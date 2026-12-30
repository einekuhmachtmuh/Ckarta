#include "ck_iocp_worker.h"

#include <errno.h>
#include <limits.h>
#include <process.h>
#include <stdlib.h>
#include <string.h>

typedef struct ck_net_iocp_worker_argument
{
	ck_net_iocp_worker_pool_t *pool;
	DWORD index;
	HANDLE test_start_gate;
} ck_net_iocp_worker_argument_t;

static void ck_net_iocp_worker_record_error(
		ck_net_iocp_worker_pool_t *pool, DWORD error)
{
	if (error == ERROR_SUCCESS)
	{
		error = ERROR_GEN_FAILURE;
	}
	(void)InterlockedCompareExchange(&pool->first_error, (LONG)error, 0);
}

static int ck_net_iocp_worker_reserve_runtime(ck_net_runtime_t *runtime)
{
	LONG active_workers = InterlockedCompareExchange(
			&runtime->active_workers, 0, 0);

	for (;;)
	{
		LONG observed;

		if (active_workers < 0 || active_workers == LONG_MAX)
		{
			return -ERROR_ARITHMETIC_OVERFLOW;
		}
		observed = InterlockedCompareExchange(&runtime->active_workers,
				active_workers + 1, active_workers);
		if (observed == active_workers)
		{
			return 0;
		}
		active_workers = observed;
	}
}

static unsigned __stdcall ck_net_iocp_worker_main(void *argument)
{
	ck_net_iocp_worker_argument_t *worker =
			(ck_net_iocp_worker_argument_t *)argument;
	ck_net_iocp_worker_pool_t *pool = worker->pool;
	HANDLE completion_port = NULL;
	DWORD wait_result;

	/*
	 * The creator reserved active_workers before _beginthreadex. Keep that
	 * reference until the worker has made its final runtime access.
	 */
	if (worker->test_start_gate != NULL)
	{
		wait_result = WaitForSingleObject(worker->test_start_gate, INFINITE);
		if (wait_result != WAIT_OBJECT_0)
		{
			DWORD error = wait_result == WAIT_FAILED
					? GetLastError() : ERROR_GEN_FAILURE;
			ck_net_iocp_worker_record_error(pool, error);
			goto worker_exit;
		}
	}
	completion_port = pool->runtime->completion_port;

	for (;;)
	{
		ck_net_iocp_completion_t completion;
		ULONG_PTR completion_key = 0;
		LPOVERLAPPED overlapped = NULL;
		DWORD bytes_transferred = 0;
		DWORD error = ERROR_SUCCESS;
		BOOL completed = GetQueuedCompletionStatus(completion_port,
				&bytes_transferred, &completion_key, &overlapped, INFINITE);
		int dispatch_result;

		if (!completed)
		{
			error = GetLastError();
		}
		if (overlapped == NULL)
		{
			if (completed && completion_key
					== CK_NET_IOCP_STOP_COMPLETION_KEY)
			{
				break;
			}
			ck_net_iocp_worker_record_error(pool, error);
			break;
		}

		completion.completion_key = completion_key;
		completion.overlapped = overlapped;
		completion.bytes_transferred = bytes_transferred;
		completion.error = error;
		if (InterlockedIncrement(&pool->active_callbacks) == 1)
		{
			ResetEvent(pool->callbacks_idle_event);
		}
		dispatch_result = pool->dispatch(pool->context, &completion);
		if (dispatch_result < 0)
		{
			ck_net_iocp_worker_record_error(pool,
					(DWORD)(-dispatch_result));
		}
		if (InterlockedDecrement(&pool->active_callbacks) == 0)
		{
			SetEvent(pool->callbacks_idle_event);
		}
	}

worker_exit:
	InterlockedDecrement(&pool->runtime->active_workers);
	return 0;
}
static int ck_net_iocp_worker_pool_start_internal(
		ck_net_iocp_worker_pool_t *pool, ck_net_runtime_t *runtime,
		DWORD worker_count, ck_net_iocp_dispatch_fn dispatch, void *context,
		HANDLE test_start_gate)
{
	ck_net_iocp_worker_argument_t *arguments;
	DWORD created = 0;
	int result;

	if (pool == NULL || runtime == NULL || worker_count == 0
			|| worker_count > MAXIMUM_WAIT_OBJECTS || dispatch == NULL)
	{
		return -ERROR_INVALID_PARAMETER;
	}
	result = ck_net_runtime_submission_enter(runtime);
	if (result != 0)
	{
		return result;
	}
	memset(pool, 0, sizeof(*pool));
	pool->runtime = runtime;
	pool->worker_count = worker_count;
	pool->dispatch = dispatch;
	pool->context = context;
	pool->thread_handles = (HANDLE *)calloc(worker_count, sizeof(HANDLE));
	arguments = (ck_net_iocp_worker_argument_t *)calloc(worker_count,
			sizeof(*arguments));
	pool->worker_arguments = arguments;
	if (pool->thread_handles == NULL || arguments == NULL)
	{
		free(pool->thread_handles);
		free(arguments);
		memset(pool, 0, sizeof(*pool));
		ck_net_runtime_submission_leave(runtime);
		return -ERROR_NOT_ENOUGH_MEMORY;
	}
	pool->callbacks_idle_event = CreateEventW(NULL, TRUE, TRUE, NULL);
	if (pool->callbacks_idle_event == NULL)
	{
		DWORD error = GetLastError();
		free(pool->thread_handles);
		free(arguments);
		memset(pool, 0, sizeof(*pool));
		ck_net_runtime_submission_leave(runtime);
		return -(int)(error == ERROR_SUCCESS ? ERROR_GEN_FAILURE : error);
	}
	pool->initialized = 1;

	for (created = 0; created < worker_count; created++)
	{
		uintptr_t thread_handle;
		arguments[created].pool = pool;
		arguments[created].index = created;
		arguments[created].test_start_gate = test_start_gate;
		result = ck_net_iocp_worker_reserve_runtime(runtime);
		if (result != 0)
		{
			break;
		}
		thread_handle = _beginthreadex(NULL, 0, ck_net_iocp_worker_main,
				&arguments[created], 0, NULL);
		if (thread_handle == 0)
		{
			InterlockedDecrement(&runtime->active_workers);
			result = errno == 0 ? -ERROR_NOT_ENOUGH_MEMORY : -errno;
			break;
		}
		pool->thread_handles[created] = (HANDLE)thread_handle;
	}
	pool->worker_count = created;
	ck_net_runtime_submission_leave(runtime);
	if (created != worker_count)
	{
		if (created == 0)
		{
			CloseHandle(pool->callbacks_idle_event);
			free(pool->thread_handles);
			free(arguments);
			memset(pool, 0, sizeof(*pool));
		}
		return result;
	}
	return 0;
}


int ck_net_iocp_worker_pool_start(ck_net_iocp_worker_pool_t *pool,
		ck_net_runtime_t *runtime, DWORD worker_count,
		ck_net_iocp_dispatch_fn dispatch, void *context)
{
	return ck_net_iocp_worker_pool_start_internal(pool, runtime, worker_count,
			dispatch, context, NULL);
}

#if defined(CKARTA_TEST_BUILD)
int ck_net_iocp_worker_pool_test_start(ck_net_iocp_worker_pool_t *pool,
		ck_net_runtime_t *runtime, DWORD worker_count,
		ck_net_iocp_dispatch_fn dispatch, void *context,
		HANDLE worker_start_gate)
{
	if (worker_start_gate == NULL)
	{
		return -ERROR_INVALID_PARAMETER;
	}
	return ck_net_iocp_worker_pool_start_internal(pool, runtime, worker_count,
			dispatch, context, worker_start_gate);
}
#endif

int ck_net_iocp_worker_pool_stop(ck_net_iocp_worker_pool_t *pool)
{
	DWORD error;
	DWORD index;
	LONG callback_error;

	if (pool == NULL || !pool->initialized || pool->runtime == NULL)
	{
		return -ERROR_INVALID_PARAMETER;
	}
	if (InterlockedCompareExchange(&pool->runtime->shutting_down, 0, 0) == 0
			|| InterlockedCompareExchange(&pool->runtime->active_submitters,
					0, 0) != 0
			|| InterlockedCompareExchange(&pool->runtime->outstanding_operations,
					0, 0) != 0
			|| InterlockedCompareExchange(&pool->runtime->open_sockets, 0, 0) != 0
			|| InterlockedCompareExchange(&pool->runtime->active_listeners,
					0, 0) != 0
			|| InterlockedCompareExchange(&pool->runtime->active_connections,
					0, 0) != 0)
	{
		return -ERROR_BUSY;
	}

	if (WaitForSingleObject(pool->callbacks_idle_event, INFINITE)
			!= WAIT_OBJECT_0
			|| InterlockedCompareExchange(&pool->active_callbacks, 0, 0) != 0)
	{
		return -ERROR_BUSY;
	}

	while (pool->stop_packets_posted < pool->worker_count)
	{
		if (!PostQueuedCompletionStatus(pool->runtime->completion_port, 0,
				CK_NET_IOCP_STOP_COMPLETION_KEY, NULL))
		{
			error = GetLastError();
			return -(int)(error == ERROR_SUCCESS ? ERROR_GEN_FAILURE : error);
		}
		pool->stop_packets_posted++;
	}

	if (WaitForMultipleObjects(pool->worker_count, pool->thread_handles,
			TRUE, INFINITE) != WAIT_OBJECT_0)
	{
		error = GetLastError();
		return -(int)(error == ERROR_SUCCESS ? ERROR_GEN_FAILURE : error);
	}

	for (index = 0; index < pool->worker_count; index++)
	{
		if (pool->thread_handles[index] != NULL
				&& !CloseHandle(pool->thread_handles[index]))
		{
			error = GetLastError();
			ck_net_iocp_worker_record_error(pool,
					(error == ERROR_SUCCESS ? ERROR_GEN_FAILURE : error));
		}
	}
	if (pool->callbacks_idle_event != NULL
			&& !CloseHandle(pool->callbacks_idle_event))
	{
		error = GetLastError();
		ck_net_iocp_worker_record_error(pool,
				(error == ERROR_SUCCESS ? ERROR_GEN_FAILURE : error));
	}
	callback_error = InterlockedCompareExchange(&pool->first_error, 0, 0);
	free(pool->thread_handles);
	free(pool->worker_arguments);
	memset(pool, 0, sizeof(*pool));
	return callback_error == 0 ? 0 : -(int)callback_error;
}


DWORD ck_net_iocp_worker_pool_error(
		const ck_net_iocp_worker_pool_t *pool)
{
	return pool == NULL ? ERROR_INVALID_PARAMETER
			: (DWORD)InterlockedCompareExchange(
					(volatile LONG *)&pool->first_error, 0, 0);
}
