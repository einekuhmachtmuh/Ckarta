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
	ck_net_accept_operation_t *operation;
	ck_net_iocp_completion_t completion;
	SOCKADDR_IN bind_address;
	SOCKADDR_IN local_address;
	SOCKADDR_IN peer_address;
	SOCKADDR_IN accepted_local_address;
	SOCKET client_socket = INVALID_SOCKET;
	SOCKET unclosed_accept_socket = INVALID_SOCKET;
	SOCKET accepted_socket = INVALID_SOCKET;
	int peer_length = (int)sizeof(peer_address);
	DWORD receive_bytes = 0;
	DWORD receive_flags = 0;
	OVERLAPPED receive_overlapped;
	WSABUF receive_buffer_descriptor;
	char receive_buffer[1];
	char sent_byte = 'K';
	int receive_result;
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

	result = ck_net_iocp_wait(&runtime, 5000, &completion);
	assert(result == 1);
	assert(completion.completion_key == (ULONG_PTR)&listener);
	assert(completion.error == ERROR_SUCCESS);
	assert(completion.bytes_transferred == 0);
	operation = CONTAINING_RECORD(completion.overlapped,
			ck_net_accept_operation_t, overlapped);
	assert(operation->listener == &listener);
	assert(ck_net_accept_retire(operation, completion.error,
			&accepted_socket) == 0);
	assert(accepted_socket != INVALID_SOCKET);
	assert(getpeername(accepted_socket, (SOCKADDR *)&peer_address,
			&peer_length) == 0);
	assert(peer_address.sin_family == AF_INET);
	assert(getsockname(accepted_socket,
			(SOCKADDR *)&accepted_local_address, &peer_length) == 0);
	assert(accepted_local_address.sin_port == local_address.sin_port);

	memset(&receive_overlapped, 0, sizeof(receive_overlapped));
	receive_buffer_descriptor.buf = receive_buffer;
	receive_buffer_descriptor.len = sizeof(receive_buffer);
	receive_result = WSARecv(accepted_socket, &receive_buffer_descriptor, 1,
			&receive_bytes, &receive_flags, &receive_overlapped, NULL);
	assert(receive_result == SOCKET_ERROR);
	assert(WSAGetLastError() == WSA_IO_PENDING);
	assert(send(client_socket, &sent_byte, 1, 0) == 1);
	assert(ck_net_iocp_wait(&runtime, 5000, &completion) == 1);
	assert(completion.completion_key == (ULONG_PTR)&listener);
	assert(completion.overlapped == &receive_overlapped);
	assert(completion.bytes_transferred == 1);
	assert(completion.error == ERROR_SUCCESS);
	assert(receive_buffer[0] == sent_byte);

	assert(ck_net_socket_close(&runtime, &accepted_socket) == 0);
	close_client(&client_socket);

	assert(ck_net_listener_post_accept(&listener, &unclosed_accept_socket) == 0);
	assert(unclosed_accept_socket == INVALID_SOCKET);
	assert(ck_net_listener_close(&listener) == 0);
	result = ck_net_iocp_wait(&runtime, 5000, &completion);
	assert(result == 1);
	assert(completion.completion_key == (ULONG_PTR)&listener);
	operation = CONTAINING_RECORD(completion.overlapped,
			ck_net_accept_operation_t, overlapped);
	assert(operation->listener == &listener);
	assert(ck_net_accept_retire(operation, completion.error,
			&accepted_socket) != 0);
	assert(accepted_socket == INVALID_SOCKET);
	assert(ck_net_runtime_destroy(&runtime) == -ERROR_BUSY);
	assert(ck_net_listener_destroy(&listener) == 0);
	assert(ck_net_runtime_destroy(&runtime) == 0);
	return 0;
}
