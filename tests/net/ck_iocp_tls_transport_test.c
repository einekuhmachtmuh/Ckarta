#include "../../c/net/ck_iocp_tls_transport.h"
#include "../../c/net/ck_iocp_worker.h"

#include <openssl/err.h>
#include <openssl/ssl.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>

#define TEST_CERTIFICATE "tests/tls/fixtures/server-cert.pem"
#define TEST_PRIVATE_KEY "tests/tls/fixtures/server-key.pem"

static void wait_for_operations(ck_net_runtime_t *runtime,
	ck_net_connection_t *connection)
{
	DWORD start = GetTickCount();
	while (InterlockedCompareExchange(&runtime->outstanding_operations,
			0, 0) != 0
			|| InterlockedCompareExchange(&connection->active_results,
					0, 0) != 0)
	{
		assert(GetTickCount() - start < 10000U);
		Sleep(1);
	}
}

int main(void)
{
	ck_net_runtime_t runtime;
	ck_net_listener_t listener;
	ck_net_connection_registry_t registry;
	ck_net_connection_t connection;
	ck_net_connection_handle_t handle;
	ck_net_iocp_tls_transport_t transport;
	ck_net_iocp_worker_pool_t workers;
	ck_net_iocp_completion_t completion;
	ck_net_operation_kind_t kind;
	ck_net_accept_operation_t *accept_operation;
	ck_tls_server_t tls_server;
	SOCKADDR_IN listen_address;
	SOCKADDR_IN local_address;
	SOCKET client_socket = INVALID_SOCKET;
	SOCKET accepted_socket = INVALID_SOCKET;
	SOCKET unclosed_accept_socket = INVALID_SOCKET;
	SSL_CTX *client_context = NULL;
	SSL *client_ssl = NULL;
	DWORD timeout = 5000U;
	static const char request[] =
			"GET /tls-transport HTTP/1.1\r\nHost: localhost\r\n\r\n";
	char plaintext[256];
	char diagnostic[256];
	size_t bytes_read = 0;
	int result;

	memset(&runtime, 0, sizeof(runtime));
	memset(&listener, 0, sizeof(listener));
	memset(&registry, 0, sizeof(registry));
	memset(&connection, 0, sizeof(connection));
	memset(&handle, 0, sizeof(handle));
	memset(&transport, 0, sizeof(transport));
	memset(&workers, 0, sizeof(workers));
	memset(&tls_server, 0, sizeof(tls_server));

	assert(ck_net_runtime_init(&runtime) == 0);
	assert(ck_net_connection_registry_init(&registry, &runtime, 1) == 0);
	memset(&listen_address, 0, sizeof(listen_address));
	listen_address.sin_family = AF_INET;
	listen_address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
	listen_address.sin_port = 0;
	assert(ck_net_listener_open(&runtime, &listener, &listen_address, 8)
			== 0);
	assert(ck_net_listener_get_local_address(&listener, &local_address) == 0);
	assert(ck_net_listener_post_accept(&listener,
			&unclosed_accept_socket) == 0);
	assert(unclosed_accept_socket == INVALID_SOCKET);

	client_socket = WSASocketW(AF_INET, SOCK_STREAM, IPPROTO_TCP,
			NULL, 0, 0);
	assert(client_socket != INVALID_SOCKET);
	assert(setsockopt(client_socket, SOL_SOCKET, SO_RCVTIMEO,
			(const char *)&timeout, (int)sizeof(timeout)) == 0);
	assert(setsockopt(client_socket, SOL_SOCKET, SO_SNDTIMEO,
			(const char *)&timeout, (int)sizeof(timeout)) == 0);
	assert(connect(client_socket, (const SOCKADDR *)&local_address,
			(int)sizeof(local_address)) == 0);
	assert(ck_net_iocp_wait(&runtime, 5000, &completion) == 1);
	assert(completion.completion_key == (ULONG_PTR)&runtime);
	assert(ck_net_iocp_completion_kind(&completion, &kind) == 0);
	assert(kind == CK_NET_OPERATION_ACCEPT);
	assert(completion.error == ERROR_SUCCESS);
	accept_operation = (ck_net_accept_operation_t *)completion.overlapped;
	assert(accept_operation->listener == &listener);
	assert(ck_net_accept_retire(accept_operation, completion.error,
			&accepted_socket) == 0);
	assert(accepted_socket != INVALID_SOCKET);
	assert(ck_net_connection_init(&runtime, &connection,
			accepted_socket) == 0);
	accepted_socket = INVALID_SOCKET;
	assert(ck_net_connection_registry_publish(&registry, &connection,
			&handle) == 0);

	assert(ck_tls_server_init(&tls_server, TEST_CERTIFICATE,
			TEST_PRIVATE_KEY, CK_TLS_DEFAULT_BIO_BUFFER_SIZE) == CK_TLS_OK);
	assert(ck_net_iocp_tls_transport_init(&transport, &tls_server,
			&registry, &handle) == 0);
	assert(ck_net_iocp_worker_pool_start(&workers, &runtime, 2,
			ck_net_iocp_tls_transport_completion, &transport) == 0);
	assert(ck_net_iocp_tls_transport_start(&transport) == 0);

	client_context = SSL_CTX_new(TLS_client_method());
	assert(client_context != NULL);
	assert(SSL_CTX_set_min_proto_version(client_context,
			TLS1_2_VERSION) == 1);
	assert(SSL_CTX_set_max_proto_version(client_context,
			TLS1_2_VERSION) == 1);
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
		unsigned long openssl_error = ERR_get_error();
		ERR_error_string_n(openssl_error, diagnostic, sizeof(diagnostic));
		(void)fprintf(stderr,
				"TLS transport client handshake failed: SSL_get_error=%d %s\n",
				ssl_error, diagnostic);
	}
	assert(result == 1);

	assert(SSL_write(client_ssl, request, (int)(sizeof(request) - 1U))
			== (int)(sizeof(request) - 1U));
	assert(WaitForSingleObject(
			ck_net_iocp_tls_transport_event(&transport), 5000)
			== WAIT_OBJECT_0);
	memset(plaintext, 0, sizeof(plaintext));
	assert(ck_net_iocp_tls_transport_read_plaintext(&transport, plaintext,
			sizeof(plaintext), &bytes_read) == 0);
	assert(bytes_read == sizeof(request) - 1U);
	assert(memcmp(plaintext, request, bytes_read) == 0);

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

	wait_for_operations(&runtime, &connection);
	assert(ck_net_iocp_tls_transport_destroy(&transport) == 0);
	{
		ck_net_connection_t *retired_connection = NULL;
		assert(ck_net_connection_registry_retire(&registry, &handle,
				&retired_connection) == 0);
		assert(retired_connection == &connection);
		assert(ck_net_connection_destroy(retired_connection) == 0);
	}
	assert(ck_net_listener_close(&listener) == 0);
	assert(ck_net_runtime_begin_shutdown(&runtime) == 0);
	assert(ck_net_iocp_worker_pool_stop(&workers) == 0);
	assert(ck_net_listener_destroy(&listener) == 0);
	assert(ck_net_connection_registry_destroy(&registry) == 0);
	assert(ck_tls_server_destroy(&tls_server) == CK_TLS_OK);
	SSL_free(client_ssl);
	SSL_CTX_free(client_context);
	assert(closesocket(client_socket) == 0);
	assert(ck_net_runtime_destroy(&runtime) == 0);

	printf("CKARTA_IOCP_TLS_TRANSPORT_LOOPBACK_OK\n");
	return 0;
}
