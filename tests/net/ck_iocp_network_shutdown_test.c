#include "../../c/net/ck_iocp_network_shutdown.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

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

static void ck_net_network_shutdown_global_drain(void)
{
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
	SOCKADDR_IN address_one;
	SOCKADDR_IN address_two;
	SOCKET client_one = INVALID_SOCKET;
	SOCKET client_two = INVALID_SOCKET;
	DWORD attempt;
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
	memset(&address_one, 0, sizeof(address_one));
	memset(&address_two, 0, sizeof(address_two));

	assert(ck_net_runtime_init(&runtime) == 0);
	assert(ck_net_connection_registry_init(&registry, &runtime, 4) == 0);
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

	client_one = ck_net_network_shutdown_connect(&address_one);
	client_two = ck_net_network_shutdown_connect(&address_two);
	for (attempt = 0; attempt < 5000U; attempt++)
	{
		if (ck_net_network_shutdown_queue_count(&consumer) == 2U)
		{
			break;
		}
		(void)ck_net_iocp_connection_consumer_wait_queued(&consumer, 1);
		Sleep(1);
	}
	assert(ck_net_network_shutdown_queue_count(&consumer) == 2U);

	/*
	 * Client sockets are not runtime-owned, but must close before the network
	 * runtime's final WSACleanup. The server-side connections remain queued
	 * with pinned registry leases for the coordinator to drain.
	 */
	assert(closesocket(client_one) == 0);
	assert(closesocket(client_two) == 0);
	client_one = INVALID_SOCKET;
	client_two = INVALID_SOCKET;

	assert(ck_net_iocp_network_shutdown_init(&shutdown, &runtime, &workers,
			&router, &consumer, &registry) == 0);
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
	assert(ck_net_iocp_network_shutdown_error(&shutdown) == ERROR_SUCCESS);
	assert(ck_net_iocp_network_shutdown_destroy(&shutdown) == 0);
	assert(!runtime.initialized);
	assert(!workers.initialized);
	assert(!router.initialized);
	assert(!consumer.initialized);
	assert(!registry.initialized);
	assert(!dispatch_one.initialized && !dispatch_two.initialized);
	assert(!listener_one.initialized && !listener_two.initialized);
	puts("CKARTA_IOCP_NETWORK_SHUTDOWN_GLOBAL_DRAIN_OK");
}

int main(void)
{
	ck_net_network_shutdown_global_drain();
	return 0;
}
