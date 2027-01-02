#include "../../c/net/ck_iocp_network_shutdown.h"
#include "../../c/net/ck_iocp_tls_transport.h"
#include "../../c/net/ck_iocp_tls_http_ingress.h"

#include <openssl/err.h>
#include <openssl/ssl.h>

#include <assert.h>
#include <stdio.h>
#include <string.h>

#define TEST_CERTIFICATE "tests/tls/fixtures/server-cert.pem"
#define TEST_PRIVATE_KEY "tests/tls/fixtures/server-key.pem"

static SOCKET ck_net_network_shutdown_connect(
		const SOCKADDR_IN *address)
{
	SOCKET socket_value = WSASocketW(AF_INET, SOCK_STREAM, IPPROTO_TCP,
			NULL, 0, 0);

	assert(socket_value != INVALID_SOCKET);
	assert(connect(socket_value, (const SOCKADDR *)address,
			(int)sizeof(*address)) == 0);
	return socket_value;
}

static void ck_net_network_shutdown_open_listener(
		ck_net_runtime_t *runtime,
		ck_net_listener_t *listener,
		SOCKADDR_IN *local_address)
{
	SOCKADDR_IN bind_address;

	memset(&bind_address, 0, sizeof(bind_address));
	bind_address.sin_family = AF_INET;
	bind_address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
	bind_address.sin_port = 0;
	assert(ck_net_listener_open(runtime, listener, &bind_address, 8) == 0);
	assert(ck_net_listener_get_local_address(listener, local_address) == 0);
}

static void ck_net_network_shutdown_open_protocol_owner(
		ck_net_iocp_connection_consumer_t *consumer,
		ck_net_connection_registry_t *registry,
		ck_tls_server_t *tls_server,
		const SOCKADDR_IN *address,
		ck_net_iocp_tls_http_ingress_t *owner,
		ck_net_connection_handle_t *handle,
		ck_net_connection_lease_t *lease,
		SOCKET *client)
{
	assert(!owner->initialized);
	memset(handle, 0, sizeof(*handle));
	memset(lease, 0, sizeof(*lease));
	*client = ck_net_network_shutdown_connect(address);
	assert(ck_net_iocp_connection_consumer_wait_queued(consumer, 5000) == 1);
	assert(ck_net_iocp_connection_consumer_take_next(
			consumer, handle, lease) == 1);
	assert(lease->active);
	assert(ck_net_iocp_tls_transport_init_with_lease(
			&owner->transport, tls_server, lease) == 0);
	assert(!lease->active);
	assert(ck_net_iocp_tls_transport_start(&owner->transport) == 0);
	owner->registry = registry;
	owner->handle = *handle;
	owner->initialized = 1;
}


static int ck_net_network_shutdown_send_fallback(
		void *context, const ck_net_iocp_completion_t *completion)
{
	ck_net_io_result_t result;
	int retired;

	(void)context;
	retired = ck_net_connection_retire(completion, &result);
	if (retired < 0)
	{
		return retired;
	}
	if (retired != 1 || result.kind != CK_NET_OPERATION_SEND)
	{
		return -ERROR_INVALID_DATA;
	}
	ck_net_io_result_release(&result);
	return 0;
}

static DWORD ck_net_network_shutdown_queue_count(
		ck_net_iocp_connection_consumer_t *consumer)
{
	DWORD count;

	EnterCriticalSection(&consumer->lock);
	count = consumer->count;
	LeaveCriticalSection(&consumer->lock);
	return count;
}

static void ck_net_network_shutdown_send_all(
		SOCKET socket_value, const char *data, size_t length)
{
	size_t offset = 0;

	while (offset < length)
	{
		int sent = send(socket_value, data + offset,
				(int)(length - offset), 0);
		assert(sent > 0);
		offset += (size_t)sent;
	}
}

static ck_net_http_input_event_t ck_net_network_shutdown_next_ready(
		ck_net_iocp_connection_consumer_t *consumer,
		const ck_net_connection_handle_t *handle,
		const ck_http_request_t **request,
		const unsigned char **body_data,
		size_t *body_length,
		DWORD *transport_error)
{
	ck_net_http_input_event_t event = CK_NET_HTTP_INPUT_INVALID;
	DWORD attempt;

	for (attempt = 0; attempt < 4U; attempt++)
	{
		assert(ck_net_iocp_connection_consumer_next_input(consumer, handle,
				&event, request, body_data, body_length,
				transport_error) == 0);
		if (event != CK_NET_HTTP_INPUT_NEED_RECEIVE)
		{
			return event;
		}
		assert(ck_net_iocp_connection_consumer_wait_input(consumer, handle,
				5000) == 1);
	}
	return event;
}

static int ck_net_network_shutdown_consumer_is_draining(
		ck_net_iocp_connection_consumer_t *consumer)
{
	int shutting_down;

	EnterCriticalSection(&consumer->lock);
	shutting_down = consumer->shutting_down;
	LeaveCriticalSection(&consumer->lock);
	return shutting_down;
}

static void ck_net_network_shutdown_global_drain(void)
{
	static const char request_bytes[] =
			"POST /shutdown-body HTTP/1.1\r\n"
			"Host: localhost\r\n"
			"Content-Length: 4\r\n"
			"\r\n"
			"DATA";
	ck_net_runtime_t runtime;
	ck_net_connection_registry_t registry;
	ck_net_iocp_connection_consumer_t consumer;
	ck_net_listener_t listener_one;
	ck_net_listener_t listener_two;
	ck_net_iocp_accept_dispatch_t dispatch_one;
	ck_net_iocp_accept_dispatch_t dispatch_two;
	ck_net_iocp_completion_router_t router;
	ck_net_iocp_worker_pool_t workers;
	ck_net_iocp_network_shutdown_t shutdown;
	ck_net_iocp_tls_transport_t tls_transport;
	ck_net_iocp_tls_http_ingress_t protocol_ingress;
	ck_net_iocp_tls_http_ingress_t protocol_ingress_two;
	ck_tls_server_t tls_server;
	ck_net_connection_lease_t tls_lease;
	ck_net_connection_lease_t protocol_lease;
	ck_net_connection_lease_t protocol_lease_two;
	ck_net_connection_handle_t tls_handle;
	ck_net_connection_handle_t protocol_handle;
	ck_net_connection_handle_t protocol_handle_two;
	ck_net_connection_handle_t handle_one;
	ck_net_connection_handle_t handle_two;
	SOCKADDR_IN address_one;
	SOCKADDR_IN address_two;
	SOCKET client_one = INVALID_SOCKET;
	SOCKET client_two = INVALID_SOCKET;
	SOCKET tls_client = INVALID_SOCKET;
	SOCKET client_four = INVALID_SOCKET;
	SOCKET client_five = INVALID_SOCKET;
	SOCKET client_six = INVALID_SOCKET;
	SSL_CTX *tls_client_context = NULL;
	SSL *tls_client_ssl = NULL;
	static const char tls_request[] =
			"GET /shutdown-tls HTTP/1.1\r\nHost: localhost\r\n\r\n";
	char tls_plaintext[256];
	size_t tls_bytes_read = 0;
	const ck_http_request_t *request = NULL;
	const unsigned char *body_data = NULL;
	size_t body_length = 0;
	DWORD transport_error = ERROR_SUCCESS;
	DWORD attempt;
	ck_net_http_input_event_t input_event;
	int result = -ERROR_BUSY;

	memset(&runtime, 0, sizeof(runtime));
	memset(&registry, 0, sizeof(registry));
	memset(&consumer, 0, sizeof(consumer));
	memset(&listener_one, 0, sizeof(listener_one));
	memset(&listener_two, 0, sizeof(listener_two));
	memset(&dispatch_one, 0, sizeof(dispatch_one));
	memset(&dispatch_two, 0, sizeof(dispatch_two));
	memset(&router, 0, sizeof(router));
	memset(&workers, 0, sizeof(workers));
	memset(&shutdown, 0, sizeof(shutdown));
	memset(&tls_transport, 0, sizeof(tls_transport));
	memset(&protocol_ingress, 0, sizeof(protocol_ingress));
	memset(&protocol_ingress_two, 0, sizeof(protocol_ingress_two));
	memset(&tls_server, 0, sizeof(tls_server));
	memset(&tls_lease, 0, sizeof(tls_lease));
	memset(&protocol_lease, 0, sizeof(protocol_lease));
	memset(&protocol_lease_two, 0, sizeof(protocol_lease_two));
	memset(&tls_handle, 0, sizeof(tls_handle));
	memset(&protocol_handle, 0, sizeof(protocol_handle));
	memset(&protocol_handle_two, 0, sizeof(protocol_handle_two));
	memset(&handle_one, 0, sizeof(handle_one));
	memset(&handle_two, 0, sizeof(handle_two));
	memset(&address_one, 0, sizeof(address_one));
	memset(&address_two, 0, sizeof(address_two));

	assert(ck_net_runtime_init(&runtime) == 0);
	assert(ck_net_connection_registry_init(&registry, &runtime, 6) == 0);
	assert(ck_tls_server_init(&tls_server, TEST_CERTIFICATE,
			TEST_PRIVATE_KEY, CK_TLS_DEFAULT_BIO_BUFFER_SIZE) == CK_TLS_OK);
	assert(ck_net_iocp_connection_consumer_init(&consumer, &registry,
			ck_net_network_shutdown_send_fallback, NULL) == 0);
	ck_net_network_shutdown_open_listener(&runtime, &listener_one,
			&address_one);
	ck_net_network_shutdown_open_listener(&runtime, &listener_two,
			&address_two);

	assert(ck_net_iocp_accept_dispatch_init(&dispatch_one, &listener_one,
			&registry, ck_net_iocp_connection_consumer_publish,
			&consumer, NULL, NULL) == 0);
	assert(ck_net_iocp_accept_dispatch_init(&dispatch_two, &listener_two,
			&registry, ck_net_iocp_connection_consumer_publish,
			&consumer, NULL, NULL) == 0);
	assert(ck_net_iocp_completion_router_init(&router, &consumer, 2) == 0);
	assert(ck_net_iocp_completion_router_register_accept_dispatch(
			&router, &dispatch_one) == 0);
	assert(ck_net_iocp_completion_router_register_accept_dispatch(
			&router, &dispatch_two) == 0);
	assert(ck_net_iocp_completion_router_seal(&router) == 0);
	assert(ck_net_iocp_worker_pool_start(&workers, &runtime, 2,
			ck_net_iocp_completion_router_completion, &router) == 0);
	assert(ck_net_iocp_accept_dispatch_start(&dispatch_one) == 0);
	assert(ck_net_iocp_accept_dispatch_start(&dispatch_two) == 0);

	/* Keep one active HTTP body borrow. */
	client_one = ck_net_network_shutdown_connect(&address_one);
	assert(ck_net_iocp_connection_consumer_wait_queued(&consumer, 5000) == 1);
	assert(ck_net_iocp_connection_consumer_accept_next(
			&consumer, &handle_one) == 1);
	ck_net_network_shutdown_send_all(client_one, request_bytes,
			sizeof(request_bytes) - 1U);
	input_event = ck_net_network_shutdown_next_ready(&consumer, &handle_one,
			&request, &body_data, &body_length, &transport_error);
	assert(input_event == CK_NET_HTTP_INPUT_BODY);
	assert(request != NULL);
	assert(body_data != NULL && body_length == 4U);
	assert(memcmp(body_data, "DATA", 4U) == 0);

	/* Keep a second connection's first WSARecv pending. */
	client_two = ck_net_network_shutdown_connect(&address_two);
	assert(ck_net_iocp_connection_consumer_wait_queued(&consumer, 5000) == 1);
	assert(ck_net_iocp_connection_consumer_accept_next(
			&consumer, &handle_two) == 1);
	EnterCriticalSection(&consumer.lock);
	assert(handle_two.slot_index < consumer.capacity);
	assert(consumer.entries[handle_two.slot_index].active);
	assert(consumer.entries[handle_two.slot_index].receive_pending);
	LeaveCriticalSection(&consumer.lock);

	/*
	 * Transfer the third queued lease to the TLS transport before any HTTP
	 * consumer slot can post its first WSARecv.
	 */
	tls_client = ck_net_network_shutdown_connect(&address_one);
	assert(ck_net_iocp_connection_consumer_wait_queued(&consumer, 5000) == 1);
	assert(ck_net_iocp_connection_consumer_take_next(
			&consumer, &tls_handle, &tls_lease) == 1);
	assert(tls_lease.active);
	assert(ck_net_iocp_tls_transport_init_with_lease(
			&tls_transport, NULL, &tls_lease) == -ERROR_INVALID_PARAMETER);
	assert(tls_lease.active);
	assert(ck_net_iocp_tls_transport_init_with_lease(
			&tls_transport, &tls_server, &tls_lease) == 0);
	assert(!tls_lease.active);
	assert(ck_net_iocp_tls_transport_start(&tls_transport) == 0);

	{
		DWORD socket_timeout = 5000U;
		assert(setsockopt(tls_client, SOL_SOCKET, SO_RCVTIMEO,
				(const char *)&socket_timeout,
				(int)sizeof(socket_timeout)) == 0);
		assert(setsockopt(tls_client, SOL_SOCKET, SO_SNDTIMEO,
				(const char *)&socket_timeout,
				(int)sizeof(socket_timeout)) == 0);
	}
	tls_client_context = SSL_CTX_new(TLS_client_method());
	assert(tls_client_context != NULL);
	assert(SSL_CTX_set_min_proto_version(tls_client_context,
			TLS1_2_VERSION) == 1);
	assert(SSL_CTX_set_max_proto_version(tls_client_context,
			TLS1_2_VERSION) == 1);
	SSL_CTX_set_verify(tls_client_context, SSL_VERIFY_NONE, NULL);
	SSL_CTX_set_security_level(tls_client_context, 0);
	tls_client_ssl = SSL_new(tls_client_context);
	assert(tls_client_ssl != NULL);
	assert(SSL_set_fd(tls_client_ssl, (int)tls_client) == 1);
	assert(SSL_set_tlsext_host_name(tls_client_ssl, "localhost") == 1);
	ERR_clear_error();
	result = SSL_connect(tls_client_ssl);
	if (result != 1)
	{
		int ssl_error = SSL_get_error(tls_client_ssl, result);
		unsigned long openssl_error = ERR_get_error();
		char diagnostic[256];
		ERR_error_string_n(openssl_error, diagnostic, sizeof(diagnostic));
		(void)fprintf(stderr,
				"shutdown TLS client handshake failed: SSL_get_error=%d %s\n",
				ssl_error, diagnostic);
	}
	assert(result == 1);
	assert(SSL_write(tls_client_ssl, tls_request,
			(int)(sizeof(tls_request) - 1U))
			== (int)(sizeof(tls_request) - 1U));
	assert(WaitForSingleObject(
			ck_net_iocp_tls_transport_event(&tls_transport), 5000)
			== WAIT_OBJECT_0);
	memset(tls_plaintext, 0, sizeof(tls_plaintext));
	assert(ck_net_iocp_tls_transport_read_plaintext(&tls_transport,
			tls_plaintext, sizeof(tls_plaintext), &tls_bytes_read) == 0);
	assert(tls_bytes_read == sizeof(tls_request) - 1U);
	assert(memcmp(tls_plaintext, tls_request, tls_bytes_read) == 0);
	EnterCriticalSection(&tls_transport.lock);
	assert(tls_transport.receive_pending);
	LeaveCriticalSection(&tls_transport.lock);

	/*
	 * Transfer a fourth accepted connection into the first TLS/HTTP protocol
	 * owner. A synthetic request borrow exercises BUSY/retry without retaining
	 * a parser pointer outside the owner.
	 */
	ck_net_network_shutdown_open_protocol_owner(&consumer, &registry,
			&tls_server, &address_one, &protocol_ingress,
			&protocol_handle, &protocol_lease, &client_four);
	protocol_ingress.request_exposed = 1;

	/*
	 * A fifth accepted connection occupies a second owner-table slot so the
	 * first slot can be retired and reused without growing the high-water mark.
	 */
	ck_net_network_shutdown_open_protocol_owner(&consumer, &registry,
			&tls_server, &address_two, &protocol_ingress_two,
			&protocol_handle_two, &protocol_lease_two, &client_five);
	protocol_ingress_two.request_exposed = 1;

	assert(ck_net_iocp_network_shutdown_init(&shutdown, &runtime, &workers,
			&router, &consumer, &registry) == 0);
	assert(ck_net_iocp_network_shutdown_register_tls_transport(
			&shutdown, &tls_transport) == 0);
	assert(ck_net_iocp_network_shutdown_register_tls_transport(
			&shutdown, &tls_transport) == -ERROR_INVALID_STATE);
	assert(ck_net_iocp_network_shutdown_register_tls_http_ingress(
			&shutdown, &protocol_ingress) == 0);
	assert(ck_net_iocp_network_shutdown_register_tls_http_ingress(
			&shutdown, &protocol_ingress) == -ERROR_INVALID_STATE);
	assert(ck_net_iocp_network_shutdown_register_tls_http_ingress(
			&shutdown, &protocol_ingress_two) == 0);
	assert(ck_net_iocp_network_shutdown_register_tls_http_ingress(
			&shutdown, &protocol_ingress_two) == -ERROR_INVALID_STATE);
	assert(ck_net_iocp_network_shutdown_register_tls_transport(
			&shutdown, &protocol_ingress.transport) == -ERROR_INVALID_STATE);

	assert(shutdown.protocol_owner_count == 2U);
	assert(shutdown.protocol_owners[0].owner == &protocol_ingress);
	assert(shutdown.protocol_owners[1].owner == &protocol_ingress_two);

	/* The coordinator's existing active_calls gate also serializes unregister. */
	assert(InterlockedCompareExchange(&shutdown.active_calls, 1, 0) == 0);
	assert(ck_net_iocp_network_shutdown_unregister_tls_http_ingress(
			&shutdown, &protocol_ingress) == -ERROR_BUSY);
	InterlockedExchange(&shutdown.active_calls, 0);

	/* A non-BUSY teardown error must leave the exact registration intact. */
	protocol_ingress.registry = NULL;
	assert(ck_net_iocp_network_shutdown_unregister_tls_http_ingress(
			&shutdown, &protocol_ingress) == -ERROR_INVALID_PARAMETER);
	assert(shutdown.protocol_owners[0].owner == &protocol_ingress);
	protocol_ingress.registry = &registry;

	/* An exposed request closes admission but retains the owner table entry. */
	assert(ck_net_iocp_network_shutdown_unregister_tls_http_ingress(
			&shutdown, &protocol_ingress) == -ERROR_BUSY);
	assert(protocol_ingress.closing);
	assert(shutdown.protocol_owners[0].owner == &protocol_ingress);
	assert(!shutdown.protocol_owners[0].shutdown_complete);
	assert(ck_net_iocp_tls_http_ingress_release_request_for_shutdown(
			&protocol_ingress) == 0);
	for (attempt = 0; attempt < 5000U; attempt++)
	{
		result = ck_net_iocp_network_shutdown_unregister_tls_http_ingress(
				&shutdown, &protocol_ingress);
		if (result == 0)
		{
			break;
		}
		assert(result == -ERROR_BUSY);
		Sleep(1);
	}
	assert(result == 0);
	assert(!protocol_ingress.initialized);
	assert(shutdown.protocol_owners[0].owner == NULL);
	assert(shutdown.protocol_owners[0].shutdown_complete);
	assert(shutdown.protocol_owner_count == 2U);
	assert(ck_net_iocp_network_shutdown_unregister_tls_http_ingress(
			&shutdown, &protocol_ingress) == -ERROR_NOT_FOUND);

	/*
	 * Reuse the cleared hole for a new connection lifetime. The high-water
	 * count must stay fixed while the second owner remains registered.
	 */
	ck_net_network_shutdown_open_protocol_owner(&consumer, &registry,
			&tls_server, &address_one, &protocol_ingress,
			&protocol_handle, &protocol_lease, &client_six);
	assert(ck_net_iocp_network_shutdown_register_tls_http_ingress(
			&shutdown, &protocol_ingress) == 0);
	assert(shutdown.protocol_owner_count == 2U);
	assert(shutdown.protocol_owners[0].owner == &protocol_ingress);
	assert(shutdown.protocol_owners[1].owner == &protocol_ingress_two);
	assert(ck_net_iocp_network_shutdown_register_tls_http_ingress(
			&shutdown, &protocol_ingress) == -ERROR_INVALID_STATE);

	for (attempt = 0; attempt < 5000U; attempt++)
	{
		result = ck_net_iocp_network_shutdown_unregister_tls_http_ingress(
				&shutdown, &protocol_ingress);
		if (result == 0)
		{
			break;
		}
		assert(result == -ERROR_BUSY);
		Sleep(1);
	}
	assert(result == 0);
	assert(!protocol_ingress.initialized);
	assert(shutdown.protocol_owners[0].owner == NULL);
	assert(shutdown.protocol_owners[0].shutdown_complete);
	assert(shutdown.protocol_owners[1].owner == &protocol_ingress_two);
	assert(shutdown.protocol_owner_count == 2U);


	/*
	 * Process-wide run wins against the second owner's unregister attempt.
	 * Its BUSY borrow keeps the exact pointer registered for global drain.
	 */
	for (attempt = 0; attempt < 5000U; attempt++)
	{
		result = ck_net_iocp_network_shutdown_run(&shutdown);
		assert(result == -ERROR_BUSY);
		if (protocol_ingress_two.closing)
		{
			break;
		}
		Sleep(1);
	}
	assert(protocol_ingress_two.closing);
	assert(!shutdown.protocol_owners_drained);
	assert(ck_net_iocp_network_shutdown_unregister_tls_http_ingress(
			&shutdown, &protocol_ingress_two) == -ERROR_INVALID_STATE);
	assert(shutdown.protocol_owners[1].owner == &protocol_ingress_two);
	assert(ck_net_iocp_tls_http_ingress_release_request_for_shutdown(
			&protocol_ingress_two) == 0);

	/*
	 * After the borrow is released, protocol teardown may still wait for TLS
	 * cancellation completions. It must finish before ordinary consumer drain.
	 */
	for (attempt = 0; attempt < 5000U; attempt++)
	{
		result = ck_net_iocp_network_shutdown_run(&shutdown);
		if (result == 0 || ck_net_network_shutdown_consumer_is_draining(
				&consumer))
		{
			break;
		}
		assert(result == -ERROR_BUSY);
		Sleep(1);
	}
	assert(result == -ERROR_BUSY);
	assert(shutdown.protocol_owners_drained);
	assert(shutdown.protocol_owners[0].shutdown_complete);
	assert(shutdown.protocol_owners[0].owner == NULL);
	assert(shutdown.protocol_owners[1].shutdown_complete);
	assert(shutdown.protocol_owners[1].owner == NULL);
	assert(!protocol_ingress.initialized);
	assert(!protocol_ingress_two.initialized);
	assert(ck_net_network_shutdown_consumer_is_draining(&consumer));
	assert(shutdown.acceptors_drained);
	assert(workers.initialized);
	assert(InterlockedCompareExchange(&runtime.active_workers, 0, 0) == 2);
	assert(ck_net_network_shutdown_queue_count(&consumer) == 0);
	assert(shutdown.tls_owner_count == 1U);
	assert(shutdown.protocol_owner_count == 2U);

	/* Existing body borrowers may acknowledge after drain admission closes. */
	assert(ck_net_iocp_connection_consumer_ack_body(
			&consumer, &handle_one) == 0);

	/*
	 * Client SOCKETs are external to the runtime and must close before the
	 * coordinator reaches its final WSACleanup.
	 */
	SSL_free(tls_client_ssl);
	tls_client_ssl = NULL;
	SSL_CTX_free(tls_client_context);
	tls_client_context = NULL;
	assert(closesocket(tls_client) == 0);
	tls_client = INVALID_SOCKET;
	assert(closesocket(client_one) == 0);
	assert(closesocket(client_two) == 0);
	assert(closesocket(client_four) == 0);
	assert(closesocket(client_five) == 0);
	assert(closesocket(client_six) == 0);
	client_one = INVALID_SOCKET;
	client_two = INVALID_SOCKET;
	client_four = INVALID_SOCKET;
	client_five = INVALID_SOCKET;
	client_six = INVALID_SOCKET;

	for (attempt = 0; attempt < 5000U; attempt++)
	{
		result = ck_net_iocp_network_shutdown_run(&shutdown);
		if (result == 0)
		{
			break;
		}
		assert(result == -ERROR_BUSY);
		Sleep(1);
	}
	assert(result == 0);
	assert(shutdown.complete);
	assert(shutdown.tls_transports_drained);
	assert(shutdown.protocol_owners_drained);
	assert(shutdown.protocol_owners[0].shutdown_complete);
	assert(shutdown.protocol_owners[0].owner == NULL);
	assert(shutdown.protocol_owners[1].shutdown_complete);
	assert(shutdown.protocol_owners[1].owner == NULL);
	assert(!protocol_ingress.initialized);
	assert(!protocol_ingress_two.initialized);
	assert(!protocol_lease.active);
	assert(!protocol_lease_two.active);
	assert(shutdown.tls_owner_count == 1U);
	assert(shutdown.tls_owners[0].abort_requested);
	assert(shutdown.tls_owners[0].transport_destroyed);
	assert(shutdown.tls_owners[0].connection_destroyed);
	assert(!tls_transport.initialized);
	assert(!tls_lease.active);
	assert(ck_net_iocp_network_shutdown_error(&shutdown) == ERROR_SUCCESS);
	assert(ck_net_iocp_network_shutdown_destroy(&shutdown) == 0);
	assert(!runtime.initialized);
	assert(!workers.initialized);
	assert(!router.initialized);
	assert(!consumer.initialized);
	assert(!registry.initialized);
	assert(!dispatch_one.initialized && !dispatch_two.initialized);
	assert(!listener_one.initialized && !listener_two.initialized);
	assert(ck_tls_server_destroy(&tls_server) == CK_TLS_OK);
	puts("CKARTA_IOCP_NETWORK_SHUTDOWN_TLS_HTTP_PROTOCOL_OWNER_DRAIN_OK");
	puts("CKARTA_IOCP_NETWORK_SHUTDOWN_PROTOCOL_OWNER_UNREGISTER_OK");
	puts("CKARTA_IOCP_NETWORK_SHUTDOWN_PROTOCOL_OWNER_SLOT_REUSE_OK");
	puts("CKARTA_IOCP_NETWORK_SHUTDOWN_RUN_UNREGISTER_ORDER_OK");
	puts("CKARTA_IOCP_NETWORK_SHUTDOWN_TLS_TRANSPORT_DRAIN_OK");
	puts("CKARTA_IOCP_NETWORK_SHUTDOWN_ACTIVE_DRAIN_RETRY_OK");
	puts("CKARTA_IOCP_NETWORK_SHUTDOWN_GLOBAL_DRAIN_OK");
}


int main(void)
{
	ck_net_network_shutdown_global_drain();
	return 0;
}
