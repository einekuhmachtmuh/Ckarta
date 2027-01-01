#include "../../c/net/ck_iocp_connection_consumer.h"
#include "../../c/net/ck_iocp_accept_dispatch.h"

#include <assert.h>
#include <process.h>
#include <stdio.h>
#include <string.h>

typedef struct ck_net_consumer_shutdown_state
{
	ck_net_runtime_t *runtime;
	HANDLE done_event;
	int result;
} ck_net_consumer_shutdown_state_t;

typedef struct ck_net_consumer_wait_state
{
	ck_net_iocp_connection_consumer_t *consumer;
	ck_net_connection_handle_t handle;
	HANDLE entered_event;
	HANDLE done_event;
	int wait_result;
} ck_net_consumer_wait_state_t;

static unsigned __stdcall ck_net_consumer_wait_main(void *opaque)
{
	ck_net_consumer_wait_state_t *state =
			(ck_net_consumer_wait_state_t *)opaque;

	(void)SetEvent(state->entered_event);
	state->wait_result = ck_net_iocp_connection_consumer_wait_input(
			state->consumer, &state->handle, INFINITE);
	(void)SetEvent(state->done_event);
	return 0;
}

static void ck_net_consumer_wait_for_entry_waiter(
		ck_net_iocp_connection_consumer_t *consumer,
		const ck_net_connection_handle_t *handle)
{
	DWORD elapsed;

	for (elapsed = 0; elapsed < 5000U; elapsed++)
	{
		LONG waiters = 0;

		EnterCriticalSection(&consumer->lock);
		if (handle->slot_index < consumer->capacity
				&& consumer->entries[handle->slot_index].active
				&& consumer->entries[handle->slot_index].handle.generation
						== handle->generation)
		{
			waiters = consumer->entries[handle->slot_index].waiters;
		}
		LeaveCriticalSection(&consumer->lock);
		if (waiters == 1)
		{
			return;
		}
		Sleep(1);
	}
	assert(0);
}

typedef struct ck_net_consumer_publish_gate
{
	ck_net_iocp_connection_consumer_t *consumer;
	HANDLE entered_event;
	HANDLE release_event;
} ck_net_consumer_publish_gate_t;

static unsigned __stdcall ck_net_consumer_shutdown_main(void *opaque)
{
	ck_net_consumer_shutdown_state_t *state =
			(ck_net_consumer_shutdown_state_t *)opaque;

	state->result = ck_net_runtime_begin_shutdown(state->runtime);
	(void)SetEvent(state->done_event);
	return 0;
}

static int ck_net_consumer_publish_after_gate(
		void *opaque, const ck_net_connection_handle_t *handle)
{
	ck_net_consumer_publish_gate_t *gate =
			(ck_net_consumer_publish_gate_t *)opaque;

	assert(SetEvent(gate->entered_event));
	assert(WaitForSingleObject(gate->release_event, 5000) == WAIT_OBJECT_0);
	return ck_net_iocp_connection_consumer_publish(gate->consumer, handle);
}

static void ck_net_consumer_send_all(SOCKET socket_value,
		const char *data, size_t length)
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

static SOCKET ck_net_consumer_connect(const SOCKADDR_IN *address)
{
	SOCKET socket_value = WSASocketW(AF_INET, SOCK_STREAM, IPPROTO_TCP,
			NULL, 0, 0);

	assert(socket_value != INVALID_SOCKET);
	assert(connect(socket_value, (const SOCKADDR *)address,
			(int)sizeof(*address)) == 0);
	return socket_value;
}

static void ck_net_consumer_start_runtime(
		ck_net_runtime_t *runtime,
		ck_net_connection_registry_t *registry,
		ck_net_listener_t *listener,
		ck_net_iocp_connection_consumer_t *consumer,
		SOCKADDR_IN *local_address)
{
	SOCKADDR_IN bind_address;

	memset(&bind_address, 0, sizeof(bind_address));
	assert(ck_net_runtime_init(runtime) == 0);
	assert(ck_net_connection_registry_init(registry, runtime, 4) == 0);
	assert(ck_net_iocp_connection_consumer_init(consumer, registry,
			NULL, NULL) == 0);
	bind_address.sin_family = AF_INET;
	bind_address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
	bind_address.sin_port = 0;
	assert(ck_net_listener_open(runtime, listener, &bind_address, 8) == 0);
	assert(ck_net_listener_get_local_address(listener, local_address) == 0);
}

static void ck_net_consumer_drain_until_idle(
		ck_net_iocp_connection_consumer_t *consumer)
{
	DWORD attempt;
	int result = -ERROR_BUSY;

	for (attempt = 0; attempt < 5000U; attempt++)
	{
		result = ck_net_iocp_connection_consumer_drain(consumer);
		if (result == 0)
		{
			return;
		}
		assert(result == -ERROR_BUSY);
		Sleep(1);
	}
	assert(result == 0);
}

static void ck_net_consumer_stop_runtime(
		ck_net_runtime_t *runtime,
		ck_net_connection_registry_t *registry,
		ck_net_listener_t *listener,
		ck_net_iocp_connection_consumer_t *consumer,
		ck_net_iocp_worker_pool_t *workers,
		ck_net_iocp_accept_dispatch_t *dispatch,
		int shutdown_started)
{
	if (!shutdown_started)
	{
		assert(ck_net_runtime_begin_shutdown(runtime) == 0);
	}
	assert(ck_net_iocp_accept_dispatch_stop(dispatch) == 0);
	assert(ck_net_iocp_accept_dispatch_wait_idle(dispatch, 5000) == 0);
	ck_net_consumer_drain_until_idle(consumer);
	EnterCriticalSection(&consumer->lock);
	assert(consumer->shutting_down == 1 && consumer->count == 0);
	for (DWORD index = 0; index < consumer->capacity; index++)
	{
		assert(!consumer->entries[index].active);
	}
	LeaveCriticalSection(&consumer->lock);
	assert(ck_net_iocp_worker_pool_stop(workers) == 0);
	assert(ck_net_iocp_accept_dispatch_retry_cleanup(dispatch) == 0);
	assert(ck_net_iocp_accept_dispatch_destroy(dispatch) == 0);
	assert(ck_net_listener_destroy(listener) == 0);
	assert(ck_net_iocp_connection_consumer_destroy(consumer) == 0);
	assert(ck_net_connection_registry_destroy(registry) == 0);
	assert(ck_net_runtime_destroy(runtime) == 0);
}

static ck_net_http_input_event_t ck_net_consumer_next_ready(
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

static void ck_net_consumer_http_ingress_and_cancel(void)
{
	static const char request_bytes[] =
			"POST /consumer HTTP/1.1\r\n"
			"Host: localhost\r\n"
			"Content-Length: 4\r\n"
			"\r\n"
			"DATA";
	ck_net_runtime_t runtime;
	ck_net_connection_registry_t registry;
	ck_net_listener_t listener;
	ck_net_iocp_connection_consumer_t consumer;
	ck_net_iocp_worker_pool_t workers;
	ck_net_iocp_accept_dispatch_t dispatch;
	ck_net_connection_handle_t handle;
	SOCKADDR_IN local_address;
	SOCKET client = INVALID_SOCKET;
	const ck_http_request_t *request = NULL;
	const unsigned char *body_data = NULL;
	size_t body_length = 0;
	DWORD transport_error = ERROR_SUCCESS;
	ck_net_http_input_event_t event;
	ck_net_consumer_wait_state_t waiter;
	HANDLE waiter_thread;
	uintptr_t waiter_thread_value;

	memset(&runtime, 0, sizeof(runtime));
	memset(&registry, 0, sizeof(registry));
	memset(&listener, 0, sizeof(listener));
	memset(&consumer, 0, sizeof(consumer));
	memset(&workers, 0, sizeof(workers));
	memset(&dispatch, 0, sizeof(dispatch));
	memset(&handle, 0, sizeof(handle));
	memset(&local_address, 0, sizeof(local_address));

	ck_net_consumer_start_runtime(&runtime, &registry, &listener,
			&consumer, &local_address);
	assert(ck_net_iocp_accept_dispatch_init(&dispatch, &listener, &registry,
			ck_net_iocp_connection_consumer_publish, &consumer,
			ck_net_iocp_connection_consumer_completion, &consumer) == 0);
	assert(ck_net_iocp_worker_pool_start(&workers, &runtime, 2,
			ck_net_iocp_accept_dispatch_completion, &dispatch) == 0);
	assert(ck_net_iocp_accept_dispatch_start(&dispatch) == 0);

	client = ck_net_consumer_connect(&local_address);
	assert(ck_net_iocp_connection_consumer_wait_queued(&consumer, 5000) == 1);
	assert(ck_net_iocp_connection_consumer_accept_next(&consumer, &handle) == 1);
	assert(handle.generation != 0);
	assert(consumer.entries[handle.slot_index].receive_pending);

	ck_net_consumer_send_all(client, request_bytes,
			sizeof(request_bytes) - 1U);
	event = ck_net_consumer_next_ready(&consumer, &handle, &request,
			&body_data, &body_length, &transport_error);
	assert(event == CK_NET_HTTP_INPUT_BODY);
	assert(request != NULL);
	assert(body_data != NULL && body_length == 4U);
	assert(memcmp(body_data, "DATA", 4U) == 0);
	assert(ck_net_iocp_connection_consumer_ack_body(&consumer, &handle) == 0);

	event = ck_net_consumer_next_ready(&consumer, &handle, &request,
			&body_data, &body_length, &transport_error);
	assert(event == CK_NET_HTTP_INPUT_REQUEST_COMPLETE);
	assert(request != NULL);
	assert(ck_net_iocp_connection_consumer_next_request(&consumer, &handle) == 0);
	event = CK_NET_HTTP_INPUT_INVALID;
	assert(ck_net_iocp_connection_consumer_next_input(&consumer, &handle,
			&event, &request, &body_data, &body_length,
			&transport_error) == 0);
	assert(event == CK_NET_HTTP_INPUT_NEED_RECEIVE);
	assert(consumer.entries[handle.slot_index].receive_pending);

	memset(&waiter, 0, sizeof(waiter));
	waiter.consumer = &consumer;
	waiter.handle = handle;
	waiter.entered_event = CreateEventW(NULL, TRUE, FALSE, NULL);
	waiter.done_event = CreateEventW(NULL, TRUE, FALSE, NULL);
	assert(waiter.entered_event != NULL && waiter.done_event != NULL);
	waiter_thread_value = _beginthreadex(NULL, 0,
			ck_net_consumer_wait_main, &waiter, 0, NULL);
	assert(waiter_thread_value != 0);
	waiter_thread = (HANDLE)waiter_thread_value;
	assert(WaitForSingleObject(waiter.entered_event, 5000) == WAIT_OBJECT_0);
	ck_net_consumer_wait_for_entry_waiter(&consumer, &handle);

	assert(ck_net_runtime_begin_shutdown(&runtime) == 0);
	assert(ck_net_iocp_accept_dispatch_stop(&dispatch) == 0);
	assert(ck_net_iocp_accept_dispatch_wait_idle(&dispatch, 5000) == 0);
	assert(ck_net_iocp_connection_consumer_drain(&consumer) == -ERROR_BUSY);
	assert(WaitForSingleObject(waiter.done_event, 5000) == WAIT_OBJECT_0);
	assert(waiter.wait_result == 1);
	ck_net_consumer_drain_until_idle(&consumer);
	assert(closesocket(client) == 0);
	client = INVALID_SOCKET;

	ck_net_consumer_stop_runtime(&runtime, &registry, &listener, &consumer,
			&workers, &dispatch, 1);
	assert(WaitForSingleObject(waiter_thread, 5000) == WAIT_OBJECT_0);
	assert(CloseHandle(waiter_thread));
	assert(CloseHandle(waiter.entered_event));
	assert(CloseHandle(waiter.done_event));
	puts("CKARTA_IOCP_CONNECTION_CONSUMER_GLOBAL_DRAIN_OK");
	puts("CKARTA_IOCP_CONNECTION_CONSUMER_HTTP_INGRESS_CANCEL_OK");
}

static void ck_net_consumer_admitted_lease_survives_shutdown(void)
{
	ck_net_runtime_t runtime;
	ck_net_connection_registry_t registry;
	ck_net_listener_t listener;
	ck_net_iocp_connection_consumer_t consumer;
	ck_net_iocp_worker_pool_t workers;
	ck_net_iocp_accept_dispatch_t dispatch;
	ck_net_consumer_publish_gate_t gate;
	ck_net_consumer_shutdown_state_t shutdown;
	SOCKADDR_IN local_address;
	SOCKET client = INVALID_SOCKET;
	HANDLE shutdown_thread;
	uintptr_t thread_value;
	DWORD elapsed = 0;

	memset(&runtime, 0, sizeof(runtime));
	memset(&registry, 0, sizeof(registry));
	memset(&listener, 0, sizeof(listener));
	memset(&consumer, 0, sizeof(consumer));
	memset(&workers, 0, sizeof(workers));
	memset(&dispatch, 0, sizeof(dispatch));
	memset(&gate, 0, sizeof(gate));
	memset(&shutdown, 0, sizeof(shutdown));
	memset(&local_address, 0, sizeof(local_address));

	ck_net_consumer_start_runtime(&runtime, &registry, &listener,
			&consumer, &local_address);
	gate.consumer = &consumer;
	gate.entered_event = CreateEventW(NULL, TRUE, FALSE, NULL);
	gate.release_event = CreateEventW(NULL, TRUE, FALSE, NULL);
	assert(gate.entered_event != NULL && gate.release_event != NULL);
	assert(ck_net_iocp_accept_dispatch_init(&dispatch, &listener, &registry,
			ck_net_consumer_publish_after_gate, &gate, NULL, NULL) == 0);
	assert(ck_net_iocp_worker_pool_start(&workers, &runtime, 1,
			ck_net_iocp_accept_dispatch_completion, &dispatch) == 0);
	assert(ck_net_iocp_accept_dispatch_start(&dispatch) == 0);
	client = ck_net_consumer_connect(&local_address);
	assert(WaitForSingleObject(gate.entered_event, 5000) == WAIT_OBJECT_0);

	shutdown.runtime = &runtime;
	shutdown.done_event = CreateEventW(NULL, TRUE, FALSE, NULL);
	assert(shutdown.done_event != NULL);
	thread_value = _beginthreadex(NULL, 0, ck_net_consumer_shutdown_main,
			&shutdown, 0, NULL);
	assert(thread_value != 0);
	shutdown_thread = (HANDLE)thread_value;
	while (InterlockedCompareExchange(&runtime.shutting_down, 0, 0) == 0
			&& elapsed < 5000U)
	{
		Sleep(1);
		elapsed++;
	}
	assert(InterlockedCompareExchange(&runtime.shutting_down, 0, 0) != 0);
	assert(WaitForSingleObject(shutdown.done_event, 0) == WAIT_TIMEOUT);
	assert(SetEvent(gate.release_event));
	assert(WaitForSingleObject(shutdown.done_event, 5000) == WAIT_OBJECT_0);
	assert(shutdown.result == 0);
	assert(WaitForSingleObject(shutdown_thread, 5000) == WAIT_OBJECT_0);
	assert(CloseHandle(shutdown_thread));
	assert(CloseHandle(shutdown.done_event));

	assert(ck_net_iocp_connection_consumer_wait_queued(&consumer, 5000) == 1);
	EnterCriticalSection(&consumer.lock);
	assert(consumer.count == 1);
	LeaveCriticalSection(&consumer.lock);
	assert(closesocket(client) == 0);
	client = INVALID_SOCKET;

	ck_net_consumer_stop_runtime(&runtime, &registry, &listener, &consumer,
			&workers, &dispatch, 1);
	assert(CloseHandle(gate.entered_event));
	assert(CloseHandle(gate.release_event));
	puts("CKARTA_IOCP_CONNECTION_CONSUMER_ADMITTED_LEASE_SHUTDOWN_OK");
}

static void ck_net_consumer_drain_waits_for_body_ack(void)
{
	static const char request_bytes[] =
			"POST /drain-body HTTP/1.1\r\n"
			"Host: localhost\r\n"
			"Content-Length: 4\r\n"
			"\r\n"
			"DATA";
	ck_net_runtime_t runtime;
	ck_net_connection_registry_t registry;
	ck_net_listener_t listener;
	ck_net_iocp_connection_consumer_t consumer;
	ck_net_iocp_worker_pool_t workers;
	ck_net_iocp_accept_dispatch_t dispatch;
	ck_net_connection_handle_t handle;
	SOCKADDR_IN local_address;
	SOCKET client = INVALID_SOCKET;
	const ck_http_request_t *request = NULL;
	const unsigned char *body_data = NULL;
	size_t body_length = 0;
	DWORD transport_error = ERROR_SUCCESS;
	ck_net_http_input_event_t event;

	memset(&runtime, 0, sizeof(runtime));
	memset(&registry, 0, sizeof(registry));
	memset(&listener, 0, sizeof(listener));
	memset(&consumer, 0, sizeof(consumer));
	memset(&workers, 0, sizeof(workers));
	memset(&dispatch, 0, sizeof(dispatch));
	memset(&handle, 0, sizeof(handle));
	memset(&local_address, 0, sizeof(local_address));

	ck_net_consumer_start_runtime(&runtime, &registry, &listener,
			&consumer, &local_address);
	assert(ck_net_iocp_accept_dispatch_init(&dispatch, &listener, &registry,
			ck_net_iocp_connection_consumer_publish, &consumer,
			ck_net_iocp_connection_consumer_completion, &consumer) == 0);
	assert(ck_net_iocp_worker_pool_start(&workers, &runtime, 2,
			ck_net_iocp_accept_dispatch_completion, &dispatch) == 0);
	assert(ck_net_iocp_accept_dispatch_start(&dispatch) == 0);

	client = ck_net_consumer_connect(&local_address);
	assert(ck_net_iocp_connection_consumer_wait_queued(&consumer, 5000) == 1);
	assert(ck_net_iocp_connection_consumer_accept_next(&consumer, &handle) == 1);
	ck_net_consumer_send_all(client, request_bytes,
			sizeof(request_bytes) - 1U);
	event = ck_net_consumer_next_ready(&consumer, &handle, &request,
			&body_data, &body_length, &transport_error);
	assert(event == CK_NET_HTTP_INPUT_BODY);
	assert(request != NULL);
	assert(body_data != NULL && body_length == 4U);
	assert(memcmp(body_data, "DATA", 4U) == 0);

	assert(ck_net_runtime_begin_shutdown(&runtime) == 0);
	assert(ck_net_iocp_accept_dispatch_stop(&dispatch) == 0);
	assert(ck_net_iocp_accept_dispatch_wait_idle(&dispatch, 5000) == 0);
	assert(ck_net_iocp_connection_consumer_drain(&consumer) == -ERROR_BUSY);
	assert(ck_net_iocp_connection_consumer_wait_queued(&consumer, 0)
			== -WSAESHUTDOWN);
	assert(ck_net_iocp_connection_consumer_wait_input(&consumer, &handle, 0)
			== -WSAESHUTDOWN);
	assert(ck_net_iocp_connection_consumer_ack_body(&consumer, &handle) == 0);

	ck_net_consumer_drain_until_idle(&consumer);
	assert(closesocket(client) == 0);
	client = INVALID_SOCKET;
	ck_net_consumer_stop_runtime(&runtime, &registry, &listener, &consumer,
			&workers, &dispatch, 1);
	puts("CKARTA_IOCP_CONNECTION_CONSUMER_DRAIN_BODY_ACK_OK");
}


typedef struct ck_net_consumer_lock_gate
{
	CRITICAL_SECTION *lock;
	HANDLE entered_event;
	HANDLE release_event;
} ck_net_consumer_lock_gate_t;

static unsigned __stdcall ck_net_consumer_lock_gate_main(void *opaque)
{
	ck_net_consumer_lock_gate_t *gate =
			(ck_net_consumer_lock_gate_t *)opaque;

	EnterCriticalSection(gate->lock);
	(void)SetEvent(gate->entered_event);
	if (WaitForSingleObject(gate->release_event, 5000) != WAIT_OBJECT_0)
	{
		LeaveCriticalSection(gate->lock);
		return 1;
	}
	LeaveCriticalSection(gate->lock);
	return 0;
}

static void ck_net_consumer_wait_pending_publish(
		ck_net_iocp_accept_dispatch_t *dispatch)
{
	DWORD elapsed;

	for (elapsed = 0; elapsed < 5000U; elapsed++)
	{
		int pending;

		EnterCriticalSection(&dispatch->lock);
		pending = dispatch->pending_publish
				&& InterlockedCompareExchange(
						&dispatch->active_accept_callbacks, 0, 0) == 0;
		LeaveCriticalSection(&dispatch->lock);
		if (pending)
		{
			return;
		}
		Sleep(1);
	}
	assert(0);
}

static void ck_net_consumer_wait_retry_backoff(
		ck_net_iocp_accept_dispatch_t *dispatch)
{
	DWORD elapsed;

	for (elapsed = 0; elapsed < 5000U; elapsed++)
	{
		int backoff_reached;

		EnterCriticalSection(&dispatch->lock);
		backoff_reached = dispatch->pending_publish
				&& dispatch->retry_delay_ms
						== CK_NET_ACCEPT_DISPATCH_RETRY_MAX_DELAY_MS;
		LeaveCriticalSection(&dispatch->lock);
		if (backoff_reached)
		{
			return;
		}
		Sleep(1);
	}
	assert(0);
}

static void ck_net_consumer_wait_auto_publish_complete(
		ck_net_iocp_accept_dispatch_t *dispatch)
{
	DWORD elapsed;

	/*
	 * queued_event is raised when the consumer queue accepts the lease, before
	 * the notifier returns to the dispatcher. Wait for the dispatcher to commit
	 * that transfer and finish posting the next AcceptEx before inspecting it.
	 */
	for (elapsed = 0; elapsed < 5000U; elapsed++)
	{
		int complete;

		EnterCriticalSection(&dispatch->lock);
		complete = dispatch->state == CK_NET_ACCEPT_DISPATCH_RUNNING
				&& !dispatch->pending_publish
				&& !dispatch->publish_retry_in_progress
				&& dispatch->retry_delay_ms == 0
				&& dispatch->accept_pending
				&& InterlockedCompareExchange(
						&dispatch->active_accept_callbacks, 0, 0) == 0;
		LeaveCriticalSection(&dispatch->lock);
		if (complete)
		{
			return;
		}
		Sleep(1);
	}
	assert(0);
}

static void ck_net_consumer_deferred_publish_auto_retry(void)
{
	ck_net_runtime_t runtime;
	ck_net_connection_registry_t registry;
	ck_net_listener_t listener;
	ck_net_iocp_connection_consumer_t consumer;
	ck_net_iocp_worker_pool_t workers;
	ck_net_iocp_accept_dispatch_t dispatch;
	ck_net_consumer_lock_gate_t gate;
	ck_net_connection_handle_t handle;
	ck_net_connection_handle_t second_handle;
	ck_net_connection_handle_t deferred_handle;
	SOCKADDR_IN local_address;
	SOCKET client = INVALID_SOCKET;
	SOCKET second_client = INVALID_SOCKET;
	HANDLE lock_thread;
	HANDLE second_lock_thread;
	HANDLE registry_try_acquire_entered_event = NULL;
	HANDLE registry_try_acquire_resume_event = NULL;
	uintptr_t thread_value;

	memset(&runtime, 0, sizeof(runtime));
	memset(&registry, 0, sizeof(registry));
	memset(&listener, 0, sizeof(listener));
	memset(&consumer, 0, sizeof(consumer));
	memset(&workers, 0, sizeof(workers));
	memset(&dispatch, 0, sizeof(dispatch));
	memset(&gate, 0, sizeof(gate));
	memset(&handle, 0, sizeof(handle));
	memset(&second_handle, 0, sizeof(second_handle));
	memset(&deferred_handle, 0, sizeof(deferred_handle));
	memset(&local_address, 0, sizeof(local_address));

	ck_net_consumer_start_runtime(&runtime, &registry, &listener,
			&consumer, &local_address);
	assert(ck_net_iocp_accept_dispatch_init(&dispatch, &listener, &registry,
			ck_net_iocp_connection_consumer_publish, &consumer,
			ck_net_iocp_connection_consumer_completion, &consumer) == 0);
	assert(ck_net_iocp_worker_pool_start(&workers, &runtime, 1,
			ck_net_iocp_accept_dispatch_completion, &dispatch) == 0);
	assert(ck_net_iocp_accept_dispatch_start(&dispatch) == 0);

	gate.lock = &consumer.lock;
	gate.entered_event = CreateEventW(NULL, TRUE, FALSE, NULL);
	gate.release_event = CreateEventW(NULL, TRUE, FALSE, NULL);
	assert(gate.entered_event != NULL && gate.release_event != NULL);
	thread_value = _beginthreadex(NULL, 0, ck_net_consumer_lock_gate_main,
			&gate, 0, NULL);
	assert(thread_value != 0);
	lock_thread = (HANDLE)thread_value;
	assert(WaitForSingleObject(gate.entered_event, 5000) == WAIT_OBJECT_0);

	client = ck_net_consumer_connect(&local_address);
	ck_net_consumer_wait_pending_publish(&dispatch);
	ck_net_consumer_wait_retry_backoff(&dispatch);
	EnterCriticalSection(&dispatch.lock);
	assert(dispatch.state == CK_NET_ACCEPT_DISPATCH_RUNNING);
	assert(!dispatch.accept_pending);
	assert(dispatch.pending_publish);
	assert(dispatch.retry_delay_ms
			== CK_NET_ACCEPT_DISPATCH_RETRY_MAX_DELAY_MS);
	assert(dispatch.pending_publish_handle.generation != 0);
	assert(InterlockedCompareExchange(&dispatch.first_error, 0, 0) == 0);
	deferred_handle = dispatch.pending_publish_handle;
	LeaveCriticalSection(&dispatch.lock);

	/* Automatic retries must preserve the exact handle while the queue is locked. */
	assert(SetEvent(gate.release_event));
	assert(WaitForSingleObject(lock_thread, 5000) == WAIT_OBJECT_0);
	assert(CloseHandle(lock_thread));
	assert(ck_net_iocp_connection_consumer_wait_queued(&consumer, 5000) == 1);
	ck_net_consumer_wait_auto_publish_complete(&dispatch);
	assert(ck_net_iocp_connection_consumer_accept_next(&consumer, &handle) == 1);
	assert(handle.slot_index == deferred_handle.slot_index);
	assert(handle.generation == deferred_handle.generation);
	assert(handle.generation != 0);
	EnterCriticalSection(&dispatch.lock);
	assert(!dispatch.pending_publish);
	assert(dispatch.retry_delay_ms == 0);
	assert(dispatch.accept_pending);
	LeaveCriticalSection(&dispatch.lock);
	assert(CloseHandle(gate.entered_event));
	assert(CloseHandle(gate.release_event));

	/*
	 * Pause inside the admitted registry try-acquire after registry_publish
	 * has completed. The retry timer must keep the exact handle pending while
	 * the registry lock is held, then transfer it automatically after release.
	 */
	registry_try_acquire_entered_event = CreateEventW(NULL, TRUE, FALSE, NULL);
	registry_try_acquire_resume_event = CreateEventW(NULL, TRUE, FALSE, NULL);
	assert(registry_try_acquire_entered_event != NULL
			&& registry_try_acquire_resume_event != NULL);
	registry.test_try_acquire_entered_event =
			registry_try_acquire_entered_event;
	registry.test_try_acquire_resume_event =
			registry_try_acquire_resume_event;
	second_client = ck_net_consumer_connect(&local_address);
	assert(WaitForSingleObject(registry_try_acquire_entered_event, 5000)
			== WAIT_OBJECT_0);

	gate.lock = &registry.lock;
	gate.entered_event = CreateEventW(NULL, TRUE, FALSE, NULL);
	gate.release_event = CreateEventW(NULL, TRUE, FALSE, NULL);
	assert(gate.entered_event != NULL && gate.release_event != NULL);
	thread_value = _beginthreadex(NULL, 0, ck_net_consumer_lock_gate_main,
			&gate, 0, NULL);
	assert(thread_value != 0);
	second_lock_thread = (HANDLE)thread_value;
	assert(WaitForSingleObject(gate.entered_event, 5000) == WAIT_OBJECT_0);
	assert(SetEvent(registry_try_acquire_resume_event));
	ck_net_consumer_wait_pending_publish(&dispatch);
	ck_net_consumer_wait_retry_backoff(&dispatch);
	EnterCriticalSection(&dispatch.lock);
	assert(dispatch.pending_publish);
	assert(!dispatch.accept_pending);
	assert(dispatch.pending_publish_handle.generation != 0);
	assert(InterlockedCompareExchange(&dispatch.first_error, 0, 0) == 0);
	deferred_handle = dispatch.pending_publish_handle;
	LeaveCriticalSection(&dispatch.lock);

	assert(SetEvent(gate.release_event));
	assert(WaitForSingleObject(second_lock_thread, 5000) == WAIT_OBJECT_0);
	assert(CloseHandle(second_lock_thread));
	assert(CloseHandle(gate.entered_event));
	assert(CloseHandle(gate.release_event));
	assert(ck_net_iocp_connection_consumer_wait_queued(&consumer, 5000) == 1);
	ck_net_consumer_wait_auto_publish_complete(&dispatch);
	assert(ck_net_iocp_connection_consumer_accept_next(
			&consumer, &second_handle) == 1);
	assert(second_handle.slot_index == deferred_handle.slot_index);
	assert(second_handle.generation == deferred_handle.generation);
	assert(second_handle.generation != 0);
	EnterCriticalSection(&dispatch.lock);
	assert(!dispatch.pending_publish);
	assert(dispatch.retry_delay_ms == 0);
	assert(dispatch.accept_pending);
	LeaveCriticalSection(&dispatch.lock);

	assert(closesocket(client) == 0);
	client = INVALID_SOCKET;
	assert(closesocket(second_client) == 0);
	second_client = INVALID_SOCKET;
	assert(ck_net_iocp_accept_dispatch_stop(&dispatch) == 0);
	assert(ck_net_runtime_begin_shutdown(&runtime) == 0);
	assert(ck_net_iocp_accept_dispatch_wait_idle(&dispatch, 5000) == 0);
	ck_net_consumer_drain_until_idle(&consumer);
	assert(ck_net_iocp_worker_pool_stop(&workers) == 0);
	assert(ck_net_iocp_accept_dispatch_retry_cleanup(&dispatch) == 0);
	registry.test_try_acquire_entered_event = NULL;
	registry.test_try_acquire_resume_event = NULL;
	assert(CloseHandle(registry_try_acquire_entered_event));
	assert(CloseHandle(registry_try_acquire_resume_event));
	assert(ck_net_iocp_accept_dispatch_destroy(&dispatch) == 0);
	assert(ck_net_listener_destroy(&listener) == 0);
	assert(ck_net_iocp_connection_consumer_destroy(&consumer) == 0);
	assert(ck_net_connection_registry_destroy(&registry) == 0);
	assert(ck_net_runtime_destroy(&runtime) == 0);
	puts("CKARTA_IOCP_ACCEPT_DEFERRED_PUBLISH_AUTO_RETRY_OK");
}

static void ck_net_consumer_deferred_publish_shutdown_cleanup(void)
{
	ck_net_runtime_t runtime;
	ck_net_connection_registry_t registry;
	ck_net_listener_t listener;
	ck_net_iocp_connection_consumer_t consumer;
	ck_net_iocp_worker_pool_t workers;
	ck_net_iocp_accept_dispatch_t dispatch;
	ck_net_consumer_lock_gate_t gate;
	SOCKADDR_IN local_address;
	SOCKET client = INVALID_SOCKET;
	HANDLE lock_thread;
	uintptr_t thread_value;

	memset(&runtime, 0, sizeof(runtime));
	memset(&registry, 0, sizeof(registry));
	memset(&listener, 0, sizeof(listener));
	memset(&consumer, 0, sizeof(consumer));
	memset(&workers, 0, sizeof(workers));
	memset(&dispatch, 0, sizeof(dispatch));
	memset(&gate, 0, sizeof(gate));
	memset(&local_address, 0, sizeof(local_address));

	ck_net_consumer_start_runtime(&runtime, &registry, &listener,
			&consumer, &local_address);
	assert(ck_net_iocp_accept_dispatch_init(&dispatch, &listener, &registry,
			ck_net_iocp_connection_consumer_publish, &consumer,
			ck_net_iocp_connection_consumer_completion, &consumer) == 0);
	assert(ck_net_iocp_worker_pool_start(&workers, &runtime, 1,
			ck_net_iocp_accept_dispatch_completion, &dispatch) == 0);
	assert(ck_net_iocp_accept_dispatch_start(&dispatch) == 0);

	gate.lock = &consumer.lock;
	gate.entered_event = CreateEventW(NULL, TRUE, FALSE, NULL);
	gate.release_event = CreateEventW(NULL, TRUE, FALSE, NULL);
	assert(gate.entered_event != NULL && gate.release_event != NULL);
	thread_value = _beginthreadex(NULL, 0, ck_net_consumer_lock_gate_main,
			&gate, 0, NULL);
	assert(thread_value != 0);
	lock_thread = (HANDLE)thread_value;
	assert(WaitForSingleObject(gate.entered_event, 5000) == WAIT_OBJECT_0);

	client = ck_net_consumer_connect(&local_address);
	ck_net_consumer_wait_pending_publish(&dispatch);
	ck_net_consumer_wait_retry_backoff(&dispatch);

	/* STOPPING must cancel and quiesce scheduled retries while the queue is locked. */
	assert(ck_net_iocp_accept_dispatch_stop(&dispatch) == 0);
	assert(SetEvent(gate.release_event));
	assert(WaitForSingleObject(lock_thread, 5000) == WAIT_OBJECT_0);
	assert(CloseHandle(lock_thread));
	assert(CloseHandle(gate.entered_event));
	assert(CloseHandle(gate.release_event));
	Sleep(CK_NET_ACCEPT_DISPATCH_RETRY_MAX_DELAY_MS * 2U);
	EnterCriticalSection(&dispatch.lock);
	assert(dispatch.state == CK_NET_ACCEPT_DISPATCH_STOPPING);
	assert(dispatch.pending_publish);
	assert(!dispatch.accept_pending);
	assert(dispatch.retry_delay_ms == 0);
	LeaveCriticalSection(&dispatch.lock);
	EnterCriticalSection(&consumer.lock);
	assert(consumer.count == 0);
	LeaveCriticalSection(&consumer.lock);

	assert(ck_net_runtime_begin_shutdown(&runtime) == 0);
	assert(ck_net_iocp_accept_dispatch_wait_idle(&dispatch, 5000) == 0);
	assert(ck_net_iocp_accept_dispatch_retry_cleanup(&dispatch) == 0);
	assert(InterlockedCompareExchange(
			&runtime.active_connections, 0, 0) == 0);
	assert(closesocket(client) == 0);
	assert(ck_net_iocp_worker_pool_stop(&workers) == 0);
	assert(ck_net_iocp_accept_dispatch_destroy(&dispatch) == 0);
	assert(ck_net_listener_destroy(&listener) == 0);
	assert(ck_net_iocp_connection_consumer_destroy(&consumer) == 0);
	assert(ck_net_connection_registry_destroy(&registry) == 0);
	assert(ck_net_runtime_destroy(&runtime) == 0);
	puts("CKARTA_IOCP_ACCEPT_DEFERRED_PUBLISH_SHUTDOWN_CLEANUP_OK");
}

static void ck_net_consumer_take_next_preserves_listener_index(void)
{
	ck_net_runtime_t runtime;
	ck_net_connection_registry_t registry;
	ck_net_listener_t listener;
	ck_net_iocp_connection_consumer_t consumer;
	ck_net_iocp_worker_pool_t workers;
	ck_net_iocp_accept_dispatch_t dispatch;
	ck_net_connection_handle_t handle;
	ck_net_connection_lease_t lease;
	ck_net_connection_t *connection;
	ck_net_connection_t *retired_connection = NULL;
	SOCKADDR_IN local_address;
	SOCKET client = INVALID_SOCKET;
	DWORD listener_index = 0;

	memset(&runtime, 0, sizeof(runtime));
	memset(&registry, 0, sizeof(registry));
	memset(&listener, 0, sizeof(listener));
	memset(&consumer, 0, sizeof(consumer));
	memset(&workers, 0, sizeof(workers));
	memset(&dispatch, 0, sizeof(dispatch));
	memset(&handle, 0, sizeof(handle));
	memset(&lease, 0, sizeof(lease));
	memset(&local_address, 0, sizeof(local_address));

	ck_net_consumer_start_runtime(&runtime, &registry, &listener,
			&consumer, &local_address);
	assert(ck_net_iocp_accept_dispatch_init(&dispatch, &listener, &registry,
			ck_net_iocp_connection_consumer_publish, &consumer,
			ck_net_iocp_connection_consumer_completion, &consumer) == 0);
	assert(ck_net_iocp_accept_dispatch_set_listener_index(
			&dispatch, 9U) == 0);
	assert(ck_net_iocp_worker_pool_start(&workers, &runtime, 1,
			ck_net_iocp_accept_dispatch_completion, &dispatch) == 0);
	assert(ck_net_iocp_accept_dispatch_start(&dispatch) == 0);
	assert(ck_net_iocp_accept_dispatch_set_listener_index(
			&dispatch, 10U) == -ERROR_BUSY);

	client = ck_net_consumer_connect(&local_address);
	assert(ck_net_iocp_connection_consumer_wait_queued(&consumer, 5000) == 1);
	assert(ck_net_iocp_connection_consumer_take_next_for_listener(
			&consumer, &handle, &lease, &listener_index) == 1);
	assert(handle.generation != 0);
	assert(listener_index == 9U);
	assert(lease.active && lease.connection != NULL);
	assert(lease.connection->listener_index == listener_index);

	connection = lease.connection;
	assert(ck_net_iocp_accept_dispatch_stop(&dispatch) == 0);
	assert(ck_net_runtime_begin_shutdown(&runtime) == 0);
	assert(ck_net_iocp_accept_dispatch_wait_idle(&dispatch, 5000) == 0);
	assert(closesocket(client) == 0);
	client = INVALID_SOCKET;
	assert(ck_net_connection_close(connection) == 0);
	assert(ck_net_connection_registry_release(&lease) == 0);
	assert(ck_net_connection_registry_retire(&registry, &handle,
			&retired_connection) == 0);
	assert(retired_connection == connection);
	assert(ck_net_connection_destroy(retired_connection) == 0);
	free(retired_connection);

	assert(ck_net_iocp_worker_pool_stop(&workers) == 0);
	assert(ck_net_iocp_accept_dispatch_retry_cleanup(&dispatch) == 0);
	assert(ck_net_iocp_accept_dispatch_destroy(&dispatch) == 0);
	assert(ck_net_listener_destroy(&listener) == 0);
	assert(ck_net_iocp_connection_consumer_destroy(&consumer) == 0);
	assert(ck_net_connection_registry_destroy(&registry) == 0);
	assert(ck_net_runtime_destroy(&runtime) == 0);
	puts("CKARTA_IOCP_TAKE_NEXT_LISTENER_IDENTITY_OK");
}

int main(void)
{
	ck_net_consumer_take_next_preserves_listener_index();
	ck_net_consumer_http_ingress_and_cancel();
	ck_net_consumer_drain_waits_for_body_ack();
	ck_net_consumer_admitted_lease_survives_shutdown();
	ck_net_consumer_deferred_publish_auto_retry();
	ck_net_consumer_deferred_publish_shutdown_cleanup();
	return 0;
}
