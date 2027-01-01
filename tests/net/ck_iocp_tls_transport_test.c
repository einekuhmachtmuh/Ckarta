#include "../../c/net/ck_iocp_tls_transport.h"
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
	ck_tls_context_set_t *context_set;
	size_t listener_index;
	ck_net_connection_registry_t *registry;
	ck_net_iocp_tls_transport_t *transport;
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
	result = ck_net_iocp_tls_transport_init_for_listener(
			test_context->transport, test_context->context_set,
			test_context->listener_index, test_context->registry, handle);
	if (result == 0)
	{
		result = ck_net_iocp_tls_transport_start(test_context->transport);
	}
	if (result != 0 && test_context->transport->initialized)
	{
		int destroy_result = ck_net_iocp_tls_transport_destroy(
				test_context->transport);
		if (destroy_result != 0)
		{
			result = destroy_result;
		}
	}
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

static void run_tls_transport_loopback(int protocol_version,
		const char *server_name, const char *ip_address, int address_family,
		size_t expected_host_index, const char *origin_host,
		const char *origin_authority, const char *absolute_target,
		const char *mismatched_authority)
{
	ck_net_runtime_t runtime;
	ck_net_listener_t listener;
	ck_net_connection_registry_t registry;
	ck_net_iocp_connection_consumer_t consumer;
	ck_net_iocp_accept_dispatch_t dispatch;
	ck_net_iocp_completion_router_t router;
	ck_net_iocp_tls_transport_t transport;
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
	char request[512];
	size_t request_length;
	char plaintext[256];
	char diagnostic[256];
	size_t bytes_read = 0;
	int result;

	assert((server_name == NULL) == (ip_address != NULL));
	assert(address_family == AF_INET || address_family == AF_INET6);

	memset(&runtime, 0, sizeof(runtime));
	memset(&listener, 0, sizeof(listener));
	memset(&registry, 0, sizeof(registry));
	memset(&consumer, 0, sizeof(consumer));
	memset(&dispatch, 0, sizeof(dispatch));
	memset(&router, 0, sizeof(router));
	memset(&transport, 0, sizeof(transport));
	memset(&workers, 0, sizeof(workers));
	memset(&test_context, 0, sizeof(test_context));
	memset(&config, 0, sizeof(config));
	memset(&context_set, 0, sizeof(context_set));

	build_transport_context_set(&config, &context_set,
			address_family == AF_INET6 ? "::1" : "127.0.0.1");
	test_context.context_set = &context_set;
	test_context.listener_index = 0U;
	test_context.registry = &registry;
	test_context.transport = &transport;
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
	assert(transport.initialized);
	connection = transport.lease.connection;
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
			"GET /tls-transport HTTP/1.1\r\nHost: %s\r\n\r\n",
			origin_authority);
	assert(request_length > 0U && request_length < sizeof(request));
	assert(SSL_write(client_ssl, request, (int)request_length)
			== (int)request_length);
	assert(WaitForSingleObject(
			ck_net_iocp_tls_transport_event(&transport), 5000)
			== WAIT_OBJECT_0);
	memset(plaintext, 0, sizeof(plaintext));
	assert(ck_net_iocp_tls_transport_read_plaintext(&transport, plaintext,
			sizeof(plaintext), &bytes_read) == 0);
	assert(bytes_read == request_length);
	assert(memcmp(plaintext, request, bytes_read) == 0);
	{
		assert_http_tls_authority(&context_set, &transport.session,
				plaintext, CK_HTTP_TLS_AUTHORITY_MATCH);
		test_http_tls_authority_binding(&context_set, &transport.session,
				origin_authority, origin_host, absolute_target,
				mismatched_authority);
	}
	{
		ck_tls_session_info_t session_info;

		size_t selected_host_index = (size_t)-1;

		assert(ck_tls_session_get_info(&transport.session, &session_info)
				== CK_TLS_OK);
		assert(session_info.protocol_version == protocol_version);
		assert(ck_tls_session_get_virtual_host_index(&transport.session,
				&selected_host_index) == CK_TLS_OK);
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

	result = SSL_shutdown(client_ssl);
	assert(result == 0 || result == 1);
	if (result == 0)
	{
		memset(plaintext, 0, sizeof(plaintext));
		result = SSL_read(client_ssl, plaintext, (int)sizeof(plaintext));
		assert(result == 0);
		assert(SSL_get_error(client_ssl, result) == SSL_ERROR_ZERO_RETURN);
		assert(SSL_shutdown(client_ssl) == 1);
	}
	assert(WaitForSingleObject(
			ck_net_iocp_tls_transport_event(&transport), 5000)
			== WAIT_OBJECT_0);
	assert(ck_net_iocp_tls_transport_state(&transport)
			== CK_NET_TLS_TRANSPORT_PEER_CLOSED);

	assert(ck_net_iocp_accept_dispatch_stop(&dispatch) == 0);
	assert(ck_net_iocp_accept_dispatch_wait_idle(&dispatch, 5000) == 0);
	wait_for_operations(&runtime, connection, &transport);
	assert(ck_net_iocp_tls_transport_destroy(&transport) == 0);
	{
		ck_net_connection_t *retired_connection = NULL;
		assert(ck_net_connection_registry_retire(&registry,
				&test_context.handle, &retired_connection) == 0);
		assert(retired_connection == connection);
		assert(ck_net_connection_destroy(retired_connection) == 0);
		free(retired_connection);
	}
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

int main(void)
{
	run_tls_transport_loopback(TLS1_2_VERSION, "localhost", NULL,
			AF_INET, 1U, "LOCALHOST", "LOCALHOST:00008443",
			"https://LOCALHOST:08443/path", "www.example.com");
	run_tls_transport_loopback(TLS1_3_VERSION, NULL, "127.0.0.1",
			AF_INET, 0U, "127.0.0.1", "127.0.0.1:8443",
			"https://127.0.0.1:08443/path", "localhost");
	run_tls_transport_loopback(TLS1_3_VERSION, NULL, "::1", AF_INET6, 0U,
			"[::1]", "[::1]:8443",
			"https://[0:0:0:0:0:0:0:1]:08443/path", "localhost");
	run_tls_transport_loopback(TLS1_3_VERSION, "www.example.com", NULL,
			AF_INET, 2U, "www.example.com", "www.example.com:8443",
			"https://www.%65xample.com:08443/path", "localhost");
	printf("CKARTA_HTTP_TLS_AUTHORITY_BINDING_OK\n");
	printf("CKARTA_IOCP_TLS_TRANSPORT_VHOST_BINDING_OK\n");
	printf("CKARTA_IOCP_TLS_TRANSPORT_LOOPBACK_OK\n");
	return 0;
}
