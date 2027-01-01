#include "../../c/net/ck_iocp_completion_router.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

typedef struct ck_net_completion_router_test_context
{
	HANDLE send_event;
	volatile LONG send_completions;
} ck_net_completion_router_test_context_t;

static void ck_net_completion_router_send_all(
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

static void ck_net_completion_router_receive_exact(
		SOCKET socket_value, const char *expected, size_t length)
{
	char buffer[16];
	size_t offset = 0;

	assert(length <= sizeof(buffer));
	while (offset < length)
	{
		int received = recv(socket_value, buffer + offset,
				(int)(length - offset), 0);
		assert(received > 0);
		offset += (size_t)received;
	}
	assert(memcmp(buffer, expected, length) == 0);
}

static SOCKET ck_net_completion_router_connect(
		const SOCKADDR_STORAGE *address, int address_length)
{
	SOCKET socket_value;
	DWORD timeout_ms = 5000;
	int expected_length;

	assert(address != NULL);
	if (address->ss_family == AF_INET)
	{
		expected_length = (int)sizeof(SOCKADDR_IN);
	}
	else
	{
		assert(address->ss_family == AF_INET6);
		expected_length = (int)sizeof(SOCKADDR_IN6);
	}
	assert(address_length == expected_length);

	socket_value = WSASocketW(address->ss_family, SOCK_STREAM, IPPROTO_TCP,
			NULL, 0, 0);
	assert(socket_value != INVALID_SOCKET);
	assert(setsockopt(socket_value, SOL_SOCKET, SO_RCVTIMEO,
			(const char *)&timeout_ms, (int)sizeof(timeout_ms)) == 0);
	assert(setsockopt(socket_value, SOL_SOCKET, SO_SNDTIMEO,
			(const char *)&timeout_ms, (int)sizeof(timeout_ms)) == 0);
	assert(connect(socket_value, (const SOCKADDR *)address,
			address_length) == 0);
	return socket_value;
}

static int ck_net_completion_router_send_fallback(
		void *opaque, const ck_net_iocp_completion_t *completion)
{
	ck_net_completion_router_test_context_t *test_context =
			(ck_net_completion_router_test_context_t *)opaque;
	ck_net_io_result_t result;
	int retired;

	retired = ck_net_connection_retire(completion, &result);
	if (retired < 0)
	{
		return retired;
	}
	if (retired == 0)
	{
		return 0;
	}
	if (result.kind != CK_NET_OPERATION_SEND
			|| result.error != ERROR_SUCCESS)
	{
		DWORD error = result.error == ERROR_SUCCESS
				? ERROR_INVALID_DATA : result.error;
		ck_net_io_result_release(&result);
		return -(int)error;
	}
	ck_net_io_result_release(&result);
	if (InterlockedIncrement(&test_context->send_completions) == 2)
	{
		if (!SetEvent(test_context->send_event))
		{
			DWORD error = GetLastError();
			return -(int)(error == ERROR_SUCCESS
					? ERROR_GEN_FAILURE : error);
		}
	}
	return 0;
}

static ck_net_http_input_event_t
ck_net_completion_router_next_ready(
		ck_net_iocp_connection_consumer_t *consumer,
		const ck_net_connection_handle_t *handle,
		const ck_http_request_t **request,
		DWORD *transport_error)
{
	ck_net_http_input_event_t event = CK_NET_HTTP_INPUT_INVALID;
	const unsigned char *body_data = NULL;
	size_t body_length = 0;
	DWORD attempt;

	for (attempt = 0; attempt < 4U; attempt++)
	{
		assert(ck_net_iocp_connection_consumer_next_input(consumer, handle,
				&event, request, &body_data, &body_length,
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

static void ck_net_completion_router_close_connection(
		ck_net_iocp_connection_consumer_t *consumer,
		const ck_net_connection_handle_t *handle)
{
	DWORD attempt;
	int result = ck_net_iocp_connection_consumer_close(consumer, handle);

	for (attempt = 0; result == -ERROR_BUSY && attempt < 8U; attempt++)
	{
		assert(ck_net_iocp_connection_consumer_wait_input(consumer, handle,
				5000) == 1);
		result = ck_net_iocp_connection_consumer_close(consumer, handle);
	}
	assert(result == 0);
}

static void ck_net_completion_router_open_listener(
		ck_net_runtime_t *runtime,
		ck_net_listener_t *listener,
		int address_family,
		SOCKADDR_STORAGE *local_address,
		int *local_address_length)
{
	if (address_family == AF_INET)
	{
		SOCKADDR_IN bind_address;

		memset(&bind_address, 0, sizeof(bind_address));
		bind_address.sin_family = AF_INET;
		bind_address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
		bind_address.sin_port = 0;
		assert(ck_net_listener_open_sockaddr(runtime, listener,
				(const SOCKADDR *)&bind_address,
				(int)sizeof(bind_address), 8) == 0);
	}
	else
	{
		SOCKADDR_IN6 bind_address;
		DWORD ipv6_only = 0;
		int option_length = (int)sizeof(ipv6_only);

		assert(address_family == AF_INET6);
		memset(&bind_address, 0, sizeof(bind_address));
		bind_address.sin6_family = AF_INET6;
		assert(InetPtonA(AF_INET6, "::1", &bind_address.sin6_addr) == 1);
		bind_address.sin6_port = 0;
		assert(ck_net_listener_open_sockaddr(runtime, listener,
				(const SOCKADDR *)&bind_address,
				(int)sizeof(bind_address), 8) == 0);
		assert(getsockopt(listener->socket, IPPROTO_IPV6, IPV6_V6ONLY,
				(char *)&ipv6_only, &option_length) == 0);
		assert(option_length == (int)sizeof(ipv6_only));
		assert(ipv6_only == 1);
	}

	*local_address_length = (int)sizeof(*local_address);
	assert(ck_net_listener_get_local_sockaddr(listener, local_address,
			local_address_length) == 0);
	assert(local_address->ss_family == address_family);
	assert(*local_address_length == (address_family == AF_INET
			? (int)sizeof(SOCKADDR_IN) : (int)sizeof(SOCKADDR_IN6)));
}

static void ck_net_completion_router_mixed_family(void)
{
	static const char request_one[] =
			"GET /listener-one HTTP/1.1\r\nHost: localhost\r\n\r\n";
	static const char request_two[] =
			"GET /listener-two HTTP/1.1\r\nHost: localhost\r\n\r\n";
	ck_net_runtime_t runtime;
	ck_net_connection_registry_t registry;
	ck_net_iocp_connection_consumer_t consumer;
	ck_net_listener_t listener_one;
	ck_net_listener_t listener_two;
	ck_net_iocp_accept_dispatch_t dispatch_one;
	ck_net_iocp_accept_dispatch_t dispatch_two;
	ck_net_iocp_completion_router_t router;
	ck_net_iocp_worker_pool_t workers;
	ck_net_completion_router_test_context_t test_context;
	ck_net_connection_handle_t handle_one;
	ck_net_connection_handle_t handle_two;
	SOCKADDR_STORAGE address_one;
	SOCKADDR_STORAGE address_two;
	int address_one_length = 0;
	int address_two_length = 0;
	SOCKET client_one = INVALID_SOCKET;
	SOCKET client_two = INVALID_SOCKET;
	const ck_http_request_t *request = NULL;
	DWORD transport_error = ERROR_SUCCESS;
	int result;

	memset(&runtime, 0, sizeof(runtime));
	memset(&registry, 0, sizeof(registry));
	memset(&consumer, 0, sizeof(consumer));
	memset(&listener_one, 0, sizeof(listener_one));
	memset(&listener_two, 0, sizeof(listener_two));
	memset(&dispatch_one, 0, sizeof(dispatch_one));
	memset(&dispatch_two, 0, sizeof(dispatch_two));
	memset(&router, 0, sizeof(router));
	memset(&workers, 0, sizeof(workers));
	memset(&test_context, 0, sizeof(test_context));
	memset(&handle_one, 0, sizeof(handle_one));
	memset(&handle_two, 0, sizeof(handle_two));
	memset(&address_one, 0, sizeof(address_one));
	memset(&address_two, 0, sizeof(address_two));

	test_context.send_event = CreateEventW(NULL, TRUE, FALSE, NULL);
	assert(test_context.send_event != NULL);
	assert(ck_net_runtime_init(&runtime) == 0);
	assert(ck_net_connection_registry_init(&registry, &runtime, 4) == 0);
	assert(ck_net_iocp_connection_consumer_init(&consumer, &registry,
			ck_net_completion_router_send_fallback, &test_context) == 0);
	ck_net_completion_router_open_listener(&runtime, &listener_one,
			AF_INET, &address_one, &address_one_length);
	ck_net_completion_router_open_listener(&runtime, &listener_two,
			AF_INET6, &address_two, &address_two_length);

	assert(ck_net_iocp_accept_dispatch_init(&dispatch_one, &listener_one,
			&registry, ck_net_iocp_connection_consumer_publish,
			&consumer, NULL, NULL) == 0);
	assert(ck_net_iocp_accept_dispatch_init(&dispatch_two, &listener_two,
			&registry, ck_net_iocp_connection_consumer_publish,
			&consumer, NULL, NULL) == 0);
	assert(ck_net_iocp_accept_dispatch_set_listener_index(
			&dispatch_one, 0U) == 0);
	assert(ck_net_iocp_accept_dispatch_set_listener_index(
			&dispatch_two, 1U) == 0);
	assert(ck_net_iocp_completion_router_init(&router, &consumer, 2) == 0);
	assert(ck_net_iocp_completion_router_register_accept_dispatch(
			&router, &dispatch_one) == 0);
	assert(ck_net_iocp_completion_router_register_accept_dispatch(
			&router, &dispatch_one) == -ERROR_ALREADY_EXISTS);
	assert(ck_net_iocp_completion_router_destroy(&router) == 0);

	assert(ck_net_iocp_completion_router_init(&router, &consumer, 2) == 0);
	assert(ck_net_iocp_completion_router_register_accept_dispatch(
			&router, &dispatch_one) == 0);
	assert(ck_net_iocp_completion_router_register_accept_dispatch(
			&router, &dispatch_two) == 0);
	assert(ck_net_iocp_completion_router_register_accept_dispatch(
			&router, &dispatch_one) == -ERROR_ALREADY_EXISTS);
	assert(ck_net_iocp_completion_router_seal(&router) == 0);
	assert(ck_net_iocp_completion_router_register_accept_dispatch(
			&router, &dispatch_one) == -ERROR_BUSY);

	assert(ck_net_iocp_worker_pool_start(&workers, &runtime, 2,
			ck_net_iocp_completion_router_completion, &router) == 0);
	assert(ck_net_iocp_accept_dispatch_start(&dispatch_one) == 0);
	assert(ck_net_iocp_accept_dispatch_start(&dispatch_two) == 0);
	assert(ck_net_iocp_accept_dispatch_set_listener_index(
			&dispatch_one, 2U) == -ERROR_BUSY);

	client_one = ck_net_completion_router_connect(&address_one,
			address_one_length);
	assert(ck_net_iocp_connection_consumer_wait_queued(&consumer, 5000) == 1);
	assert(ck_net_iocp_connection_consumer_accept_next(
			&consumer, &handle_one) == 1);

	client_two = ck_net_completion_router_connect(&address_two,
			address_two_length);
	assert(ck_net_iocp_connection_consumer_wait_queued(&consumer, 5000) == 1);
	assert(ck_net_iocp_connection_consumer_accept_next(
			&consumer, &handle_two) == 1);
	assert(handle_one.generation != 0 && handle_two.generation != 0);
	assert(handle_one.slot_index != handle_two.slot_index);
	assert(consumer.entries[handle_one.slot_index].lease.connection
			->listener_index == 0U);
	assert(consumer.entries[handle_two.slot_index].lease.connection
			->listener_index == 1U);

	ck_net_completion_router_send_all(client_one, request_one,
			sizeof(request_one) - 1U);
	ck_net_completion_router_send_all(client_two, request_two,
			sizeof(request_two) - 1U);
	assert(ck_net_completion_router_next_ready(&consumer, &handle_one,
			&request, &transport_error) == CK_NET_HTTP_INPUT_REQUEST_COMPLETE);
	assert(request != NULL);
	assert(request->target.length == sizeof("/listener-one") - 1U);
	assert(memcmp(request->target.data, "/listener-one",
			sizeof("/listener-one") - 1U) == 0);
	request = NULL;
	assert(ck_net_completion_router_next_ready(&consumer, &handle_two,
			&request, &transport_error) == CK_NET_HTTP_INPUT_REQUEST_COMPLETE);
	assert(request != NULL);
	assert(request->target.length == sizeof("/listener-two") - 1U);
	assert(memcmp(request->target.data, "/listener-two",
			sizeof("/listener-two") - 1U) == 0);

	result = ck_net_connection_post_send(
			consumer.entries[handle_one.slot_index].lease.connection,
			NULL, "ONE", 3U);
	assert(result >= 0);
	result = ck_net_connection_post_send(
			consumer.entries[handle_two.slot_index].lease.connection,
			NULL, "TWO", 3U);
	assert(result >= 0);
	ck_net_completion_router_receive_exact(client_one, "ONE", 3U);
	ck_net_completion_router_receive_exact(client_two, "TWO", 3U);
	assert(WaitForSingleObject(test_context.send_event, 5000) == WAIT_OBJECT_0);
	assert(InterlockedCompareExchange(
			&test_context.send_completions, 0, 0) == 2);

	assert(ck_net_iocp_connection_consumer_next_request(
			&consumer, &handle_one) == 0);
	assert(ck_net_iocp_connection_consumer_next_request(
			&consumer, &handle_two) == 0);
	{
		ck_net_http_input_event_t event;
		const unsigned char *body_data = NULL;
		size_t body_length = 0;

		assert(ck_net_iocp_connection_consumer_next_input(&consumer,
				&handle_one, &event, &request, &body_data, &body_length,
				&transport_error) == 0);
		assert(event == CK_NET_HTTP_INPUT_NEED_RECEIVE);
		assert(ck_net_iocp_connection_consumer_next_input(&consumer,
				&handle_two, &event, &request, &body_data, &body_length,
				&transport_error) == 0);
		assert(event == CK_NET_HTTP_INPUT_NEED_RECEIVE);
	}
	assert(ck_net_iocp_connection_consumer_close(&consumer,
			&handle_one) == -ERROR_BUSY);
	assert(ck_net_iocp_connection_consumer_close(&consumer,
			&handle_two) == -ERROR_BUSY);

	assert(ck_net_iocp_accept_dispatch_stop(&dispatch_one) == 0);
	assert(ck_net_iocp_accept_dispatch_stop(&dispatch_two) == 0);
	assert(ck_net_runtime_begin_shutdown(&runtime) == 0);
	assert(ck_net_iocp_accept_dispatch_wait_idle(&dispatch_one, 5000) == 0);
	assert(ck_net_iocp_accept_dispatch_wait_idle(&dispatch_two, 5000) == 0);

	ck_net_completion_router_close_connection(&consumer, &handle_one);
	ck_net_completion_router_close_connection(&consumer, &handle_two);
	assert(closesocket(client_one) == 0);
	assert(closesocket(client_two) == 0);
	client_one = INVALID_SOCKET;
	client_two = INVALID_SOCKET;

	assert(ck_net_iocp_worker_pool_stop(&workers) == 0);
	assert(ck_net_iocp_completion_router_error(&router) == ERROR_SUCCESS);
	assert(ck_net_iocp_completion_router_destroy(&router) == 0);
	assert(ck_net_iocp_accept_dispatch_retry_cleanup(&dispatch_one) == 0);
	assert(ck_net_iocp_accept_dispatch_retry_cleanup(&dispatch_two) == 0);
	assert(ck_net_iocp_accept_dispatch_destroy(&dispatch_one) == 0);
	assert(ck_net_iocp_accept_dispatch_destroy(&dispatch_two) == 0);
	assert(ck_net_listener_destroy(&listener_one) == 0);
	assert(ck_net_listener_destroy(&listener_two) == 0);
	assert(ck_net_iocp_connection_consumer_destroy(&consumer) == 0);
	assert(ck_net_connection_registry_destroy(&registry) == 0);
	assert(ck_net_runtime_destroy(&runtime) == 0);
	assert(CloseHandle(test_context.send_event));
	puts("CKARTA_IOCP_COMPLETION_ROUTER_MIXED_IPV4_IPV6_OK");
	puts("CKARTA_IOCP_COMPLETION_ROUTER_MULTI_LISTENER_OK");
	puts("CKARTA_IOCP_COMPLETION_ROUTER_SEND_FALLBACK_OK");
}

int main(void)
{
	ck_net_completion_router_mixed_family();
	return 0;
}
