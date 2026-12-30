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
	ck_net_connection_handle_t handle_one;
	ck_net_connection_handle_t handle_two;
	SOCKADDR_IN address_one;
	SOCKADDR_IN address_two;
	SOCKET client_one = INVALID_SOCKET;
	SOCKET client_two = INVALID_SOCKET;
	SOCKET client_three = INVALID_SOCKET;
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
	memset(&handle_one, 0, sizeof(handle_one));
	memset(&handle_two, 0, sizeof(handle_two));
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

	/* Keep a third accepted connection lease queued but not dequeued. */
	client_three = ck_net_network_shutdown_connect(&address_one);
	for (attempt = 0; attempt < 5000U; attempt++)
	{
		if (ck_net_network_shutdown_queue_count(&consumer) == 1U)
		{
			break;
		}
		(void)ck_net_iocp_connection_consumer_wait_queued(&consumer, 1);
		Sleep(1);
	}
	assert(ck_net_network_shutdown_queue_count(&consumer) == 1U);

	assert(ck_net_iocp_network_shutdown_init(&shutdown, &runtime, &workers,
			&router, &consumer, &registry) == 0);

	/*
	 * Let the coordinator stop acceptors and close runtime admission. It must
	 * reach consumer drain, then remain retryable while the body span and
	 * pending RECEIVE completion still belong to live workers.
	 */
	for (attempt = 0; attempt < 5000U; attempt++)
	{
		result = ck_net_iocp_network_shutdown_run(&shutdown);
		if (result == 0)
		{
			break;
		}
		assert(result == -ERROR_BUSY);
		if (ck_net_network_shutdown_consumer_is_draining(&consumer))
		{
			break;
		}
		Sleep(1);
	}
	assert(result == -ERROR_BUSY);
	assert(ck_net_network_shutdown_consumer_is_draining(&consumer));
	assert(shutdown.acceptors_drained);
	assert(workers.initialized);
	assert(InterlockedCompareExchange(&runtime.active_workers, 0, 0) == 2);
	assert(ck_net_network_shutdown_queue_count(&consumer) == 0);

	/* Existing body borrowers may acknowledge after drain admission closes. */
	assert(ck_net_iocp_connection_consumer_ack_body(
			&consumer, &handle_one) == 0);

	/*
	 * Client SOCKETs are external to the runtime and must close before the
	 * coordinator reaches its final WSACleanup.
	 */
	assert(closesocket(client_one) == 0);
	assert(closesocket(client_two) == 0);
	assert(closesocket(client_three) == 0);
	client_one = INVALID_SOCKET;
	client_two = INVALID_SOCKET;
	client_three = INVALID_SOCKET;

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
	puts("CKARTA_IOCP_NETWORK_SHUTDOWN_ACTIVE_DRAIN_RETRY_OK");
	puts("CKARTA_IOCP_NETWORK_SHUTDOWN_GLOBAL_DRAIN_OK");
}


int main(void)
{
	ck_net_network_shutdown_global_drain();
	return 0;
}
