#include "../../c/net/ck_iocp_listener.h"

#include <assert.h>
#include <string.h>

static void close_client(SOCKET *socket_value)
{
	if (*socket_value != INVALID_SOCKET)
	{
		assert(closesocket(*socket_value) == 0);
		*socket_value = INVALID_SOCKET;
	}
}

int main(void)
{
	ck_net_runtime_t runtime;
	ck_net_listener_t listener;
	ck_net_listener_t *completion_listener = NULL;
	ck_net_accept_operation_t *operation = NULL;
	SOCKADDR_IN bind_address;
	SOCKADDR_IN local_address;
	SOCKADDR_IN peer_address;
	SOCKET client_socket = INVALID_SOCKET;
	SOCKET unclosed_accept_socket = INVALID_SOCKET;
	SOCKET accepted_socket = INVALID_SOCKET;
	int peer_length = (int)sizeof(peer_address);
	DWORD bytes_transferred = 0;
	DWORD completion_error = 0;
	int result;

	memset(&runtime, 0, sizeof(runtime));
	memset(&listener, 0, sizeof(listener));
	memset(&bind_address, 0, sizeof(bind_address));
	bind_address.sin_family = AF_INET;
	bind_address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
	bind_address.sin_port = 0;

	assert(ck_net_runtime_init(&runtime) == 0);
	assert(ck_net_listener_open(&runtime, &listener,
			&bind_address, SOMAXCONN) == 0);
	assert(ck_net_listener_get_local_address(&listener, &local_address) == 0);
	assert(ntohs(local_address.sin_port) != 0);

	assert(ck_net_listener_post_accept(&listener, &unclosed_accept_socket) == 0);
	assert(unclosed_accept_socket == INVALID_SOCKET);
	client_socket = WSASocketW(AF_INET, SOCK_STREAM, IPPROTO_TCP,
			NULL, 0, WSA_FLAG_OVERLAPPED);
	assert(client_socket != INVALID_SOCKET);
	assert(connect(client_socket, (const SOCKADDR *)&local_address,
			(int)sizeof(local_address)) == 0);

	result = ck_net_iocp_wait(&runtime, 5000, &completion_listener,
			&operation, &bytes_transferred, &completion_error);
	assert(result == 1);
	assert(completion_listener == &listener);
	assert(completion_error == ERROR_SUCCESS);
	assert(bytes_transferred == 0);
	assert(ck_net_accept_retire(operation, completion_error,
			&accepted_socket) == 0);
	assert(accepted_socket != INVALID_SOCKET);
	assert(getpeername(accepted_socket, (SOCKADDR *)&peer_address,
			&peer_length) == 0);
	assert(peer_address.sin_family == AF_INET);

	assert(ck_net_socket_close(&runtime, &accepted_socket) == 0);
	close_client(&client_socket);

	assert(ck_net_listener_post_accept(&listener, &unclosed_accept_socket) == 0);
	assert(unclosed_accept_socket == INVALID_SOCKET);
	assert(ck_net_listener_close(&listener) == 0);
	result = ck_net_iocp_wait(&runtime, 5000, &completion_listener,
			&operation, &bytes_transferred, &completion_error);
	assert(result == 1);
	assert(completion_listener == &listener);
	assert(ck_net_accept_retire(operation, completion_error,
			&accepted_socket) != 0);
	assert(accepted_socket == INVALID_SOCKET);
	assert(ck_net_runtime_destroy(&runtime) == -ERROR_BUSY);
	assert(ck_net_listener_destroy(&listener) == 0);
	assert(ck_net_runtime_destroy(&runtime) == 0);
	return 0;
}
