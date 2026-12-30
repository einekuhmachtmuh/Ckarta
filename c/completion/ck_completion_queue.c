#include "ck_completion_queue.h"

#include <string.h>

static int ck_completion_queue_publish_locked(
	ck_completion_queue_t *queue,
	const ck_completion_record_t *record)
{
	DWORD error;
	int was_empty = queue->count == 0U;

	queue->entries[queue->tail] = *record;
	queue->tail = (queue->tail + 1U) % CK_COMPLETION_QUEUE_CAPACITY;
	queue->count++;

	/*
	 * The ring is authoritative. One data packet wakes the single consumer
	 * when an empty ring becomes non-empty; per-record packets can accumulate
	 * as stale notifications when a consumer partially drains a batch.
	 */
	if (!was_empty || queue->data_notification_posted)
	{
		return 0;
	}
	if (PostQueuedCompletionStatus(queue->completion_port, 0,
			CK_COMPLETION_QUEUE_DATA_KEY, NULL))
	{
		queue->data_notification_posted = 1;
		return 0;
	}

	error = GetLastError();
	queue->tail = (queue->tail + CK_COMPLETION_QUEUE_CAPACITY - 1U)
			% CK_COMPLETION_QUEUE_CAPACITY;
	queue->count--;
	return -(int)(error == ERROR_SUCCESS ? ERROR_GEN_FAILURE : error);
}

int ck_completion_queue_init(ck_completion_queue_t *queue)
{
	if (queue == NULL)
	{
		return -ERROR_INVALID_PARAMETER;
	}

	memset(queue, 0, sizeof(*queue));
	InitializeCriticalSection(&queue->lock);
	InitializeConditionVariable(&queue->not_full);
	InitializeConditionVariable(&queue->waiters_drained);

	queue->completion_port = CreateIoCompletionPort(
			INVALID_HANDLE_VALUE, NULL, 0, 0);
	if (queue->completion_port == NULL)
	{
		DWORD error = GetLastError();
		DeleteCriticalSection(&queue->lock);
		return -(int)(error == ERROR_SUCCESS ? ERROR_GEN_FAILURE : error);
	}

	queue->initialized = 1;
	return 0;
}

int ck_completion_queue_push(ck_completion_queue_t *queue,
	const ck_completion_record_t *record)
{
	int result;

	if (queue == NULL || record == NULL || !queue->initialized)
	{
		return -ERROR_INVALID_PARAMETER;
	}

	EnterCriticalSection(&queue->lock);
	if (queue->closed)
	{
		LeaveCriticalSection(&queue->lock);
		return 2;
	}
	if (queue->count == CK_COMPLETION_QUEUE_CAPACITY)
	{
		LeaveCriticalSection(&queue->lock);
		return 1;
	}

	result = ck_completion_queue_publish_locked(queue, record);
	LeaveCriticalSection(&queue->lock);
	return result;
}

int ck_completion_queue_push_wait(ck_completion_queue_t *queue,
	const ck_completion_record_t *record)
{
	if (queue == NULL || record == NULL || !queue->initialized)
	{
		return -ERROR_INVALID_PARAMETER;
	}

	EnterCriticalSection(&queue->lock);
	while (!queue->closed && queue->count == CK_COMPLETION_QUEUE_CAPACITY)
	{
		BOOL waited;
		++queue->waiting_producers;
		waited = SleepConditionVariableCS(&queue->not_full,
				&queue->lock, INFINITE);
		--queue->waiting_producers;
		if (!waited)
		{
			DWORD error = GetLastError();
			LeaveCriticalSection(&queue->lock);
			return -(int)(error == ERROR_SUCCESS ? ERROR_GEN_FAILURE : error);
		}
	}

	if (queue->closed)
	{
		LeaveCriticalSection(&queue->lock);
		return 2;
	}

	{
		int result = ck_completion_queue_publish_locked(queue, record);
		LeaveCriticalSection(&queue->lock);
		return result;
	}
}

int ck_completion_queue_pop(ck_completion_queue_t *queue,
	ck_completion_record_t *record)
{
	if (queue == NULL || record == NULL || !queue->initialized)
	{
		return -ERROR_INVALID_PARAMETER;
	}

	EnterCriticalSection(&queue->lock);
	if (queue->count == 0U)
	{
		LeaveCriticalSection(&queue->lock);
		return 0;
	}

	*record = queue->entries[queue->head];
	queue->head = (queue->head + 1U) % CK_COMPLETION_QUEUE_CAPACITY;
	queue->count--;
	WakeConditionVariable(&queue->not_full);
	LeaveCriticalSection(&queue->lock);
	return 1;
}

int ck_completion_queue_wait(ck_completion_queue_t *queue,
	uint32_t timeout_ms)
{
	OVERLAPPED_ENTRY entries[CK_COMPLETION_QUEUE_CAPACITY];
	ULONG entry_count = 0;
	ULONG i;
	DWORD error = ERROR_SUCCESS;
	DWORD timeout = timeout_ms == UINT32_MAX ? INFINITE : (DWORD)timeout_ms;
	int has_records;
	int invalid_packet = 0;
	int result;
	BOOL dequeued;

	if (queue == NULL || !queue->initialized)
	{
		return -ERROR_INVALID_PARAMETER;
	}

	EnterCriticalSection(&queue->lock);
	if (queue->destroying)
	{
		LeaveCriticalSection(&queue->lock);
		return -ERROR_OPERATION_ABORTED;
	}
	if (queue->active_waiters != 0U)
	{
		LeaveCriticalSection(&queue->lock);
		return -ERROR_BUSY;
	}
	has_records = queue->count != 0U;
	if (!has_records && queue->closed)
	{
		LeaveCriticalSection(&queue->lock);
		return -ERROR_OPERATION_ABORTED;
	}
	++queue->active_waiters;
	LeaveCriticalSection(&queue->lock);

	/*
	 * When records already exist, poll rather than block. This retires a
	 * pending coalesced wake packet when present; the ring count remains the
	 * source of truth if the caller previously consumed only part of a batch.
	 */
	dequeued = GetQueuedCompletionStatusEx(queue->completion_port,
			entries, CK_COMPLETION_QUEUE_CAPACITY, &entry_count,
			has_records ? 0U : timeout, FALSE);
	if (!dequeued)
	{
		error = GetLastError();
	}
	else
	{
		for (i = 0; i < entry_count; i++)
		{
			if (entries[i].lpOverlapped != NULL
					|| (entries[i].lpCompletionKey != CK_COMPLETION_QUEUE_DATA_KEY
					&& entries[i].lpCompletionKey != CK_COMPLETION_QUEUE_CLOSE_KEY))
			{
				invalid_packet = 1;
				break;
			}
		}
	}

	EnterCriticalSection(&queue->lock);
	if (dequeued)
	{
		for (i = 0; i < entry_count; i++)
		{
			if (entries[i].lpCompletionKey == CK_COMPLETION_QUEUE_DATA_KEY)
			{
				queue->data_notification_posted = 0;
			}
		}
	}
	--queue->active_waiters;
	WakeConditionVariable(&queue->waiters_drained);

	if (invalid_packet)
	{
		result = -ERROR_INVALID_DATA;
	}
	else if (queue->count != 0U)
	{
		result = (int)queue->count;
	}
	else if (queue->closed)
	{
		result = -ERROR_OPERATION_ABORTED;
	}
	else if (!dequeued && error == WAIT_TIMEOUT)
	{
		result = 0;
	}
	else if (!dequeued)
	{
		result = -(int)(error == ERROR_SUCCESS ? ERROR_GEN_FAILURE : error);
	}
	else
	{
		result = 0;
	}
	LeaveCriticalSection(&queue->lock);
	return result;
}

int ck_completion_queue_close(ck_completion_queue_t *queue)
{
	DWORD error;

	if (queue == NULL || !queue->initialized)
	{
		return -ERROR_INVALID_PARAMETER;
	}

	EnterCriticalSection(&queue->lock);
	queue->closed = 1;
	WakeAllConditionVariable(&queue->not_full);
	if (queue->close_notification_posted)
	{
		LeaveCriticalSection(&queue->lock);
		return 1;
	}
	if (!PostQueuedCompletionStatus(queue->completion_port, 0,
			CK_COMPLETION_QUEUE_CLOSE_KEY, NULL))
	{
		error = GetLastError();
		LeaveCriticalSection(&queue->lock);
		return -(int)(error == ERROR_SUCCESS ? ERROR_GEN_FAILURE : error);
	}
	queue->close_notification_posted = 1;

	LeaveCriticalSection(&queue->lock);
	return 0;
}

int ck_completion_queue_destroy(ck_completion_queue_t *queue)
{
	int close_result;
	DWORD error;

	if (queue == NULL)
	{
		return -ERROR_INVALID_PARAMETER;
	}
	if (!queue->initialized)
	{
		return 0;
	}

	close_result = ck_completion_queue_close(queue);
	EnterCriticalSection(&queue->lock);
	if (close_result < 0 && queue->active_waiters != 0U)
	{
		LeaveCriticalSection(&queue->lock);
		return close_result;
	}

	/* Prevent new waiters and join the current consumer before CloseHandle. */
	queue->destroying = 1;
	while (queue->active_waiters != 0U)
	{
		if (!SleepConditionVariableCS(&queue->waiters_drained,
				&queue->lock, INFINITE))
		{
			error = GetLastError();
			LeaveCriticalSection(&queue->lock);
			return -(int)(error == ERROR_SUCCESS ? ERROR_GEN_FAILURE : error);
		}
	}
	LeaveCriticalSection(&queue->lock);

	/* The owner must already have stopped and joined every publisher. */
	if (!CloseHandle(queue->completion_port))
	{
		error = GetLastError();
		return -(int)(error == ERROR_SUCCESS ? ERROR_GEN_FAILURE : error);
	}
	queue->completion_port = NULL;
	queue->initialized = 0;
	DeleteCriticalSection(&queue->lock);
	memset(queue, 0, sizeof(*queue));
	return 0;
}
