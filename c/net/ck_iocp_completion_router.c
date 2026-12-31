#include "ck_iocp_completion_router.h"
#include "ck_iocp_connection.h"

#include <stdlib.h>
#include <string.h>

static void ck_net_iocp_completion_router_record_error(
		ck_net_iocp_completion_router_t *router, DWORD error)
{
	if (error == ERROR_SUCCESS)
	{
		error = ERROR_GEN_FAILURE;
	}
	(void)InterlockedCompareExchange(&router->first_error, (LONG)error, 0);
}

int ck_net_iocp_completion_router_init(
		ck_net_iocp_completion_router_t *router,
		ck_net_iocp_connection_consumer_t *consumer,
		DWORD listener_capacity)
{
	if (router == NULL || consumer == NULL || !consumer->initialized
			|| consumer->runtime == NULL || consumer->registry == NULL
			|| !consumer->runtime->initialized
			|| !consumer->registry->initialized
			|| consumer->registry->runtime != consumer->runtime
			|| consumer->fallback == NULL || listener_capacity == 0)
	{
		return -ERROR_INVALID_PARAMETER;
	}
	if (InterlockedCompareExchange(
			&consumer->runtime->shutting_down, 0, 0) != 0)
	{
		return -WSAESHUTDOWN;
	}

	memset(router, 0, sizeof(*router));
	router->routes = (ck_net_iocp_completion_route_t *)calloc(
			(size_t)listener_capacity, sizeof(*router->routes));
	if (router->routes == NULL)
	{
		return -ERROR_NOT_ENOUGH_MEMORY;
	}
	InitializeCriticalSection(&router->lock);
	router->runtime = consumer->runtime;
	router->registry = consumer->registry;
	router->consumer = consumer;
	router->route_capacity = listener_capacity;
	router->initialized = 1;
	return 0;
}

int ck_net_iocp_completion_router_register_accept_dispatch(
		ck_net_iocp_completion_router_t *router,
		ck_net_iocp_accept_dispatch_t *dispatch)
{
	DWORD index;
	int result = 0;
	int ready;

	if (router == NULL || !router->initialized || dispatch == NULL
			|| !dispatch->initialized || dispatch->listener == NULL
			|| dispatch->registry != router->registry
			|| dispatch->runtime != router->runtime
			|| !dispatch->listener->initialized
			|| dispatch->listener->runtime != router->runtime)
	{
		return -ERROR_INVALID_PARAMETER;
	}

	result = ck_net_runtime_submission_enter(router->runtime);
	if (result != 0)
	{
		return result;
	}
	EnterCriticalSection(&router->lock);
	if (router->sealed)
	{
		LeaveCriticalSection(&router->lock);
		ck_net_runtime_submission_leave(router->runtime);
		return -ERROR_BUSY;
	}

	for (index = 0; index < router->route_count; index++)
	{
		if (router->routes[index].listener == dispatch->listener
				|| router->routes[index].dispatch == dispatch)
		{
			result = -ERROR_ALREADY_EXISTS;
			break;
		}
	}
	if (result != 0)
	{
		LeaveCriticalSection(&router->lock);
		ck_net_runtime_submission_leave(router->runtime);
		return result;
	}
	if (router->route_count == router->route_capacity)
	{
		LeaveCriticalSection(&router->lock);
		ck_net_runtime_submission_leave(router->runtime);
		return -ERROR_BUSY;
	}

	/*
	 * Router lock -> dispatcher lock is the only nested order. Completion
	 * routing releases the router lock before calling a dispatcher.
	 */
	EnterCriticalSection(&dispatch->lock);
	ready = dispatch->state == CK_NET_ACCEPT_DISPATCH_READY
			&& !dispatch->accept_pending
			&& dispatch->cleanup_kind == CK_NET_ACCEPT_CLEANUP_NONE
			&& !dispatch->cleanup_in_progress;
	LeaveCriticalSection(&dispatch->lock);
	if (!ready)
	{
		LeaveCriticalSection(&router->lock);
		ck_net_runtime_submission_leave(router->runtime);
		return -ERROR_INVALID_STATE;
	}

	router->routes[router->route_count].listener = dispatch->listener;
	router->routes[router->route_count].dispatch = dispatch;
	router->route_count++;
	LeaveCriticalSection(&router->lock);
	ck_net_runtime_submission_leave(router->runtime);
	return 0;
}

int ck_net_iocp_completion_router_seal(
		ck_net_iocp_completion_router_t *router)
{
	DWORD index;

	if (router == NULL || !router->initialized)
	{
		return -ERROR_INVALID_PARAMETER;
	}
	{
		int admission_result = ck_net_runtime_submission_enter(router->runtime);
		if (admission_result != 0)
		{
			return admission_result;
		}
	}
	EnterCriticalSection(&router->lock);
	if (router->sealed || router->route_count == 0)
	{
		LeaveCriticalSection(&router->lock);
		ck_net_runtime_submission_leave(router->runtime);
		return -ERROR_INVALID_STATE;
	}

	for (index = 0; index < router->route_count; index++)
	{
		ck_net_iocp_accept_dispatch_t *dispatch =
				router->routes[index].dispatch;
		int ready;

		EnterCriticalSection(&dispatch->lock);
		ready = dispatch->state == CK_NET_ACCEPT_DISPATCH_READY
				&& !dispatch->accept_pending
				&& dispatch->cleanup_kind == CK_NET_ACCEPT_CLEANUP_NONE
				&& !dispatch->cleanup_in_progress;
		LeaveCriticalSection(&dispatch->lock);
		if (!ready)
		{
			LeaveCriticalSection(&router->lock);
			ck_net_runtime_submission_leave(router->runtime);
			return -ERROR_BUSY;
		}
	}
	router->sealed = 1;
	LeaveCriticalSection(&router->lock);
	ck_net_runtime_submission_leave(router->runtime);
	return 0;
}

int ck_net_iocp_completion_router_completion(
		void *context, const ck_net_iocp_completion_t *completion)
{
	ck_net_iocp_completion_router_t *router =
			(ck_net_iocp_completion_router_t *)context;
	ck_net_operation_kind_t kind;
	ck_net_iocp_accept_dispatch_t *dispatch = NULL;
	int result;

	if (router == NULL || !router->initialized || completion == NULL
			|| completion->overlapped == NULL)
	{
		return -ERROR_INVALID_PARAMETER;
	}

	InterlockedIncrement(&router->active_callbacks);
	EnterCriticalSection(&router->lock);
	if (!router->sealed)
	{
		LeaveCriticalSection(&router->lock);
		ck_net_iocp_completion_router_record_error(
				router, ERROR_NOT_READY);
		InterlockedDecrement(&router->active_callbacks);
		return -ERROR_NOT_READY;
	}
	LeaveCriticalSection(&router->lock);

	result = ck_net_iocp_completion_kind(completion, &kind);
	if (result != 0)
	{
		goto completion_exit;
	}

	if (kind == CK_NET_OPERATION_ACCEPT)
	{
		ck_net_accept_operation_t *operation =
				(ck_net_accept_operation_t *)completion->overlapped;
		ck_net_listener_t *listener = operation->listener;
		DWORD index;

		if (listener == NULL)
		{
			result = -ERROR_INVALID_DATA;
			goto completion_exit;
		}

		EnterCriticalSection(&router->lock);
		for (index = 0; index < router->route_count; index++)
		{
			if (router->routes[index].listener == listener)
			{
				dispatch = router->routes[index].dispatch;
				break;
			}
		}
		LeaveCriticalSection(&router->lock);

		if (dispatch == NULL)
		{
			/*
			 * Do not guess the owner or free an unregistered OVERLAPPED.
			 * The operation remains pinned; the process coordinator must
			 * treat this route-table violation as fatal and retain owners.
			 */
			result = -ERROR_NOT_FOUND;
			goto completion_exit;
		}
		result = ck_net_iocp_accept_dispatch_completion(dispatch, completion);
	}
	else if (kind == CK_NET_OPERATION_RECEIVE
			|| kind == CK_NET_OPERATION_SEND)
	{
		int handled = 0;

		result = ck_net_connection_dispatch_completion(completion, &handled);
		if (result == 0 && !handled)
		{
			result = ck_net_iocp_connection_consumer_completion(
					router->consumer, completion);
		}
	}
	else
	{
		result = -ERROR_INVALID_DATA;
	}

completion_exit:
	if (result < 0)
	{
		ck_net_iocp_completion_router_record_error(
				router, (DWORD)(-result));
	}
	InterlockedDecrement(&router->active_callbacks);
	return result;
}

DWORD ck_net_iocp_completion_router_error(
		const ck_net_iocp_completion_router_t *router)
{
	return router == NULL ? ERROR_INVALID_PARAMETER
			: (DWORD)InterlockedCompareExchange(
					(volatile LONG *)&router->first_error, 0, 0);
}

int ck_net_iocp_completion_router_destroy(
		ck_net_iocp_completion_router_t *router)
{
	DWORD index;
	int sealed;

	if (router == NULL || !router->initialized)
	{
		return -ERROR_INVALID_PARAMETER;
	}
	if (InterlockedCompareExchange(&router->active_callbacks, 0, 0) != 0)
	{
		return -ERROR_BUSY;
	}

	EnterCriticalSection(&router->lock);
	sealed = router->sealed;
	for (index = 0; index < router->route_count; index++)
	{
		ck_net_iocp_accept_dispatch_t *dispatch =
				router->routes[index].dispatch;
		int quiescent;

		EnterCriticalSection(&dispatch->lock);
		if (sealed)
		{
			quiescent = dispatch->state == CK_NET_ACCEPT_DISPATCH_STOPPING
					&& !dispatch->accept_pending
					&& dispatch->cleanup_kind == CK_NET_ACCEPT_CLEANUP_NONE
					&& !dispatch->cleanup_in_progress
					&& InterlockedCompareExchange(
							&dispatch->active_accept_callbacks, 0, 0) == 0;
		}
		else
		{
			quiescent = dispatch->state == CK_NET_ACCEPT_DISPATCH_READY
					&& !dispatch->accept_pending
					&& dispatch->cleanup_kind == CK_NET_ACCEPT_CLEANUP_NONE
					&& !dispatch->cleanup_in_progress
					&& InterlockedCompareExchange(
							&dispatch->active_accept_callbacks, 0, 0) == 0;
		}
		LeaveCriticalSection(&dispatch->lock);
		if (!quiescent || WaitForSingleObject(dispatch->idle_event, 0)
				!= WAIT_OBJECT_0)
		{
			LeaveCriticalSection(&router->lock);
			return -ERROR_BUSY;
		}
	}
	router->initialized = 0;
	LeaveCriticalSection(&router->lock);

	free(router->routes);
	DeleteCriticalSection(&router->lock);
	memset(router, 0, sizeof(*router));
	return 0;
}
