#include "ck_completion_queue.h"

#include <string.h>

static int ck_completion_queue_publish_locked(
	ck_completion_queue_t *queue,
	const ck_completion_record_t *record)
{
	DWORD error;

	queue->entries[queue->tail] = *record;
	queue->tail = (queue->tail + 1U) % CK_COMPLETION_QUEUE_CAPACITY;
	queue->count++;

	if (PostQueuedCompletionStatus(queue->completion_port, 0,
			CK_COMPLETION_QUEUE_DATA_KEY, NULL))
	{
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
		if (!SleepConditionVariableCS(&queue->not_full,
				&queue->lock, INFINITE))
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
	int data_count = 0;
	int close_seen = 0;
	DWORD timeout = timeout_ms == UINT32_MAX ? INFINITE : (DWORD)timeout_ms;

	if (queue == NULL || !queue->initialized)
	{
		return -ERROR_INVALID_PARAMETER;
	}

	EnterCriticalSection(&queue->lock);
	if (queue->closed && queue->count == 0U)
	{
		LeaveCriticalSection(&queue->lock);
		return -ERROR_OPERATION_ABORTED;
	}
	LeaveCriticalSection(&queue->lock);

	if (!GetQueuedCompletionStatusEx(queue->completion_port,
			entries, CK_COMPLETION_QUEUE_CAPACITY, &entry_count,
			timeout, FALSE))
	{
		DWORD error = GetLastError();
		if (error == WAIT_TIMEOUT)
		{
			return 0;
		}
		return -(int)(error == ERROR_SUCCESS ? ERROR_GEN_FAILURE : error);
	}

	for (i = 0; i < entry_count; i++)
	{
		if (entries[i].lpOverlapped != NULL)
		{
			return -ERROR_INVALID_DATA;
		}
		if (entries[i].lpCompletionKey == CK_COMPLETION_QUEUE_DATA_KEY)
		{
			data_count++;
		}
		else if (entries[i].lpCompletionKey == CK_COMPLETION_QUEUE_CLOSE_KEY)
		{
			close_seen = 1;
		}
		else
		{
			return -ERROR_INVALID_DATA;
		}
	}

	if (data_count != 0)
	{
		return data_count;
	}
	return close_seen ? -ERROR_OPERATION_ABORTED : 0;
}

int ck_completion_queue_close(ck_completion_queue_t *queue)
{
	DWORD error;

	if (queue == NULL || !queue->initialized)
	{
		return -ERROR_INVALID_PARAMETER;
	}

	EnterCriticalSection(&queue->lock);
	if (queue->closed)
	{
		LeaveCriticalSection(&queue->lock);
		return 1;
	}

	queue->closed = 1;
	WakeAllConditionVariable(&queue->not_full);
	if (!PostQueuedCompletionStatus(queue->completion_port, 0,
			CK_COMPLETION_QUEUE_CLOSE_KEY, NULL))
	{
		error = GetLastError();
		LeaveCriticalSection(&queue->lock);
		return -(int)(error == ERROR_SUCCESS ? ERROR_GEN_FAILURE : error);
	}

	LeaveCriticalSection(&queue->lock);
	return 0;
}

void ck_completion_queue_destroy(ck_completion_queue_t *queue)
{
	if (queue == NULL || !queue->initialized)
	{
		return;
	}

	(void)ck_completion_queue_close(queue);
	(void)CloseHandle(queue->completion_port);
	queue->completion_port = NULL;
	queue->initialized = 0;
	DeleteCriticalSection(&queue->lock);
}
