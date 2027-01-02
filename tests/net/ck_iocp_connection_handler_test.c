#include "../../c/net/ck_iocp_connection.h"

#include <assert.h>
#include <process.h>
#include <stdio.h>
#include <string.h>

typedef struct ck_net_connection_handler_test_context
{
	HANDLE entered_event;
	HANDLE release_event;
	HANDLE result_released_event;
	HANDLE return_event;
	const ck_net_iocp_completion_t *completion;
	volatile LONG handled;
	volatile LONG dispatch_result;
} ck_net_connection_handler_test_context_t;

static int ck_net_connection_handler_gate(
		void *opaque, const ck_net_iocp_completion_t *completion)
{
	ck_net_connection_handler_test_context_t *context =
			(ck_net_connection_handler_test_context_t *)opaque;
	ck_net_io_result_t result;
	int retired;
	DWORD wait_result;

	if (!SetEvent(context->entered_event))
	{
		DWORD error = GetLastError();
		return -(int)(error == ERROR_SUCCESS ? ERROR_GEN_FAILURE : error);
	}
	wait_result = WaitForSingleObject(context->release_event, 5000);
	if (wait_result != WAIT_OBJECT_0)
	{
		DWORD error = wait_result == WAIT_FAILED
				? GetLastError() : ERROR_TIMEOUT;
		return -(int)(error == ERROR_SUCCESS ? ERROR_GEN_FAILURE : error);
	}
	retired = ck_net_connection_retire(completion, &result);
	if (retired != 1)
	{
		return retired < 0 ? retired : -ERROR_INVALID_DATA;
	}
	if (result.kind != CK_NET_OPERATION_RECEIVE
			|| result.error != ERROR_SUCCESS
			|| result.bytes_transferred != 5U
			|| result.buffer == NULL
			|| memcmp(result.buffer, "PINOK", 5U) != 0)
	{
		ck_net_io_result_release(&result);
		return -ERROR_INVALID_DATA;
	}
	ck_net_io_result_release(&result);
	if (!SetEvent(context->result_released_event))
	{
		DWORD error = GetLastError();
		return -(int)(error == ERROR_SUCCESS ? ERROR_GEN_FAILURE : error);
	}
	wait_result = WaitForSingleObject(context->return_event, 5000);
	if (wait_result != WAIT_OBJECT_0)
	{
		DWORD error = wait_result == WAIT_FAILED
				? GetLastError() : ERROR_TIMEOUT;
		return -(int)(error == ERROR_SUCCESS ? ERROR_GEN_FAILURE : error);
	}
	return 0;
}

static unsigned __stdcall ck_net_connection_handler_dispatch_thread(
		void *opaque)
{
	ck_net_connection_handler_test_context_t *context =
			(ck_net_connection_handler_test_context_t *)opaque;
	int handled = 0;
	int result = ck_net_connection_dispatch_completion(
			context->completion, &handled);

	InterlockedExchange(&context->handled, handled);
	InterlockedExchange(&context->dispatch_result, result);
	return 0;
}

int main(void)
{
	ck_net_runtime_t runtime;
	ck_net_listener_t listener;
	ck_net_connection_t connection;
	ck_net_io_result_t io_result;
	TCP_INFO_v0 tcp_info;
	ck_net_accept_operation_t *accept_operation;
	ck_net_iocp_completion_t completion;
	ck_net_operation_kind_t kind;
	ck_net_connection_handler_test_context_t context;
	SOCKADDR_IN listen_address;
	SOCKADDR_IN local_address;
	SOCKET client_socket = INVALID_SOCKET;
	SOCKET accepted_socket = INVALID_SOCKET;
	SOCKET unclosed_accept_socket = INVALID_SOCKET;
	HANDLE dispatch_thread = NULL;
	unsigned int thread_id = 0;
	unsigned int send_completion_index;
	int send_retired = 0;
	int retire_result;
	char response_bytes[8];
	char extra_byte;
	DWORD bounded_received = 0U;
	DWORD bounded_receive_length;

	memset(&runtime, 0, sizeof(runtime));
	memset(&listener, 0, sizeof(listener));
	memset(&connection, 0, sizeof(connection));
	memset(&context, 0, sizeof(context));
	assert(ck_net_runtime_init(&runtime) == 0);
	memset(&listen_address, 0, sizeof(listen_address));
	listen_address.sin_family = AF_INET;
	listen_address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
	listen_address.sin_port = 0;
	assert(ck_net_listener_open(&runtime, &listener, &listen_address, 8) == 0);
	assert(ck_net_listener_get_local_address(&listener, &local_address) == 0);
	assert(ck_net_listener_post_accept(&listener, &unclosed_accept_socket) == 0);
	assert(unclosed_accept_socket == INVALID_SOCKET);

	client_socket = WSASocketW(AF_INET, SOCK_STREAM, IPPROTO_TCP,
			NULL, 0, 0);
	assert(client_socket != INVALID_SOCKET);
	assert(connect(client_socket, (const SOCKADDR *)&local_address,
			(int)sizeof(local_address)) == 0);
	assert(ck_net_iocp_wait(&runtime, 5000, &completion) == 1);
	assert(ck_net_iocp_completion_kind(&completion, &kind) == 0);
	assert(kind == CK_NET_OPERATION_ACCEPT);
	assert(completion.error == ERROR_SUCCESS);
	accept_operation = (ck_net_accept_operation_t *)completion.overlapped;
	assert(accept_operation->listener == &listener);
	assert(ck_net_accept_retire(accept_operation, completion.error,
			&accepted_socket) == 0);
	assert(accepted_socket != INVALID_SOCKET);
	assert(ck_net_connection_init(&runtime, &connection, accepted_socket) == 0);
	accepted_socket = INVALID_SOCKET;

	/* Query a live accepted socket without creating an IOCP operation. */
	assert(ck_net_connection_query_tcp_info(&connection, &tcp_info) == 0);
	assert(tcp_info.State == TCPSTATE_ESTABLISHED);
	assert(tcp_info.Mss > 0U);

	context.entered_event = CreateEventW(NULL, TRUE, FALSE, NULL);
	context.release_event = CreateEventW(NULL, TRUE, FALSE, NULL);
	context.result_released_event = CreateEventW(NULL, TRUE, FALSE, NULL);
	context.return_event = CreateEventW(NULL, TRUE, FALSE, NULL);
	assert(context.entered_event != NULL && context.release_event != NULL
			&& context.result_released_event != NULL
			&& context.return_event != NULL);
	assert(ck_net_connection_set_completion_handler(&connection,
			ck_net_connection_handler_gate, &context) == 0);
	assert(ck_net_connection_set_completion_handler(&connection,
			ck_net_connection_handler_gate, &context) == -ERROR_ALREADY_EXISTS);
	assert(ck_net_connection_clear_completion_handler(&connection,
			ck_net_connection_handler_gate, &context) == -ERROR_BUSY);

	assert(ck_net_connection_post_receive_limited(&connection, 0U)
			== -ERROR_INVALID_PARAMETER);
	assert(ck_net_connection_post_receive_limited(&connection,
			CK_NET_RECEIVE_BUFFER_SIZE + 1U) == -ERROR_INVALID_PARAMETER);
	assert(connection.receive_active == 0);
	assert(InterlockedCompareExchange(
			&connection.outstanding_operations, 0, 0) == 0);

	/* A half-close must wait for the entire partial-send chain to retire. */
	assert(ck_net_connection_test_set_max_send_chunk_size(&connection, 2U)
			== 0);
	assert(ck_net_connection_post_send(&connection, NULL, "RESPONSE", 8U)
			>= 0);
	assert(ck_net_connection_shutdown_send(&connection) == -ERROR_BUSY);
	for (send_completion_index = 0U; send_completion_index < 8U;
			send_completion_index++)
	{
		assert(ck_net_iocp_wait(&runtime, 5000, &completion) == 1);
		assert(ck_net_iocp_completion_kind(&completion, &kind) == 0);
		assert(kind == CK_NET_OPERATION_SEND);
		retire_result = ck_net_connection_retire(&completion, &io_result);
		assert(retire_result == 0 || retire_result == 1);
		if (retire_result == 1)
		{
			send_retired = 1;
			break;
		}
		assert(ck_net_connection_shutdown_send(&connection) == -ERROR_BUSY);
	}
	assert(send_retired);
	assert(io_result.kind == CK_NET_OPERATION_SEND
			&& io_result.error == ERROR_SUCCESS
			&& io_result.bytes_transferred == 8U
			&& io_result.partial_completions > 0U);
	ck_net_io_result_release(&io_result);
	assert(ck_net_connection_shutdown_send(&connection) == 0);
	assert(ck_net_connection_shutdown_send(&connection) == -ERROR_INVALID_STATE);
	assert(ck_net_connection_post_send(&connection, NULL, "X", 1U)
			== -WSAESHUTDOWN);

	/* SD_SEND leaves the existing RECEIVE direction available. */
	assert(ck_net_connection_post_receive_limited(&connection, 3U) >= 0);
	{
		size_t response_length = 0U;
		while (response_length < sizeof(response_bytes))
		{
			int received = recv(client_socket,
					response_bytes + response_length,
					(int)(sizeof(response_bytes) - response_length), 0);
			assert(received > 0);
			response_length += (size_t)received;
		}
	}
	assert(memcmp(response_bytes, "RESPONSE", sizeof(response_bytes)) == 0);
	assert(recv(client_socket, &extra_byte, 1, 0) == 0);
	assert(send(client_socket, "LATE", 4, 0) == 4);
	while (bounded_received < 3U)
	{
		bounded_receive_length = 3U - bounded_received;
		assert(ck_net_connection_post_receive_limited(&connection,
				bounded_receive_length) >= 0);
		assert(ck_net_iocp_wait(&runtime, 5000, &completion) == 1);
		assert(ck_net_iocp_completion_kind(&completion, &kind) == 0);
		assert(kind == CK_NET_OPERATION_RECEIVE);
		assert(ck_net_connection_retire(&completion, &io_result) == 1);
		assert(io_result.kind == CK_NET_OPERATION_RECEIVE
				&& io_result.error == ERROR_SUCCESS
				&& io_result.bytes_transferred > 0U
				&& io_result.bytes_transferred <= bounded_receive_length
				&& io_result.buffer_capacity == bounded_receive_length
				&& memcmp(io_result.buffer, "LATE" + bounded_received,
						io_result.bytes_transferred) == 0);
		bounded_received += io_result.bytes_transferred;
		ck_net_io_result_release(&io_result);
	}

	assert(ck_net_connection_post_receive_limited(&connection, 1U) >= 0);
	assert(ck_net_iocp_wait(&runtime, 5000, &completion) == 1);
	assert(ck_net_iocp_completion_kind(&completion, &kind) == 0);
	assert(kind == CK_NET_OPERATION_RECEIVE);
	assert(ck_net_connection_retire(&completion, &io_result) == 1);
	assert(io_result.kind == CK_NET_OPERATION_RECEIVE
			&& io_result.error == ERROR_SUCCESS
			&& io_result.bytes_transferred == 1U
			&& io_result.buffer_capacity == 1U
			&& memcmp(io_result.buffer, "E", 1U) == 0);
	ck_net_io_result_release(&io_result);

	assert(ck_net_connection_post_receive(&connection) >= 0);
	assert(send(client_socket, "PINOK", 5, 0) == 5);
	assert(ck_net_iocp_wait(&runtime, 5000, &completion) == 1);
	assert(ck_net_iocp_completion_kind(&completion, &kind) == 0);
	assert(kind == CK_NET_OPERATION_RECEIVE);
	context.completion = &completion;
	dispatch_thread = (HANDLE)_beginthreadex(NULL, 0,
			ck_net_connection_handler_dispatch_thread,
			&context, 0, &thread_id);
	assert(dispatch_thread != NULL);
	assert(WaitForSingleObject(context.entered_event, 5000) == WAIT_OBJECT_0);
	assert(InterlockedCompareExchange(
			&connection.active_completion_dispatches, 0, 0) == 1);
	assert(ck_net_connection_clear_completion_handler(&connection,
			ck_net_connection_handler_gate, &context) == -ERROR_BUSY);
	assert(ck_net_connection_close(&connection) == 0);
	memset(&tcp_info, 0xA5, sizeof(tcp_info));
	assert(ck_net_connection_query_tcp_info(&connection, &tcp_info)
			== -WSAESHUTDOWN);
	assert(tcp_info.State == TCPSTATE_CLOSED);
	assert(ck_net_connection_destroy(&connection) == -ERROR_BUSY);
	assert(SetEvent(context.release_event));
	assert(WaitForSingleObject(context.result_released_event, 5000)
			== WAIT_OBJECT_0);
	assert(InterlockedCompareExchange(
			&connection.outstanding_operations, 0, 0) == 0);
	assert(InterlockedCompareExchange(&connection.active_results, 0, 0) == 0);
	assert(InterlockedCompareExchange(
			&connection.active_completion_dispatches, 0, 0) == 1);
	assert(ck_net_connection_clear_completion_handler(&connection,
			ck_net_connection_handler_gate, &context) == -ERROR_BUSY);
	assert(ck_net_connection_destroy(&connection) == -ERROR_BUSY);
	assert(SetEvent(context.return_event));
	assert(WaitForSingleObject(dispatch_thread, 5000) == WAIT_OBJECT_0);
	assert(InterlockedCompareExchange(&context.handled, 0, 0) == 1);
	assert(InterlockedCompareExchange(&context.dispatch_result, 0, 0) == 0);
	assert(InterlockedCompareExchange(
			&connection.active_completion_dispatches, 0, 0) == 0);
	assert(ck_net_connection_clear_completion_handler(&connection,
			ck_net_connection_handler_gate, &context) == 0);
	assert(ck_net_connection_destroy(&connection) == 0);
	assert(CloseHandle(dispatch_thread));
	dispatch_thread = NULL;
	assert(closesocket(client_socket) == 0);
	client_socket = INVALID_SOCKET;
	assert(ck_net_listener_close(&listener) == 0);
	assert(ck_net_runtime_begin_shutdown(&runtime) == 0);
	assert(ck_net_listener_destroy(&listener) == 0);
	assert(CloseHandle(context.entered_event));
	assert(CloseHandle(context.release_event));
	assert(CloseHandle(context.result_released_event));
	assert(CloseHandle(context.return_event));
	assert(ck_net_runtime_destroy(&runtime) == 0);

	printf("CKARTA_IOCP_CONNECTION_RECEIVE_LENGTH_LIMIT_OK\n");
	printf("CKARTA_IOCP_CONNECTION_TCP_INFO_OK\n");
	printf("CKARTA_IOCP_CONNECTION_COMPLETION_HANDLER_PIN_OK\n");
	return 0;
}
