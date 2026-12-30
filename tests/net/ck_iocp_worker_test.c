#include "../../c/net/ck_iocp_worker.h"
#include "../../c/net/ck_iocp_connection.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

typedef struct ck_net_worker_test_context
{
	ck_net_runtime_t *runtime;
	ck_net_listener_t *listener;
	ck_net_connection_t connections[2];
	HANDLE second_worker_event;
	HANDLE completed_event;
	volatile LONG callbacks_entered;
	volatile LONG callbacks_completed;
	volatile LONG callback_error;
	DWORD worker_ids[2];
} ck_net_worker_test_context_t;

static void ck_net_worker_test_record_error(
		ck_net_worker_test_context_t *context, DWORD error)
{
	(void)InterlockedCompareExchange(&context->callback_error,
			(LONG)(error == ERROR_SUCCESS ? ERROR_GEN_FAILURE : error), 0);
}

static int ck_net_worker_test_dispatch(
		void *opaque, const ck_net_iocp_completion_t *completion)
{
	ck_net_worker_test_context_t *context =
			(ck_net_worker_test_context_t *)opaque;
	ck_net_accept_operation_t *operation;
	SOCKET accepted_socket = INVALID_SOCKET;
	ck_net_operation_kind_t kind;
	LONG slot;
	DWORD wait_result;
	int result;

	if (completion->completion_key != (ULONG_PTR)context->runtime
			|| ck_net_iocp_completion_kind(completion, &kind) != 0
			|| kind != CK_NET_OPERATION_ACCEPT)
	{
		ck_net_worker_test_record_error(context, ERROR_INVALID_DATA);
		return -ERROR_INVALID_DATA;
	}
	operation = (ck_net_accept_operation_t *)completion->overlapped;
	if (operation->listener != context->listener)
	{
		ck_net_worker_test_record_error(context, ERROR_INVALID_DATA);
		return -ERROR_INVALID_DATA;
	}

	slot = InterlockedIncrement(&context->callbacks_entered) - 1;
	if (slot < 2)
	{
		context->worker_ids[slot] = GetCurrentThreadId();
	}
	else
	{
		ck_net_worker_test_record_error(context, ERROR_TOO_MANY_CMDS);
	}
	if (slot == 0)
	{
		wait_result = WaitForSingleObject(context->second_worker_event, 5000);
		if (wait_result != WAIT_OBJECT_0)
		{
			ck_net_worker_test_record_error(context, ERROR_TIMEOUT);
		}
	}
	else if (slot == 1)
	{
		if (!SetEvent(context->second_worker_event))
		{
			ck_net_worker_test_record_error(context, ERROR_GEN_FAILURE);
		}
	}


	result = ck_net_accept_retire(operation, completion->error,
			&accepted_socket);
	if (result != 0)
	{
		ck_net_worker_test_record_error(context, (DWORD)(result < 0
				? -result : ERROR_SUCCESS));
	}
	else if (slot >= 0 && slot < 2 && accepted_socket != INVALID_SOCKET)
	{
		result = ck_net_connection_init(context->runtime,
				&context->connections[slot], accepted_socket);
		if (result == 0)
		{
			accepted_socket = INVALID_SOCKET;
		}
		else
		{
			ck_net_worker_test_record_error(context, (DWORD)(-result));
		}
	}
	if (accepted_socket != INVALID_SOCKET
			&& ck_net_socket_close(context->runtime, &accepted_socket) != 0)
	{
		ck_net_worker_test_record_error(context, WSAGetLastError());
	}

	if (InterlockedIncrement(&context->callbacks_completed) == 2)
	{
		SetEvent(context->completed_event);
	}
	return InterlockedCompareExchange(&context->callback_error, 0, 0) == 0
			? 0 : -ERROR_GEN_FAILURE;
}

static int ck_net_worker_test_unexpected_dispatch(
		void *context, const ck_net_iocp_completion_t *completion)
{
	(void)context;
	(void)completion;
	return -ERROR_INVALID_DATA;
}

static void ck_net_worker_test_lifetime_reservation(void)
{
	ck_net_runtime_t runtime;
	ck_net_iocp_worker_pool_t pool;
	HANDLE worker_start_gate;

	memset(&runtime, 0, sizeof(runtime));
	memset(&pool, 0, sizeof(pool));
	assert(ck_net_runtime_init(&runtime) == 0);
	worker_start_gate = CreateEventW(NULL, TRUE, FALSE, NULL);
	assert(worker_start_gate != NULL);

	/* The worker is held before its first IOCP read; its lifetime is reserved. */
	assert(ck_net_iocp_worker_pool_test_start(&pool, &runtime, 1,
			ck_net_worker_test_unexpected_dispatch, NULL,
			worker_start_gate) == 0);
	assert(InterlockedCompareExchange(&runtime.active_workers, 0, 0) == 1);
	assert(ck_net_runtime_begin_shutdown(&runtime) == 0);
	assert(ck_net_runtime_destroy(&runtime) == -ERROR_BUSY);

	assert(SetEvent(worker_start_gate));
	assert(ck_net_iocp_worker_pool_stop(&pool) == 0);
	assert(InterlockedCompareExchange(&runtime.active_workers, 0, 0) == 0);
	assert(ck_net_runtime_destroy(&runtime) == 0);
	assert(CloseHandle(worker_start_gate));
	puts("CKARTA_IOCP_WORKER_LIFETIME_RESERVATION_OK");
}

int main(void)
{
	ck_net_runtime_t runtime;
	ck_net_listener_t listener;
	ck_net_iocp_worker_pool_t pool;
	ck_net_worker_test_context_t context;
	SOCKADDR_IN bind_address;
	SOCKADDR_IN local_address;
	SOCKET client_sockets[2] = { INVALID_SOCKET, INVALID_SOCKET };
	SOCKET unclosed_accept_socket = INVALID_SOCKET;
	DWORD wait_result;
	unsigned int index;

	memset(&runtime, 0, sizeof(runtime));
	memset(&listener, 0, sizeof(listener));
	memset(&pool, 0, sizeof(pool));
	memset(&context, 0, sizeof(context));
	memset(&bind_address, 0, sizeof(bind_address));

	ck_net_worker_test_lifetime_reservation();
	assert(ck_net_runtime_init(&runtime) == 0);
	bind_address.sin_family = AF_INET;
	bind_address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
	bind_address.sin_port = 0;
	assert(ck_net_listener_open(&runtime, &listener, &bind_address, 8) == 0);
	assert(ck_net_listener_get_local_address(&listener, &local_address) == 0);

	context.runtime = &runtime;
	context.listener = &listener;
	context.second_worker_event = CreateEventW(NULL, TRUE, FALSE, NULL);
	context.completed_event = CreateEventW(NULL, TRUE, FALSE, NULL);
	assert(context.second_worker_event != NULL && context.completed_event != NULL);
	assert(ck_net_iocp_worker_pool_start(&pool, &runtime, 2,
			ck_net_worker_test_dispatch, &context) == 0);
	assert(InterlockedCompareExchange(&runtime.active_workers, 0, 0) == 2);

	for (index = 0; index < 2U; index++)
	{
		assert(ck_net_listener_post_accept(&listener,
				&unclosed_accept_socket) == 0);
		assert(unclosed_accept_socket == INVALID_SOCKET);
		client_sockets[index] = WSASocketW(AF_INET, SOCK_STREAM,
				IPPROTO_TCP, NULL, 0, 0);
		assert(client_sockets[index] != INVALID_SOCKET);
		assert(connect(client_sockets[index],
				(const SOCKADDR *)&local_address, (int)sizeof(local_address)) == 0);
	}

	wait_result = WaitForSingleObject(context.completed_event, 5000);
	assert(wait_result == WAIT_OBJECT_0);
	assert(context.callbacks_entered == 2);
	assert(context.worker_ids[0] != context.worker_ids[1]);
	assert(InterlockedCompareExchange(&context.callback_error, 0, 0) == 0);
	assert(ck_net_iocp_worker_pool_error(&pool) == ERROR_SUCCESS);

	assert(context.connections[0].initialized);
	assert(context.connections[1].initialized);
	assert(context.connections[0].generation > 0);
	assert(context.connections[1].generation > 0);
	assert(context.connections[0].generation != context.connections[1].generation);
	assert(ck_net_runtime_begin_shutdown(&runtime) == 0);
	assert(ck_net_listener_post_accept(&listener, &unclosed_accept_socket)
			== -WSAESHUTDOWN);
	assert(unclosed_accept_socket == INVALID_SOCKET);
	assert(ck_net_connection_post_receive(&context.connections[0])
			== -WSAESHUTDOWN);
	assert(ck_net_connection_post_send(&context.connections[1], NULL, "x", 1U)
			== -WSAESHUTDOWN);
	for (index = 0; index < 2U; index++)
	{
		assert(ck_net_connection_close(&context.connections[index]) == 0);
		assert(ck_net_connection_destroy(&context.connections[index]) == 0);
	}
	assert(ck_net_listener_close(&listener) == 0);
	assert(ck_net_listener_destroy(&listener) == 0);
	for (index = 0; index < 2U; index++)
	{
		if (client_sockets[index] != INVALID_SOCKET)
		{
			assert(closesocket(client_sockets[index]) == 0);
			client_sockets[index] = INVALID_SOCKET;
		}
	}
	assert(ck_net_iocp_worker_pool_stop(&pool) == 0);
	assert(InterlockedCompareExchange(&runtime.active_workers, 0, 0) == 0);
	assert(ck_net_runtime_destroy(&runtime) == 0);
	CloseHandle(context.completed_event);
	CloseHandle(context.second_worker_event);
	return 0;
}
