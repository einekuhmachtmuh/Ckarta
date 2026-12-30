#include "../../c/completion/ck_completion_queue.h"

#include <assert.h>
#include <process.h>
#include <stdint.h>
#include <string.h>
#include <windows.h>

typedef struct producer_args
{
	ck_completion_queue_t *queue;
	uint64_t base;
	int result;
} producer_args_t;

typedef struct wait_producer_args
{
	ck_completion_queue_t *queue;
	HANDLE started;
	int result;
} wait_producer_args_t;

typedef struct wait_consumer_args
{
	ck_completion_queue_t *queue;
	HANDLE started;
	int result;
} wait_consumer_args_t;

static unsigned __stdcall wait_producer_main(void *argument)
{
	wait_producer_args_t *args = (wait_producer_args_t *)argument;
	ck_completion_record_t record;

	if (args->started != NULL)
	{
		SetEvent(args->started);
	}
	memset(&record, 0, sizeof(record));
	record.request_id = 40000;
	record.owner_token = 400;
	record.lifetime_token = 500;
	record.cycle_id = 2;
	args->result = ck_completion_queue_push_wait(args->queue, &record);
	return 0;
}

static unsigned __stdcall wait_consumer_main(void *argument)
{
	wait_consumer_args_t *args = (wait_consumer_args_t *)argument;

	SetEvent(args->started);
	args->result = ck_completion_queue_wait(args->queue, UINT32_MAX);
	return 0;
}

static unsigned __stdcall producer_main(void *argument)
{
	producer_args_t *args = (producer_args_t *)argument;
	ck_completion_record_t record;
	uint64_t i;

	for (i = 0; i < 8; i++)
	{
		memset(&record, 0, sizeof(record));
		record.request_id = args->base + i;
		record.owner_token = 1000 + i;
		record.lifetime_token = 2000 + i;
		record.cycle_id = 1;
		record.result = (int64_t)i;
		if (ck_completion_queue_push(args->queue, &record) != 0)
		{
			args->result = -1;
			return 1;
		}
	}

	args->result = 0;
	return 0;
}

int main(void)
{
	ck_completion_queue_t queue;
	ck_completion_record_t record;
	producer_args_t left = { 0 };
	producer_args_t right = { 0 };
	wait_producer_args_t blocked = { 0 };
	ck_completion_queue_t wait_queue;
	wait_consumer_args_t waiter;
	HANDLE threads[2];
	HANDLE started_event;
	uintptr_t blocked_thread;
	uintptr_t left_thread;
	uintptr_t right_thread;
	uintptr_t wait_thread_value;
	int packet_count;
	int count = 0;
	int result;
	unsigned int i;

	assert(ck_completion_queue_init(&queue) == 0);

	left.queue = &queue;
	left.base = 100;
	right.queue = &queue;
	right.base = 200;
	left_thread = _beginthreadex(NULL, 0, producer_main, &left, 0, NULL);
	right_thread = _beginthreadex(NULL, 0, producer_main, &right, 0, NULL);
	assert(left_thread != 0 && right_thread != 0);
	threads[0] = (HANDLE)left_thread;
	threads[1] = (HANDLE)right_thread;
	assert(WaitForMultipleObjects(2, threads, TRUE, 5000) == WAIT_OBJECT_0);
	assert(CloseHandle(threads[0]));
	assert(CloseHandle(threads[1]));
	assert(left.result == 0 && right.result == 0);

	packet_count = ck_completion_queue_wait(&queue, 1000);
	assert(packet_count == 16);
	for (i = 0; i < (unsigned int)packet_count; i++)
	{
		result = ck_completion_queue_pop(&queue, &record);
		assert(result == 1);
		assert(record.status == 0);
		assert(record.request_id == 100 + (uint64_t)record.result
				|| record.request_id == 200 + (uint64_t)record.result);
		count++;
	}
	assert(count == 16);
	assert(ck_completion_queue_pop(&queue, &record) == 0);

	for (i = 0; i < CK_COMPLETION_QUEUE_CAPACITY; i++)
	{
		memset(&record, 0, sizeof(record));
		record.request_id = 10000 + i;
		record.owner_token = 100 + i;
		record.lifetime_token = 200 + i;
		record.cycle_id = 1;
		assert(ck_completion_queue_push(&queue, &record) == 0);
	}
	assert(ck_completion_queue_push(&queue, &record) == 1);
	blocked.queue = &queue;
	blocked_thread = _beginthreadex(NULL, 0, wait_producer_main,
			&blocked, 0, NULL);
	assert(blocked_thread != 0);
	packet_count = ck_completion_queue_wait(&queue, 1000);
	assert(packet_count == (int)CK_COMPLETION_QUEUE_CAPACITY);
	for (i = 0; i < CK_COMPLETION_QUEUE_CAPACITY; i++)
	{
		assert(ck_completion_queue_pop(&queue, &record) == 1);
	}
	assert(WaitForSingleObject((HANDLE)blocked_thread, 5000) == WAIT_OBJECT_0);
	assert(CloseHandle((HANDLE)blocked_thread));
	assert(blocked.result == 0);
	assert(ck_completion_queue_wait(&queue, 1000) == 1);
	assert(ck_completion_queue_pop(&queue, &record) == 1);
	assert(record.request_id == 40000);
	assert(ck_completion_queue_pop(&queue, &record) == 0);

	/*
	 * Data and close packets may be dequeued in one IOCP batch. Partial
	 * consumption must leave the ring immediately readable on the next wait.
	 */
	for (i = 0; i < 3; i++)
	{
		memset(&record, 0, sizeof(record));
		record.request_id = 30000 + i;
		assert(ck_completion_queue_push(&queue, &record) == 0);
	}
	assert(ck_completion_queue_close(&queue) == 0);
	assert(ck_completion_queue_wait(&queue, 1000) == 3);
	assert(ck_completion_queue_pop(&queue, &record) == 1);
	assert(ck_completion_queue_wait(&queue, 1000) == 2);
	assert(ck_completion_queue_pop(&queue, &record) == 1);
	assert(ck_completion_queue_wait(&queue, 1000) == 1);
	assert(ck_completion_queue_pop(&queue, &record) == 1);
	assert(ck_completion_queue_wait(&queue, 1000) == -ERROR_OPERATION_ABORTED);
	assert(ck_completion_queue_pop(&queue, &record) == 0);
	assert(ck_completion_queue_close(&queue) == 1);
	assert(ck_completion_queue_push(&queue, &record) == 2);
	assert(ck_completion_queue_destroy(&queue) == 0);

	/* Close must wake a publisher blocked by the bounded ring capacity. */
	assert(ck_completion_queue_init(&wait_queue) == 0);
	for (i = 0; i < CK_COMPLETION_QUEUE_CAPACITY; i++)
	{
		memset(&record, 0, sizeof(record));
		assert(ck_completion_queue_push(&wait_queue, &record) == 0);
	}
	started_event = CreateEventW(NULL, TRUE, FALSE, NULL);
	assert(started_event != NULL);
	blocked.queue = &wait_queue;
	blocked.started = started_event;
	blocked.result = -1;
	blocked_thread = _beginthreadex(NULL, 0, wait_producer_main,
			&blocked, 0, NULL);
	assert(blocked_thread != 0);
	assert(WaitForSingleObject(started_event, 5000) == WAIT_OBJECT_0);
	for (i = 0; i < 5000; i++)
	{
		size_t waiting;
		EnterCriticalSection(&wait_queue.lock);
		waiting = wait_queue.waiting_producers;
		LeaveCriticalSection(&wait_queue.lock);
		if (waiting == 1U)
		{
			break;
		}
		Sleep(1);
	}
	assert(i < 5000);
	assert(ck_completion_queue_close(&wait_queue) == 0);
	assert(WaitForSingleObject((HANDLE)blocked_thread, 5000) == WAIT_OBJECT_0);
	assert(CloseHandle((HANDLE)blocked_thread));
	assert(blocked.result == 2);
	assert(CloseHandle(started_event));
	assert(ck_completion_queue_destroy(&wait_queue) == 0);

	/* destroy() must join an active IOCP consumer before closing the port. */
	assert(ck_completion_queue_init(&wait_queue) == 0);
	started_event = CreateEventW(NULL, TRUE, FALSE, NULL);
	assert(started_event != NULL);
	waiter.queue = &wait_queue;
	waiter.started = started_event;
	waiter.result = 0;
	wait_thread_value = _beginthreadex(NULL, 0, wait_consumer_main,
			&waiter, 0, NULL);
	assert(wait_thread_value != 0);
	assert(WaitForSingleObject(started_event, 5000) == WAIT_OBJECT_0);
	for (i = 0; i < 5000; i++)
	{
		size_t active;
		EnterCriticalSection(&wait_queue.lock);
		active = wait_queue.active_waiters;
		LeaveCriticalSection(&wait_queue.lock);
		if (active == 1U)
		{
			break;
		}
		Sleep(1);
	}
	assert(i < 5000);
	assert(ck_completion_queue_destroy(&wait_queue) == 0);
	assert(WaitForSingleObject((HANDLE)wait_thread_value, 5000) == WAIT_OBJECT_0);
	assert(CloseHandle((HANDLE)wait_thread_value));
	assert(waiter.result == -ERROR_OPERATION_ABORTED);
	assert(CloseHandle(started_event));
	return 0;
}
