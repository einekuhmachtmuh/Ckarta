#include "../../c/net/ck_iocp_accept_dispatch.h"

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct ck_net_accept_test_queue
{
	CRITICAL_SECTION lock;
	HANDLE available_event;
	ck_net_connection_handle_t handles[8];
	DWORD head;
	DWORD count;
	int reject;
} ck_net_accept_test_queue_t;

static int ck_net_accept_test_publish(
		void *opaque, const ck_net_connection_handle_t *handle)
{
	ck_net_accept_test_queue_t *queue =
			(ck_net_accept_test_queue_t *)opaque;

	if (queue->reject)
	{
		return -ERROR_NOT_ENOUGH_MEMORY;
	}
	EnterCriticalSection(&queue->lock);
	if (queue->count >= 8U)
	{
		LeaveCriticalSection(&queue->lock);
		return -ERROR_NOT_ENOUGH_MEMORY;
	}
	queue->handles[(queue->head + queue->count) % 8U] = *handle;
	queue->count++;
	(void)SetEvent(queue->available_event);
	LeaveCriticalSection(&queue->lock);
	return 0;
}

static void ck_net_accept_test_queue_init(
		ck_net_accept_test_queue_t *queue, int reject)
{
	memset(queue, 0, sizeof(*queue));
	InitializeCriticalSection(&queue->lock);
	queue->available_event = CreateEventW(NULL, TRUE, FALSE, NULL);
	assert(queue->available_event != NULL);
	queue->reject = reject;
}

static void ck_net_accept_test_queue_destroy(ck_net_accept_test_queue_t *queue)
{
	assert(CloseHandle(queue->available_event));
	DeleteCriticalSection(&queue->lock);
}

static void ck_net_accept_test_take_handle(ck_net_accept_test_queue_t *queue,
		ck_net_connection_handle_t *handle)
{
	DWORD wait_result = WaitForSingleObject(queue->available_event, 5000);

	assert(wait_result == WAIT_OBJECT_0);
	EnterCriticalSection(&queue->lock);
	assert(queue->count != 0);
	*handle = queue->handles[queue->head];
	queue->head = (queue->head + 1U) % 8U;
	queue->count--;
	if (queue->count == 0)
	{
		(void)ResetEvent(queue->available_event);
	}
	LeaveCriticalSection(&queue->lock);
}

static void ck_net_accept_test_close_clients(SOCKET *clients, DWORD count)
{
	DWORD index;

	for (index = 0; index < count; index++)
	{
		if (clients[index] != INVALID_SOCKET)
		{
			assert(closesocket(clients[index]) == 0);
			clients[index] = INVALID_SOCKET;
		}
	}
}

static SOCKET ck_net_accept_test_connect(const SOCKADDR_IN *address)
{
	SOCKET client = WSASocketW(AF_INET, SOCK_STREAM, IPPROTO_TCP, NULL, 0, 0);
	assert(client != INVALID_SOCKET);
	assert(connect(client, (const SOCKADDR *)address,
			(int)sizeof(*address)) == 0);
	return client;
}

static void ck_net_accept_test_retire_connection(
		ck_net_connection_registry_t *registry,
		const ck_net_connection_handle_t *handle)
{
	ck_net_connection_lease_t lease;
	ck_net_connection_t *connection = NULL;

	memset(&lease, 0, sizeof(lease));
	assert(ck_net_connection_registry_acquire(registry, handle, &lease) == 0);
	assert(lease.active);
	assert(lease.connection != NULL && lease.connection->initialized);
	assert(ck_net_connection_registry_release(&lease) == 0);
	assert(ck_net_connection_registry_retire(registry, handle, &connection) == 0);
	assert(connection != NULL);
	assert(ck_net_connection_close(connection) == 0);
	assert(ck_net_connection_destroy(connection) == 0);
	free(connection);
}

static void ck_net_accept_test_success(void)
{
	ck_net_runtime_t runtime;
	ck_net_listener_t listener;
	ck_net_connection_registry_t registry;
	ck_net_iocp_worker_pool_t workers;
	ck_net_iocp_accept_dispatch_t dispatch;
	ck_net_accept_test_queue_t queue;
	ck_net_connection_handle_t handles[2];
	SOCKADDR_IN bind_address;
	SOCKADDR_IN local_address;
	SOCKET clients[2] = { INVALID_SOCKET, INVALID_SOCKET };
	unsigned int index;

	memset(&runtime, 0, sizeof(runtime));
	memset(&listener, 0, sizeof(listener));
	memset(&registry, 0, sizeof(registry));
	memset(&workers, 0, sizeof(workers));
	memset(&dispatch, 0, sizeof(dispatch));
	memset(&bind_address, 0, sizeof(bind_address));
	memset(handles, 0, sizeof(handles));

	assert(ck_net_runtime_init(&runtime) == 0);
	assert(ck_net_connection_registry_init(&registry, &runtime, 4) == 0);
	bind_address.sin_family = AF_INET;
	bind_address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
	bind_address.sin_port = 0;
	assert(ck_net_listener_open(&runtime, &listener, &bind_address, 8) == 0);
	assert(ck_net_listener_get_local_address(&listener, &local_address) == 0);
	ck_net_accept_test_queue_init(&queue, 0);
	assert(ck_net_iocp_accept_dispatch_init(&dispatch, &listener, &registry,
			ck_net_accept_test_publish, &queue, NULL, NULL) == 0);
	assert(ck_net_iocp_worker_pool_start(&workers, &runtime, 2,
			ck_net_iocp_accept_dispatch_completion, &dispatch) == 0);
	assert(ck_net_iocp_accept_dispatch_start(&dispatch) == 0);

	for (index = 0; index < 2U; index++)
	{
		clients[index] = ck_net_accept_test_connect(&local_address);
		ck_net_accept_test_take_handle(&queue, &handles[index]);
		assert(handles[index].generation != 0);
	}

	for (index = 0; index < 2U; index++)
	{
		ck_net_connection_lease_t lease;
		memset(&lease, 0, sizeof(lease));
		assert(ck_net_connection_registry_acquire(&registry,
				&handles[index], &lease) == 0);
		assert(lease.connection->runtime == &runtime);
		assert(lease.connection->generation > 0);
		assert(ck_net_connection_registry_release(&lease) == 0);
	}
	assert(ck_net_runtime_begin_shutdown(&runtime) == 0);
	assert(ck_net_iocp_accept_dispatch_stop(&dispatch) == 0);
	assert(ck_net_iocp_accept_dispatch_wait_idle(&dispatch, 5000) == 0);
	assert(ck_net_listener_destroy(&listener) == 0);
	for (index = 0; index < 2U; index++)
	{
		ck_net_accept_test_retire_connection(&registry, &handles[index]);
	}
	ck_net_accept_test_close_clients(clients, 2);
	assert(ck_net_iocp_worker_pool_stop(&workers) == 0);
	assert(ck_net_iocp_accept_dispatch_retry_cleanup(&dispatch) == 0);
	assert(ck_net_iocp_accept_dispatch_destroy(&dispatch) == 0);
	assert(ck_net_connection_registry_destroy(&registry) == 0);
	assert(ck_net_runtime_destroy(&runtime) == 0);
	ck_net_accept_test_queue_destroy(&queue);
	puts("CKARTA_IOCP_ACCEPT_REGISTRY_DISPATCH_OK");
}

static void ck_net_accept_test_rejection_cleanup(void)
{
	ck_net_runtime_t runtime;
	ck_net_listener_t listener;
	ck_net_connection_registry_t registry;
	ck_net_iocp_worker_pool_t workers;
	ck_net_iocp_accept_dispatch_t dispatch;
	ck_net_accept_test_queue_t queue;
	SOCKADDR_IN bind_address;
	SOCKADDR_IN local_address;
	SOCKET client = INVALID_SOCKET;
	int stop_result;

	memset(&runtime, 0, sizeof(runtime));
	memset(&listener, 0, sizeof(listener));
	memset(&registry, 0, sizeof(registry));
	memset(&workers, 0, sizeof(workers));
	memset(&dispatch, 0, sizeof(dispatch));
	memset(&bind_address, 0, sizeof(bind_address));

	assert(ck_net_runtime_init(&runtime) == 0);
	assert(ck_net_connection_registry_init(&registry, &runtime, 2) == 0);
	bind_address.sin_family = AF_INET;
	bind_address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
	bind_address.sin_port = 0;
	assert(ck_net_listener_open(&runtime, &listener, &bind_address, 8) == 0);
	assert(ck_net_listener_get_local_address(&listener, &local_address) == 0);
	ck_net_accept_test_queue_init(&queue, 1);
	assert(ck_net_iocp_accept_dispatch_init(&dispatch, &listener, &registry,
			ck_net_accept_test_publish, &queue, NULL, NULL) == 0);
	assert(ck_net_iocp_worker_pool_start(&workers, &runtime, 1,
			ck_net_iocp_accept_dispatch_completion, &dispatch) == 0);
	assert(ck_net_iocp_accept_dispatch_start(&dispatch) == 0);
	client = ck_net_accept_test_connect(&local_address);
	assert(ck_net_iocp_accept_dispatch_wait_idle(&dispatch, 5000) == 0);
	assert(ck_net_iocp_accept_dispatch_error(&dispatch)
			== ERROR_NOT_ENOUGH_MEMORY);
	assert(ck_net_iocp_accept_dispatch_retry_cleanup(&dispatch) == 0);
	EnterCriticalSection(&queue.lock);
	assert(queue.count == 0);
	LeaveCriticalSection(&queue.lock);

	assert(ck_net_runtime_begin_shutdown(&runtime) == 0);
	assert(ck_net_iocp_accept_dispatch_stop(&dispatch) == 0);
	assert(ck_net_iocp_accept_dispatch_wait_idle(&dispatch, 5000) == 0);
	assert(ck_net_listener_destroy(&listener) == 0);
	stop_result = ck_net_iocp_worker_pool_stop(&workers);
	assert(stop_result == -ERROR_NOT_ENOUGH_MEMORY);
	assert(ck_net_iocp_accept_dispatch_retry_cleanup(&dispatch) == 0);
	assert(ck_net_iocp_accept_dispatch_destroy(&dispatch) == 0);
	assert(ck_net_connection_registry_destroy(&registry) == 0);
	if (client != INVALID_SOCKET)
	{
		assert(closesocket(client) == 0);
	}
	assert(ck_net_runtime_destroy(&runtime) == 0);
	ck_net_accept_test_queue_destroy(&queue);
	puts("CKARTA_IOCP_ACCEPT_DISPATCH_REJECTION_CLEANUP_OK");
}

int main(void)
{
	ck_net_accept_test_success();
	ck_net_accept_test_rejection_cleanup();
	return 0;
}
