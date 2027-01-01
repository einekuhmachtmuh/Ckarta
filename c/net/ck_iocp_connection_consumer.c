#include "ck_iocp_connection_consumer.h"

#include <stdlib.h>
#include <string.h>

static int ck_net_consumer_win32_error(DWORD error)
{
	return -(int)(error == ERROR_SUCCESS ? ERROR_GEN_FAILURE : error);
}

static ck_net_connection_consumer_entry_t *
ck_net_consumer_find_entry_locked(
		ck_net_iocp_connection_consumer_t *consumer,
		const ck_net_connection_handle_t *handle)
{
	ck_net_connection_consumer_entry_t *entry;

	if (handle == NULL || handle->slot_index >= consumer->capacity)
	{
		return NULL;
	}
	entry = &consumer->entries[handle->slot_index];
	if (!entry->active || entry->handle.generation != handle->generation)
	{
		return NULL;
	}
	return entry;
}

static ck_net_connection_consumer_entry_t *
ck_net_consumer_find_generation_locked(
		ck_net_iocp_connection_consumer_t *consumer, LONG64 generation)
{
	DWORD index;

	for (index = 0; index < consumer->capacity; index++)
	{
		ck_net_connection_consumer_entry_t *entry =
				&consumer->entries[index];

		if (entry->active && entry->lease.active
				&& entry->lease.connection != NULL
				&& entry->lease.connection->generation == generation)
		{
			return entry;
		}
	}
	return NULL;
}

static void ck_net_consumer_remove_queue_head_locked(
		ck_net_iocp_connection_consumer_t *consumer)
{
	consumer->head = (consumer->head + 1U) % consumer->capacity;
	consumer->count--;
	if (consumer->count == 0)
	{
		(void)ResetEvent(consumer->queued_event);
	}
}

int ck_net_iocp_connection_consumer_init(
		ck_net_iocp_connection_consumer_t *consumer,
		ck_net_connection_registry_t *registry,
		ck_net_iocp_dispatch_fn fallback,
		void *fallback_context)
{
	DWORD index;

	if (consumer == NULL || registry == NULL || !registry->initialized
			|| registry->runtime == NULL || registry->capacity == 0)
	{
		return -ERROR_INVALID_PARAMETER;
	}

	memset(consumer, 0, sizeof(*consumer));
	InitializeCriticalSection(&consumer->lock);
	consumer->items = (ck_net_connection_consumer_item_t *)calloc(
			registry->capacity, sizeof(*consumer->items));
	consumer->entries = (ck_net_connection_consumer_entry_t *)calloc(
			registry->capacity, sizeof(*consumer->entries));
	if (consumer->items == NULL || consumer->entries == NULL)
	{
		free(consumer->items);
		free(consumer->entries);
		DeleteCriticalSection(&consumer->lock);
		memset(consumer, 0, sizeof(*consumer));
		return -ERROR_NOT_ENOUGH_MEMORY;
	}

	consumer->queued_event = CreateEventW(NULL, TRUE, FALSE, NULL);
	if (consumer->queued_event == NULL)
	{
		DWORD error = GetLastError();
		free(consumer->items);
		free(consumer->entries);
		DeleteCriticalSection(&consumer->lock);
		memset(consumer, 0, sizeof(*consumer));
		return ck_net_consumer_win32_error(error);
	}
	for (index = 0; index < registry->capacity; index++)
	{
		consumer->entries[index].input_event =
				CreateEventW(NULL, TRUE, FALSE, NULL);
		if (consumer->entries[index].input_event == NULL)
		{
			DWORD error = GetLastError();
			while (index != 0)
			{
				index--;
				(void)CloseHandle(consumer->entries[index].input_event);
			}
			(void)CloseHandle(consumer->queued_event);
			free(consumer->items);
			free(consumer->entries);
			DeleteCriticalSection(&consumer->lock);
			memset(consumer, 0, sizeof(*consumer));
			return ck_net_consumer_win32_error(error);
		}
	}
	consumer->runtime = registry->runtime;
	consumer->registry = registry;
	consumer->capacity = registry->capacity;
	consumer->fallback = fallback;
	consumer->fallback_context = fallback_context;
	consumer->initialized = 1;
	return 0;
}

int ck_net_iocp_connection_consumer_publish(
		void *context, const ck_net_connection_handle_t *handle)
{
	ck_net_iocp_connection_consumer_t *consumer =
			(ck_net_iocp_connection_consumer_t *)context;
	ck_net_connection_lease_t lease;
	DWORD queue_index;
	int result;

	memset(&lease, 0, sizeof(lease));
	if (consumer == NULL || !consumer->initialized || handle == NULL
			|| handle->slot_index >= consumer->capacity)
	{
		return -ERROR_INVALID_PARAMETER;
	}
	if (!TryEnterCriticalSection(&consumer->lock))
	{
		return -ERROR_BUSY;
	}
	if (consumer->shutting_down)
	{
		LeaveCriticalSection(&consumer->lock);
		return -WSAESHUTDOWN;
	}
	if (consumer->count == consumer->capacity
			|| consumer->entries[handle->slot_index].active)
	{
		LeaveCriticalSection(&consumer->lock);
		return -ERROR_NOT_ENOUGH_MEMORY;
	}

	/*
	 * The accept dispatcher holds runtime admission around this callback.
	 * This try-acquire avoids the shutdown race without blocking the bounded
	 * notifier: begin_shutdown may have closed new admission but must wait for
	 * the dispatcher reservation that authorizes this acquisition.
	 */
	result = ck_net_connection_registry_try_acquire_admitted(
			consumer->registry, handle, &lease);
	if (result != 0)
	{
		LeaveCriticalSection(&consumer->lock);
		return result;
	}

	queue_index = (consumer->head + consumer->count) % consumer->capacity;
	consumer->items[queue_index].handle = *handle;
	consumer->items[queue_index].lease = lease;
	consumer->count++;
	/*
	 * Keep the accepted lease even if event signalling fails. A timed poll
	 * checks the authoritative ring count, so notification failure cannot
	 * make the registry entry ownerless or cause duplicate rejection cleanup.
	 */
	(void)SetEvent(consumer->queued_event);
	LeaveCriticalSection(&consumer->lock);
	return 0;
}

int ck_net_iocp_connection_consumer_wait_queued(
		ck_net_iocp_connection_consumer_t *consumer, DWORD timeout_ms)
{
	DWORD wait_result;
	DWORD error = ERROR_SUCCESS;

	if (consumer == NULL || !consumer->initialized)
	{
		return -ERROR_INVALID_PARAMETER;
	}
	EnterCriticalSection(&consumer->lock);
	if (consumer->shutting_down)
	{
		LeaveCriticalSection(&consumer->lock);
		return -WSAESHUTDOWN;
	}
	if (consumer->count != 0)
	{
		LeaveCriticalSection(&consumer->lock);
		return 1;
	}
	InterlockedIncrement(&consumer->active_waiters);
	LeaveCriticalSection(&consumer->lock);

	wait_result = WaitForSingleObject(consumer->queued_event, timeout_ms);
	if (wait_result == WAIT_FAILED)
	{
		error = GetLastError();
	}
	EnterCriticalSection(&consumer->lock);
	InterlockedDecrement(&consumer->active_waiters);
	{
		int shutting_down = consumer->shutting_down;
		LeaveCriticalSection(&consumer->lock);
		if (wait_result == WAIT_FAILED)
		{
			return ck_net_consumer_win32_error(error);
		}
		if (shutting_down)
		{
			return -WSAESHUTDOWN;
		}
	}

	if (wait_result == WAIT_OBJECT_0)
	{
		return 1;
	}
	if (wait_result == WAIT_TIMEOUT)
	{
		EnterCriticalSection(&consumer->lock);
		wait_result = consumer->count != 0 ? WAIT_OBJECT_0 : WAIT_TIMEOUT;
		LeaveCriticalSection(&consumer->lock);
		return wait_result == WAIT_OBJECT_0 ? 1 : 0;
	}
	return ck_net_consumer_win32_error(error);
}

int ck_net_iocp_connection_consumer_accept_next(
		ck_net_iocp_connection_consumer_t *consumer,
		ck_net_connection_handle_t *handle)
{
	ck_net_connection_consumer_item_t *item;
	ck_net_connection_consumer_entry_t *entry;
	DWORD slot_index;
	int result;

	if (consumer == NULL || !consumer->initialized || handle == NULL)
	{
		return -ERROR_INVALID_PARAMETER;
	}
	memset(handle, 0, sizeof(*handle));
	EnterCriticalSection(&consumer->lock);
	if (consumer->shutting_down)
	{
		LeaveCriticalSection(&consumer->lock);
		return -WSAESHUTDOWN;
	}
	if (consumer->count == 0)
	{
		LeaveCriticalSection(&consumer->lock);
		return 0;
	}
	item = &consumer->items[consumer->head];
	slot_index = item->handle.slot_index;
	if (slot_index >= consumer->capacity)
	{
		LeaveCriticalSection(&consumer->lock);
		return -ERROR_INVALID_DATA;
	}
	entry = &consumer->entries[slot_index];
	if (entry->active || !item->lease.active
			|| item->lease.connection == NULL)
	{
		LeaveCriticalSection(&consumer->lock);
		return -ERROR_BUSY;
	}
	result = ck_net_http_input_init(&entry->input, item->lease.connection);
	if (result != 0)
	{
		LeaveCriticalSection(&consumer->lock);
		return result;
	}

	entry->handle = item->handle;
	entry->lease = item->lease;
	memset(item, 0, sizeof(*item));
	entry->active = 1;
	entry->closing = 0;
	entry->receive_pending = 1;
	entry->waiters = 0;
	(void)ResetEvent(entry->input_event);
	*handle = entry->handle;
	ck_net_consumer_remove_queue_head_locked(consumer);

	result = ck_net_connection_post_receive(entry->lease.connection);
	if (result < 0)
	{
		entry->receive_pending = 0;
		entry->input.transport_failed = 1;
		entry->input.transport_error = (DWORD)(-result);
		(void)SetEvent(entry->input_event);
	}
	LeaveCriticalSection(&consumer->lock);
	return 1;
}

int ck_net_iocp_connection_consumer_take_next_for_listener(
		ck_net_iocp_connection_consumer_t *consumer,
		ck_net_connection_handle_t *handle,
		ck_net_connection_lease_t *lease,
		DWORD *listener_index)
{
	ck_net_connection_consumer_item_t *item;
	ck_net_connection_t *connection;
	int valid;

	if (consumer == NULL || !consumer->initialized || handle == NULL
			|| lease == NULL || listener_index == NULL || lease->active)
	{
		return -ERROR_INVALID_PARAMETER;
	}
	memset(lease, 0, sizeof(*lease));
	memset(handle, 0, sizeof(*handle));
	*listener_index = 0;
	EnterCriticalSection(&consumer->lock);
	if (consumer->shutting_down)
	{
		LeaveCriticalSection(&consumer->lock);
		return -WSAESHUTDOWN;
	}
	if (consumer->count == 0)
	{
		LeaveCriticalSection(&consumer->lock);
		return 0;
	}
	item = &consumer->items[consumer->head];
	connection = item->lease.connection;
	if (item->cleanup_connection != NULL || !item->lease.active
			|| item->lease.registry != consumer->registry
			|| connection == NULL
			|| item->handle.slot_index != item->lease.slot_index
			|| item->handle.generation != item->lease.generation)
	{
		LeaveCriticalSection(&consumer->lock);
		return -ERROR_INVALID_DATA;
	}

	EnterCriticalSection(&connection->lock);
	valid = connection->initialized
			&& connection->runtime == consumer->runtime
			&& connection->socket != INVALID_SOCKET
			&& !connection->closing
			&& connection->completion_handler == NULL
			&& InterlockedCompareExchange(
					&connection->outstanding_operations, 0, 0) == 0
			&& InterlockedCompareExchange(
					&connection->active_results, 0, 0) == 0
			&& InterlockedCompareExchange(
					&connection->active_completion_dispatches, 0, 0) == 0;
	LeaveCriticalSection(&connection->lock);
	if (!valid)
	{
		LeaveCriticalSection(&consumer->lock);
		return -ERROR_BUSY;
	}

	*handle = item->handle;
	*lease = item->lease;
	*listener_index = connection->listener_index;
	memset(item, 0, sizeof(*item));
	ck_net_consumer_remove_queue_head_locked(consumer);
	LeaveCriticalSection(&consumer->lock);
	return 1;
}

int ck_net_iocp_connection_consumer_take_next(
		ck_net_iocp_connection_consumer_t *consumer,
		ck_net_connection_handle_t *handle,
		ck_net_connection_lease_t *lease)
{
	DWORD listener_index = 0;

	return ck_net_iocp_connection_consumer_take_next_for_listener(
			consumer, handle, lease, &listener_index);
}

int ck_net_iocp_connection_consumer_completion(
		void *context, const ck_net_iocp_completion_t *completion)
{
	ck_net_iocp_connection_consumer_t *consumer =
			(ck_net_iocp_connection_consumer_t *)context;
	ck_net_io_result_t io_result;
	ck_net_connection_consumer_entry_t *entry;
	ck_net_operation_kind_t kind;
	int result;
	int accepted;

	if (consumer == NULL || !consumer->initialized || completion == NULL)
	{
		return -ERROR_INVALID_PARAMETER;
	}
	result = ck_net_iocp_completion_kind(completion, &kind);
	if (result != 0)
	{
		return result;
	}
	if (kind != CK_NET_OPERATION_RECEIVE)
	{
		return consumer->fallback == NULL ? -ERROR_INVALID_DATA
				: consumer->fallback(consumer->fallback_context, completion);
	}

	InterlockedIncrement(&consumer->active_callbacks);
	result = ck_net_connection_retire(completion, &io_result);
	if (result != 1)
	{
		InterlockedDecrement(&consumer->active_callbacks);
		return result < 0 ? result : -ERROR_INVALID_DATA;
	}

	EnterCriticalSection(&consumer->lock);
	entry = ck_net_consumer_find_generation_locked(consumer,
			io_result.connection_generation);
	if (entry == NULL || !entry->receive_pending)
	{
		ck_net_io_result_release(&io_result);
		LeaveCriticalSection(&consumer->lock);
		InterlockedDecrement(&consumer->active_callbacks);
		return -ERROR_NOT_FOUND;
	}
	entry->receive_pending = 0;
	if (entry->closing)
	{
		ck_net_io_result_release(&io_result);
		accepted = 0;
	}
	else
	{
		accepted = ck_net_http_input_accept_receive(&entry->input,
				&io_result);
		if (accepted != 0)
		{
			if (io_result.operation != NULL)
			{
				ck_net_io_result_release(&io_result);
			}
			entry->input.terminal = 1;
			entry->input.terminal_event = CK_NET_HTTP_INPUT_INVALID;
			entry->input.transport_error = (DWORD)(-accepted);
		}
	}
	if (!SetEvent(entry->input_event) && accepted == 0)
	{
		DWORD error = GetLastError();
		accepted = ck_net_consumer_win32_error(error);
	}
	LeaveCriticalSection(&consumer->lock);
	InterlockedDecrement(&consumer->active_callbacks);
	return accepted == 0 ? 0 : accepted;
}

int ck_net_iocp_connection_consumer_next_input(
		ck_net_iocp_connection_consumer_t *consumer,
		const ck_net_connection_handle_t *handle,
		ck_net_http_input_event_t *event,
		const ck_http_request_t **request,
		const unsigned char **body_data,
		size_t *body_length,
		DWORD *transport_error)
{
	ck_net_connection_consumer_entry_t *entry;
	ck_net_http_input_event_t input_event;
	int result;

	if (consumer == NULL || !consumer->initialized || event == NULL
			|| request == NULL || body_data == NULL || body_length == NULL
			|| transport_error == NULL)
	{
		return -ERROR_INVALID_PARAMETER;
	}
	EnterCriticalSection(&consumer->lock);
	entry = ck_net_consumer_find_entry_locked(consumer, handle);
	if (entry == NULL || entry->closing)
	{
		LeaveCriticalSection(&consumer->lock);
		return -WSAESHUTDOWN;
	}
	input_event = ck_net_http_input_next(&entry->input, request, body_data,
			body_length, transport_error);
	if (input_event == CK_NET_HTTP_INPUT_NEED_RECEIVE
			&& !entry->receive_pending)
	{
		(void)ResetEvent(entry->input_event);
		entry->receive_pending = 1;
		result = ck_net_connection_post_receive(entry->lease.connection);
		if (result < 0)
		{
			entry->receive_pending = 0;
			entry->input.transport_failed = 1;
			entry->input.transport_error = (DWORD)(-result);
			(void)SetEvent(entry->input_event);
			input_event = ck_net_http_input_next(&entry->input, request,
					body_data, body_length, transport_error);
		}
	}
	*event = input_event;
	LeaveCriticalSection(&consumer->lock);
	return 0;
}

int ck_net_iocp_connection_consumer_wait_input(
		ck_net_iocp_connection_consumer_t *consumer,
		const ck_net_connection_handle_t *handle, DWORD timeout_ms)
{
	ck_net_connection_consumer_entry_t *entry;
	HANDLE input_event;
	DWORD wait_result;
	DWORD error = ERROR_SUCCESS;

	if (consumer == NULL || !consumer->initialized)
	{
		return -ERROR_INVALID_PARAMETER;
	}
	EnterCriticalSection(&consumer->lock);
	if (consumer->shutting_down)
	{
		LeaveCriticalSection(&consumer->lock);
		return -WSAESHUTDOWN;
	}
	entry = ck_net_consumer_find_entry_locked(consumer, handle);
	if (entry == NULL)
	{
		LeaveCriticalSection(&consumer->lock);
		return -ERROR_NOT_FOUND;
	}
	if (entry->closing)
	{
		LeaveCriticalSection(&consumer->lock);
		return -WSAESHUTDOWN;
	}
	entry->waiters++;
	input_event = entry->input_event;
	LeaveCriticalSection(&consumer->lock);

	wait_result = WaitForSingleObject(input_event, timeout_ms);
	if (wait_result == WAIT_FAILED)
	{
		error = GetLastError();
	}
	EnterCriticalSection(&consumer->lock);
	entry = ck_net_consumer_find_entry_locked(consumer, handle);
	if (entry == NULL || entry->waiters <= 0)
	{
		LeaveCriticalSection(&consumer->lock);
		return -ERROR_INVALID_DATA;
	}
	entry->waiters--;
	if (entry->closing && entry->receive_pending && entry->waiters == 0)
	{
		/* Consume the close wakeup; the cancellation completion will signal again. */
		(void)ResetEvent(entry->input_event);
	}
	LeaveCriticalSection(&consumer->lock);

	if (wait_result == WAIT_OBJECT_0)
	{
		return 1;
	}
	if (wait_result == WAIT_TIMEOUT)
	{
		return 0;
	}
	return ck_net_consumer_win32_error(error);
}

int ck_net_iocp_connection_consumer_ack_body(
		ck_net_iocp_connection_consumer_t *consumer,
		const ck_net_connection_handle_t *handle)
{
	ck_net_connection_consumer_entry_t *entry;
	int result;

	if (consumer == NULL || !consumer->initialized)
	{
		return -ERROR_INVALID_PARAMETER;
	}
	EnterCriticalSection(&consumer->lock);
	entry = ck_net_consumer_find_entry_locked(consumer, handle);
	if (entry == NULL)
	{
		LeaveCriticalSection(&consumer->lock);
		return -ERROR_NOT_FOUND;
	}
	result = ck_net_http_input_ack_body(&entry->input);
	LeaveCriticalSection(&consumer->lock);
	return result;
}

int ck_net_iocp_connection_consumer_next_request(
		ck_net_iocp_connection_consumer_t *consumer,
		const ck_net_connection_handle_t *handle)
{
	ck_net_connection_consumer_entry_t *entry;
	int result;

	if (consumer == NULL || !consumer->initialized)
	{
		return -ERROR_INVALID_PARAMETER;
	}
	EnterCriticalSection(&consumer->lock);
	entry = ck_net_consumer_find_entry_locked(consumer, handle);
	if (entry == NULL || entry->closing)
	{
		LeaveCriticalSection(&consumer->lock);
		return -WSAESHUTDOWN;
	}
	result = ck_net_http_input_next_request(&entry->input);
	LeaveCriticalSection(&consumer->lock);
	return result;
}

int ck_net_iocp_connection_consumer_close(
		ck_net_iocp_connection_consumer_t *consumer,
		const ck_net_connection_handle_t *handle)
{
	ck_net_connection_consumer_entry_t *entry;
	ck_net_connection_t *connection = NULL;
	int result;

	if (consumer == NULL || !consumer->initialized)
	{
		return -ERROR_INVALID_PARAMETER;
	}
	EnterCriticalSection(&consumer->lock);
	entry = ck_net_consumer_find_entry_locked(consumer, handle);
	if (entry == NULL)
	{
		LeaveCriticalSection(&consumer->lock);
		return -ERROR_NOT_FOUND;
	}
	entry->closing = 1;
	(void)SetEvent(entry->input_event);

	if (entry->cleanup_connection != NULL)
	{
		connection = entry->cleanup_connection;
	}
	else if (entry->lease.active)
	{
		connection = entry->lease.connection;
		result = ck_net_connection_close(connection);
		if (result != 0)
		{
			LeaveCriticalSection(&consumer->lock);
			return result;
		}
	}
	if (entry->receive_pending || entry->waiters != 0
			|| entry->input.body_pending)
	{
		LeaveCriticalSection(&consumer->lock);
		return -ERROR_BUSY;
	}
	if (connection != NULL
			&& (InterlockedCompareExchange(
					&connection->outstanding_operations, 0, 0) != 0
				|| InterlockedCompareExchange(
					&connection->active_results, 0, 0) != 0))
	{
		LeaveCriticalSection(&consumer->lock);
		return -ERROR_BUSY;
	}
	if (entry->lease.active)
	{
		result = ck_net_connection_registry_release(&entry->lease);
		if (result != 0)
		{
			LeaveCriticalSection(&consumer->lock);
			return result;
		}
	}
	if (entry->cleanup_connection == NULL)
	{
		result = ck_net_connection_registry_retire(consumer->registry,
				&entry->handle, &connection);
		if (result != 0)
		{
			LeaveCriticalSection(&consumer->lock);
			return result;
		}
		entry->cleanup_connection = connection;
	}
	result = ck_net_connection_destroy(entry->cleanup_connection);
	if (result != 0)
	{
		LeaveCriticalSection(&consumer->lock);
		return result;
	}
	free(entry->cleanup_connection);
	entry->cleanup_connection = NULL;
	entry->active = 0;
	entry->receive_pending = 0;
	entry->closing = 0;
	entry->waiters = 0;
	memset(&entry->handle, 0, sizeof(entry->handle));
	memset(&entry->input, 0, sizeof(entry->input));
	memset(&entry->lease, 0, sizeof(entry->lease));
	(void)ResetEvent(entry->input_event);
	LeaveCriticalSection(&consumer->lock);
	return 0;
}

int ck_net_iocp_connection_consumer_discard_next(
		ck_net_iocp_connection_consumer_t *consumer)
{
	ck_net_connection_consumer_item_t *item;
	ck_net_connection_t *connection;
	int result;

	if (consumer == NULL || !consumer->initialized)
	{
		return -ERROR_INVALID_PARAMETER;
	}
	EnterCriticalSection(&consumer->lock);
	if (consumer->count == 0)
	{
		LeaveCriticalSection(&consumer->lock);
		return 0;
	}
	item = &consumer->items[consumer->head];
	if (item->cleanup_connection != NULL)
	{
		connection = item->cleanup_connection;
	}
	else if (item->lease.active)
	{
		connection = item->lease.connection;
		result = ck_net_connection_close(connection);
		if (result != 0)
		{
			LeaveCriticalSection(&consumer->lock);
			return result;
		}
		result = ck_net_connection_registry_release(&item->lease);
		if (result != 0)
		{
			LeaveCriticalSection(&consumer->lock);
			return result;
		}
		connection = NULL;
	}
	else
	{
		connection = NULL;
	}

	if (item->cleanup_connection == NULL)
	{
		result = ck_net_connection_registry_retire(consumer->registry,
				&item->handle, &connection);
		if (result != 0)
		{
			LeaveCriticalSection(&consumer->lock);
			return result;
		}
		item->cleanup_connection = connection;
	}
	result = ck_net_connection_destroy(item->cleanup_connection);
	if (result != 0)
	{
		LeaveCriticalSection(&consumer->lock);
		return result;
	}
	free(item->cleanup_connection);
	memset(item, 0, sizeof(*item));
	ck_net_consumer_remove_queue_head_locked(consumer);
	LeaveCriticalSection(&consumer->lock);
	return 1;
}

int ck_net_iocp_connection_consumer_drain(
		ck_net_iocp_connection_consumer_t *consumer)
{
	DWORD index;
	int pending = 0;
	int first_error = 0;

	if (consumer == NULL || !consumer->initialized
			|| consumer->runtime == NULL
			|| InterlockedCompareExchange(
					&consumer->runtime->shutting_down, 0, 0) == 0)
	{
		return -ERROR_INVALID_STATE;
	}
	if (InterlockedCompareExchange(
			&consumer->runtime->active_submitters, 0, 0) != 0)
	{
		return -ERROR_BUSY;
	}

	EnterCriticalSection(&consumer->lock);
	if (consumer->drain_in_progress)
	{
		LeaveCriticalSection(&consumer->lock);
		return -ERROR_BUSY;
	}
	consumer->drain_in_progress = 1;
	consumer->shutting_down = 1;
	if (!SetEvent(consumer->queued_event))
	{
		DWORD error = GetLastError();
		first_error = (int)(error == ERROR_SUCCESS
				? ERROR_GEN_FAILURE : error);
	}
	for (index = 0; index < consumer->capacity; index++)
	{
		ck_net_connection_consumer_entry_t *entry =
				&consumer->entries[index];

		if (!entry->active)
		{
			continue;
		}
		entry->closing = 1;
		if (!SetEvent(entry->input_event) && first_error == 0)
		{
			DWORD error = GetLastError();
			first_error = (int)(error == ERROR_SUCCESS
					? ERROR_GEN_FAILURE : error);
		}
	}
	LeaveCriticalSection(&consumer->lock);

	/*
	 * Queued entries have not posted WSARecv. Retire them before active slots,
	 * preserving lease -> registry retirement -> connection destruction order.
	 */
	for (index = 0; index < consumer->capacity; index++)
	{
		int result = ck_net_iocp_connection_consumer_discard_next(consumer);

		if (result == 1)
		{
			continue;
		}
		if (result == 0)
		{
			break;
		}
		if (result == -ERROR_BUSY)
		{
			pending = 1;
		}
		else if (first_error == 0)
		{
			first_error = -result;
		}
		break;
	}

	/*
	 * A busy result is expected while RECEIVE cancellation completions, body
	 * acknowledgements or input waiters remain. Workers must stay alive so
	 * closesocket completion packets can retire the connection operations.
	 */
	for (index = 0; index < consumer->capacity; index++)
	{
		ck_net_connection_handle_t handle;
		int active;
		int result;

		memset(&handle, 0, sizeof(handle));
		EnterCriticalSection(&consumer->lock);
		active = consumer->entries[index].active;
		if (active)
		{
			handle = consumer->entries[index].handle;
		}
		LeaveCriticalSection(&consumer->lock);
		if (!active)
		{
			continue;
		}

		result = ck_net_iocp_connection_consumer_close(consumer, &handle);
		if (result == -ERROR_BUSY)
		{
			pending = 1;
		}
		else if (result != 0 && first_error == 0)
		{
			first_error = -result;
		}
	}

	EnterCriticalSection(&consumer->lock);
	if (consumer->count != 0
			|| InterlockedCompareExchange(
					&consumer->active_callbacks, 0, 0) != 0
			|| InterlockedCompareExchange(
					&consumer->active_waiters, 0, 0) != 0)
	{
		pending = 1;
	}
	for (index = 0; index < consumer->capacity; index++)
	{
		if (consumer->entries[index].active
				|| consumer->entries[index].waiters != 0)
		{
			pending = 1;
			break;
		}
	}
	consumer->drain_in_progress = 0;
	LeaveCriticalSection(&consumer->lock);

	if (first_error != 0)
	{
		return -first_error;
	}
	return pending ? -ERROR_BUSY : 0;
}

int ck_net_iocp_connection_consumer_destroy(
		ck_net_iocp_connection_consumer_t *consumer)
{
	DWORD index;

	if (consumer == NULL || !consumer->initialized)
	{
		return -ERROR_INVALID_PARAMETER;
	}
	EnterCriticalSection(&consumer->lock);
	if (consumer->drain_in_progress
			|| consumer->count != 0
			|| InterlockedCompareExchange(&consumer->active_callbacks, 0, 0) != 0
			|| InterlockedCompareExchange(&consumer->active_waiters, 0, 0) != 0)
	{
		LeaveCriticalSection(&consumer->lock);
		return -ERROR_BUSY;
	}
	for (index = 0; index < consumer->capacity; index++)
	{
		if (consumer->entries[index].active
				|| consumer->entries[index].waiters != 0)
		{
			LeaveCriticalSection(&consumer->lock);
			return -ERROR_BUSY;
		}
	}
	consumer->initialized = 0;
	LeaveCriticalSection(&consumer->lock);

	for (index = 0; index < consumer->capacity; index++)
	{
		(void)CloseHandle(consumer->entries[index].input_event);
	}
	(void)CloseHandle(consumer->queued_event);
	free(consumer->items);
	free(consumer->entries);
	DeleteCriticalSection(&consumer->lock);
	memset(consumer, 0, sizeof(*consumer));
	return 0;
}
