#include "ck_iocp_accept_dispatch.h"

#include <stdlib.h>
#include <string.h>

static int ck_net_accept_dispatch_retry_publish(
		ck_net_iocp_accept_dispatch_t *dispatch);

static VOID CALLBACK ck_net_accept_dispatch_retry_timer_callback(
		PTP_CALLBACK_INSTANCE instance, PVOID context, PTP_TIMER timer);

static void ck_net_accept_dispatch_cancel_retry_locked(
		ck_net_iocp_accept_dispatch_t *dispatch)
{
	if (dispatch->retry_timer != NULL)
	{
		SetThreadpoolTimer(dispatch->retry_timer, NULL, 0, 0);
	}
	dispatch->retry_delay_ms = 0;
}

static void ck_net_accept_dispatch_schedule_retry_locked(
		ck_net_iocp_accept_dispatch_t *dispatch)
{
	ULARGE_INTEGER relative_due;
	FILETIME due_time;

	if (dispatch->state != CK_NET_ACCEPT_DISPATCH_RUNNING
			|| !dispatch->pending_publish || dispatch->retry_timer == NULL)
	{
		return;
	}
	if (dispatch->retry_delay_ms == 0)
	{
		dispatch->retry_delay_ms =
				CK_NET_ACCEPT_DISPATCH_RETRY_INITIAL_DELAY_MS;
	}
	else if (dispatch->retry_delay_ms
			< CK_NET_ACCEPT_DISPATCH_RETRY_MAX_DELAY_MS)
	{
		if (dispatch->retry_delay_ms
				> CK_NET_ACCEPT_DISPATCH_RETRY_MAX_DELAY_MS / 2U)
		{
			dispatch->retry_delay_ms =
					CK_NET_ACCEPT_DISPATCH_RETRY_MAX_DELAY_MS;
		}
		else
		{
			dispatch->retry_delay_ms *= 2U;
		}
	}

	/* A negative FILETIME is a relative due time in 100-ns units. */
	relative_due.QuadPart = (ULONGLONG)(-((LONGLONG)
			dispatch->retry_delay_ms * 10000LL));
	due_time.dwLowDateTime = relative_due.LowPart;
	due_time.dwHighDateTime = relative_due.HighPart;
	SetThreadpoolTimer(dispatch->retry_timer, &due_time, 0, 0);
}

static VOID CALLBACK ck_net_accept_dispatch_retry_timer_callback(
		PTP_CALLBACK_INSTANCE instance, PVOID context, PTP_TIMER timer)
{
	(void)instance;
	(void)timer;
	(void)ck_net_accept_dispatch_retry_publish(
			(ck_net_iocp_accept_dispatch_t *)context);
}

static void ck_net_accept_dispatch_record_error(
		ck_net_iocp_accept_dispatch_t *dispatch, DWORD error)
{
	if (error == ERROR_SUCCESS)
	{
		error = ERROR_GEN_FAILURE;
	}
	(void)InterlockedCompareExchange(&dispatch->first_error, (LONG)error, 0);
}

static void ck_net_accept_dispatch_set_idle_locked(
		ck_net_iocp_accept_dispatch_t *dispatch)
{
	if (!dispatch->accept_pending
			&& InterlockedCompareExchange(
					&dispatch->active_accept_callbacks, 0, 0) == 0)
	{
		(void)SetEvent(dispatch->idle_event);
	}
}

static int ck_net_accept_dispatch_is_stopping(
		ck_net_iocp_accept_dispatch_t *dispatch)
{
	int stopping;

	EnterCriticalSection(&dispatch->lock);
	stopping = dispatch->state == CK_NET_ACCEPT_DISPATCH_STOPPING
			|| InterlockedCompareExchange(&dispatch->runtime->shutting_down,
					0, 0) != 0;
	LeaveCriticalSection(&dispatch->lock);
	return stopping;
}

static void ck_net_accept_dispatch_fail(
		ck_net_iocp_accept_dispatch_t *dispatch, DWORD error)
{
	ck_net_accept_dispatch_record_error(dispatch, error);
	EnterCriticalSection(&dispatch->lock);
	if (dispatch->state == CK_NET_ACCEPT_DISPATCH_RUNNING)
	{
		dispatch->state = CK_NET_ACCEPT_DISPATCH_FAILED;
	}
	LeaveCriticalSection(&dispatch->lock);
}

static int ck_net_accept_dispatch_store_cleanup(
		ck_net_iocp_accept_dispatch_t *dispatch,
		ck_net_accept_cleanup_kind_t kind, const void *resource)
{
	int result = 0;

	EnterCriticalSection(&dispatch->lock);
	if (dispatch->cleanup_kind == CK_NET_ACCEPT_CLEANUP_NONE)
	{
		dispatch->cleanup_kind = kind;
		switch (kind)
		{
		case CK_NET_ACCEPT_CLEANUP_SOCKET:
			dispatch->cleanup_socket = *(const SOCKET *)resource;
			break;
		case CK_NET_ACCEPT_CLEANUP_CONNECTION:
			dispatch->cleanup_connection =
					*(ck_net_connection_t *const *)resource;
			break;
		case CK_NET_ACCEPT_CLEANUP_HANDLE:
			dispatch->cleanup_handle =
					*(const ck_net_connection_handle_t *)resource;
			break;
		default:
			result = -ERROR_INVALID_PARAMETER;
			break;
		}
	}
	else
	{
		result = -ERROR_BUSY;
	}
	LeaveCriticalSection(&dispatch->lock);
	if (result != 0)
	{
		ck_net_accept_dispatch_record_error(dispatch, (DWORD)(-result));
	}
	return result;
}

static int ck_net_accept_dispatch_cleanup_connection(
		ck_net_iocp_accept_dispatch_t *dispatch,
		ck_net_connection_t *connection)
{
	int result;

	if (connection == NULL)
	{
		return 0;
	}
	if (connection->initialized)
	{
		result = ck_net_connection_close(connection);
		if (result == 0)
		{
			result = ck_net_connection_destroy(connection);
		}
		if (result != 0)
		{
			int store_result = ck_net_accept_dispatch_store_cleanup(
					dispatch, CK_NET_ACCEPT_CLEANUP_CONNECTION, &connection);
			return store_result == 0 ? result : store_result;
		}
	}
	free(connection);
	return 0;
}

static int ck_net_accept_dispatch_close_socket(
		ck_net_iocp_accept_dispatch_t *dispatch, SOCKET *socket_value)
{
	int result;

	if (socket_value == NULL || *socket_value == INVALID_SOCKET)
	{
		return 0;
	}
	result = ck_net_socket_close(dispatch->runtime, socket_value);
	if (result != 0)
	{
		int store_result = ck_net_accept_dispatch_store_cleanup(
				dispatch, CK_NET_ACCEPT_CLEANUP_SOCKET, socket_value);
		return store_result == 0 ? result : store_result;
	}
	return 0;
}

static int ck_net_accept_dispatch_cleanup_handle(
		ck_net_iocp_accept_dispatch_t *dispatch,
		const ck_net_connection_handle_t *handle)
{
	ck_net_connection_t *connection = NULL;
	int result;

	result = ck_net_connection_registry_retire(dispatch->registry, handle,
			&connection);
	if (result != 0)
	{
		int store_result = ck_net_accept_dispatch_store_cleanup(
				dispatch, CK_NET_ACCEPT_CLEANUP_HANDLE, handle);
		return store_result == 0 ? result : store_result;
	}
	return ck_net_accept_dispatch_cleanup_connection(dispatch, connection);
}

static int ck_net_accept_dispatch_post_next(
		ck_net_iocp_accept_dispatch_t *dispatch)
{
	SOCKET unclosed_socket = INVALID_SOCKET;
	int result;
	int stopping;

	EnterCriticalSection(&dispatch->lock);
	if (dispatch->state != CK_NET_ACCEPT_DISPATCH_RUNNING)
	{
		LeaveCriticalSection(&dispatch->lock);
		return 0;
	}
	/* One deferred handle bounds unpublished accepted sockets per listener. */
	if (dispatch->pending_publish)
	{
		LeaveCriticalSection(&dispatch->lock);
		return 0;
	}
	if (dispatch->accept_pending)
	{
		LeaveCriticalSection(&dispatch->lock);
		return -ERROR_BUSY;
	}
	dispatch->accept_pending = 1;
	(void)ResetEvent(dispatch->idle_event);
	LeaveCriticalSection(&dispatch->lock);

	result = ck_net_listener_post_accept(dispatch->listener, &unclosed_socket);
	if (result == 0)
	{
		return 0;
	}
	if (unclosed_socket != INVALID_SOCKET)
	{
		int close_result = ck_net_accept_dispatch_close_socket(
				dispatch, &unclosed_socket);
		if (close_result != 0)
		{
			ck_net_accept_dispatch_record_error(dispatch,
					(DWORD)(-close_result));
		}
	}
	stopping = ck_net_accept_dispatch_is_stopping(dispatch)
			|| result == -WSAESHUTDOWN;
	EnterCriticalSection(&dispatch->lock);
	dispatch->accept_pending = 0;
	if (stopping)
	{
		dispatch->state = CK_NET_ACCEPT_DISPATCH_STOPPING;
	}
	else
	{
		dispatch->state = CK_NET_ACCEPT_DISPATCH_FAILED;
		ck_net_accept_dispatch_record_error(dispatch, (DWORD)(-result));
	}
	ck_net_accept_dispatch_set_idle_locked(dispatch);
	LeaveCriticalSection(&dispatch->lock);
	return stopping ? 0 : result;
}

int ck_net_iocp_accept_dispatch_init(
		ck_net_iocp_accept_dispatch_t *dispatch,
		ck_net_listener_t *listener,
		ck_net_connection_registry_t *registry,
		ck_net_accept_publish_fn publish,
		void *publish_context,
		ck_net_iocp_dispatch_fn fallback,
		void *fallback_context)
{
	if (dispatch == NULL || listener == NULL || registry == NULL
			|| publish == NULL || !listener->initialized
			|| !registry->initialized || listener->runtime == NULL
			|| listener->runtime != registry->runtime)
	{
		return -ERROR_INVALID_PARAMETER;
	}
	memset(dispatch, 0, sizeof(*dispatch));
	InitializeCriticalSection(&dispatch->lock);
	dispatch->idle_event = CreateEventW(NULL, TRUE, TRUE, NULL);
	if (dispatch->idle_event == NULL)
	{
		DWORD error = GetLastError();
		DeleteCriticalSection(&dispatch->lock);
		memset(dispatch, 0, sizeof(*dispatch));
		return -(int)(error == ERROR_SUCCESS ? ERROR_GEN_FAILURE : error);
	}
	dispatch->retry_timer = CreateThreadpoolTimer(
			ck_net_accept_dispatch_retry_timer_callback, dispatch, NULL);
	if (dispatch->retry_timer == NULL)
	{
		DWORD error = GetLastError();
		(void)CloseHandle(dispatch->idle_event);
		DeleteCriticalSection(&dispatch->lock);
		memset(dispatch, 0, sizeof(*dispatch));
		return -(int)(error == ERROR_SUCCESS ? ERROR_GEN_FAILURE : error);
	}
	dispatch->runtime = listener->runtime;
	dispatch->listener = listener;
	dispatch->registry = registry;
	dispatch->publish = publish;
	dispatch->publish_context = publish_context;
	dispatch->fallback = fallback;
	dispatch->fallback_context = fallback_context;
	dispatch->cleanup_socket = INVALID_SOCKET;
	dispatch->state = CK_NET_ACCEPT_DISPATCH_READY;
	dispatch->initialized = 1;
	return 0;
}

int ck_net_iocp_accept_dispatch_set_listener_index(
		ck_net_iocp_accept_dispatch_t *dispatch, DWORD listener_index)
{
	int result = 0;

	if (dispatch == NULL || !dispatch->initialized)
	{
		return -ERROR_INVALID_PARAMETER;
	}
	EnterCriticalSection(&dispatch->lock);
	if (dispatch->state != CK_NET_ACCEPT_DISPATCH_READY)
	{
		result = -ERROR_BUSY;
	}
	else
	{
		dispatch->listener_index = listener_index;
	}
	LeaveCriticalSection(&dispatch->lock);
	return result;
}

int ck_net_iocp_accept_dispatch_start(
		ck_net_iocp_accept_dispatch_t *dispatch)
{
	if (dispatch == NULL || !dispatch->initialized)
	{
		return -ERROR_INVALID_PARAMETER;
	}
	EnterCriticalSection(&dispatch->lock);
	if (dispatch->state != CK_NET_ACCEPT_DISPATCH_READY)
	{
		LeaveCriticalSection(&dispatch->lock);
		return -ERROR_BUSY;
	}
	dispatch->state = CK_NET_ACCEPT_DISPATCH_RUNNING;
	LeaveCriticalSection(&dispatch->lock);
	{
		int result = ck_net_accept_dispatch_post_next(dispatch);
		if (result == 0)
		{
			int stopped_without_pending_accept;
			EnterCriticalSection(&dispatch->lock);
			stopped_without_pending_accept =
					dispatch->state == CK_NET_ACCEPT_DISPATCH_STOPPING
					&& !dispatch->accept_pending;
			LeaveCriticalSection(&dispatch->lock);
			if (stopped_without_pending_accept
					&& InterlockedCompareExchange(
							&dispatch->runtime->shutting_down, 0, 0) != 0)
			{
				return -WSAESHUTDOWN;
			}
		}
		return result;
	}
}

static int ck_net_accept_dispatch_publish_socket(
		ck_net_iocp_accept_dispatch_t *dispatch, SOCKET accepted_socket)
{
	ck_net_connection_t *connection;
	ck_net_connection_handle_t handle;
	int result;

	connection = (ck_net_connection_t *)calloc(1, sizeof(*connection));
	if (connection == NULL)
	{
		result = -ERROR_NOT_ENOUGH_MEMORY;
		(void)ck_net_accept_dispatch_close_socket(dispatch, &accepted_socket);
		return result;
	}
	result = ck_net_connection_init(dispatch->runtime, connection,
			accepted_socket);
	if (result != 0)
	{
		(void)ck_net_accept_dispatch_close_socket(dispatch, &accepted_socket);
		free(connection);
		return result;
	}

	/* Stamp the route before publishing the connection to any consumer. */
	connection->listener_index = dispatch->listener_index;
	result = ck_net_connection_registry_publish(dispatch->registry,
			connection, &handle);
	if (result != 0)
	{
		int cleanup_result = ck_net_accept_dispatch_cleanup_connection(
				dispatch, connection);
		if (result == -WSAESHUTDOWN
				&& ck_net_accept_dispatch_is_stopping(dispatch)
				&& cleanup_result == 0)
		{
			return 0;
		}
		return cleanup_result == 0 ? result : cleanup_result;
	}

	/*
	 * Serialize the value-handle notification against runtime shutdown.
	 * If shutdown has already closed admission, retire the registry entry;
	 * otherwise begin_shutdown must wait until the bounded notifier returns.
	 */
	result = ck_net_runtime_submission_enter(dispatch->runtime);
	if (result != 0)
	{
		int cleanup_result = ck_net_accept_dispatch_cleanup_handle(
				dispatch, &handle);
		return cleanup_result == 0 ? result : cleanup_result;
	}
	result = dispatch->publish(dispatch->publish_context, &handle);
	ck_net_runtime_submission_leave(dispatch->runtime);
	if (result > 0)
	{
		result = -ERROR_INVALID_DATA;
	}
	if (result == -ERROR_BUSY)
	{
		int deferred = 0;

		/*
		 * The notifier contract gives ERROR_BUSY a precise meaning:
		 * transient try-lock contention. Keep this registry handle under
		 * dispatcher ownership and stop posting AcceptEx until it is
		 * published or shutdown transfers it to retry_cleanup().
		 */
		EnterCriticalSection(&dispatch->lock);
		if (dispatch->state == CK_NET_ACCEPT_DISPATCH_RUNNING
				&& InterlockedCompareExchange(
						&dispatch->runtime->shutting_down, 0, 0) == 0
				&& !dispatch->pending_publish
				&& dispatch->cleanup_kind == CK_NET_ACCEPT_CLEANUP_NONE)
		{
			dispatch->pending_publish_handle = handle;
			dispatch->pending_publish = 1;
			ck_net_accept_dispatch_schedule_retry_locked(dispatch);
			deferred = 1;
		}
		LeaveCriticalSection(&dispatch->lock);
		if (deferred)
		{
			return 0;
		}
	}
	if (result != 0)
	{
		int cleanup_result = ck_net_accept_dispatch_cleanup_handle(
				dispatch, &handle);
		return cleanup_result == 0 ? result : cleanup_result;
	}
	return 0;
}

static int ck_net_accept_dispatch_retry_publish(
		ck_net_iocp_accept_dispatch_t *dispatch)
{
	ck_net_connection_handle_t handle;
	int result;
	int post_next = 0;

	if (dispatch == NULL || !dispatch->initialized)
	{
		return -ERROR_INVALID_PARAMETER;
	}
	memset(&handle, 0, sizeof(handle));
	EnterCriticalSection(&dispatch->lock);
	if (!dispatch->pending_publish)
	{
		LeaveCriticalSection(&dispatch->lock);
		return 0;
	}
	if (dispatch->state != CK_NET_ACCEPT_DISPATCH_RUNNING)
	{
		LeaveCriticalSection(&dispatch->lock);
		return -WSAESHUTDOWN;
	}
	if (dispatch->publish_retry_in_progress
			|| InterlockedCompareExchange(
					&dispatch->active_accept_callbacks, 0, 0) != 0)
	{
		ck_net_accept_dispatch_schedule_retry_locked(dispatch);
		LeaveCriticalSection(&dispatch->lock);
		return -ERROR_BUSY;
	}
	dispatch->publish_retry_in_progress = 1;
	(void)ResetEvent(dispatch->idle_event);
	InterlockedIncrement(&dispatch->active_accept_callbacks);
	handle = dispatch->pending_publish_handle;
	LeaveCriticalSection(&dispatch->lock);

	/*
	 * Each attempt owns a fresh, short submission reservation. Never wait for
	 * a notifier lock while retaining admission; ERROR_BUSY leaves the exact
	 * same handle with this dispatcher for a later retry.
	 */
	result = ck_net_runtime_submission_enter(dispatch->runtime);
	if (result == 0)
	{
		result = dispatch->publish(dispatch->publish_context, &handle);
		ck_net_runtime_submission_leave(dispatch->runtime);
		if (result > 0)
		{
			result = -ERROR_INVALID_DATA;
		}
	}

	EnterCriticalSection(&dispatch->lock);
	if (result == 0)
	{
		dispatch->pending_publish = 0;
		memset(&dispatch->pending_publish_handle, 0,
				sizeof(dispatch->pending_publish_handle));
		ck_net_accept_dispatch_cancel_retry_locked(dispatch);
		post_next = dispatch->state == CK_NET_ACCEPT_DISPATCH_RUNNING;
	}
	else if (result == -ERROR_BUSY)
	{
		ck_net_accept_dispatch_schedule_retry_locked(dispatch);
	}
	else if (dispatch->state == CK_NET_ACCEPT_DISPATCH_RUNNING
			&& dispatch->cleanup_kind == CK_NET_ACCEPT_CLEANUP_NONE)
	{
		dispatch->cleanup_kind = CK_NET_ACCEPT_CLEANUP_HANDLE;
		dispatch->cleanup_handle = handle;
		dispatch->pending_publish = 0;
		memset(&dispatch->pending_publish_handle, 0,
				sizeof(dispatch->pending_publish_handle));
		dispatch->state = CK_NET_ACCEPT_DISPATCH_FAILED;
		ck_net_accept_dispatch_cancel_retry_locked(dispatch);
		ck_net_accept_dispatch_record_error(dispatch, (DWORD)(-result));
	}
	dispatch->publish_retry_in_progress = 0;
	LeaveCriticalSection(&dispatch->lock);

	/*
	 * Keep this retry callback active until the next AcceptEx submission has
	 * completed. Otherwise wait_idle() can observe the publication state as
	 * idle in the gap before post_next() reserves the next accept operation.
	 */
	if (result == 0 && post_next)
	{
		result = ck_net_accept_dispatch_post_next(dispatch);
	}

	EnterCriticalSection(&dispatch->lock);
	InterlockedDecrement(&dispatch->active_accept_callbacks);
	ck_net_accept_dispatch_set_idle_locked(dispatch);
	LeaveCriticalSection(&dispatch->lock);
	return result;
}

static int ck_net_accept_dispatch_accept_completion(
		ck_net_iocp_accept_dispatch_t *dispatch,
		const ck_net_iocp_completion_t *completion)
{
	ck_net_accept_operation_t *operation =
			(ck_net_accept_operation_t *)completion->overlapped;
	SOCKET accepted_socket = INVALID_SOCKET;
	DWORD completion_error = completion->error;
	int result;
	int stopping;
	int identity_error = 0;

	InterlockedIncrement(&dispatch->active_accept_callbacks);
	EnterCriticalSection(&dispatch->lock);
	if (dispatch->accept_pending)
	{
		dispatch->accept_pending = 0;
	}
	else
	{
		identity_error = 1;
	}
	LeaveCriticalSection(&dispatch->lock);

	if (completion->completion_key != (ULONG_PTR)dispatch->runtime)
	{
		identity_error = 1;
		completion_error = ERROR_INVALID_DATA;
	}
	result = ck_net_accept_retire(operation, completion_error, &accepted_socket);
	stopping = ck_net_accept_dispatch_is_stopping(dispatch);

	if (accepted_socket != INVALID_SOCKET && result != 0)
	{
		int close_result = ck_net_accept_dispatch_close_socket(
				dispatch, &accepted_socket);
		if (close_result != 0)
		{
			ck_net_accept_dispatch_fail(dispatch, (DWORD)(-close_result));
			result = close_result;
		}
	}

	if (identity_error)
	{
		if (accepted_socket != INVALID_SOCKET)
		{
			int close_result = ck_net_accept_dispatch_close_socket(
					dispatch, &accepted_socket);
			if (close_result != 0)
			{
				ck_net_accept_dispatch_record_error(dispatch,
						(DWORD)(-close_result));
			}
		}
		ck_net_accept_dispatch_fail(dispatch, ERROR_INVALID_DATA);
		result = -ERROR_INVALID_DATA;
	}
	else if (result < 0)
	{
		if (!stopping)
		{
			ck_net_accept_dispatch_fail(dispatch, (DWORD)(-result));
		}
		else
		{
			result = 0;
		}
	}
	else if (result == 1)
	{
		if (!stopping)
		{
			ck_net_accept_dispatch_fail(dispatch, ERROR_INVALID_DATA);
			result = -ERROR_INVALID_DATA;
		}
		else
		{
			result = 0;
		}
	}
	else if (accepted_socket == INVALID_SOCKET)
	{
		ck_net_accept_dispatch_fail(dispatch, ERROR_INVALID_DATA);
		result = -ERROR_INVALID_DATA;
	}
	else if (stopping)
	{
		/* A successful accept observed after shutdown is never published. */
		result = ck_net_accept_dispatch_close_socket(dispatch, &accepted_socket);
		if (result != 0)
		{
			ck_net_accept_dispatch_fail(dispatch, (DWORD)(-result));
		}
	}
	else
	{
		result = ck_net_accept_dispatch_publish_socket(dispatch, accepted_socket);
		accepted_socket = INVALID_SOCKET;
		if (result != 0 && !(result == -WSAESHUTDOWN
				&& ck_net_accept_dispatch_is_stopping(dispatch)))
		{
			ck_net_accept_dispatch_fail(dispatch, (DWORD)(-result));
		}
		else
		{
			result = ck_net_accept_dispatch_post_next(dispatch);
		}
	}

	InterlockedDecrement(&dispatch->active_accept_callbacks);
	EnterCriticalSection(&dispatch->lock);
	ck_net_accept_dispatch_set_idle_locked(dispatch);
	LeaveCriticalSection(&dispatch->lock);
	return result;
}

int ck_net_iocp_accept_dispatch_completion(
		void *context, const ck_net_iocp_completion_t *completion)
{
	ck_net_iocp_accept_dispatch_t *dispatch =
			(ck_net_iocp_accept_dispatch_t *)context;
	ck_net_operation_kind_t kind;
	ck_net_accept_operation_t *operation;

	if (dispatch == NULL || !dispatch->initialized || completion == NULL
			|| completion->overlapped == NULL)
	{
		return -ERROR_INVALID_PARAMETER;
	}
	if (ck_net_iocp_completion_kind(completion, &kind) != 0)
	{
		return -ERROR_INVALID_DATA;
	}
	if (kind != CK_NET_OPERATION_ACCEPT)
	{
		return dispatch->fallback == NULL ? -ERROR_NOT_SUPPORTED
				: dispatch->fallback(dispatch->fallback_context, completion);
	}

	operation = (ck_net_accept_operation_t *)completion->overlapped;
	if (operation->listener != dispatch->listener)
	{
		if (dispatch->fallback != NULL)
		{
			return dispatch->fallback(dispatch->fallback_context, completion);
		}
		/*
		 * A shared IOCP with multiple listeners must supply a fallback router.
		 * Without one, retire this valid operation through its recorded owner
		 * so the foreign OVERLAPPED/socket is not abandoned.
		 */
		if (operation->listener == NULL
				|| operation->listener->runtime != dispatch->runtime)
		{
			return -ERROR_INVALID_DATA;
		}
		{
			SOCKET orphan_socket = INVALID_SOCKET;
			(void)ck_net_accept_retire(operation, ERROR_INVALID_DATA,
					&orphan_socket);
			if (orphan_socket != INVALID_SOCKET)
			{
				(void)ck_net_accept_dispatch_close_socket(
						dispatch, &orphan_socket);
			}
			ck_net_accept_dispatch_fail(dispatch, ERROR_INVALID_DATA);
		}
		return -ERROR_INVALID_DATA;
	}
	return ck_net_accept_dispatch_accept_completion(dispatch, completion);
}

int ck_net_iocp_accept_dispatch_stop(
		ck_net_iocp_accept_dispatch_t *dispatch)
{
	int result;

	if (dispatch == NULL || !dispatch->initialized)
	{
		return -ERROR_INVALID_PARAMETER;
	}
	EnterCriticalSection(&dispatch->lock);
	dispatch->state = CK_NET_ACCEPT_DISPATCH_STOPPING;
	ck_net_accept_dispatch_cancel_retry_locked(dispatch);
	LeaveCriticalSection(&dispatch->lock);

	/*
	 * Disarming alone does not retire an already queued timer callback.
	 * Wait outside dispatch->lock so a callback that has started can observe
	 * STOPPING and return without rearming or posting another AcceptEx.
	 */
	if (dispatch->retry_timer != NULL)
	{
		WaitForThreadpoolTimerCallbacks(dispatch->retry_timer, TRUE);
	}

	result = ck_net_listener_close(dispatch->listener);
	if (result != 0)
	{
		ck_net_accept_dispatch_record_error(dispatch, (DWORD)(-result));
	}
	EnterCriticalSection(&dispatch->lock);
	ck_net_accept_dispatch_set_idle_locked(dispatch);
	LeaveCriticalSection(&dispatch->lock);
	return result;
}

int ck_net_iocp_accept_dispatch_wait_idle(
		ck_net_iocp_accept_dispatch_t *dispatch, DWORD timeout_ms)
{
	DWORD wait_result;

	if (dispatch == NULL || !dispatch->initialized)
	{
		return -ERROR_INVALID_PARAMETER;
	}
	wait_result = WaitForSingleObject(dispatch->idle_event, timeout_ms);
	if (wait_result == WAIT_OBJECT_0)
	{
		return 0;
	}
	if (wait_result == WAIT_TIMEOUT)
	{
		return -ERROR_TIMEOUT;
	}
	{
		DWORD error = GetLastError();
		return -(int)(error == ERROR_SUCCESS ? ERROR_GEN_FAILURE : error);
	}
}

int ck_net_iocp_accept_dispatch_retry_cleanup(
		ck_net_iocp_accept_dispatch_t *dispatch)
{
	ck_net_accept_cleanup_kind_t kind;
	ck_net_connection_handle_t handle;
	ck_net_connection_t *connection;
	SOCKET socket_value;
	int result = 0;
	DWORD wait_result;

	if (dispatch == NULL || !dispatch->initialized)
	{
		return -ERROR_INVALID_PARAMETER;
	}
	wait_result = WaitForSingleObject(dispatch->idle_event, 0);
	if (wait_result != WAIT_OBJECT_0)
	{
		return -ERROR_BUSY;
	}

	EnterCriticalSection(&dispatch->lock);
	if (dispatch->cleanup_in_progress || dispatch->publish_retry_in_progress)
	{
		LeaveCriticalSection(&dispatch->lock);
		return -ERROR_BUSY;
	}
	dispatch->cleanup_in_progress = 1;
	kind = dispatch->cleanup_kind;
	if (kind == CK_NET_ACCEPT_CLEANUP_NONE && dispatch->pending_publish)
	{
		if (dispatch->state == CK_NET_ACCEPT_DISPATCH_RUNNING)
		{
			dispatch->cleanup_in_progress = 0;
			LeaveCriticalSection(&dispatch->lock);
			return -ERROR_BUSY;
		}
		kind = CK_NET_ACCEPT_CLEANUP_HANDLE;
		handle = dispatch->pending_publish_handle;
		dispatch->pending_publish = 0;
		memset(&dispatch->pending_publish_handle, 0,
				sizeof(dispatch->pending_publish_handle));
	}
	else
	{
		handle = dispatch->cleanup_handle;
	}
	connection = dispatch->cleanup_connection;
	socket_value = dispatch->cleanup_socket;
	dispatch->cleanup_kind = CK_NET_ACCEPT_CLEANUP_NONE;
	dispatch->cleanup_connection = NULL;
	dispatch->cleanup_socket = INVALID_SOCKET;
	memset(&dispatch->cleanup_handle, 0, sizeof(dispatch->cleanup_handle));
	LeaveCriticalSection(&dispatch->lock);

	switch (kind)
	{
	case CK_NET_ACCEPT_CLEANUP_NONE:
		break;
	case CK_NET_ACCEPT_CLEANUP_SOCKET:
		result = ck_net_socket_close(dispatch->runtime, &socket_value);
		if (result != 0)
		{
			(void)ck_net_accept_dispatch_store_cleanup(dispatch,
					CK_NET_ACCEPT_CLEANUP_SOCKET, &socket_value);
		}
		break;
	case CK_NET_ACCEPT_CLEANUP_CONNECTION:
		result = ck_net_accept_dispatch_cleanup_connection(
				dispatch, connection);
		break;
	case CK_NET_ACCEPT_CLEANUP_HANDLE:
		connection = NULL;
		result = ck_net_connection_registry_retire(dispatch->registry,
				&handle, &connection);
		if (result != 0)
		{
			(void)ck_net_accept_dispatch_store_cleanup(dispatch,
					CK_NET_ACCEPT_CLEANUP_HANDLE, &handle);
		}
		else
		{
			result = ck_net_accept_dispatch_cleanup_connection(
					dispatch, connection);
		}
		break;
	default:
		result = -ERROR_INVALID_DATA;
		break;
	}

	EnterCriticalSection(&dispatch->lock);
	dispatch->cleanup_in_progress = 0;
	ck_net_accept_dispatch_set_idle_locked(dispatch);
	LeaveCriticalSection(&dispatch->lock);
	return result;
}

DWORD ck_net_iocp_accept_dispatch_error(
		const ck_net_iocp_accept_dispatch_t *dispatch)
{
	return dispatch == NULL ? ERROR_INVALID_PARAMETER
			: (DWORD)InterlockedCompareExchange(
					(volatile LONG *)&dispatch->first_error, 0, 0);
}

int ck_net_iocp_accept_dispatch_destroy(
		ck_net_iocp_accept_dispatch_t *dispatch)
{
	int busy;
	DWORD wait_result;

	if (dispatch == NULL || !dispatch->initialized)
	{
		return -ERROR_INVALID_PARAMETER;
	}
	wait_result = WaitForSingleObject(dispatch->idle_event, 0);
	if (wait_result != WAIT_OBJECT_0)
	{
		return -ERROR_BUSY;
	}
	EnterCriticalSection(&dispatch->lock);
	busy = dispatch->state != CK_NET_ACCEPT_DISPATCH_STOPPING
			|| dispatch->accept_pending || dispatch->cleanup_in_progress
			|| dispatch->cleanup_kind != CK_NET_ACCEPT_CLEANUP_NONE
			|| dispatch->pending_publish || dispatch->publish_retry_in_progress
			|| InterlockedCompareExchange(
					&dispatch->active_accept_callbacks, 0, 0) != 0;
	LeaveCriticalSection(&dispatch->lock);
	if (busy)
	{
		return -ERROR_BUSY;
	}
	EnterCriticalSection(&dispatch->lock);
	ck_net_accept_dispatch_cancel_retry_locked(dispatch);
	LeaveCriticalSection(&dispatch->lock);
	if (dispatch->retry_timer != NULL)
	{
		WaitForThreadpoolTimerCallbacks(dispatch->retry_timer, TRUE);
	}
	if (!CloseHandle(dispatch->idle_event))
	{
		DWORD error = GetLastError();
		return -(int)(error == ERROR_SUCCESS ? ERROR_GEN_FAILURE : error);
	}
	if (dispatch->retry_timer != NULL)
	{
		CloseThreadpoolTimer(dispatch->retry_timer);
		dispatch->retry_timer = NULL;
	}
	DeleteCriticalSection(&dispatch->lock);
	memset(dispatch, 0, sizeof(*dispatch));
	return 0;
}
