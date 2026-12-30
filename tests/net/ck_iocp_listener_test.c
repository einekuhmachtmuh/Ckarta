#include "../../c/net/ck_iocp_connection.h"

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CK_NET_TEST_PEER_COUNT 2U
#define CK_NET_TEST_SEND_SIZE (256U * 1024U)

static void close_client(SOCKET *socket_value)
{
	if (*socket_value != INVALID_SOCKET)
	{
		assert(closesocket(*socket_value) == 0);
		*socket_value = INVALID_SOCKET;
	}
}

static void wait_for_accept(ck_net_runtime_t *runtime,
	ck_net_listener_t *listener, SOCKET *accepted_socket)
{
	ck_net_iocp_completion_t completion;
	ck_net_operation_kind_t kind;
	ck_net_accept_operation_t *operation;

	assert(ck_net_iocp_wait(runtime, 5000, &completion) == 1);
	assert(completion.completion_key == (ULONG_PTR)runtime);
	assert(ck_net_iocp_completion_kind(&completion, &kind) == 0);
	assert(kind == CK_NET_OPERATION_ACCEPT);
	assert(completion.error == ERROR_SUCCESS);
	assert(completion.bytes_transferred == 0);
	operation = (ck_net_accept_operation_t *)completion.overlapped;
	assert(operation->listener == listener);
	assert(ck_net_accept_retire(operation, completion.error,
			accepted_socket) == 0);
	assert(*accepted_socket != INVALID_SOCKET);
}

int main(void)
{
	ck_net_runtime_t runtime;
	ck_net_listener_t listener;
	ck_net_connection_t connection;
	ck_net_connection_t peer_connections[CK_NET_TEST_PEER_COUNT];
	ck_net_iocp_completion_t completion;
	ck_net_io_result_t io_result;
	ck_net_operation_kind_t kind;
	SOCKADDR_IN bind_address;
	SOCKADDR_IN local_address;
	SOCKADDR_IN peer_address;
	SOCKADDR_IN accepted_local_address;
	SOCKET client_socket = INVALID_SOCKET;
	SOCKET cancel_client = INVALID_SOCKET;
	SOCKET reset_client = INVALID_SOCKET;
	SOCKET peer_clients[CK_NET_TEST_PEER_COUNT] = {
		INVALID_SOCKET, INVALID_SOCKET
	};
	SOCKET unclosed_accept_socket = INVALID_SOCKET;
	SOCKET accepted_socket = INVALID_SOCKET;
	int peer_length = (int)sizeof(peer_address);
	char sent_byte = 'K';
	char *send_payload;
	char *receive_payload;
	DWORD total_received = 0;
	int send_completed = 0;
	int small_receive_completed = 0;
	int small_send_completed = 0;
	int small_client_received = 0;
	int cancel_receive_retired = 0;
	int cancel_send_retired = 0;
	int stale_generation_rejected = 0;
	LONG64 saved_generation;
	LINGER reset_linger;
	u_long nonblocking = 1;
	char received_byte = 0;
	int receive_count;
	int result;
	unsigned int i;

	memset(&runtime, 0, sizeof(runtime));
	memset(&listener, 0, sizeof(listener));
	memset(&connection, 0, sizeof(connection));
	memset(peer_connections, 0, sizeof(peer_connections));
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
	wait_for_accept(&runtime, &listener, &accepted_socket);
	assert(getpeername(accepted_socket, (SOCKADDR *)&peer_address,
			&peer_length) == 0);
	assert(peer_address.sin_family == AF_INET);
	assert(getsockname(accepted_socket,
			(SOCKADDR *)&accepted_local_address, &peer_length) == 0);
	assert(accepted_local_address.sin_port == local_address.sin_port);

	assert(ck_net_connection_init(&runtime, &connection, accepted_socket) == 0);
	accepted_socket = INVALID_SOCKET;

	assert(ck_net_connection_post_receive(&connection)
			== CK_NET_SUBMISSION_PENDING);
	assert(ck_net_connection_post_send(&connection, &sent_byte, 1)
			>= CK_NET_SUBMISSION_PENDING);
	assert(send(client_socket, &sent_byte, 1, 0) == 1);
	assert(ioctlsocket(client_socket, FIONBIO, &nonblocking) == 0);

	/* A receive and a send may be outstanding on this connection together. */
	for (i = 0; i < 5000U
			&& (!small_receive_completed || !small_send_completed
			|| !small_client_received); i++)
	{
		if (!small_client_received)
		{
			receive_count = recv(client_socket, &received_byte, 1, 0);
			if (receive_count == 1)
			{
				assert(received_byte == sent_byte);
				small_client_received = 1;
			}
			else if (receive_count == SOCKET_ERROR)
			{
				assert(WSAGetLastError() == WSAEWOULDBLOCK);
			}
		}
		result = ck_net_iocp_wait(&runtime, 10, &completion);
		assert(result >= 0);
		if (result == 1)
		{
			assert(ck_net_iocp_completion_kind(&completion, &kind) == 0);
			if (kind == CK_NET_OPERATION_RECEIVE)
			{
				assert(!stale_generation_rejected);
				/*
				 * Simulate a completion arriving after this connection token
				 * has advanced. The owner must reject its payload as stale but
				 * still retire the operation and release its storage exactly
				 * once. Restore the live token before the next operation.
				 */
				EnterCriticalSection(&connection.lock);
				saved_generation = connection.generation;
				connection.generation = saved_generation + 1;
				LeaveCriticalSection(&connection.lock);
				assert(ck_net_connection_retire(&completion, &io_result) == 1);
				EnterCriticalSection(&connection.lock);
				connection.generation = saved_generation;
				LeaveCriticalSection(&connection.lock);
				assert(io_result.error == ERROR_INVALID_DATA);
				assert(!io_result.cancelled_by_close);
				assert(!io_result.peer_eof);
				assert(io_result.kind == CK_NET_OPERATION_RECEIVE);
				assert(io_result.bytes_transferred == 1);
				assert(io_result.buffer != NULL);
				assert(connection.receive_active == 0);
				stale_generation_rejected = 1;
				small_receive_completed = 1;
			}
			else
			{
				assert(kind == CK_NET_OPERATION_SEND);
				assert(ck_net_connection_retire(&completion, &io_result) == 1);
				assert(io_result.error == ERROR_SUCCESS);
				assert(!io_result.cancelled_by_close);
				assert(io_result.kind == CK_NET_OPERATION_SEND);
				assert(io_result.bytes_transferred == 1);
				small_send_completed = 1;
			}
			ck_net_io_result_release(&io_result);
		}
	}
	assert(small_receive_completed);
	assert(small_send_completed);
	assert(stale_generation_rejected);
	assert(small_client_received);

	send_payload = (char *)malloc(CK_NET_TEST_SEND_SIZE);
	receive_payload = (char *)malloc(CK_NET_TEST_SEND_SIZE);
	assert(send_payload != NULL && receive_payload != NULL);
	for (i = 0; i < CK_NET_TEST_SEND_SIZE; i++)
	{
		send_payload[i] = (char)(i * 31U + 7U);
	}
	assert(ioctlsocket(client_socket, FIONBIO, &nonblocking) == 0);
	assert(ck_net_connection_post_send(&connection, send_payload,
			CK_NET_TEST_SEND_SIZE) >= CK_NET_SUBMISSION_PENDING);
	assert(ck_net_connection_post_send(&connection, &sent_byte, 1)
			== -ERROR_BUSY);

	for (i = 0; i < 5000U
			&& (!send_completed || total_received < CK_NET_TEST_SEND_SIZE); i++)
	{
		if (total_received < CK_NET_TEST_SEND_SIZE)
		{
			receive_count = recv(client_socket,
					receive_payload + total_received,
					(int)(CK_NET_TEST_SEND_SIZE - total_received), 0);
			if (receive_count > 0)
			{
				total_received += (DWORD)receive_count;
			}
			else if (receive_count == SOCKET_ERROR)
			{
				assert(WSAGetLastError() == WSAEWOULDBLOCK);
			}
		}
		result = ck_net_iocp_wait(&runtime, 10, &completion);
		assert(result >= 0);
		if (result == 1)
		{
			assert(ck_net_iocp_completion_kind(&completion, &kind) == 0);
			assert(kind == CK_NET_OPERATION_SEND);
			result = ck_net_connection_retire(&completion, &io_result);
			assert(result == 0 || result == 1);
			if (result == 1)
			{
				assert(io_result.kind == CK_NET_OPERATION_SEND);
				assert(io_result.error == ERROR_SUCCESS);
				assert(io_result.bytes_transferred == CK_NET_TEST_SEND_SIZE);
				send_completed = 1;
				ck_net_io_result_release(&io_result);
			}
		}
	}
	assert(send_completed);
	assert(total_received == CK_NET_TEST_SEND_SIZE);
	assert(memcmp(send_payload, receive_payload, CK_NET_TEST_SEND_SIZE) == 0);
	free(receive_payload);
	free(send_payload);

	/*
	 * Reuse the same connection owner's receive slot after a prior
	 * completion has been retired, then post once more to observe EOF.
	 */
	assert(ck_net_connection_post_receive(&connection)
			>= CK_NET_SUBMISSION_PENDING);
	assert(send(client_socket, &sent_byte, 1, 0) == 1);
	assert(ck_net_iocp_wait(&runtime, 5000, &completion) == 1);
	assert(ck_net_iocp_completion_kind(&completion, &kind) == 0);
	assert(kind == CK_NET_OPERATION_RECEIVE);
	assert(ck_net_connection_retire(&completion, &io_result) == 1);
	assert(io_result.error == ERROR_SUCCESS);
	assert(!io_result.cancelled_by_close);
	assert(io_result.bytes_transferred == 1);
	assert(io_result.buffer != NULL);
	assert(io_result.buffer[0] == sent_byte);
	assert(!io_result.peer_eof);
	assert(connection.receive_active == 0);
	ck_net_io_result_release(&io_result);

	assert(ck_net_connection_post_receive(&connection)
			>= CK_NET_SUBMISSION_PENDING);
	assert(shutdown(client_socket, SD_SEND) == 0);
	assert(ck_net_iocp_wait(&runtime, 5000, &completion) == 1);
	assert(ck_net_iocp_completion_kind(&completion, &kind) == 0);
	assert(kind == CK_NET_OPERATION_RECEIVE);
	assert(ck_net_connection_retire(&completion, &io_result) == 1);
	assert(io_result.error == ERROR_SUCCESS);
	assert(!io_result.cancelled_by_close);
	assert(io_result.bytes_transferred == 0);
	assert(io_result.peer_eof);
	ck_net_io_result_release(&io_result);

	assert(ck_net_connection_close(&connection) == 0);
	assert(ck_net_connection_destroy(&connection) == 0);
	close_client(&client_socket);

	/*
	 * A peer abortive close is a transport failure, not a local close
	 * cancellation and not a successful zero-byte EOF.
	 */
	assert(ck_net_listener_post_accept(&listener, &unclosed_accept_socket) == 0);
	reset_client = WSASocketW(AF_INET, SOCK_STREAM, IPPROTO_TCP,
			NULL, 0, WSA_FLAG_OVERLAPPED);
	assert(reset_client != INVALID_SOCKET);
	assert(connect(reset_client, (const SOCKADDR *)&local_address,
			(int)sizeof(local_address)) == 0);
	wait_for_accept(&runtime, &listener, &accepted_socket);
	assert(ck_net_connection_init(&runtime, &connection, accepted_socket) == 0);
	accepted_socket = INVALID_SOCKET;
	assert(ck_net_connection_post_receive(&connection)
			== CK_NET_SUBMISSION_PENDING);
	reset_linger.l_onoff = 1;
	reset_linger.l_linger = 0;
	assert(setsockopt(reset_client, SOL_SOCKET, SO_LINGER,
			(const char *)&reset_linger, (int)sizeof(reset_linger)) == 0);
	assert(closesocket(reset_client) == 0);
	reset_client = INVALID_SOCKET;
	assert(ck_net_iocp_wait(&runtime, 5000, &completion) == 1);
	assert(ck_net_iocp_completion_kind(&completion, &kind) == 0);
	assert(kind == CK_NET_OPERATION_RECEIVE);
	assert(ck_net_connection_retire(&completion, &io_result) == 1);
	if (io_result.error != WSAECONNRESET
			&& io_result.error != ERROR_NETNAME_DELETED)
	{
		fprintf(stderr,
				"CK_NET_PEER_RESET_STATUS error=%lu expected_wsa=%d expected_win32=%lu bytes=%lu cancelled=%d eof=%d\n",
				(unsigned long)io_result.error, WSAECONNRESET,
				(unsigned long)ERROR_NETNAME_DELETED,
				(unsigned long)io_result.bytes_transferred,
				io_result.cancelled_by_close, io_result.peer_eof);
	}
	assert(io_result.error == WSAECONNRESET
			|| io_result.error == ERROR_NETNAME_DELETED);
	assert(!io_result.cancelled_by_close);
	assert(!io_result.peer_eof);
	assert(io_result.bytes_transferred == 0);
	ck_net_io_result_release(&io_result);
	assert(ck_net_connection_close(&connection) == 0);
	assert(ck_net_connection_destroy(&connection) == 0);

	/*
	 * Two independent connections have pending receives before both peers
	 * abort. Each completion must retire against its own connection owner.
	 */
	for (i = 0; i < CK_NET_TEST_PEER_COUNT; i++)
	{
		assert(ck_net_listener_post_accept(&listener,
				&unclosed_accept_socket) == 0);
		assert(unclosed_accept_socket == INVALID_SOCKET);
		peer_clients[i] = WSASocketW(AF_INET, SOCK_STREAM, IPPROTO_TCP,
				NULL, 0, WSA_FLAG_OVERLAPPED);
		assert(peer_clients[i] != INVALID_SOCKET);
		assert(connect(peer_clients[i], (const SOCKADDR *)&local_address,
				(int)sizeof(local_address)) == 0);
		wait_for_accept(&runtime, &listener, &accepted_socket);
		assert(ck_net_connection_init(&runtime, &peer_connections[i],
				accepted_socket) == 0);
		accepted_socket = INVALID_SOCKET;
		assert(ck_net_connection_post_receive(&peer_connections[i])
				== CK_NET_SUBMISSION_PENDING);
	}
	assert(InterlockedCompareExchange(&runtime.active_connections, 0, 0)
			== (LONG)CK_NET_TEST_PEER_COUNT);
	reset_linger.l_onoff = 1;
	reset_linger.l_linger = 0;
	for (i = 0; i < CK_NET_TEST_PEER_COUNT; i++)
	{
		assert(setsockopt(peer_clients[i], SOL_SOCKET, SO_LINGER,
				(const char *)&reset_linger, (int)sizeof(reset_linger)) == 0);
		assert(closesocket(peer_clients[i]) == 0);
		peer_clients[i] = INVALID_SOCKET;
	}
	for (i = 0; i < CK_NET_TEST_PEER_COUNT; i++)
	{
		assert(ck_net_iocp_wait(&runtime, 5000, &completion) == 1);
		assert(ck_net_iocp_completion_kind(&completion, &kind) == 0);
		assert(kind == CK_NET_OPERATION_RECEIVE);
		assert(ck_net_connection_retire(&completion, &io_result) == 1);
		assert(io_result.error == WSAECONNRESET
				|| io_result.error == ERROR_NETNAME_DELETED);
		assert(!io_result.cancelled_by_close);
		assert(!io_result.peer_eof);
		assert(io_result.bytes_transferred == 0);
		assert(io_result.kind == CK_NET_OPERATION_RECEIVE);
		ck_net_io_result_release(&io_result);
	}
	assert(InterlockedCompareExchange(&runtime.outstanding_operations, 0, 0)
			== 0);
	for (i = 0; i < CK_NET_TEST_PEER_COUNT; i++)
	{
		assert(ck_net_connection_close(&peer_connections[i]) == 0);
		assert(ck_net_connection_destroy(&peer_connections[i]) == 0);
	}
	assert(InterlockedCompareExchange(&runtime.active_connections, 0, 0)
			== 0);

	assert(ck_net_listener_post_accept(&listener, &unclosed_accept_socket) == 0);
	cancel_client = WSASocketW(AF_INET, SOCK_STREAM, IPPROTO_TCP,
			NULL, 0, WSA_FLAG_OVERLAPPED);
	assert(cancel_client != INVALID_SOCKET);
	assert(connect(cancel_client, (const SOCKADDR *)&local_address,
			(int)sizeof(local_address)) == 0);
	wait_for_accept(&runtime, &listener, &accepted_socket);
	assert(ck_net_connection_init(&runtime, &connection, accepted_socket) == 0);
	accepted_socket = INVALID_SOCKET;
	result = ck_net_connection_post_receive(&connection);
	if (result != CK_NET_SUBMISSION_PENDING)
	{
		fprintf(stderr,
				"CK_NET_CANCEL_TEST_EXPECTED_PENDING_RECEIVE actual=%d\n",
				result);
	}
	assert(result == CK_NET_SUBMISSION_PENDING);
	assert(ck_net_connection_post_send(&connection, &sent_byte, 1)
			>= CK_NET_SUBMISSION_PENDING);
	assert(ck_net_connection_close(&connection) == 0);
	assert(ck_net_connection_destroy(&connection) == -ERROR_BUSY);

	/*
	 * Both an outstanding receive and send must retire exactly once after
	 * closesocket. The send may have won the close race; receive must cancel
	 * because the peer has not sent any bytes.
	 */
	for (i = 0; i < 2U; i++)
	{
		assert(ck_net_iocp_wait(&runtime, 5000, &completion) == 1);
		assert(ck_net_iocp_completion_kind(&completion, &kind) == 0);
		assert(ck_net_connection_retire(&completion, &io_result) == 1);
		if (kind == CK_NET_OPERATION_RECEIVE)
		{
			assert(!cancel_receive_retired);
			assert(io_result.kind == CK_NET_OPERATION_RECEIVE);
			if (!io_result.cancelled_by_close
					|| (io_result.error != ERROR_OPERATION_ABORTED
					&& io_result.error != ERROR_CONNECTION_ABORTED))
			{
				fprintf(stderr,
						"CK_NET_CANCEL_RECEIVE_STATUS error=%lu bytes=%lu peer_eof=%d\n",
						(unsigned long)io_result.error,
						(unsigned long)io_result.bytes_transferred,
						io_result.peer_eof);
			}
			assert(io_result.cancelled_by_close);
			assert(io_result.error == ERROR_OPERATION_ABORTED
					|| io_result.error == ERROR_CONNECTION_ABORTED);
			cancel_receive_retired = 1;
		}
		else
		{
			assert(kind == CK_NET_OPERATION_SEND);
			assert(!cancel_send_retired);
			assert(io_result.kind == CK_NET_OPERATION_SEND);
			if (io_result.cancelled_by_close)
			{
				assert(io_result.error == ERROR_OPERATION_ABORTED
						|| io_result.error == ERROR_CONNECTION_ABORTED);
			}
			else
			{
				assert(io_result.error == ERROR_SUCCESS);
				assert(io_result.bytes_transferred == 1);
			}
			cancel_send_retired = 1;
		}
		assert(ck_net_connection_destroy(&connection) == -ERROR_BUSY);
		ck_net_io_result_release(&io_result);
	}
	assert(cancel_receive_retired);
	assert(cancel_send_retired);
	assert(ck_net_connection_destroy(&connection) == 0);
	close_client(&cancel_client);

	assert(ck_net_listener_post_accept(&listener, &unclosed_accept_socket) == 0);
	assert(unclosed_accept_socket == INVALID_SOCKET);
	assert(ck_net_listener_close(&listener) == 0);
	assert(ck_net_iocp_wait(&runtime, 5000, &completion) == 1);
	assert(completion.completion_key == (ULONG_PTR)&runtime);
	assert(ck_net_iocp_completion_kind(&completion, &kind) == 0);
	assert(kind == CK_NET_OPERATION_ACCEPT);
	{
		ck_net_accept_operation_t *operation =
				(ck_net_accept_operation_t *)completion.overlapped;
		assert(operation->listener == &listener);
		assert(ck_net_accept_retire(operation, completion.error,
				&accepted_socket) != 0);
	}
	assert(accepted_socket == INVALID_SOCKET);
	assert(ck_net_runtime_destroy(&runtime) == -ERROR_BUSY);
	assert(ck_net_listener_destroy(&listener) == 0);
	assert(ck_net_runtime_destroy(&runtime) == 0);
	return 0;
}
