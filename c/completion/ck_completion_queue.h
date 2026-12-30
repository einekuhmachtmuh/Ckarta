#ifndef CKARTA_COMPLETION_QUEUE_H
#define CKARTA_COMPLETION_QUEUE_H

#include <windows.h>
#include <stddef.h>
#include <stdint.h>

#define CK_COMPLETION_QUEUE_ABI_VERSION 1u
#define CK_COMPLETION_QUEUE_CAPACITY 64u
#define CK_COMPLETION_QUEUE_DATA_KEY ((ULONG_PTR)0x434B5144u)
#define CK_COMPLETION_QUEUE_CLOSE_KEY ((ULONG_PTR)0x434B5143u)

typedef struct ck_completion_record
{
	uint64_t request_id;
	uint64_t owner_token;
	uint64_t lifetime_token;
	uint64_t cycle_id;
	int64_t result;
	int32_t status;
} ck_completion_record_t;

typedef struct ck_completion_queue
{
	CRITICAL_SECTION lock;
	CONDITION_VARIABLE not_full;
	CONDITION_VARIABLE waiters_drained;
	HANDLE completion_port;
	ck_completion_record_t entries[CK_COMPLETION_QUEUE_CAPACITY];
	size_t head;
	size_t tail;
	size_t count;
	size_t active_waiters;
	size_t waiting_producers;
	int initialized;
	int closed;
	int destroying;
	int data_notification_posted;
	int close_notification_posted;
} ck_completion_queue_t;

int ck_completion_queue_init(ck_completion_queue_t *queue);
int ck_completion_queue_push(ck_completion_queue_t *queue,
		const ck_completion_record_t *record);
int ck_completion_queue_push_wait(ck_completion_queue_t *queue,
		const ck_completion_record_t *record);
int ck_completion_queue_pop(ck_completion_queue_t *queue,
		ck_completion_record_t *record);
int ck_completion_queue_wait(ck_completion_queue_t *queue,
		uint32_t timeout_ms);
int ck_completion_queue_close(ck_completion_queue_t *queue);
/*
 * Caller must stop and join all publishers and externally prevent new queue
 * API calls before destroy. Destroy joins an IOCP waiter already in progress;
 * it cannot protect a caller that begins concurrently with object reclamation.
 * Returns zero on destruction, or a negative Win32 error while retaining
 * the queue object for a retry.
 */
int ck_completion_queue_destroy(ck_completion_queue_t *queue);

#endif
