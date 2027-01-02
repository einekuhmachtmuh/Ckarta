#include "../../c/net/ck_iocp_tls_transport.h"
#include "../../c/net/ck_iocp_tls_http_ingress.h"
#include "../../c/net/ck_iocp_tls_http_response_owner.h"
#include "../../c/jni/ck_request.h"
#include "../../c/net/ck_iocp_completion_router.h"
#include "../../c/net/ck_iocp_worker.h"
#include "../../c/tls/ck_tls_context_set.h"
#include "../../c/http/ck_http_tls_authority.h"

#include <openssl/err.h>
#include <openssl/ssl.h>
#include <openssl/x509_vfy.h>
#include <openssl/x509v3.h>
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define TEST_CERTIFICATE "tests/tls/fixtures/ip-server-cert.pem"
#define TEST_PRIVATE_KEY "tests/tls/fixtures/server-key.pem"

typedef struct ck_net_tls_router_test_context
{
	ck_net_iocp_connection_consumer_t *consumer;
	HANDLE published_event;
	ck_net_connection_handle_t handle;
	int publish_result;
	DWORD signal_error;
	volatile LONG fallback_completions;
} ck_net_tls_router_test_context_t;

static int ck_net_tls_router_publish(
		void *opaque, const ck_net_connection_handle_t *handle)
{
	ck_net_tls_router_test_context_t *test_context =
			(ck_net_tls_router_test_context_t *)opaque;
	int result;

	test_context->handle = *handle;
	result = ck_net_iocp_connection_consumer_publish(
			test_context->consumer, handle);
	test_context->publish_result = result;
	if (!SetEvent(test_context->published_event))
	{
		test_context->signal_error = GetLastError();
	}
	return result;
}

static int ck_net_tls_router_fallback(
		void *opaque, const ck_net_iocp_completion_t *completion)
{
	ck_net_tls_router_test_context_t *test_context =
			(ck_net_tls_router_test_context_t *)opaque;
	ck_net_io_result_t result;
	int retired = ck_net_connection_retire(completion, &result);

	if (retired < 0)
	{
		return retired;
	}
	if (retired == 0)
	{
		return 0;
	}
	ck_net_io_result_release(&result);
	InterlockedIncrement(&test_context->fallback_completions);
	return 0;
}

static void set_host_certificate(ck_config_t *config,
		const char *host_id, const char *certificate_path)
{
	char error[256];

	assert(ck_config_set_virtual_host_tls_certificate_chain(config,
			host_id, certificate_path, error, sizeof(error)) == 0);
	assert(ck_config_set_virtual_host_tls_private_key(config, host_id,
			TEST_PRIVATE_KEY, error, sizeof(error)) == 0);
}

static void build_transport_context_set(ck_config_t *config,
		ck_tls_context_set_t *context_set, const char *listener_address)
{
	char error[256];

	assert(ck_config_init(config) == 0);
	assert(ck_config_add_listener(config, "loopback", listener_address,
			"8443", "128", "4096", error, sizeof(error)) == 0);
	assert(ck_config_add_virtual_host(config, "loopback", "default",
			"default", error, sizeof(error)) == 0);
	set_host_certificate(config, "default", TEST_CERTIFICATE);

	assert(ck_config_add_virtual_host(config, "loopback", "localhost",
			"named", error, sizeof(error)) == 0);
	assert(ck_config_add_virtual_host_server_name(config, "localhost",
			"localhost", error, sizeof(error)) == 0);
	set_host_certificate(config, "localhost",
			"tests/tls/fixtures/server-cert.pem");

	assert(ck_config_add_virtual_host(config, "loopback", "example",
			"named", error, sizeof(error)) == 0);
	assert(ck_config_add_virtual_host_server_name(config, "example",
			"www.example.com", error, sizeof(error)) == 0);
	set_host_certificate(config, "example",
			"tests/tls/fixtures/wildcard-server-cert.pem");

	assert(ck_config_validate(config, error, sizeof(error)) == 0);
	assert(ck_tls_context_set_init(context_set, config, 0) == CK_TLS_OK);
	assert(context_set->server_count == 3U);
}

static int test_server_certificate_matches_dns_id(X509 *certificate,
		const char *dns_name)
{
	X509_STORE *store = NULL;
	X509_STORE_CTX *verify_context = NULL;
	X509_VERIFY_PARAM *verify_parameters;
	int result = 0;

	/*
	 * OpenSSL 4.1 deprecates X509_check_host(). Use the same supported
	 * verification-parameter path as the TLS engine and trust only the
	 * observed leaf. PARTIAL_CHAIN keeps this a leaf SAN check, not an
	 * issuer-chain trust assertion.
	 */
	ERR_clear_error();
	store = X509_STORE_new();
	verify_context = X509_STORE_CTX_new();
	if (store == NULL || verify_context == NULL)
	{
		goto done;
	}
	if (X509_STORE_add_cert(store, certificate) != 1 ||
			X509_STORE_CTX_init(verify_context, store, certificate, NULL) != 1)
	{
		goto done;
	}
	verify_parameters = X509_STORE_CTX_get0_param(verify_context);
	if (verify_parameters == NULL)
	{
		goto done;
	}
	X509_VERIFY_PARAM_set_hostflags(verify_parameters,
			X509_CHECK_FLAG_NEVER_CHECK_SUBJECT |
			X509_CHECK_FLAG_NO_PARTIAL_WILDCARDS);
	if (X509_VERIFY_PARAM_set1_host(verify_parameters, dns_name, 0U) != 1 ||
			X509_VERIFY_PARAM_set_flags(verify_parameters,
					X509_V_FLAG_PARTIAL_CHAIN) != 1)
	{
		goto done;
	}
	result = X509_verify_cert(verify_context);

done:
	X509_STORE_CTX_free(verify_context);
	X509_STORE_free(store);
	return result;
}

static int test_server_certificate_matches_ip_id(X509 *certificate,
		const char *ip_address)
{
	X509_STORE *store = NULL;
	X509_STORE_CTX *verify_context = NULL;
	X509_VERIFY_PARAM *verify_parameters;
	int result = 0;

	ERR_clear_error();
	store = X509_STORE_new();
	verify_context = X509_STORE_CTX_new();
	if (store == NULL || verify_context == NULL)
	{
		goto done;
	}
	if (X509_STORE_add_cert(store, certificate) != 1 ||
			X509_STORE_CTX_init(verify_context, store, certificate, NULL) != 1)
	{
		goto done;
	}
	verify_parameters = X509_STORE_CTX_get0_param(verify_context);
	if (verify_parameters == NULL ||
			X509_VERIFY_PARAM_set1_ip_asc(verify_parameters, ip_address) != 1 ||
			X509_VERIFY_PARAM_set_flags(verify_parameters,
				X509_V_FLAG_PARTIAL_CHAIN) != 1)
	{
		goto done;
	}
	result = X509_verify_cert(verify_context);

done:
	X509_STORE_CTX_free(verify_context);
	X509_STORE_free(store);
	return result;
}
static void wait_for_operations(ck_net_runtime_t *runtime,
	ck_net_connection_t *connection,
	ck_net_iocp_tls_transport_t *transport)
{
	DWORD start = GetTickCount();
	while (InterlockedCompareExchange(&runtime->outstanding_operations,
			0, 0) != 0
			|| InterlockedCompareExchange(&connection->outstanding_operations,
					0, 0) != 0
			|| InterlockedCompareExchange(&connection->active_results,
					0, 0) != 0
			|| InterlockedCompareExchange(
					&connection->active_completion_dispatches, 0, 0) != 0
			|| InterlockedCompareExchange(&transport->active_callbacks,
					0, 0) != 0)
	{
		assert(GetTickCount() - start < 10000U);
		Sleep(1);
	}
}


static void wait_for_tls_http_event(
		ck_net_iocp_tls_http_ingress_t *owner,
		ck_net_tls_http_ingress_event_t expected,
		const ck_http_request_t **request,
		const unsigned char **body_data,
		size_t *body_length)
{
	DWORD start = GetTickCount();
	for (;;)
	{
		ck_net_tls_http_ingress_event_t event;
		unsigned http_status = 0;
		DWORD transport_error = ERROR_SUCCESS;
		int result = ck_net_iocp_tls_http_ingress_next_event(owner,
				&event, request, body_data, body_length, &http_status,
				&transport_error);
		assert(result == 0);
		if (event != CK_NET_TLS_HTTP_EVENT_NEED_INPUT)
		{
			if (event != expected)
			{
				(void)fprintf(stderr,
						"TLS HTTP ingress event mismatch: expected=%d actual=%d status=%u transport=%lu\n",
						(int)expected, (int)event, http_status,
						(unsigned long)transport_error);
			}
			assert(event == expected);
			return;
		}
		assert(ck_net_iocp_tls_http_ingress_event(owner) != NULL);
		assert(WaitForSingleObject(
				ck_net_iocp_tls_http_ingress_event(owner), 500U)
				!= WAIT_FAILED);
		assert(GetTickCount() - start < 10000U);
	}
}

static void wait_for_tls_http_authority_rejection(
		ck_net_iocp_tls_http_ingress_t *owner, unsigned expected_status)
{
	DWORD start = GetTickCount();
	for (;;)
	{
		ck_net_tls_http_ingress_event_t event;
		const ck_http_request_t *request = NULL;
		const unsigned char *body_data = NULL;
		size_t body_length = 0;
		unsigned http_status = 0;
		DWORD transport_error = ERROR_SUCCESS;
		assert(ck_net_iocp_tls_http_ingress_next_event(owner,
				&event, &request, &body_data, &body_length, &http_status,
				&transport_error) == 0);
		if (event == CK_NET_TLS_HTTP_EVENT_NEED_INPUT)
		{
			assert(WaitForSingleObject(
					ck_net_iocp_tls_http_ingress_event(owner), 500U)
					!= WAIT_FAILED);
			assert(GetTickCount() - start < 10000U);
			continue;
		}
		assert(event == CK_NET_TLS_HTTP_EVENT_AUTHORITY_REJECTED);
		assert(http_status == expected_status);
		assert(request == NULL && body_data == NULL && body_length == 0U);
		assert(transport_error == ERROR_SUCCESS);
		return;
	}
}

static void wait_for_tls_http_protocol_error(
		ck_net_iocp_tls_http_ingress_t *owner, unsigned expected_status)
{
	DWORD start = GetTickCount();
	for (;;)
	{
		ck_net_tls_http_ingress_event_t event;
		const ck_http_request_t *request = NULL;
		const unsigned char *body_data = NULL;
		size_t body_length = 0;
		unsigned http_status = 0;
		DWORD transport_error = ERROR_SUCCESS;
		assert(ck_net_iocp_tls_http_ingress_next_event(owner,
				&event, &request, &body_data, &body_length, &http_status,
				&transport_error) == 0);
		if (event == CK_NET_TLS_HTTP_EVENT_NEED_INPUT)
		{
			assert(WaitForSingleObject(
					ck_net_iocp_tls_http_ingress_event(owner), 500U)
					!= WAIT_FAILED);
			assert(GetTickCount() - start < 10000U);
			continue;
		}
		assert(event == CK_NET_TLS_HTTP_EVENT_PROTOCOL_ERROR);
		assert(http_status == expected_status);
		assert(request == NULL && body_data == NULL && body_length == 0U);
		assert(transport_error == ERROR_SUCCESS);
		return;
	}
}

static void wait_for_tls_http_chunk_crlf_fragment(
		ck_net_iocp_tls_http_ingress_t *owner)
{
	DWORD start = GetTickCount();
	for (;;)
	{
		ck_net_tls_http_ingress_event_t event;
		const ck_http_request_t *request = NULL;
		const unsigned char *body_data = NULL;
		size_t body_length = 0;
		unsigned http_status = 0;
		DWORD transport_error = ERROR_SUCCESS;
		assert(ck_net_iocp_tls_http_ingress_next_event(owner,
				&event, &request, &body_data, &body_length, &http_status,
				&transport_error) == 0);
		assert(event == CK_NET_TLS_HTTP_EVENT_NEED_INPUT);
		if (owner->input.chunked.state == CK_HTTP_CHUNKED_DATA_CRLF
				&& owner->staging_size == 1U
				&& owner->staging[0] == '\r')
		{
			return;
		}
		assert(WaitForSingleObject(
				ck_net_iocp_tls_http_ingress_event(owner), 100U)
				!= WAIT_FAILED);
		assert(GetTickCount() - start < 10000U);
	}
}

static void wait_for_tls_http_partial_header(
		ck_net_iocp_tls_http_ingress_t *owner)
{
	DWORD start = GetTickCount();
	for (;;)
	{
		ck_net_tls_http_ingress_event_t event;
		const ck_http_request_t *request = NULL;
		const unsigned char *body_data = NULL;
		size_t body_length = 0;
		unsigned http_status = 0;
		DWORD transport_error = ERROR_SUCCESS;
		assert(WaitForSingleObject(
				ck_net_iocp_tls_http_ingress_event(owner), 500U)
				!= WAIT_FAILED);
		assert(ck_net_iocp_tls_http_ingress_next_event(owner,
				&event, &request, &body_data, &body_length, &http_status,
				&transport_error) == 0);
		assert(event == CK_NET_TLS_HTTP_EVENT_NEED_INPUT);
		if (owner->input.parser.length != 0)
		{
			return;
		}
		assert(GetTickCount() - start < 10000U);
	}
}

static ck_http_tls_authority_result_t validate_http_tls_authority_text(
		const ck_tls_context_set_t *context_set,
		ck_tls_session_t *session, const char *request_text)
{
	ck_http_parser_t parser;
	ck_http_request_t request;
	size_t consumed = 0;
	ck_http_parse_result_t parse_result;
	size_t length;

	assert(request_text != NULL);
	length = strlen(request_text);
	ck_http_parser_init(&parser);
	parse_result = ck_http_parser_feed(&parser, request_text, length,
			&consumed, &request);
	if (parse_result != CK_HTTP_PARSE_COMPLETE || consumed != length)
	{
		return CK_HTTP_TLS_AUTHORITY_BAD_REQUEST;
	}
	return ck_http_tls_authority_validate(context_set, session, &request);
}

static void assert_http_tls_authority(
		const ck_tls_context_set_t *context_set,
		ck_tls_session_t *session, const char *request_text,
		ck_http_tls_authority_result_t expected)
{
	assert(validate_http_tls_authority_text(
			context_set, session, request_text) == expected);
}

static void test_http_tls_authority_binding(
		const ck_tls_context_set_t *context_set,
		ck_tls_session_t *session, const char *origin_authority,
		const char *origin_host, const char *absolute_target,
		const char *mismatched_authority)
{
	char request[1024];
	ck_tls_context_set_t wrong_set;

	assert(origin_authority != NULL);
	assert(origin_host != NULL);
	assert(absolute_target != NULL);
	assert(mismatched_authority != NULL);
	(void)snprintf(request, sizeof(request),
			"GET /path HTTP/1.1\r\nHost: %s\r\n\r\n",
			origin_authority);
	assert_http_tls_authority(context_set, session, request,
			CK_HTTP_TLS_AUTHORITY_MATCH);
	(void)snprintf(request, sizeof(request),
			"OPTIONS * HTTP/1.1\r\nHost: %s\r\n\r\n",
			origin_authority);
	assert_http_tls_authority(context_set, session, request,
			CK_HTTP_TLS_AUTHORITY_MATCH);

	(void)snprintf(request, sizeof(request),
			"GET %s HTTP/1.1\r\nHost: wrong.example:8443\r\n\r\n",
			absolute_target);
	assert_http_tls_authority(context_set, session, request,
			CK_HTTP_TLS_AUTHORITY_MATCH);

	(void)snprintf(request, sizeof(request),
			"GET /path HTTP/1.1\r\nHost: %s\r\n\r\n",
			mismatched_authority);
	assert_http_tls_authority(context_set, session, request,
			CK_HTTP_TLS_AUTHORITY_MISDIRECTED);
	(void)snprintf(request, sizeof(request),
			"GET /path HTTP/1.1\r\nHost: %s:9443\r\n\r\n",
			origin_host);
	assert_http_tls_authority(context_set, session, request,
			CK_HTTP_TLS_AUTHORITY_MISDIRECTED);
	(void)snprintf(request, sizeof(request),
			"GET /path HTTP/1.1\r\nHost: %s\r\n\r\n",
			origin_host);
	assert_http_tls_authority(context_set, session, request,
			CK_HTTP_TLS_AUTHORITY_MISDIRECTED);
	(void)snprintf(request, sizeof(request),
			"GET /path HTTP/1.1\r\nHost: %s:\r\n\r\n",
			origin_host);
	assert_http_tls_authority(context_set, session, request,
			CK_HTTP_TLS_AUTHORITY_MISDIRECTED);
	(void)snprintf(request, sizeof(request),
			"GET /path HTTP/1.1\r\nHost: %s:99999\r\n\r\n",
			origin_host);
	assert_http_tls_authority(context_set, session, request,
			CK_HTTP_TLS_AUTHORITY_BAD_REQUEST);
	(void)snprintf(request, sizeof(request),
			"GET /path HTTP/1.1\r\nHost: %s:0\r\n\r\n",
			origin_host);
	assert_http_tls_authority(context_set, session, request,
			CK_HTTP_TLS_AUTHORITY_MISDIRECTED);
	(void)snprintf(request, sizeof(request),
			"GET https://%s:8443/path HTTP/1.1\r\nHost: wrong.example:8443\r\n\r\n",
			mismatched_authority);
	assert_http_tls_authority(context_set, session, request,
			CK_HTTP_TLS_AUTHORITY_MISDIRECTED);
	(void)snprintf(request, sizeof(request),
			"GET http://%s:8443/path HTTP/1.1\r\nHost: %s:8443\r\n\r\n",
			origin_host, origin_host);
	assert_http_tls_authority(context_set, session, request,
			CK_HTTP_TLS_AUTHORITY_MISDIRECTED);
	assert_http_tls_authority(context_set, session,
			"CONNECT localhost:8443 HTTP/1.1\r\nHost: ignored.example\r\n\r\n",
			CK_HTTP_TLS_AUTHORITY_NOT_IMPLEMENTED);
	assert_http_tls_authority(context_set, session,
			"GET /path HTTP/1.1\r\nHost: [v1.foo]:8443\r\n\r\n",
			CK_HTTP_TLS_AUTHORITY_NOT_IMPLEMENTED);
	assert_http_tls_authority(context_set, session,
			"GET /path HTTP/1.1\r\nHost: localhost%2F.example:8443\r\n\r\n",
			CK_HTTP_TLS_AUTHORITY_BAD_REQUEST);
	memset(&wrong_set, 0, sizeof(wrong_set));
	(void)snprintf(request, sizeof(request),
			"GET /path HTTP/1.1\r\nHost: %s\r\n\r\n",
			origin_authority);
	assert_http_tls_authority(&wrong_set, session, request,
			CK_HTTP_TLS_AUTHORITY_INVALID_SESSION);
}


typedef struct ck_tls_client_read_test_context
{
	SSL *ssl;
	unsigned char *buffer;
	size_t length;
	int result;
} ck_tls_client_read_test_context_t;

static DWORD WINAPI tls_client_read_exact_thread(void *opaque)
{
	ck_tls_client_read_test_context_t *context =
			(ck_tls_client_read_test_context_t *)opaque;
	size_t offset = 0;

	while (offset < context->length)
	{
		size_t remaining = context->length - offset;
		int capacity = remaining > 4096U ? 4096 : (int)remaining;
		int received = SSL_read(context->ssl, context->buffer + offset,
				capacity);
		if (received <= 0)
		{
			context->result = -SSL_get_error(context->ssl, received);
			return 1U;
		}
		offset += (size_t)received;
	}
	context->result = 0;
	return 0U;
}

static uint64_t test_tls_transport_write_fence(
		ck_net_iocp_tls_transport_t *transport,
		ck_net_connection_t *connection, SSL *client_ssl,
		const unsigned char *expected, size_t expected_size,
		unsigned minimum_retry_count)
{
	ck_tls_client_read_test_context_t read_context;
	HANDLE read_thread;
	HANDLE write_event;
	uint64_t fence = 0;
	unsigned retry_count = 0;
	ck_tls_result_t tls_result;
	uint64_t rejected_fence = 0;
	int fence_released = 0;

	assert(transport != NULL && connection != NULL && client_ssl != NULL);
	assert(expected != NULL && expected_size != 0U);
	memset(&read_context, 0, sizeof(read_context));
	read_context.ssl = client_ssl;
	read_context.length = expected_size;
	read_context.buffer = (unsigned char *)malloc(expected_size);
	assert(read_context.buffer != NULL);
	read_thread = CreateThread(NULL, 0, tls_client_read_exact_thread,
			&read_context, 0, NULL);
	assert(read_thread != NULL);
	write_event = ck_net_iocp_tls_transport_write_event(transport);
	assert(write_event != NULL);

	for (;;)
	{
		tls_result = ck_net_iocp_tls_transport_write_plaintext(
				transport, expected, expected_size, &fence);
		if (tls_result != CK_TLS_WANT_READ
				&& tls_result != CK_TLS_WANT_WRITE)
		{
			break;
		}
		retry_count++;
		assert(retry_count < 512U);
		assert(WaitForSingleObject(write_event, 5000U) == WAIT_OBJECT_0);
	}
	if (tls_result != CK_TLS_OK)
	{
		char diagnostic[256];
		(void)ck_net_iocp_tls_transport_get_error(
				transport, diagnostic, sizeof(diagnostic));
		(void)fprintf(stderr,
				"TLS application write failed: result=%d error=%s\n",
				(int)tls_result, diagnostic);
	}
	assert(tls_result == CK_TLS_OK);
	assert(fence != 0U);
	assert(ck_net_iocp_tls_transport_graceful_close(transport)
			== -ERROR_BUSY);
	assert(retry_count >= minimum_retry_count);
	assert(ck_net_iocp_tls_transport_write_plaintext(transport,
			expected, expected_size, &rejected_fence) == CK_TLS_BUSY);
	assert(rejected_fence == 0U);
	if (fence != UINT64_MAX)
	{
		int ignored_drained = 0;
		assert(ck_net_iocp_tls_transport_outbound_fence_drained(
				transport, fence + 1U, &ignored_drained) == -ERROR_INVALID_DATA);
	}
	{
		int drained = 0;
		assert(ck_net_iocp_tls_transport_outbound_fence_drained(
				transport, fence, &drained) == 0);
		if (!drained)
		{
			int release_result =
					ck_net_iocp_tls_transport_release_outbound_fence(
							transport, fence);
			/*
			 * SEND completion may win between the separate drained query
			 * and release calls. BUSY is required only if the fence is
			 * still pending when release takes the transport lock.
			 */
			if (release_result == 0)
			{
				fence_released = 1;
			}
			else
			{
				assert(release_result == -ERROR_BUSY);
			}
		}
	}

	if (!fence_released)
	{
		for (;;)
		{
			int drained = 0;
			int status = ck_net_iocp_tls_transport_outbound_fence_drained(
					transport, fence, &drained);
			assert(status == 0);
			if (drained)
			{
				break;
			}
			assert(WaitForSingleObject(write_event, 5000U) == WAIT_OBJECT_0);
		}
		assert(ck_net_iocp_tls_transport_release_outbound_fence(
				transport, fence) == 0);
	}
	assert(WaitForSingleObject(read_thread, 5000U) == WAIT_OBJECT_0);
	{
		DWORD thread_result = 0;
		assert(GetExitCodeThread(read_thread, &thread_result));
		assert(thread_result == 0U);
	}
	assert(read_context.result == 0);
	assert(memcmp(read_context.buffer, expected, expected_size) == 0);
	assert(CloseHandle(read_thread));
	free(read_context.buffer);
	return fence;
}

static void run_tls_transport_loopback(int protocol_version,
		const char *server_name, const char *ip_address, int address_family,
		size_t expected_host_index, int test_local_graceful_close,
		const char *origin_host,
		const char *origin_authority, const char *absolute_target,
		const char *mismatched_authority)
{
	ck_net_runtime_t runtime;
	ck_net_listener_t listener;
	ck_net_connection_registry_t registry;
	ck_net_iocp_connection_consumer_t consumer;
	ck_net_iocp_accept_dispatch_t dispatch;
	ck_net_iocp_completion_router_t router;
	ck_net_iocp_tls_http_ingress_t ingress;
	ck_net_iocp_worker_pool_t workers;
	ck_net_tls_router_test_context_t test_context;
	ck_net_connection_t *connection;
	ck_config_t config;
	ck_tls_context_set_t context_set;
	SOCKADDR_STORAGE listen_address;
	SOCKADDR_STORAGE local_address;
	int listen_address_length;
	int local_address_length;
	SOCKET client_socket = INVALID_SOCKET;
	SSL_CTX *client_context = NULL;
	SSL *client_ssl = NULL;
	DWORD timeout = 5000U;
	char request[1024];
	size_t request_length;
	char diagnostic[256];
	int result;

	assert((server_name == NULL) == (ip_address != NULL));
	assert(address_family == AF_INET || address_family == AF_INET6);

	memset(&runtime, 0, sizeof(runtime));
	memset(&listener, 0, sizeof(listener));
	memset(&registry, 0, sizeof(registry));
	memset(&consumer, 0, sizeof(consumer));
	memset(&dispatch, 0, sizeof(dispatch));
	memset(&router, 0, sizeof(router));
	memset(&ingress, 0, sizeof(ingress));
	memset(&workers, 0, sizeof(workers));
	memset(&test_context, 0, sizeof(test_context));
	memset(&config, 0, sizeof(config));
	memset(&context_set, 0, sizeof(context_set));

	build_transport_context_set(&config, &context_set,
			address_family == AF_INET6 ? "::1" : "127.0.0.1");
	test_context.consumer = &consumer;
	test_context.published_event = CreateEventW(NULL, TRUE, FALSE, NULL);
	assert(test_context.published_event != NULL);

	assert(ck_net_runtime_init(&runtime) == 0);
	assert(ck_net_connection_registry_init(&registry, &runtime, 1) == 0);
	assert(ck_net_iocp_connection_consumer_init(&consumer, &registry,
			ck_net_tls_router_fallback, &test_context) == 0);
	memset(&listen_address, 0, sizeof(listen_address));
	if (address_family == AF_INET6)
	{
		SOCKADDR_IN6 *ipv6_address = (SOCKADDR_IN6 *)&listen_address;
		ipv6_address->sin6_family = AF_INET6;
		ipv6_address->sin6_addr.u.Byte[15] = 1;
		listen_address_length = (int)sizeof(*ipv6_address);
		assert(ip_address == NULL || strcmp(ip_address, "::1") == 0);
	}
	else
	{
		SOCKADDR_IN *ipv4_address = (SOCKADDR_IN *)&listen_address;
		ipv4_address->sin_family = AF_INET;
		ipv4_address->sin_addr.s_addr = htonl(INADDR_LOOPBACK);
		listen_address_length = (int)sizeof(*ipv4_address);
		assert(ip_address == NULL || strcmp(ip_address, "127.0.0.1") == 0);
	}
	assert(ck_net_listener_open_sockaddr(&runtime, &listener,
			(const SOCKADDR *)&listen_address, listen_address_length - 1, 8)
			== -ERROR_INVALID_PARAMETER);
	assert(!listener.initialized);
	assert(ck_net_listener_open_sockaddr(&runtime, &listener,
			(const SOCKADDR *)&listen_address, listen_address_length, 8) == 0);
	assert(ck_net_listener_get_local_sockaddr(&listener, &local_address,
			&local_address_length) == 0);
	assert(local_address.ss_family == address_family);
	assert(listener.address_family == address_family);
	if (address_family == AF_INET6)
	{
		DWORD ipv6_only = 0;
		int ipv6_only_length = (int)sizeof(ipv6_only);
		assert(getsockopt(listener.socket, IPPROTO_IPV6, IPV6_V6ONLY,
				(char *)&ipv6_only, &ipv6_only_length) == 0);
		assert(ipv6_only == 1);
	}

	assert(ck_net_iocp_accept_dispatch_init(&dispatch, &listener, &registry,
			ck_net_tls_router_publish, &test_context, NULL, NULL) == 0);
	assert(ck_net_iocp_completion_router_init(&router, &consumer, 1) == 0);
	assert(ck_net_iocp_completion_router_register_accept_dispatch(
			&router, &dispatch) == 0);
	assert(ck_net_iocp_completion_router_seal(&router) == 0);
	assert(ck_net_iocp_worker_pool_start(&workers, &runtime, 2,
			ck_net_iocp_completion_router_completion, &router) == 0);
	assert(ck_net_iocp_accept_dispatch_start(&dispatch) == 0);

	client_socket = WSASocketW(address_family, SOCK_STREAM, IPPROTO_TCP,
			NULL, 0, 0);
	assert(client_socket != INVALID_SOCKET);
	assert(setsockopt(client_socket, SOL_SOCKET, SO_RCVTIMEO,
			(const char *)&timeout, (int)sizeof(timeout)) == 0);
	assert(setsockopt(client_socket, SOL_SOCKET, SO_SNDTIMEO,
			(const char *)&timeout, (int)sizeof(timeout)) == 0);
	assert(connect(client_socket, (const SOCKADDR *)&local_address,
			local_address_length) == 0);
	assert(WaitForSingleObject(test_context.published_event, 5000)
			== WAIT_OBJECT_0);
	assert(test_context.signal_error == ERROR_SUCCESS);
	assert(test_context.publish_result == 0);
	assert(ck_net_iocp_tls_http_ingress_init_from_consumer(
			&ingress, &context_set, &consumer) == 0);
	assert(ingress.listener_index == 0U);
	assert(ck_net_iocp_tls_http_ingress_start(&ingress) == 0);
	assert(ingress.transport.initialized);
	assert(ingress.handle.generation == test_context.handle.generation);
	connection = ingress.transport.lease.connection;
	assert(connection != NULL);

	client_context = SSL_CTX_new(TLS_client_method());
	assert(client_context != NULL);
	assert(SSL_CTX_set_min_proto_version(client_context,
			protocol_version) == 1);
	assert(SSL_CTX_set_max_proto_version(client_context,
			protocol_version) == 1);
	SSL_CTX_set_verify(client_context, SSL_VERIFY_NONE, NULL);
	SSL_CTX_set_security_level(client_context, 0);
	client_ssl = SSL_new(client_context);
	assert(client_ssl != NULL);
	assert(SSL_set_fd(client_ssl, (int)client_socket) == 1);
	if (server_name != NULL)
	{
		assert(SSL_set_tlsext_host_name(client_ssl, server_name) == 1);
	}
	ERR_clear_error();
	result = SSL_connect(client_ssl);
	if (result != 1)
	{
		int ssl_error = SSL_get_error(client_ssl, result);
		unsigned long openssl_error = ERR_get_error();
		ERR_error_string_n(openssl_error, diagnostic, sizeof(diagnostic));
		(void)fprintf(stderr,
				"TLS transport client handshake failed: SSL_get_error=%d %s\n",
				ssl_error, diagnostic);
	}
	assert(result == 1);

	request_length = (size_t)snprintf(request, sizeof(request),
			"POST /one HTTP/1.1\r\nHost: %s\r\n"
			"Content-Length: 5\r\n\r\nhello"
			"POST /two HTTP/1.1\r\nHost: %s\r\n"
			"Transfer-Encoding: chunked\r\n\r\n"
			"3\r\nabc\r\n0\r\nX-Test: value\r\n\r\n"
			"GET /three HTTP/1.1\r\nHost: %s\r\n\r\n",
			origin_authority, origin_authority, origin_authority);
	assert(request_length > 0U && request_length < sizeof(request));
	{
		const char *host_start = strstr(request, "\r\nHost:");
		const char *chunk_tail = strstr(request, "\n0\r\nX-Test: value");
		size_t first_fragment;
		size_t chunk_tail_offset;
		assert(host_start != NULL && chunk_tail != NULL);
		first_fragment = (size_t)(host_start - request) + 7U;
		chunk_tail_offset = (size_t)(chunk_tail - request);
		assert(first_fragment < chunk_tail_offset
				&& chunk_tail_offset < request_length);
		assert(SSL_write(client_ssl, request, (int)first_fragment)
				== (int)first_fragment);
		wait_for_tls_http_partial_header(&ingress);
		assert(SSL_write(client_ssl, request + first_fragment,
				(int)(chunk_tail_offset - first_fragment))
				== (int)(chunk_tail_offset - first_fragment));
	}
	{
		const ck_http_request_t *parsed_request = NULL;
		const unsigned char *body_data = NULL;
		size_t body_length = 0;
		wait_for_tls_http_event(&ingress,
				CK_NET_TLS_HTTP_EVENT_REQUEST_HEADERS,
				&parsed_request, &body_data, &body_length);
		assert(parsed_request != NULL);
		assert(parsed_request->method.length == 4U);
		assert(memcmp(parsed_request->method.data, "POST", 4U) == 0);
		assert(parsed_request->body_mode == CK_HTTP_BODY_CONTENT_LENGTH);
		wait_for_tls_http_event(&ingress, CK_NET_TLS_HTTP_EVENT_BODY,
				&parsed_request, &body_data, &body_length);
		assert(body_length == 5U && memcmp(body_data, "hello", 5U) == 0);
		assert(ck_net_iocp_tls_http_ingress_ack_body(&ingress) == 0);
		wait_for_tls_http_event(&ingress,
				CK_NET_TLS_HTTP_EVENT_MESSAGE_COMPLETE,
				&parsed_request, &body_data, &body_length);
		assert(ck_net_iocp_tls_http_ingress_next_request(&ingress) == 0);

		wait_for_tls_http_event(&ingress,
				CK_NET_TLS_HTTP_EVENT_REQUEST_HEADERS,
				&parsed_request, &body_data, &body_length);
		assert(parsed_request->body_mode == CK_HTTP_BODY_CHUNKED);
		wait_for_tls_http_event(&ingress, CK_NET_TLS_HTTP_EVENT_BODY,
				&parsed_request, &body_data, &body_length);
		assert(body_length == 3U && memcmp(body_data, "abc", 3U) == 0);
		assert(ck_net_iocp_tls_http_ingress_ack_body(&ingress) == 0);
		wait_for_tls_http_chunk_crlf_fragment(&ingress);
		{
			const char *chunk_tail = strstr(request, "\n0\r\nX-Test: value");
			size_t chunk_tail_offset;
			assert(chunk_tail != NULL);
			chunk_tail_offset = (size_t)(chunk_tail - request);
			assert(SSL_write(client_ssl, request + chunk_tail_offset,
					(int)(request_length - chunk_tail_offset))
					== (int)(request_length - chunk_tail_offset));
		}
		wait_for_tls_http_event(&ingress,
				CK_NET_TLS_HTTP_EVENT_MESSAGE_COMPLETE,
				&parsed_request, &body_data, &body_length);
		printf("CKARTA_IOCP_TLS_HTTP_CHUNK_CRLF_SPLIT_OK\n");
		assert(ck_net_iocp_tls_http_ingress_next_request(&ingress) == 0);

		wait_for_tls_http_event(&ingress,
				CK_NET_TLS_HTTP_EVENT_REQUEST_HEADERS,
				&parsed_request, &body_data, &body_length);
		assert(parsed_request->method.length == 3U);
		assert(memcmp(parsed_request->method.data, "GET", 3U) == 0);
		wait_for_tls_http_event(&ingress,
				CK_NET_TLS_HTTP_EVENT_MESSAGE_COMPLETE,
				&parsed_request, &body_data, &body_length);
		assert(ck_net_iocp_tls_http_ingress_next_request(&ingress) == 0);
	}
	{
		static const unsigned char response_one[] =
				"HTTP/1.1 204 No Content\r\n\r\n";
		static const unsigned char response_two[] =
				"HTTP/1.1 200 OK\r\nContent-Length: 3\r\n\r\nok!";
		uint64_t response_one_fence;
		uint64_t response_two_fence;
		response_one_fence = test_tls_transport_write_fence(
				&ingress.transport, connection, client_ssl,
				response_one, sizeof(response_one) - 1U, 0U);
		response_two_fence = test_tls_transport_write_fence(
				&ingress.transport, connection, client_ssl,
				response_two, sizeof(response_two) - 1U, 0U);
		assert(response_two_fence > response_one_fence);
		if (expected_host_index == 1U)
		{
			size_t large_size = 128U * 1024U;
			unsigned char *large_response =
					(unsigned char *)malloc(large_size);
			size_t index;
			assert(large_response != NULL);
			for (index = 0; index < large_size; index++)
			{
				large_response[index] =
						(unsigned char)('a' + (index % 23U));
			}
			assert(ck_net_connection_test_set_max_send_chunk_size(
					connection, 1024U) == 0);
			{
				uint64_t large_fence = test_tls_transport_write_fence(
						&ingress.transport, connection, client_ssl,
						large_response, large_size, 1U);
				assert(large_fence > response_two_fence);
			}
			assert(ingress.transport.test_partial_send_completions != 0U);
			assert(ck_net_connection_test_set_max_send_chunk_size(
					connection, 0U) == 0);
			free(large_response);
			printf("CKARTA_IOCP_TLS_TRANSPORT_WRITE_FENCE_OK\n");
		}
	}
	if (test_local_graceful_close)
	{
		char unexpected_data;
		int read_result;

		assert(ck_net_iocp_tls_transport_graceful_close(
				&ingress.transport) == 0);
		read_result = SSL_read(client_ssl, &unexpected_data,
				(int)sizeof(unexpected_data));
		assert(read_result == 0);
		assert(SSL_get_error(client_ssl, read_result)
				== SSL_ERROR_ZERO_RETURN);
		assert(WaitForSingleObject(
				ck_net_iocp_tls_http_ingress_event(&ingress), 5000U)
				== WAIT_OBJECT_0);
		assert(ck_net_iocp_tls_transport_state(&ingress.transport)
				== CK_NET_TLS_TRANSPORT_LOCAL_CLOSING);
		printf("CKARTA_IOCP_TLS_TRANSPORT_GRACEFUL_CLOSE_NOTIFY_OK\n");
	}
	else if (expected_host_index == 1U)
	{
		request_length = (size_t)snprintf(request, sizeof(request),
				"GET /wrong-host HTTP/1.1\r\nHost: %s:8443\r\n\r\n",
				mismatched_authority);
		assert(request_length > 0U && request_length < sizeof(request));
		assert(SSL_write(client_ssl, request, (int)request_length)
				== (int)request_length);
		wait_for_tls_http_authority_rejection(&ingress, 421U);
		printf("CKARTA_IOCP_TLS_HTTP_AUTHORITY_REJECT_BEFORE_EXPOSURE_OK\n");
	}
	else if (expected_host_index == 2U)
	{
		const ck_http_request_t *parsed_request = NULL;
		const unsigned char *body_data = NULL;
		size_t body_length = 0;
		request_length = (size_t)snprintf(request, sizeof(request),
				"POST /fragmented-body HTTP/1.1\r\nHost: %s\r\n"
				"Content-Length: 4\r\n\r\nda",
				origin_authority);
		assert(request_length > 0U && request_length < sizeof(request));
		assert(SSL_write(client_ssl, request, (int)request_length)
				== (int)request_length);
		wait_for_tls_http_event(&ingress,
				CK_NET_TLS_HTTP_EVENT_REQUEST_HEADERS,
				&parsed_request, &body_data, &body_length);
		wait_for_tls_http_event(&ingress, CK_NET_TLS_HTTP_EVENT_BODY,
				&parsed_request, &body_data, &body_length);
		assert(body_length == 2U && memcmp(body_data, "da", 2U) == 0);
		assert(ck_net_iocp_tls_http_ingress_ack_body(&ingress) == 0);
		assert(SSL_write(client_ssl, "ta", 2) == 2);
		wait_for_tls_http_event(&ingress, CK_NET_TLS_HTTP_EVENT_BODY,
				&parsed_request, &body_data, &body_length);
		assert(body_length == 2U && memcmp(body_data, "ta", 2U) == 0);
		assert(ck_net_iocp_tls_http_ingress_ack_body(&ingress) == 0);
		wait_for_tls_http_event(&ingress,
				CK_NET_TLS_HTTP_EVENT_MESSAGE_COMPLETE,
				&parsed_request, &body_data, &body_length);
		assert(ck_net_iocp_tls_http_ingress_next_request(&ingress) == 0);
		printf("CKARTA_IOCP_TLS_HTTP_BODY_FRAGMENT_ACK_OK\n");
		{
			static const char partial_request[] =
					"GET /incomplete HTTP/1.1\r\nHost:";
			assert(SSL_write(client_ssl, partial_request,
					(int)(sizeof(partial_request) - 1U))
					== (int)(sizeof(partial_request) - 1U));
		}
	}
	else
	{
		const ck_http_request_t *parsed_request = NULL;
		const unsigned char *body_data = NULL;
		size_t body_length = 0;
		request_length = (size_t)snprintf(request, sizeof(request),
				"POST /shutdown HTTP/1.1\r\nHost: %s\r\n"
				"Content-Length: 4\r\n\r\ndata",
				origin_authority);
		assert(request_length > 0U && request_length < sizeof(request));
		assert(SSL_write(client_ssl, request, (int)request_length)
				== (int)request_length);
		wait_for_tls_http_event(&ingress,
				CK_NET_TLS_HTTP_EVENT_REQUEST_HEADERS,
				&parsed_request, &body_data, &body_length);
		wait_for_tls_http_event(&ingress, CK_NET_TLS_HTTP_EVENT_BODY,
				&parsed_request, &body_data, &body_length);
		assert(body_length == 4U && memcmp(body_data, "data", 4U) == 0);
		assert(ck_net_iocp_tls_http_ingress_shutdown(&ingress)
				== -ERROR_BUSY);
		assert(ck_net_iocp_tls_http_ingress_ack_body(&ingress) == 0);
		assert(ck_net_iocp_tls_http_ingress_release_request_for_shutdown(
				&ingress) == 0);
		printf("CKARTA_IOCP_TLS_HTTP_BORROWED_SHUTDOWN_OK\n");
	}
	{
		test_http_tls_authority_binding(&context_set,
				&ingress.transport.session, origin_authority, origin_host,
				absolute_target, mismatched_authority);
	}
	{
		ck_tls_session_info_t session_info;

		size_t selected_host_index = (size_t)-1;

		assert(ck_tls_session_get_info(&ingress.transport.session,
				&session_info) == CK_TLS_OK);
		assert(session_info.protocol_version == protocol_version);
		assert(ck_tls_session_get_virtual_host_index(
				&ingress.transport.session, &selected_host_index) == CK_TLS_OK);
		assert(selected_host_index == expected_host_index);
		assert(ck_tls_context_set_destroy(&context_set) == CK_TLS_BUSY);
		if (ip_address != NULL)
		{
			X509 *server_certificate;

			assert(session_info.server_name[0] == '\0');
			server_certificate = SSL_get1_peer_certificate(client_ssl);
			assert(server_certificate != NULL);
			assert(test_server_certificate_matches_ip_id(server_certificate,
					ip_address) == 1);
			X509_free(server_certificate);
		}
		else
		{
			X509 *server_certificate;

			assert(strcmp(session_info.server_name, server_name) == 0);
			server_certificate = SSL_get1_peer_certificate(client_ssl);
			assert(server_certificate != NULL);
			assert(test_server_certificate_matches_dns_id(server_certificate,
					server_name) == 1);
			X509_free(server_certificate);
		}
	}

	if (!test_local_graceful_close)
	{
		result = SSL_shutdown(client_ssl);
		assert(result == 0 || result == 1);
		if (result == 0)
		{
			memset(request, 0, sizeof(request));
			result = SSL_read(client_ssl, request, (int)sizeof(request));
			assert(result == 0);
			assert(SSL_get_error(client_ssl, result) == SSL_ERROR_ZERO_RETURN);
			assert(SSL_shutdown(client_ssl) == 1);
		}
	}
	if (expected_host_index == 2U && !test_local_graceful_close)
	{
		wait_for_tls_http_protocol_error(&ingress, 400U);
		printf("CKARTA_IOCP_TLS_HTTP_CLOSE_NOTIFY_INCOMPLETE_400_OK\n");
	}
	else
	{
		assert(WaitForSingleObject(
				ck_net_iocp_tls_http_ingress_event(&ingress), 5000)
				== WAIT_OBJECT_0);
	}
	assert(ck_net_iocp_tls_transport_state(&ingress.transport)
			== (test_local_graceful_close
					? CK_NET_TLS_TRANSPORT_LOCAL_CLOSING
					: CK_NET_TLS_TRANSPORT_PEER_CLOSED));

	assert(ck_net_iocp_accept_dispatch_stop(&dispatch) == 0);
	assert(ck_net_iocp_accept_dispatch_wait_idle(&dispatch, 5000) == 0);
	wait_for_operations(&runtime, connection, &ingress.transport);
	if (test_local_graceful_close)
	{
		assert(ingress.transport.socket_close_started);
		assert(!ingress.transport.receive_pending);
	}
	assert(ck_net_iocp_tls_http_ingress_shutdown(&ingress) == 0);
	SSL_free(client_ssl);
	client_ssl = NULL;
	SSL_CTX_free(client_context);
	client_context = NULL;
	assert(closesocket(client_socket) == 0);
	client_socket = INVALID_SOCKET;

	assert(ck_net_runtime_begin_shutdown(&runtime) == 0);
	assert(ck_net_iocp_worker_pool_stop(&workers) == 0);
	assert(ck_net_iocp_completion_router_error(&router) == ERROR_SUCCESS);
	assert(InterlockedCompareExchange(
			&test_context.fallback_completions, 0, 0) == 0);
	assert(ck_net_iocp_completion_router_destroy(&router) == 0);
	assert(ck_net_iocp_accept_dispatch_retry_cleanup(&dispatch) == 0);
	assert(ck_net_iocp_accept_dispatch_destroy(&dispatch) == 0);
	assert(ck_net_listener_destroy(&listener) == 0);
	assert(ck_net_iocp_connection_consumer_destroy(&consumer) == 0);
	assert(ck_net_connection_registry_destroy(&registry) == 0);
	assert(ck_tls_context_set_destroy(&context_set) == CK_TLS_OK);
	ck_config_destroy(&config);
	assert(CloseHandle(test_context.published_event));
	assert(ck_net_runtime_destroy(&runtime) == 0);

	if (ip_address != NULL && address_family == AF_INET)
	{
		printf("CKARTA_IOCP_TLS_TRANSPORT_NO_SNI_IP_ID_OK\n");
	}
	if (ip_address != NULL && address_family == AF_INET6)
	{
		printf("CKARTA_IOCP_TLS_TRANSPORT_IPV6_NO_SNI_IP_ID_OK\n");
	}
}


static void wait_for_managed_tls_plaintext(
		ck_net_iocp_tls_http_ingress_t *owner, size_t expected_bytes)
{
	uint64_t deadline = GetTickCount64() + 5000U;

	for (;;)
	{
		size_t observed;
		EnterCriticalSection(&owner->transport.lock);
		observed = owner->transport.plaintext_size;
		LeaveCriticalSection(&owner->transport.lock);
		if (observed >= expected_bytes)
		{
			return;
		}
		assert(GetTickCount64() < deadline);
		Sleep(1U);
	}
}

static void wait_for_managed_tls_transport_eof(
		ck_net_iocp_tls_http_ingress_t *owner)
{
	uint64_t deadline = GetTickCount64() + 5000U;

	for (;;)
	{
		int eof_pending;
		EnterCriticalSection(&owner->transport.lock);
		eof_pending = owner->transport.transport_eof_pending;
		LeaveCriticalSection(&owner->transport.lock);
		if (eof_pending)
		{
			return;
		}
		assert(GetTickCount64() < deadline);
		Sleep(1U);
	}
}

typedef struct ck_managed_event_gap_test_context
{
	SSL *client_ssl;
	ck_net_iocp_tls_http_ingress_t *owner;
	const char *first_fragment;
	const char *second_fragment;
	size_t total_bytes;
	int called;
} ck_managed_event_gap_test_context_t;

static void managed_event_gap_send_hook(void *opaque, HANDLE event_handle)
{
	ck_managed_event_gap_test_context_t *context =
			(ck_managed_event_gap_test_context_t *)opaque;
	size_t first_length = strlen(context->first_fragment);
	size_t second_length = strlen(context->second_fragment);

	/* The parser has returned NEED_INPUT and the worker has not consumed data. */
	assert(WaitForSingleObject(event_handle, 0) == WAIT_TIMEOUT);
	assert(SSL_write(context->client_ssl, context->first_fragment,
			(int)first_length) == (int)first_length);
	assert(WaitForSingleObject(event_handle, 5000U) == WAIT_OBJECT_0);
	assert(SSL_write(context->client_ssl, context->second_fragment,
			(int)second_length) == (int)second_length);
	wait_for_managed_tls_plaintext(context->owner, context->total_bytes);
	/* A manual-reset event remains signalled across both plaintext arrivals. */
	assert(WaitForSingleObject(event_handle, 0) == WAIT_OBJECT_0);
	context->called += 1;
}

static int drive_managed_tls_http_response_owner(
		ck_net_iocp_tls_http_response_owner_t *owner,
		ck_net_iocp_tls_http_ingress_t *ingress)
{
	uint64_t started = GetTickCount64();

	for (;;)
	{
		int result = ck_net_iocp_tls_http_response_owner_progress(owner,
				ingress);
		HANDLE write_event;
		DWORD wait_result;

		if (result != CK_NET_TLS_HTTP_RESPONSE_PROGRESS_WAIT_FOR_EVENT)
		{
			return result;
		}

		/*
		 * The ingress response_pending gate must remain authoritative while
		 * OpenSSL borrows the source or the outbound fence is still pending.
		 */
		{
			ck_net_tls_http_ingress_event_t blocked_event =
					CK_NET_TLS_HTTP_EVENT_TIMEOUT;
			const ck_http_request_t *blocked_request =
					&ingress->input.request;
			const unsigned char *blocked_body_data =
					(const unsigned char *)"sentinel";
			size_t blocked_body_length = 1U;
			unsigned blocked_http_status = 99U;
			DWORD blocked_transport_error = ERROR_INVALID_HANDLE;
			ck_net_tls_http_deadline_phase_t blocked_timeout_phase =
					CK_NET_TLS_HTTP_DEADLINE_HANDSHAKE;
			int gate_result = ck_net_iocp_tls_http_ingress_next_event_wait(
					ingress, &blocked_event, &blocked_request,
					&blocked_body_data, &blocked_body_length,
					&blocked_http_status, &blocked_transport_error,
					&blocked_timeout_phase);

			assert(gate_result == -ERROR_BUSY);
			assert(blocked_event == CK_NET_TLS_HTTP_EVENT_NEED_INPUT);
			assert(blocked_request == NULL && blocked_body_data == NULL);
			assert(blocked_body_length == 0U && blocked_http_status == 0U);
			assert(blocked_transport_error == ERROR_SUCCESS);
			assert(blocked_timeout_phase == CK_NET_TLS_HTTP_DEADLINE_NONE);
		}
		write_event = ck_net_iocp_tls_http_response_owner_write_event(
				owner, ingress);
		assert(write_event != NULL);
		wait_result = WaitForSingleObject(write_event, 5000U);
		if (wait_result != WAIT_OBJECT_0)
		{
			(void)fprintf(stderr,
					"TLS HTTP response owner wait failed: wait=%lu error=%lu\n",
					(unsigned long)wait_result,
					(unsigned long)(wait_result == WAIT_FAILED
							? GetLastError() : ERROR_SUCCESS));
			assert(wait_result == WAIT_OBJECT_0);
		}
		assert(GetTickCount64() - started < 30000U);
	}
}

static void read_tls_exact(SSL *ssl, const char *expected, size_t length)
{
	char actual[CK_HTTP_RESPONSE_HEADER_BUFFER_BYTES
			+ CK_HTTP_RESPONSE_BODY_BUFFER_BYTES];
	size_t received = 0;

	assert(ssl != NULL && expected != NULL && length <= sizeof(actual));
	while (received < length)
	{
		int chunk = (int)(length - received);
		int result = SSL_read(ssl, actual + received, chunk);

		if (result <= 0)
		{
			int ssl_error = SSL_get_error(ssl, result);

			(void)fprintf(stderr,
					"TLS client response read failed: ssl_error=%d received=%zu expected=%zu\n",
					ssl_error, received, length);
			ERR_print_errors_fp(stderr);
			assert(result > 0);
		}
		received += (size_t)result;
	}
	assert(memcmp(actual, expected, length) == 0);
}

static void expect_managed_tls_http_event(
		ck_net_iocp_tls_http_ingress_t *owner,
		ck_net_tls_http_ingress_event_t expected,
		unsigned expected_status,
		ck_net_tls_http_deadline_phase_t expected_phase,
		const ck_http_request_t **request,
		const unsigned char **body_data, size_t *body_length)
{
	ck_net_tls_http_ingress_event_t event = CK_NET_TLS_HTTP_EVENT_NEED_INPUT;
	unsigned status = 0;
	DWORD transport_error = ERROR_SUCCESS;
	ck_net_tls_http_deadline_phase_t phase = CK_NET_TLS_HTTP_DEADLINE_NONE;
	int result = ck_net_iocp_tls_http_ingress_next_event_wait(owner,
			&event, request, body_data, body_length, &status,
			&transport_error, &phase);

	if (result != 0 || event != expected || status != expected_status
			|| phase != expected_phase)
	{
		(void)fprintf(stderr,
				"managed TLS HTTP event mismatch: result=%d expected=%d actual=%d status=%u phase=%d error=%lu\n",
				result, (int)expected, (int)event, status, (int)phase,
				(unsigned long)transport_error);
	}
	assert(result == 0);
	assert(event == expected);
	assert(status == expected_status);
	assert(phase == expected_phase);
	if (expected == CK_NET_TLS_HTTP_EVENT_TIMEOUT)
	{
		assert(transport_error == ERROR_TIMEOUT);
	}
	else
	{
		assert(transport_error == ERROR_SUCCESS);
	}
}

static void run_managed_tls_http_owner(unsigned scenario)
{
	enum
	{
		MANAGED_HANDSHAKE_TIMEOUT = 1,
		MANAGED_HEADER_TIMEOUT = 2,
		MANAGED_CONTENT_LENGTH_LIMIT = 3,
		MANAGED_CHUNKED_MULTI_SPAN_LIMIT = 4,
		MANAGED_BODY_IDLE_TIMEOUT = 5,
		MANAGED_BODY_TOTAL_TIMEOUT = 6,
		MANAGED_KEEPALIVE_TIMEOUT = 7,
		MANAGED_BACKPRESSURE_PAUSE = 8,
		MANAGED_CONNECTION_CLOSE = 9,
		MANAGED_CHUNKED_EXACT_LIMIT = 10,
		MANAGED_CONTENT_LENGTH_UINT64_MAX = 11,
		MANAGED_CONTENT_LENGTH_UINT64_OVERFLOW = 12,
		MANAGED_EVENT_PREQUEUED = 13,
		MANAGED_EVENT_BETWEEN_DRAIN_AND_WAIT = 14,
		MANAGED_EVENT_PEER_CLOSE = 15,
		MANAGED_EVENT_PEER_RESET = 16,
		MANAGED_WAIT_FAILED = 17,
		MANAGED_RESPONSE_PIPELINE = 18,
		MANAGED_REQUEST_SEQUENCE_EXHAUSTION = 19,
		MANAGED_RESPONSE_OWNER_PIPELINE = 20,
		MANAGED_TCP_HALF_CLOSE_RESPONSE_PIPELINE = 21,
		MANAGED_TCP_HALF_CLOSE_INCOMPLETE_HEADERS = 22
	};
	ck_net_runtime_t runtime;
	ck_net_listener_t listener;
	ck_net_connection_registry_t registry;
	ck_net_iocp_connection_consumer_t consumer;
	ck_net_iocp_accept_dispatch_t dispatch;
	ck_net_iocp_completion_router_t router;
	ck_net_iocp_tls_http_ingress_t ingress;
	ck_net_iocp_worker_pool_t workers;
	ck_net_tls_router_test_context_t test_context;
	ck_net_tls_http_memory_budget_t budget;
	ck_net_tls_http_ingress_policy_t policy;
	ck_net_connection_t *connection;
	ck_config_t config;
	ck_tls_context_set_t context_set;
	SOCKADDR_STORAGE listen_address;
	SOCKADDR_STORAGE local_address;
	int listen_address_length;
	int local_address_length;
	SOCKET client_socket = INVALID_SOCKET;
	SSL_CTX *client_context = NULL;
	SSL *client_ssl = NULL;
	DWORD socket_timeout = 5000U;
	const ck_http_request_t *request = NULL;
	const unsigned char *body_data = NULL;
	size_t body_length = 0;
	char request_text[256];
	ck_managed_event_gap_test_context_t gap_context;
	unsigned event_http_status;
	DWORD event_transport_error;
	ck_net_tls_http_deadline_phase_t event_timeout_phase;
	ck_net_tls_http_ingress_event_t observed_event;
	int result;
	uint64_t budget_capacity;

	assert(scenario >= MANAGED_HANDSHAKE_TIMEOUT
			&& scenario <= MANAGED_TCP_HALF_CLOSE_INCOMPLETE_HEADERS);
	memset(&runtime, 0, sizeof(runtime));
	memset(&listener, 0, sizeof(listener));
	memset(&registry, 0, sizeof(registry));
	memset(&consumer, 0, sizeof(consumer));
	memset(&dispatch, 0, sizeof(dispatch));
	memset(&router, 0, sizeof(router));
	memset(&ingress, 0, sizeof(ingress));
	memset(&workers, 0, sizeof(workers));
	memset(&test_context, 0, sizeof(test_context));
	memset(&budget, 0, sizeof(budget));
	memset(&policy, 0, sizeof(policy));
	memset(&gap_context, 0, sizeof(gap_context));
	memset(&config, 0, sizeof(config));
	memset(&context_set, 0, sizeof(context_set));

	build_transport_context_set(&config, &context_set, "127.0.0.1");
	test_context.consumer = &consumer;
	test_context.published_event = CreateEventW(NULL, TRUE, FALSE, NULL);
	assert(test_context.published_event != NULL);
	assert(ck_net_runtime_init(&runtime) == 0);
	assert(ck_net_connection_registry_init(&registry, &runtime, 1) == 0);
	assert(ck_net_iocp_connection_consumer_init(&consumer, &registry,
			ck_net_tls_router_fallback, &test_context) == 0);

	memset(&listen_address, 0, sizeof(listen_address));
	{
		SOCKADDR_IN *address = (SOCKADDR_IN *)&listen_address;
		address->sin_family = AF_INET;
		address->sin_addr.s_addr = htonl(INADDR_LOOPBACK);
		listen_address_length = (int)sizeof(*address);
	}
	assert(ck_net_listener_open_sockaddr(&runtime, &listener,
			(const SOCKADDR *)&listen_address, listen_address_length, 8) == 0);
	assert(ck_net_listener_get_local_sockaddr(&listener, &local_address,
			&local_address_length) == 0);
	assert(local_address.ss_family == AF_INET);

	assert(ck_net_iocp_accept_dispatch_init(&dispatch, &listener, &registry,
			ck_net_tls_router_publish, &test_context, NULL, NULL) == 0);
	assert(ck_net_iocp_completion_router_init(&router, &consumer, 1) == 0);
	assert(ck_net_iocp_completion_router_register_accept_dispatch(
			&router, &dispatch) == 0);
	assert(ck_net_iocp_completion_router_seal(&router) == 0);
	assert(ck_net_iocp_worker_pool_start(&workers, &runtime, 2,
			ck_net_iocp_completion_router_completion, &router) == 0);
	assert(ck_net_iocp_accept_dispatch_start(&dispatch) == 0);

	client_socket = WSASocketW(AF_INET, SOCK_STREAM, IPPROTO_TCP,
			NULL, 0, 0);
	assert(client_socket != INVALID_SOCKET);
	assert(setsockopt(client_socket, SOL_SOCKET, SO_RCVTIMEO,
			(const char *)&socket_timeout, (int)sizeof(socket_timeout)) == 0);
	assert(setsockopt(client_socket, SOL_SOCKET, SO_SNDTIMEO,
			(const char *)&socket_timeout, (int)sizeof(socket_timeout)) == 0);
	assert(connect(client_socket, (const SOCKADDR *)&local_address,
			local_address_length) == 0);
	assert(WaitForSingleObject(test_context.published_event, 5000)
			== WAIT_OBJECT_0);
	assert(test_context.signal_error == ERROR_SUCCESS);
	assert(test_context.publish_result == 0);

	policy.handshake_timeout_ms = 5000U;
	policy.header_timeout_ms = 5000U;
	policy.body_total_timeout_ms = 5000U;
	policy.body_idle_timeout_ms = 5000U;
	policy.keep_alive_timeout_ms = 5000U;
	policy.maximum_request_body_bytes = 4U;
	policy.body_total_counts_backpressure = 1;
	if (scenario == MANAGED_HANDSHAKE_TIMEOUT)
	{
		policy.handshake_timeout_ms = 150U;
	}
	else if (scenario == MANAGED_HEADER_TIMEOUT)
	{
		policy.header_timeout_ms = 150U;
	}
	else if (scenario == MANAGED_BODY_IDLE_TIMEOUT)
	{
		policy.body_idle_timeout_ms = 150U;
	}
	else if (scenario == MANAGED_BODY_TOTAL_TIMEOUT)
	{
		policy.body_total_timeout_ms = 150U;
	}
	else if (scenario == MANAGED_KEEPALIVE_TIMEOUT)
	{
		policy.keep_alive_timeout_ms = 150U;
	}
	else if (scenario == MANAGED_BACKPRESSURE_PAUSE)
	{
		policy.body_total_timeout_ms = 150U;
		policy.body_total_counts_backpressure = 0;
	}
	assert(ck_net_tls_http_memory_budget_init(&budget,
			CK_NET_TLS_HTTP_OWNER_MEMORY_RESERVATION_BYTES - 1U) == 0);
	assert(ck_net_iocp_tls_http_ingress_init_managed_from_consumer(
			&ingress, &context_set, &consumer, &policy, &budget)
			== -ERROR_NOT_ENOUGH_MEMORY);
	assert(!ingress.initialized);
	assert(ck_net_tls_http_memory_budget_reserved(&budget) == 0U);
	assert(ck_net_tls_http_memory_budget_destroy(&budget) == 0);
	memset(&budget, 0, sizeof(budget));
	budget_capacity = CK_NET_TLS_HTTP_OWNER_MEMORY_RESERVATION_BYTES;
	if (scenario == MANAGED_RESPONSE_OWNER_PIPELINE
			|| scenario == MANAGED_TCP_HALF_CLOSE_RESPONSE_PIPELINE)
	{
		budget_capacity +=
				CK_NET_TLS_HTTP_RESPONSE_OWNER_MEMORY_RESERVATION_BYTES;
	}
	assert(ck_net_tls_http_memory_budget_init(&budget, budget_capacity) == 0);
	assert(ck_net_iocp_tls_http_ingress_init_managed_from_consumer(
			&ingress, &context_set, &consumer, &policy, &budget) == 0);
	assert(ck_net_tls_http_memory_budget_reserved(&budget)
			== CK_NET_TLS_HTTP_OWNER_MEMORY_RESERVATION_BYTES);
	assert(ingress.listener_index == 0U);
	assert(ck_net_iocp_tls_http_ingress_start(&ingress) == 0);
	assert(ingress.transport.initialized);
	assert(ingress.handle.generation == test_context.handle.generation);
	connection = ingress.transport.lease.connection;
	assert(connection != NULL);

	if (scenario != MANAGED_HANDSHAKE_TIMEOUT)
	{
		client_context = SSL_CTX_new(TLS_client_method());
		assert(client_context != NULL);
		assert(SSL_CTX_set_min_proto_version(client_context,
				TLS1_3_VERSION) == 1);
		assert(SSL_CTX_set_max_proto_version(client_context,
				TLS1_3_VERSION) == 1);
		SSL_CTX_set_verify(client_context, SSL_VERIFY_NONE, NULL);
		SSL_CTX_set_security_level(client_context, 0);
		client_ssl = SSL_new(client_context);
		assert(client_ssl != NULL);
		assert(SSL_set_fd(client_ssl, (int)client_socket) == 1);
		assert(SSL_set_tlsext_host_name(client_ssl, "localhost") == 1);
		ERR_clear_error();
		result = SSL_connect(client_ssl);
		if (result != 1)
		{
			int ssl_error = SSL_get_error(client_ssl, result);
			(void)fprintf(stderr,
					"managed TLS client handshake failed: SSL_get_error=%d\n",
					ssl_error);
		}
		assert(result == 1);
	}

	switch (scenario)
	{
	case MANAGED_HANDSHAKE_TIMEOUT:
		expect_managed_tls_http_event(&ingress,
				CK_NET_TLS_HTTP_EVENT_TIMEOUT, 0U,
				CK_NET_TLS_HTTP_DEADLINE_HANDSHAKE,
				&request, &body_data, &body_length);
		break;

	case MANAGED_HEADER_TIMEOUT:
		expect_managed_tls_http_event(&ingress,
				CK_NET_TLS_HTTP_EVENT_TIMEOUT, 408U,
				CK_NET_TLS_HTTP_DEADLINE_HEADERS,
				&request, &body_data, &body_length);
		break;

	case MANAGED_CONTENT_LENGTH_LIMIT:
		(void)snprintf(request_text, sizeof(request_text),
				"POST /limit HTTP/1.1\r\nHost: localhost:8443\r\n"
				"Content-Length: 5\r\n\r\n");
		assert(SSL_write(client_ssl, request_text,
				(int)strlen(request_text)) == (int)strlen(request_text));
		expect_managed_tls_http_event(&ingress,
				CK_NET_TLS_HTTP_EVENT_PROTOCOL_ERROR, 413U,
				CK_NET_TLS_HTTP_DEADLINE_NONE,
				&request, &body_data, &body_length);
		assert(request == NULL && body_data == NULL && body_length == 0U);
		break;

	case MANAGED_CONTENT_LENGTH_UINT64_MAX:
		(void)snprintf(request_text, sizeof(request_text),
				"POST /max-length HTTP/1.1\r\nHost: localhost:8443\r\n"
				"Content-Length: 18446744073709551615\r\n\r\n");
		assert(SSL_write(client_ssl, request_text,
				(int)strlen(request_text)) == (int)strlen(request_text));
		expect_managed_tls_http_event(&ingress,
				CK_NET_TLS_HTTP_EVENT_PROTOCOL_ERROR, 413U,
				CK_NET_TLS_HTTP_DEADLINE_NONE,
				&request, &body_data, &body_length);
		assert(request == NULL && body_data == NULL && body_length == 0U);
		break;

	case MANAGED_CONTENT_LENGTH_UINT64_OVERFLOW:
		(void)snprintf(request_text, sizeof(request_text),
				"POST /overflow-length HTTP/1.1\r\nHost: localhost:8443\r\n"
				"Content-Length: 18446744073709551616\r\n\r\n");
		assert(SSL_write(client_ssl, request_text,
				(int)strlen(request_text)) == (int)strlen(request_text));
		expect_managed_tls_http_event(&ingress,
				CK_NET_TLS_HTTP_EVENT_PROTOCOL_ERROR, 400U,
				CK_NET_TLS_HTTP_DEADLINE_NONE,
				&request, &body_data, &body_length);
		assert(request == NULL && body_data == NULL && body_length == 0U);
		break;

	case MANAGED_CHUNKED_MULTI_SPAN_LIMIT:
		(void)snprintf(request_text, sizeof(request_text),
				"POST /chunked HTTP/1.1\r\nHost: localhost:8443\r\n"
				"Transfer-Encoding: chunked\r\n\r\n");
		assert(SSL_write(client_ssl, request_text,
				(int)strlen(request_text)) == (int)strlen(request_text));
		expect_managed_tls_http_event(&ingress,
				CK_NET_TLS_HTTP_EVENT_REQUEST_HEADERS, 0U,
				CK_NET_TLS_HTTP_DEADLINE_NONE,
				&request, &body_data, &body_length);
		assert(request != NULL);

		(void)snprintf(request_text, sizeof(request_text), "3\r\nabc\r\n");
		assert(SSL_write(client_ssl, request_text,
				(int)strlen(request_text)) == (int)strlen(request_text));
		expect_managed_tls_http_event(&ingress,
				CK_NET_TLS_HTTP_EVENT_BODY, 0U,
				CK_NET_TLS_HTTP_DEADLINE_NONE,
				&request, &body_data, &body_length);
		assert(body_length == 3U && memcmp(body_data, "abc", 3U) == 0);
		assert(ck_net_iocp_tls_http_ingress_ack_body(&ingress) == 0);

		(void)snprintf(request_text, sizeof(request_text),
				"2\r\nde\r\n0\r\n\r\n");
		assert(SSL_write(client_ssl, request_text,
				(int)strlen(request_text)) == (int)strlen(request_text));
		expect_managed_tls_http_event(&ingress,
				CK_NET_TLS_HTTP_EVENT_PROTOCOL_ERROR, 413U,
				CK_NET_TLS_HTTP_DEADLINE_NONE,
				&request, &body_data, &body_length);
		assert(request != NULL && body_data == NULL && body_length == 0U);
		break;

	case MANAGED_CHUNKED_EXACT_LIMIT:
		(void)snprintf(request_text, sizeof(request_text),
				"POST /chunked-exact HTTP/1.1\r\nHost: localhost:8443\r\n"
				"Transfer-Encoding: chunked\r\n\r\n"
				"4\r\ndata\r\n0\r\n\r\n");
		assert(SSL_write(client_ssl, request_text,
				(int)strlen(request_text)) == (int)strlen(request_text));
		expect_managed_tls_http_event(&ingress,
				CK_NET_TLS_HTTP_EVENT_REQUEST_HEADERS, 0U,
				CK_NET_TLS_HTTP_DEADLINE_NONE,
				&request, &body_data, &body_length);
		assert(request != NULL);
		expect_managed_tls_http_event(&ingress,
				CK_NET_TLS_HTTP_EVENT_BODY, 0U,
				CK_NET_TLS_HTTP_DEADLINE_NONE,
				&request, &body_data, &body_length);
		assert(body_length == 4U && memcmp(body_data, "data", 4U) == 0);
		assert(ck_net_iocp_tls_http_ingress_ack_body(&ingress) == 0);
		expect_managed_tls_http_event(&ingress,
				CK_NET_TLS_HTTP_EVENT_MESSAGE_COMPLETE, 0U,
				CK_NET_TLS_HTTP_DEADLINE_NONE,
				&request, &body_data, &body_length);
		assert(ck_net_iocp_tls_http_ingress_response_drained(
				&ingress, 0) == 1);
		break;

	case MANAGED_BODY_IDLE_TIMEOUT:
	case MANAGED_BODY_TOTAL_TIMEOUT:
		(void)snprintf(request_text, sizeof(request_text),
				"POST /wait HTTP/1.1\r\nHost: localhost:8443\r\n"
				"Content-Length: 4\r\n\r\n");
		assert(SSL_write(client_ssl, request_text,
				(int)strlen(request_text)) == (int)strlen(request_text));
		expect_managed_tls_http_event(&ingress,
				CK_NET_TLS_HTTP_EVENT_REQUEST_HEADERS, 0U,
				CK_NET_TLS_HTTP_DEADLINE_NONE,
				&request, &body_data, &body_length);
		assert(request != NULL);
		expect_managed_tls_http_event(&ingress,
				CK_NET_TLS_HTTP_EVENT_TIMEOUT, 408U,
				scenario == MANAGED_BODY_IDLE_TIMEOUT
						? CK_NET_TLS_HTTP_DEADLINE_BODY_IDLE
						: CK_NET_TLS_HTTP_DEADLINE_BODY_TOTAL,
				&request, &body_data, &body_length);
		break;

	case MANAGED_KEEPALIVE_TIMEOUT:
	case MANAGED_BACKPRESSURE_PAUSE:
		(void)snprintf(request_text, sizeof(request_text),
				"POST /body HTTP/1.1\r\nHost: localhost:8443\r\n"
				"Content-Length: 4\r\n\r\ndata");
		assert(SSL_write(client_ssl, request_text,
				(int)strlen(request_text)) == (int)strlen(request_text));
		expect_managed_tls_http_event(&ingress,
				CK_NET_TLS_HTTP_EVENT_REQUEST_HEADERS, 0U,
				CK_NET_TLS_HTTP_DEADLINE_NONE,
				&request, &body_data, &body_length);
		assert(request != NULL);
		expect_managed_tls_http_event(&ingress, CK_NET_TLS_HTTP_EVENT_BODY,
				0U, CK_NET_TLS_HTTP_DEADLINE_NONE,
				&request, &body_data, &body_length);
		assert(body_length == 4U && memcmp(body_data, "data", 4U) == 0);
		if (scenario == MANAGED_BACKPRESSURE_PAUSE)
		{
			Sleep(250U);
		}
		assert(ck_net_iocp_tls_http_ingress_ack_body(&ingress) == 0);
		expect_managed_tls_http_event(&ingress,
				CK_NET_TLS_HTTP_EVENT_MESSAGE_COMPLETE, 0U,
				CK_NET_TLS_HTTP_DEADLINE_NONE,
				&request, &body_data, &body_length);
		assert(ck_net_iocp_tls_http_ingress_response_drained(
				&ingress, 1) == 0);
		if (scenario == MANAGED_KEEPALIVE_TIMEOUT)
		{
			expect_managed_tls_http_event(&ingress,
					CK_NET_TLS_HTTP_EVENT_TIMEOUT, 0U,
					CK_NET_TLS_HTTP_DEADLINE_KEEP_ALIVE,
					&request, &body_data, &body_length);
		}
		break;

	case MANAGED_EVENT_PREQUEUED:
		(void)snprintf(request_text, sizeof(request_text),
				"GET /prequeued HTTP/1.1\r\nHost: localhost:8443\r\n\r\n");
		assert(SSL_write(client_ssl, request_text,
				(int)strlen(request_text)) == (int)strlen(request_text));
		wait_for_managed_tls_plaintext(&ingress, strlen(request_text));
		assert(WaitForSingleObject(
				ck_net_iocp_tls_http_ingress_event(&ingress), 0)
				== WAIT_OBJECT_0);
		/* Plaintext was queued before entry; the owner must drain it first. */
		expect_managed_tls_http_event(&ingress,
				CK_NET_TLS_HTTP_EVENT_REQUEST_HEADERS, 0U,
				CK_NET_TLS_HTTP_DEADLINE_NONE,
				&request, &body_data, &body_length);
		assert(request != NULL);
		assert(WaitForSingleObject(
				ck_net_iocp_tls_http_ingress_event(&ingress), 0)
				== WAIT_TIMEOUT);
		expect_managed_tls_http_event(&ingress,
				CK_NET_TLS_HTTP_EVENT_MESSAGE_COMPLETE, 0U,
				CK_NET_TLS_HTTP_DEADLINE_NONE,
				&request, &body_data, &body_length);
		assert(ck_net_iocp_tls_http_ingress_response_drained(
				&ingress, 0) == 1);
		break;

	case MANAGED_EVENT_BETWEEN_DRAIN_AND_WAIT:
		gap_context.client_ssl = client_ssl;
		gap_context.owner = &ingress;
		gap_context.first_fragment = "GET /gap HTTP/1.1\r\nHost: local";
		gap_context.second_fragment = "host:8443\r\n\r\n";
		gap_context.total_bytes = strlen(gap_context.first_fragment)
				+ strlen(gap_context.second_fragment);
		ingress.test_before_wait = managed_event_gap_send_hook;
		ingress.test_before_wait_context = &gap_context;
		expect_managed_tls_http_event(&ingress,
				CK_NET_TLS_HTTP_EVENT_REQUEST_HEADERS, 0U,
				CK_NET_TLS_HTTP_DEADLINE_NONE,
				&request, &body_data, &body_length);
		assert(gap_context.called == 1);
		assert(ingress.test_before_wait == NULL
				&& ingress.test_before_wait_context == NULL);
		assert(request != NULL);
		/* The final drain consumed the coalesced plaintext and reset the event. */
		assert(WaitForSingleObject(
				ck_net_iocp_tls_http_ingress_event(&ingress), 0)
				== WAIT_TIMEOUT);
		expect_managed_tls_http_event(&ingress,
				CK_NET_TLS_HTTP_EVENT_MESSAGE_COMPLETE, 0U,
				CK_NET_TLS_HTTP_DEADLINE_NONE,
				&request, &body_data, &body_length);
		assert(ck_net_iocp_tls_http_ingress_response_drained(
				&ingress, 0) == 1);
		break;

	case MANAGED_EVENT_PEER_CLOSE:
		assert(SSL_shutdown(client_ssl) >= 0);
		expect_managed_tls_http_event(&ingress,
				CK_NET_TLS_HTTP_EVENT_PEER_EOF, 0U,
				CK_NET_TLS_HTTP_DEADLINE_NONE,
				&request, &body_data, &body_length);
		assert(WaitForSingleObject(
				ck_net_iocp_tls_http_ingress_event(&ingress), 0)
				== WAIT_OBJECT_0);
		break;

	case MANAGED_EVENT_PEER_RESET:
		{
			struct linger linger_option;
			linger_option.l_onoff = 1;
			linger_option.l_linger = 0;
			assert(setsockopt(client_socket, SOL_SOCKET, SO_LINGER,
					(const char *)&linger_option,
					(int)sizeof(linger_option)) == 0);
			assert(closesocket(client_socket) == 0);
			client_socket = INVALID_SOCKET;
		}
		observed_event = CK_NET_TLS_HTTP_EVENT_NEED_INPUT;
		request = NULL;
		body_data = NULL;
		body_length = 0;
		event_http_status = 0;
		event_transport_error = ERROR_SUCCESS;
		event_timeout_phase = CK_NET_TLS_HTTP_DEADLINE_NONE;
		assert(ck_net_iocp_tls_http_ingress_next_event_wait(&ingress,
				&observed_event, &request, &body_data, &body_length,
				&event_http_status, &event_transport_error,
				&event_timeout_phase) == 0);
		assert(observed_event == CK_NET_TLS_HTTP_EVENT_TRANSPORT_ERROR);
		assert(event_transport_error != ERROR_SUCCESS);
		assert(event_http_status == 0U && request == NULL
				&& body_data == NULL && body_length == 0U);
		assert(event_timeout_phase == CK_NET_TLS_HTTP_DEADLINE_NONE);
		assert(WaitForSingleObject(
				ck_net_iocp_tls_http_ingress_event(&ingress), 0)
				== WAIT_OBJECT_0);
		break;

	case MANAGED_WAIT_FAILED:
		{
			HANDLE valid_event =
					ck_net_iocp_tls_http_ingress_event(&ingress);
			assert(valid_event != NULL);
			/* A deliberately invalid HANDLE exercises the real Win32 failure. */
			ingress.transport.plaintext_event = (HANDLE)(UINT_PTR)1U;
			observed_event = CK_NET_TLS_HTTP_EVENT_NEED_INPUT;
			request = NULL;
			body_data = NULL;
			body_length = 0;
			event_http_status = 0;
			event_transport_error = ERROR_SUCCESS;
			event_timeout_phase = CK_NET_TLS_HTTP_DEADLINE_NONE;
			assert(ck_net_iocp_tls_http_ingress_next_event_wait(&ingress,
					&observed_event, &request, &body_data, &body_length,
					&event_http_status, &event_transport_error,
					&event_timeout_phase) == 0);
			assert(observed_event == CK_NET_TLS_HTTP_EVENT_WAIT_ERROR);
			assert(event_transport_error == ERROR_INVALID_HANDLE);
			assert(ingress.last_wait_error == ERROR_INVALID_HANDLE);
			assert(event_http_status == 0U && request == NULL
					&& body_data == NULL && body_length == 0U);
			assert(event_timeout_phase == CK_NET_TLS_HTTP_DEADLINE_NONE);
			/* Restore the owned event before asynchronous teardown proceeds. */
			ingress.transport.plaintext_event = valid_event;
		}
		break;

	case MANAGED_CONNECTION_CLOSE:
		(void)snprintf(request_text, sizeof(request_text),
				"GET /close HTTP/1.1\r\nHost: localhost:8443\r\n"
				"Connection: close\r\n\r\n");
		assert(SSL_write(client_ssl, request_text,
				(int)strlen(request_text)) == (int)strlen(request_text));
		expect_managed_tls_http_event(&ingress,
				CK_NET_TLS_HTTP_EVENT_REQUEST_HEADERS, 0U,
				CK_NET_TLS_HTTP_DEADLINE_NONE,
				&request, &body_data, &body_length);
		expect_managed_tls_http_event(&ingress,
				CK_NET_TLS_HTTP_EVENT_MESSAGE_COMPLETE, 0U,
				CK_NET_TLS_HTTP_DEADLINE_NONE,
				&request, &body_data, &body_length);
		assert(ck_net_iocp_tls_http_ingress_response_drained(
				&ingress, 1) == 1);
		assert(ck_net_iocp_tls_http_ingress_next_event_wait(&ingress,
				&(ck_net_tls_http_ingress_event_t){0}, &request, &body_data,
				&body_length, &(unsigned){0}, &(DWORD){0},
				&(ck_net_tls_http_deadline_phase_t){0}) == -ERROR_INVALID_STATE);
		break;

	case MANAGED_RESPONSE_PIPELINE:
	{
		static const char first_target[] = "/first";
		static const char second_target[] = "/second";
		static const unsigned char stable_body[] = { 'd', 'a', 't', 'a' };
		static const char pipeline_request[] =
				"POST /first HTTP/1.1\r\nHost: localhost:8443\r\n"
				"Content-Length: 4\r\n\r\ndata"
				"GET /second HTTP/1.1\r\nHost: localhost:8443\r\n\r\n";
		ck_request_t first_request;
		ck_request_t early_request;
		ck_request_t duplicate_request;
		ck_request_t second_bound_request;
		const ck_http_request_t *first_parser_request;
		uint64_t saved_generation;

		assert(SSL_write(client_ssl, pipeline_request,
				(int)(sizeof(pipeline_request) - 1U))
				== (int)(sizeof(pipeline_request) - 1U));
		wait_for_managed_tls_plaintext(&ingress,
				sizeof(pipeline_request) - 1U);

		expect_managed_tls_http_event(&ingress,
				CK_NET_TLS_HTTP_EVENT_REQUEST_HEADERS, 0U,
				CK_NET_TLS_HTTP_DEADLINE_NONE,
				&request, &body_data, &body_length);
		assert(request != NULL);
		assert(ingress.request_sequence == 1U);
		first_parser_request = request;
		assert(request->target.length == sizeof(first_target) - 1U);
		assert(memcmp(request->target.data, first_target,
				sizeof(first_target) - 1U) == 0);
		assert(ck_net_iocp_tls_http_ingress_bind_request(&ingress,
				&early_request, stable_body, sizeof(stable_body), 101U, 102U,
				103U) == -ERROR_INVALID_STATE);

		expect_managed_tls_http_event(&ingress,
				CK_NET_TLS_HTTP_EVENT_BODY, 0U,
				CK_NET_TLS_HTTP_DEADLINE_NONE,
				&request, &body_data, &body_length);
		assert(body_length == sizeof(stable_body));
		assert(memcmp(body_data, stable_body, sizeof(stable_body)) == 0);
		assert(ingress.request_sequence == 1U);
		assert(ck_net_iocp_tls_http_ingress_ack_body(&ingress) == 0);
		assert(ingress.request_sequence == 1U);
		expect_managed_tls_http_event(&ingress,
				CK_NET_TLS_HTTP_EVENT_MESSAGE_COMPLETE, 0U,
				CK_NET_TLS_HTTP_DEADLINE_NONE,
				&request, &body_data, &body_length);
		assert(ingress.response_pending && ingress.request_sequence == 1U);

		/*
		 * These states are unreachable in the normal event order after
		 * MESSAGE_COMPLETE; perturb them independently to cover the guards.
		 */
		ingress.body_borrowed = 1;
		assert(ck_net_iocp_tls_http_ingress_bind_request(&ingress,
				&early_request, stable_body, sizeof(stable_body), 101U, 102U,
				103U) == -ERROR_INVALID_STATE);
		ingress.body_borrowed = 0;
		ingress.input.pending_body_length = 1U;
		assert(ck_net_iocp_tls_http_ingress_bind_request(&ingress,
				&early_request, stable_body, sizeof(stable_body), 101U, 102U,
				103U) == -ERROR_INVALID_STATE);
		ingress.input.pending_body_length = 0U;
		assert(ck_net_iocp_tls_http_ingress_bind_request(&ingress,
				&early_request, stable_body, sizeof(stable_body), 101U, 0U,
				103U) == -ERROR_INVALID_PARAMETER);
		assert(ck_net_iocp_tls_http_ingress_bind_request(&ingress,
				&early_request, stable_body, sizeof(stable_body), 101U, 102U,
				0U) == -ERROR_INVALID_PARAMETER);

		assert(ck_net_iocp_tls_http_ingress_bind_request(&ingress,
				&first_request, stable_body, sizeof(stable_body), 0U, 102U,
				103U) == -ERROR_INVALID_PARAMETER);
		assert(!ingress.request_bound);
		assert(ck_net_iocp_tls_http_ingress_bind_request(&ingress,
				&first_request, ingress.staging, 1U, 101U, 102U,
				103U) == -ERROR_INVALID_PARAMETER);
		assert(!ingress.request_bound);

		saved_generation = ingress.handle.generation;
		ingress.handle.generation = saved_generation + 1U;
		assert(ck_net_iocp_tls_http_ingress_bind_request(&ingress,
				&first_request, stable_body, sizeof(stable_body), 101U, 102U,
				103U) == -ERROR_INVALID_DATA);
		ingress.handle.generation = saved_generation;
		assert(!ingress.request_bound);

		assert(ck_net_iocp_tls_http_ingress_bind_request(&ingress,
				&first_request, stable_body, sizeof(stable_body), 101U, 102U,
				103U) == 0);
		assert(ck_request_state(&first_request) == CK_REQUEST_PENDING);
		assert(first_request.connection_generation == saved_generation);
		assert(first_request.ingress_request_sequence == 1U);
		assert(first_request.descriptor.request_id == 101U);
		assert(first_request.descriptor.owner_token == 102U);
		assert(first_request.descriptor.lifetime_token == 103U);
		assert(first_request.descriptor.body == stable_body);
		assert(first_request.descriptor.body_length == sizeof(stable_body));
		assert(ingress.request_bound);
		assert(ck_net_iocp_tls_http_ingress_bind_request(&ingress,
				&duplicate_request, stable_body, sizeof(stable_body), 104U,
				105U, 106U) == -ERROR_INVALID_STATE);

		{
			ck_net_tls_http_ingress_event_t blocked_event =
					CK_NET_TLS_HTTP_EVENT_TIMEOUT;
			const ck_http_request_t *blocked_request =
					&ingress.input.request;
			const unsigned char *blocked_body_data =
					(const unsigned char *)"sentinel";
			size_t blocked_body_length = 1U;
			unsigned blocked_http_status = 99U;
			DWORD blocked_transport_error = ERROR_INVALID_HANDLE;
			ck_net_tls_http_deadline_phase_t blocked_timeout_phase =
					CK_NET_TLS_HTTP_DEADLINE_HANDSHAKE;

			result = ck_net_iocp_tls_http_ingress_next_event_wait(&ingress,
					&blocked_event, &blocked_request, &blocked_body_data,
					&blocked_body_length, &blocked_http_status,
					&blocked_transport_error, &blocked_timeout_phase);
			assert(result == -ERROR_BUSY);
			assert(blocked_event == CK_NET_TLS_HTTP_EVENT_NEED_INPUT);
			assert(blocked_request == NULL && blocked_body_data == NULL);
			assert(blocked_body_length == 0U && blocked_http_status == 0U);
			assert(blocked_transport_error == ERROR_SUCCESS);
			assert(blocked_timeout_phase == CK_NET_TLS_HTTP_DEADLINE_NONE);
		}

		assert(ck_net_iocp_tls_http_ingress_response_drained(
				&ingress, 1) == 0);
		assert(!ingress.request_bound);
		expect_managed_tls_http_event(&ingress,
				CK_NET_TLS_HTTP_EVENT_REQUEST_HEADERS, 0U,
				CK_NET_TLS_HTTP_DEADLINE_NONE,
				&request, &body_data, &body_length);
		assert(request == first_parser_request);
		assert(request->target.length == sizeof(second_target) - 1U);
		assert(memcmp(request->target.data, second_target,
				sizeof(second_target) - 1U) == 0);
		assert(ingress.request_sequence == 2U);
		assert(first_request.ingress_request_sequence == 1U);
		expect_managed_tls_http_event(&ingress,
				CK_NET_TLS_HTTP_EVENT_MESSAGE_COMPLETE, 0U,
				CK_NET_TLS_HTTP_DEADLINE_NONE,
				&request, &body_data, &body_length);
		assert(ingress.response_pending);
		assert(ck_net_iocp_tls_http_ingress_bind_request(&ingress,
				&second_bound_request, NULL, 0U, 201U, 202U, 203U) == 0);
		assert(ck_request_state(&second_bound_request) == CK_REQUEST_PENDING);
		assert(second_bound_request.connection_generation == saved_generation);
		assert(second_bound_request.ingress_request_sequence == 2U);
		assert(first_request.ingress_request_sequence == 1U);
		assert(ck_net_iocp_tls_http_ingress_response_drained(
				&ingress, 0) == 1);
		printf("CKARTA_IOCP_TLS_HTTP_REQUEST_BINDING_OK\n");
		break;
	}

	case MANAGED_REQUEST_SEQUENCE_EXHAUSTION:
	{
		static const char sequence_request[] =
				"GET /sequence HTTP/1.1\r\nHost: localhost:8443\r\n\r\n";

		ingress.request_sequence = UINT64_MAX;
		assert(SSL_write(client_ssl, sequence_request,
				(int)(sizeof(sequence_request) - 1U))
				== (int)(sizeof(sequence_request) - 1U));
		wait_for_managed_tls_plaintext(&ingress,
					sizeof(sequence_request) - 1U);
		observed_event = CK_NET_TLS_HTTP_EVENT_NEED_INPUT;
		request = NULL;
		body_data = NULL;
		body_length = 0;
		event_http_status = 0U;
		event_transport_error = ERROR_SUCCESS;
		event_timeout_phase = CK_NET_TLS_HTTP_DEADLINE_NONE;
		result = ck_net_iocp_tls_http_ingress_next_event_wait(&ingress,
				&observed_event, &request, &body_data, &body_length,
				&event_http_status, &event_transport_error,
				&event_timeout_phase);
		assert(result == -ERROR_ARITHMETIC_OVERFLOW);
		assert(ingress.request_sequence == UINT64_MAX);
		assert(ingress.closing && ingress.protocol_failed);
		assert(!ingress.request_exposed && !ingress.request_bound);
		assert(request == NULL && body_data == NULL && body_length == 0U);
		printf("CKARTA_IOCP_TLS_HTTP_REQUEST_SEQUENCE_EXHAUSTION_OK\n");
		break;
	}

	case MANAGED_RESPONSE_OWNER_PIPELINE:
	{
		static const char pipelined_requests[] =
				"HEAD /first HTTP/1.1\r\nHost: localhost:8443\r\n\r\n"
				"GET /second HTTP/1.1\r\nHost: localhost:8443\r\n"
				"Connection: close\r\n\r\n";
		static const char head_response[] =
				"HTTP/1.1 200 \r\nContent-Length: 5\r\n\r\n";
		static const char get_response[] =
				"HTTP/1.1 200 \r\nContent-Length: 6\r\n"
				"Connection: close\r\n\r\nsecond";
		ck_net_iocp_tls_http_response_owner_t response_owner;
		ck_request_t first_request;
		ck_request_t second_request;
		ck_http_response_t response;
		const ck_http_request_t *first_parser_request;
		uint64_t saved_request_generation;
		uint64_t saved_owner_token;
		int progress_result;

		memset(&response_owner, 0, sizeof(response_owner));
		assert(ck_net_tls_http_memory_budget_reserved(&budget)
				== CK_NET_TLS_HTTP_OWNER_MEMORY_RESERVATION_BYTES);
		assert(ck_net_iocp_tls_http_response_owner_init(
				&response_owner, &budget) == 0);
		assert(ck_net_tls_http_memory_budget_reserved(&budget)
				== CK_NET_TLS_HTTP_OWNER_MEMORY_RESERVATION_BYTES
					+ CK_NET_TLS_HTTP_RESPONSE_OWNER_MEMORY_RESERVATION_BYTES);

		assert(SSL_write(client_ssl, pipelined_requests,
				(int)(sizeof(pipelined_requests) - 1U))
				== (int)(sizeof(pipelined_requests) - 1U));
		wait_for_managed_tls_plaintext(&ingress,
				sizeof(pipelined_requests) - 1U);
		expect_managed_tls_http_event(&ingress,
				CK_NET_TLS_HTTP_EVENT_REQUEST_HEADERS, 0U,
				CK_NET_TLS_HTTP_DEADLINE_NONE,
				&request, &body_data, &body_length);
		assert(request != NULL && request->method.length == 4U);
		assert(memcmp(request->method.data, "HEAD", 4U) == 0);
		first_parser_request = request;
		assert(ingress.request_sequence == 1U);
		expect_managed_tls_http_event(&ingress,
				CK_NET_TLS_HTTP_EVENT_MESSAGE_COMPLETE, 0U,
				CK_NET_TLS_HTTP_DEADLINE_NONE,
				&request, &body_data, &body_length);
		assert(ingress.response_pending && !ingress.request_bound);

		assert(ck_net_iocp_tls_http_ingress_bind_request(&ingress,
				&first_request, NULL, 0U, 301U, 302U, 303U) == 0);
		assert(ingress.request_bound);
		assert(ck_request_state(&first_request) == CK_REQUEST_PENDING);
		ck_http_response_init(&response);
		assert(ck_http_response_set_status(&response, 200U) == 0);
		assert(ck_http_response_write_body(&response,
				(const unsigned char *)"hello", 5U) == 0);
		assert(ck_http_response_state(&response) == CK_HTTP_RESPONSE_COMMITTED);

		assert(ck_request_begin(&first_request) == 0);
		saved_request_generation = first_request.connection_generation;
		first_request.connection_generation += 1U;
		assert(ck_net_iocp_tls_http_response_owner_prepare(&response_owner,
				&ingress, &first_request, &response) == -ERROR_INVALID_DATA);
		first_request.connection_generation = saved_request_generation;
		first_request.ingress_request_sequence = 2U;
		assert(ck_net_iocp_tls_http_response_owner_prepare(&response_owner,
				&ingress, &first_request, &response) == -ERROR_INVALID_DATA);
		first_request.ingress_request_sequence = 1U;
		saved_owner_token = first_request.descriptor.owner_token;
		first_request.descriptor.owner_token = 0U;
		assert(ck_net_iocp_tls_http_response_owner_prepare(&response_owner,
				&ingress, &first_request, &response) == -ERROR_INVALID_PARAMETER);
		first_request.descriptor.owner_token = saved_owner_token;

		assert(ck_net_iocp_tls_http_response_owner_prepare(&response_owner,
				&ingress, &first_request, &response) == 0);
		assert(response.head_response);
		assert(ck_http_response_state(&response) == CK_HTTP_RESPONSE_FINISHED);
		assert(ck_http_response_body_length(&response) == 0U);
		assert(response_owner.request_id == 301U);
		assert(response_owner.owner_token == 302U);
		assert(response_owner.lifetime_token == 303U);
		assert(response_owner.connection_generation
				== ingress.transport.lease.generation);
		assert(response_owner.ingress_request_sequence == 1U);
		assert(response_owner.serialized_length == sizeof(head_response) - 1U);
		assert(memcmp(response_owner.serialized, head_response,
				sizeof(head_response) - 1U) == 0);

		progress_result = drive_managed_tls_http_response_owner(
				&response_owner, &ingress);
		assert(progress_result
				== CK_NET_TLS_HTTP_RESPONSE_PROGRESS_KEEP_ALIVE);
		assert(ck_net_iocp_tls_http_response_owner_state(&response_owner)
				== CK_NET_TLS_HTTP_RESPONSE_OWNER_DRAINED_KEEP_ALIVE);
		assert(ck_request_finish(&first_request) == 0);
		read_tls_exact(client_ssl, head_response, sizeof(head_response) - 1U);
		assert(ck_net_iocp_tls_http_response_owner_reset(&response_owner) == 0);

		expect_managed_tls_http_event(&ingress,
				CK_NET_TLS_HTTP_EVENT_REQUEST_HEADERS, 0U,
				CK_NET_TLS_HTTP_DEADLINE_NONE,
				&request, &body_data, &body_length);
		assert(request == first_parser_request);
		assert(request->method.length == 3U
				&& memcmp(request->method.data, "GET", 3U) == 0);
		assert(ingress.request_sequence == 2U);
		expect_managed_tls_http_event(&ingress,
				CK_NET_TLS_HTTP_EVENT_MESSAGE_COMPLETE, 0U,
				CK_NET_TLS_HTTP_DEADLINE_NONE,
				&request, &body_data, &body_length);
		assert(ingress.response_pending && request->connection_close_required);
		assert(ck_net_iocp_tls_http_ingress_bind_request(&ingress,
				&second_request, NULL, 0U, 304U, 305U, 306U) == 0);
		assert(ck_request_state(&second_request) == CK_REQUEST_PENDING);
		assert(second_request.connection_generation == saved_request_generation);
		assert(second_request.ingress_request_sequence == 2U);
		assert(ck_request_begin(&second_request) == 0);

		ck_http_response_init(&response);
		assert(ck_http_response_set_status(&response, 200U) == 0);
		assert(ck_http_response_write_body(&response,
				(const unsigned char *)"second", 6U) == 0);
		assert(ck_http_response_finish(&response) == 0);
		assert(ck_net_iocp_tls_http_response_owner_prepare(&response_owner,
				&ingress, &second_request, &response) == 0);
		assert(response_owner.close_after_response);
		assert(response_owner.serialized_length == sizeof(get_response) - 1U);
		assert(memcmp(response_owner.serialized, get_response,
				sizeof(get_response) - 1U) == 0);
		response.body[0] = 'X';
		assert(memcmp(response_owner.serialized
				+ response_owner.serialized_length - 6U,
				"second", 6U) == 0);

		progress_result = drive_managed_tls_http_response_owner(
				&response_owner, &ingress);
		assert(progress_result
				== CK_NET_TLS_HTTP_RESPONSE_PROGRESS_CLOSE_REQUIRED);
		assert(ck_net_iocp_tls_http_response_owner_state(&response_owner)
				== CK_NET_TLS_HTTP_RESPONSE_OWNER_CLOSE_REQUIRED);
		assert(ingress.closing && !ingress.request_exposed
				&& !ingress.request_bound && !ingress.response_pending);
		assert(ck_request_finish(&second_request) == 0);
		read_tls_exact(client_ssl, get_response, sizeof(get_response) - 1U);
		assert(ck_net_tls_http_memory_budget_reserved(&budget)
				== CK_NET_TLS_HTTP_OWNER_MEMORY_RESERVATION_BYTES
					+ CK_NET_TLS_HTTP_RESPONSE_OWNER_MEMORY_RESERVATION_BYTES);
		assert(ck_net_iocp_tls_http_response_owner_destroy(
				&response_owner, &ingress) == 0);
		assert(ck_net_tls_http_memory_budget_reserved(&budget)
				== CK_NET_TLS_HTTP_OWNER_MEMORY_RESERVATION_BYTES);
		printf("CKARTA_IOCP_TLS_HTTP_RESPONSE_OWNER_PIPELINE_OK\n");
		break;
	}



	case MANAGED_TCP_HALF_CLOSE_RESPONSE_PIPELINE:
	{
		static const char request_and_pipeline[] =
				"GET /half-close HTTP/1.1\r\nHost: localhost:8443\r\n"
				"Connection: close\r\n\r\n"
				"GET /must-not-run HTTP/1.1\r\nHost: localhost:8443\r\n\r\n";
		static const char expected_response[] =
				"HTTP/1.1 200 \r\nContent-Length: 8\r\n"
				"Connection: close\r\n\r\nresponse";
		ck_net_iocp_tls_http_response_owner_t response_owner;
		ck_request_t app_request;
		ck_http_response_t response;
		int progress_result;

		memset(&response_owner, 0, sizeof(response_owner));
		assert(ck_net_iocp_tls_http_response_owner_init(
				&response_owner, &budget) == 0);
		assert(SSL_write(client_ssl, request_and_pipeline,
				(int)(sizeof(request_and_pipeline) - 1U))
				== (int)(sizeof(request_and_pipeline) - 1U));
		assert(shutdown(client_socket, SD_SEND) == 0);
		wait_for_managed_tls_plaintext(&ingress,
				sizeof(request_and_pipeline) - 1U);
		wait_for_managed_tls_transport_eof(&ingress);
		assert(ingress.transport.state == CK_NET_TLS_TRANSPORT_OPEN);
		assert(ingress.transport.transport_eof_pending);
		assert(!ingress.transport.transport_eof_signalled);

		expect_managed_tls_http_event(&ingress,
				CK_NET_TLS_HTTP_EVENT_REQUEST_HEADERS, 0U,
				CK_NET_TLS_HTTP_DEADLINE_NONE,
				&request, &body_data, &body_length);
		assert(request != NULL);
		assert(request->connection_close_required);
		assert(request->target.length == sizeof("/half-close") - 1U);
		assert(memcmp(request->target.data, "/half-close",
				sizeof("/half-close") - 1U) == 0);
		expect_managed_tls_http_event(&ingress,
				CK_NET_TLS_HTTP_EVENT_MESSAGE_COMPLETE, 0U,
				CK_NET_TLS_HTTP_DEADLINE_NONE,
				&request, &body_data, &body_length);
		assert(ingress.response_pending);
		assert(ingress.request_sequence == 1U);
		assert(ingress.staging_size >= sizeof("GET /must-not-run") - 1U);
		assert(memcmp(ingress.staging, "GET /must-not-run",
				sizeof("GET /must-not-run") - 1U) == 0);

		assert(ck_net_iocp_tls_http_ingress_bind_request(&ingress,
				&app_request, NULL, 0U, 401U, 402U, 403U) == 0);
		assert(ck_request_begin(&app_request) == 0);
		ck_http_response_init(&response);
		assert(ck_http_response_set_status(&response, 200U) == 0);
		assert(ck_http_response_write_body(&response,
				(const unsigned char *)"response", 8U) == 0);
		assert(ck_http_response_finish(&response) == 0);
		assert(ck_net_iocp_tls_http_response_owner_prepare(
				&response_owner, &ingress, &app_request, &response) == 0);
		assert(response_owner.close_after_response);
		assert(response_owner.serialized_length
				== sizeof(expected_response) - 1U);
		assert(memcmp(response_owner.serialized, expected_response,
				sizeof(expected_response) - 1U) == 0);

		progress_result = drive_managed_tls_http_response_owner(
				&response_owner, &ingress);
		assert(progress_result
				== CK_NET_TLS_HTTP_RESPONSE_PROGRESS_CLOSE_REQUIRED);
		assert(ck_net_iocp_tls_http_response_owner_state(&response_owner)
				== CK_NET_TLS_HTTP_RESPONSE_OWNER_CLOSE_REQUIRED);
		assert(ingress.closing && !ingress.request_exposed
				&& !ingress.request_bound && !ingress.response_pending);
		assert(ingress.transport.state == CK_NET_TLS_TRANSPORT_OPEN);
		assert(ingress.transport.transport_eof_pending);
		assert(!ingress.transport.transport_eof_signalled);
		assert(ck_request_finish(&app_request) == 0);
		read_tls_exact(client_ssl, expected_response,
				sizeof(expected_response) - 1U);

		observed_event = CK_NET_TLS_HTTP_EVENT_TIMEOUT;
		request = &ingress.input.request;
		body_data = (const unsigned char *)"sentinel";
		body_length = 1U;
		event_http_status = 99U;
		event_transport_error = ERROR_INVALID_HANDLE;
		event_timeout_phase = CK_NET_TLS_HTTP_DEADLINE_HANDSHAKE;
		result = ck_net_iocp_tls_http_ingress_next_event_wait(&ingress,
				&observed_event, &request, &body_data, &body_length,
				&event_http_status, &event_transport_error,
				&event_timeout_phase);
		assert(result == -ERROR_INVALID_STATE);
		assert(observed_event == CK_NET_TLS_HTTP_EVENT_NEED_INPUT);
		assert(request == NULL && body_data == NULL && body_length == 0U);
		assert(event_http_status == 0U
				&& event_transport_error == ERROR_SUCCESS
				&& event_timeout_phase == CK_NET_TLS_HTTP_DEADLINE_NONE);
		assert(ingress.request_sequence == 1U);
		assert(ck_net_iocp_tls_http_response_owner_destroy(
				&response_owner, &ingress) == 0);
		assert(ck_net_tls_http_memory_budget_reserved(&budget)
				== CK_NET_TLS_HTTP_OWNER_MEMORY_RESERVATION_BYTES);
		printf("CKARTA_IOCP_TLS_HTTP_TCP_HALF_CLOSE_RESPONSE_PIPELINE_OK\n");
		break;
	}

	case MANAGED_TCP_HALF_CLOSE_INCOMPLETE_HEADERS:
	{
		static const char incomplete_request[] =
				"GET /incomplete HTTP/1.1\r\nHost: localhost:8443\r\n";

		assert(SSL_write(client_ssl, incomplete_request,
				(int)(sizeof(incomplete_request) - 1U))
				== (int)(sizeof(incomplete_request) - 1U));
		assert(shutdown(client_socket, SD_SEND) == 0);
		wait_for_managed_tls_plaintext(&ingress,
				sizeof(incomplete_request) - 1U);
		wait_for_managed_tls_transport_eof(&ingress);

		observed_event = CK_NET_TLS_HTTP_EVENT_NEED_INPUT;
		request = NULL;
		body_data = NULL;
		body_length = 0U;
		event_http_status = 99U;
		event_transport_error = ERROR_SUCCESS;
		event_timeout_phase = CK_NET_TLS_HTTP_DEADLINE_NONE;
		result = ck_net_iocp_tls_http_ingress_next_event_wait(&ingress,
				&observed_event, &request, &body_data, &body_length,
				&event_http_status, &event_transport_error,
				&event_timeout_phase);
		assert(result == 0);
		assert(observed_event == CK_NET_TLS_HTTP_EVENT_TRANSPORT_ERROR);
		assert(request == NULL && body_data == NULL && body_length == 0U);
		assert(event_http_status == 0U);
		assert(event_transport_error == ERROR_INVALID_DATA);
		assert(event_timeout_phase == CK_NET_TLS_HTTP_DEADLINE_NONE);
		assert(ingress.transport.state == CK_NET_TLS_TRANSPORT_FAILED);
		assert(!ingress.request_exposed && !ingress.request_bound);
		assert(ingress.request_sequence == 0U);
		printf("CKARTA_IOCP_TLS_HTTP_TCP_HALF_CLOSE_INCOMPLETE_FAIL_CLOSED_OK\n");
		break;
	}

	default:
		assert(0);
	}

	assert(ck_net_iocp_accept_dispatch_stop(&dispatch) == 0);
	assert(ck_net_iocp_accept_dispatch_wait_idle(&dispatch, 5000) == 0);
	if (ingress.request_exposed)
	{
		assert(ck_net_iocp_tls_http_ingress_shutdown(&ingress) == -ERROR_BUSY);
		assert(ck_net_iocp_tls_http_ingress_release_request_for_shutdown(
				&ingress) == 0);
	}
	result = ck_net_iocp_tls_http_ingress_shutdown(&ingress);
	if (result == -ERROR_BUSY)
	{
		wait_for_operations(&runtime, connection, &ingress.transport);
		result = ck_net_iocp_tls_http_ingress_shutdown(&ingress);
	}
	assert(result == 0);
	assert(ck_net_tls_http_memory_budget_reserved(&budget) == 0U);
	assert(ck_net_tls_http_memory_budget_destroy(&budget) == 0);

	if (client_ssl != NULL)
	{
		SSL_free(client_ssl);
		client_ssl = NULL;
	}
	if (client_context != NULL)
	{
		SSL_CTX_free(client_context);
		client_context = NULL;
	}
	if (client_socket != INVALID_SOCKET)
	{
		assert(closesocket(client_socket) == 0);
		client_socket = INVALID_SOCKET;
	}

	assert(ck_net_runtime_begin_shutdown(&runtime) == 0);
	assert(ck_net_iocp_worker_pool_stop(&workers) == 0);
	assert(ck_net_iocp_completion_router_error(&router) == ERROR_SUCCESS);
	assert(InterlockedCompareExchange(
			&test_context.fallback_completions, 0, 0) == 0);
	assert(ck_net_iocp_completion_router_destroy(&router) == 0);
	assert(ck_net_iocp_accept_dispatch_retry_cleanup(&dispatch) == 0);
	assert(ck_net_iocp_accept_dispatch_destroy(&dispatch) == 0);
	assert(ck_net_listener_destroy(&listener) == 0);
	assert(ck_net_iocp_connection_consumer_destroy(&consumer) == 0);
	assert(ck_net_connection_registry_destroy(&registry) == 0);
	assert(ck_tls_context_set_destroy(&context_set) == CK_TLS_OK);
	ck_config_destroy(&config);
	assert(CloseHandle(test_context.published_event));
	assert(ck_net_runtime_destroy(&runtime) == 0);
	printf("CKARTA_IOCP_TLS_HTTP_MANAGED_OWNER_%u_OK\n", scenario);
}

static void test_staged_drain_policy_and_budget(void)
{
	ck_net_tls_http_drain_policy_t policy;
	ck_net_tls_http_drain_budget_t budget;

	memset(&policy, 0, sizeof(policy));
	memset(&budget, 0, sizeof(budget));
	policy.total_timeout_ms = 30000U;
	policy.idle_timeout_ms = 5000U;
	policy.maximum_discard_bytes = 65536U;
	assert(ck_net_tls_http_drain_policy_validate(&policy) == 0);
	policy.idle_timeout_ms = policy.total_timeout_ms + 1U;
	assert(ck_net_tls_http_drain_policy_validate(&policy)
			== -ERROR_INVALID_PARAMETER);
	policy.idle_timeout_ms = 5000U;
	policy.maximum_discard_bytes = 0U;
	assert(ck_net_tls_http_drain_policy_validate(&policy)
			== -ERROR_INVALID_PARAMETER);
	policy.maximum_discard_bytes = 65536U;
	policy.total_timeout_ms = 0U;
	assert(ck_net_tls_http_drain_policy_validate(&policy)
			== -ERROR_INVALID_PARAMETER);
	policy.total_timeout_ms = 30000U;
	assert(ck_net_tls_http_drain_policy_validate(NULL)
			== -ERROR_INVALID_PARAMETER);

	assert(ck_net_tls_http_drain_budget_init(&budget, 0U)
			== -ERROR_INVALID_PARAMETER);
	assert(ck_net_tls_http_drain_budget_init(&budget, 2U) == 0);
	assert(ck_net_tls_http_drain_budget_reserve(&budget) == 0);
	assert(ck_net_tls_http_drain_budget_reserve(&budget) == 0);
	assert(InterlockedCompareExchange(&budget.active_drains, 0, 0) == 2);
	assert(ck_net_tls_http_drain_budget_reserve(&budget)
			== -ERROR_NOT_ENOUGH_MEMORY);
	assert(ck_net_tls_http_drain_budget_destroy(&budget) == -ERROR_BUSY);
	assert(ck_net_tls_http_drain_budget_release(&budget) == 0);
	assert(ck_net_tls_http_drain_budget_release(&budget) == 0);
	assert(ck_net_tls_http_drain_budget_release(&budget)
			== -ERROR_INVALID_DATA);
	assert(ck_net_tls_http_drain_budget_reserve(&budget) == 0);
	assert(ck_net_tls_http_drain_budget_release(&budget) == 0);
	assert(ck_net_tls_http_drain_budget_destroy(&budget) == 0);
	printf("CKARTA_TLS_HTTP_DRAIN_POLICY_BUDGET_OK\n");
}


typedef struct ck_net_tls_http_drain_budget_test_context
{
	ck_net_tls_http_drain_budget_t *budget;
	HANDLE start_event;
	volatile LONG *reserved_count;
	volatile LONG *exhausted_count;
	volatile LONG *unexpected_count;
} ck_net_tls_http_drain_budget_test_context_t;

static DWORD WINAPI ck_net_tls_http_drain_budget_reserve_worker(
		LPVOID opaque)
{
	ck_net_tls_http_drain_budget_test_context_t *context =
			(ck_net_tls_http_drain_budget_test_context_t *)opaque;
	DWORD wait_result;
	int reserve_result;

	wait_result = WaitForSingleObject(context->start_event, 5000U);
	if (wait_result != WAIT_OBJECT_0)
	{
		InterlockedIncrement(context->unexpected_count);
		return 1U;
	}

	reserve_result = ck_net_tls_http_drain_budget_reserve(context->budget);
	if (reserve_result == 0)
	{
		InterlockedIncrement(context->reserved_count);
	}
	else if (reserve_result == -ERROR_NOT_ENOUGH_MEMORY)
	{
		InterlockedIncrement(context->exhausted_count);
	}
	else
	{
		InterlockedIncrement(context->unexpected_count);
	}
	return 0U;
}

static void test_staged_drain_budget_concurrent_admission(void)
{
	enum { worker_count = 16U, active_capacity = 4U };
	ck_net_tls_http_drain_budget_t budget;
	ck_net_tls_http_drain_budget_test_context_t contexts[worker_count];
	HANDLE workers[worker_count];
	HANDLE start_event;
	LONG reserved_count = 0;
	LONG exhausted_count = 0;
	LONG unexpected_count = 0;
	DWORD wait_result;
	DWORD exit_code;
	DWORD index;

	memset(&budget, 0, sizeof(budget));
	memset(contexts, 0, sizeof(contexts));
	memset(workers, 0, sizeof(workers));
	assert(ck_net_tls_http_drain_budget_init(
			&budget, active_capacity) == 0);
	start_event = CreateEventW(NULL, TRUE, FALSE, NULL);
	assert(start_event != NULL);

	for (index = 0; index < worker_count; index++)
	{
		contexts[index].budget = &budget;
		contexts[index].start_event = start_event;
		contexts[index].reserved_count = &reserved_count;
		contexts[index].exhausted_count = &exhausted_count;
		contexts[index].unexpected_count = &unexpected_count;
		workers[index] = CreateThread(NULL, 0,
				ck_net_tls_http_drain_budget_reserve_worker,
				&contexts[index], 0, NULL);
		assert(workers[index] != NULL);
	}

	assert(SetEvent(start_event));
	wait_result = WaitForMultipleObjects(worker_count, workers, TRUE,
			10000U);
	assert(wait_result == WAIT_OBJECT_0);
	for (index = 0; index < worker_count; index++)
	{
		assert(GetExitCodeThread(workers[index], &exit_code));
		assert(exit_code == 0U);
		assert(CloseHandle(workers[index]));
	}
	assert(CloseHandle(start_event));

	assert(InterlockedCompareExchange(&reserved_count, 0, 0)
			== (LONG)active_capacity);
	assert(InterlockedCompareExchange(&exhausted_count, 0, 0)
			== (LONG)(worker_count - active_capacity));
	assert(InterlockedCompareExchange(&unexpected_count, 0, 0) == 0);
	assert(InterlockedCompareExchange(&budget.active_drains, 0, 0)
			== (LONG)active_capacity);

	for (index = 0; index < active_capacity; index++)
	{
		assert(ck_net_tls_http_drain_budget_release(&budget) == 0);
	}
	assert(ck_net_tls_http_drain_budget_destroy(&budget) == 0);
	printf("CKARTA_TLS_HTTP_DRAIN_BUDGET_CONCURRENT_ADMISSION_OK\n");
}


int main(void)
{
	test_staged_drain_policy_and_budget();
	test_staged_drain_budget_concurrent_admission();
	run_tls_transport_loopback(TLS1_2_VERSION, "localhost", NULL,
			AF_INET, 1U, 0, "LOCALHOST", "LOCALHOST:00008443",
			"https://LOCALHOST:08443/path", "www.example.com");
	run_tls_transport_loopback(TLS1_3_VERSION, NULL, "127.0.0.1",
			AF_INET, 0U, 0, "127.0.0.1", "127.0.0.1:8443",
			"https://127.0.0.1:08443/path", "localhost");
	run_tls_transport_loopback(TLS1_3_VERSION, NULL, "::1", AF_INET6, 0U, 0,
			"[::1]", "[::1]:8443",
			"https://[0:0:0:0:0:0:0:1]:08443/path", "localhost");
	run_tls_transport_loopback(TLS1_3_VERSION, "www.example.com", NULL,
			AF_INET, 2U, 0, "www.example.com", "www.example.com:8443",
			"https://www.%65xample.com:08443/path", "localhost");
	run_tls_transport_loopback(TLS1_2_VERSION, "localhost", NULL,
			AF_INET, 1U, 1, "LOCALHOST", "LOCALHOST:00008443",
			"https://LOCALHOST:08443/graceful-close", "www.example.com");
	run_managed_tls_http_owner(1U);
	run_managed_tls_http_owner(2U);
	run_managed_tls_http_owner(3U);
	run_managed_tls_http_owner(4U);
	run_managed_tls_http_owner(5U);
	run_managed_tls_http_owner(6U);
	run_managed_tls_http_owner(7U);
	run_managed_tls_http_owner(8U);
	run_managed_tls_http_owner(9U);
	run_managed_tls_http_owner(10U);
	run_managed_tls_http_owner(11U);
	run_managed_tls_http_owner(12U);
	run_managed_tls_http_owner(13U);
	run_managed_tls_http_owner(14U);
	run_managed_tls_http_owner(15U);
	run_managed_tls_http_owner(16U);
	run_managed_tls_http_owner(17U);
	run_managed_tls_http_owner(18U);
	run_managed_tls_http_owner(19U);
	run_managed_tls_http_owner(20U);
	run_managed_tls_http_owner(21U);
	run_managed_tls_http_owner(22U);
	printf("CKARTA_HTTP_TLS_AUTHORITY_BINDING_OK\n");
	printf("CKARTA_IOCP_TLS_TRANSPORT_VHOST_BINDING_OK\n");
	printf("CKARTA_IOCP_TLS_TRANSPORT_LOOPBACK_OK\n");
	printf("CKARTA_IOCP_TLS_HTTP_INGRESS_OWNER_OK\n");
	return 0;
}
