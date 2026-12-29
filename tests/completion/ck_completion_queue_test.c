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
	int result;
} wait_producer_args_t;

static unsigned __stdcall wait_producer_main(void *argument)
{
	wait_producer_args_t *args = (wait_producer_args_t *)argument;
	ck_completion_record_t record;

	memset(&record, 0, sizeof(record));
	record.request_id = 40000;
	record.owner_token = 400;
	record.lifetime_token = 500;
	record.cycle_id = 2;
	args->result = ck_completion_queue_push_wait(args->queue, &record);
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
	HANDLE threads[2];
	uintptr_t blocked_thread;
	uintptr_t left_thread;
	uintptr_t right_thread;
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

	assert(ck_completion_queue_close(&queue) == 0);
	assert(ck_completion_queue_wait(&queue, 1000) == -ERROR_OPERATION_ABORTED);
	assert(ck_completion_queue_pop(&queue, &record) == 0);
	assert(ck_completion_queue_close(&queue) == 1);
	assert(ck_completion_queue_push(&queue, &record) == 2);
	ck_completion_queue_destroy(&queue);
	return 0;
}
