#include "ck_iocp_network_shutdown.h"

#include <stdlib.h>
#include <string.h>

static void ck_net_network_shutdown_record_error(
		ck_net_iocp_network_shutdown_t *shutdown, DWORD error)
{
	if (error == ERROR_SUCCESS)
	{
		error = ERROR_GEN_FAILURE;
	}
	(void)InterlockedCompareExchange(&shutdown->first_error,
			(LONG)error, 0);
}

static int ck_net_network_shutdown_runtime_is_drained(
		const ck_net_runtime_t *runtime)
{
	return InterlockedCompareExchange(
			(volatile LONG *)&runtime->active_submitters, 0, 0) == 0
			&& InterlockedCompareExchange(
					(volatile LONG *)&runtime->outstanding_operations, 0, 0) == 0
			&& InterlockedCompareExchange(
					(volatile LONG *)&runtime->open_sockets, 0, 0) == 0
			&& InterlockedCompareExchange(
					(volatile LONG *)&runtime->active_connections, 0, 0) == 0;
}

int ck_net_iocp_network_shutdown_init(
		ck_net_iocp_network_shutdown_t *shutdown,
		ck_net_runtime_t *runtime,
		ck_net_iocp_worker_pool_t *workers,
		ck_net_iocp_completion_router_t *router,
		ck_net_iocp_connection_consumer_t *consumer,
		ck_net_connection_registry_t *registry)
{
	DWORD index;
	DWORD route_count;

	if (shutdown == NULL || runtime == NULL || workers == NULL
			|| router == NULL || consumer == NULL || registry == NULL
			|| !runtime->initialized || !workers->initialized
			|| !router->initialized || !consumer->initialized
			|| !registry->initialized || workers->runtime != runtime
			|| router->runtime != runtime || router->registry != registry
			|| router->consumer != consumer || consumer->runtime != runtime
			|| consumer->registry != registry || registry->runtime != runtime
			|| consumer->capacity != registry->capacity
			|| workers->dispatch != ck_net_iocp_completion_router_completion
			|| workers->context != router || workers->worker_count == 0
			|| workers->thread_handles == NULL
			|| workers->callbacks_idle_event == NULL)
	{
		return -ERROR_INVALID_PARAMETER;
	}
	if (InterlockedCompareExchange(&runtime->shutting_down, 0, 0) != 0)
	{
		return -WSAESHUTDOWN;
	}
	if (InterlockedCompareExchange(&runtime->active_workers, 0, 0)
			!= (LONG)workers->worker_count)
	{
		return -ERROR_INVALID_STATE;
	}
	if (ck_net_iocp_completion_router_error(router) != ERROR_SUCCESS)
	{
		return -(int)ck_net_iocp_completion_router_error(router);
	}

	EnterCriticalSection(&router->lock);
	if (!router->sealed || router->route_count == 0
			|| router->route_count > router->route_capacity)
	{
		LeaveCriticalSection(&router->lock);
		return -ERROR_INVALID_STATE;
	}
	route_count = router->route_count;
	if (InterlockedCompareExchange(&runtime->active_listeners, 0, 0)
			!= (LONG)route_count)
	{
		LeaveCriticalSection(&router->lock);
		return -ERROR_INVALID_STATE;
	}
	memset(shutdown, 0, sizeof(*shutdown));
	shutdown->routes =
			(ck_net_iocp_network_shutdown_route_t *)calloc(route_count,
					sizeof(*shutdown->routes));
	if (shutdown->routes == NULL)
	{
		LeaveCriticalSection(&router->lock);
		return -ERROR_NOT_ENOUGH_MEMORY;
	}
	for (index = 0; index < route_count; index++)
	{
		shutdown->routes[index].listener = router->routes[index].listener;
		shutdown->routes[index].dispatch = router->routes[index].dispatch;
	}
	LeaveCriticalSection(&router->lock);

	for (index = 0; index < route_count; index++)
	{
		ck_net_listener_t *listener = shutdown->routes[index].listener;
		ck_net_iocp_accept_dispatch_t *dispatch =
				shutdown->routes[index].dispatch;
		int valid;

		if (listener == NULL || dispatch == NULL || !listener->initialized
				|| !dispatch->initialized)
		{
			free(shutdown->routes);
			memset(shutdown, 0, sizeof(*shutdown));
			return -ERROR_INVALID_STATE;
		}
		EnterCriticalSection(&dispatch->lock);
		valid = listener->runtime == runtime
				&& dispatch->runtime == runtime
				&& dispatch->registry == registry
				&& dispatch->listener == listener
				&& dispatch->publish
						== ck_net_iocp_connection_consumer_publish
				&& dispatch->publish_context == consumer
				&& dispatch->state == CK_NET_ACCEPT_DISPATCH_RUNNING;
		LeaveCriticalSection(&dispatch->lock);
		if (!valid)
		{
			free(shutdown->routes);
			memset(shutdown, 0, sizeof(*shutdown));
			return -ERROR_INVALID_STATE;
		}
	}

	shutdown->tls_owners =
			(ck_net_iocp_network_shutdown_tls_owner_t *)calloc(
					registry->capacity, sizeof(*shutdown->tls_owners));
	if (shutdown->tls_owners == NULL)
	{
		free(shutdown->routes);
		memset(shutdown, 0, sizeof(*shutdown));
		return -ERROR_NOT_ENOUGH_MEMORY;
	}
	shutdown->tls_owner_capacity = registry->capacity;
	shutdown->protocol_owners =
			(ck_net_iocp_network_shutdown_protocol_owner_t *)calloc(
					registry->capacity, sizeof(*shutdown->protocol_owners));
	if (shutdown->protocol_owners == NULL)
	{
		free(shutdown->tls_owners);
		free(shutdown->routes);
		memset(shutdown, 0, sizeof(*shutdown));
		return -ERROR_NOT_ENOUGH_MEMORY;
	}
	shutdown->protocol_owner_capacity = registry->capacity;
	shutdown->runtime = runtime;
	shutdown->workers = workers;
	shutdown->router = router;
	shutdown->consumer = consumer;
	shutdown->registry = registry;
	shutdown->route_count = route_count;
	shutdown->initialized = 1;
	return 0;
}

static int ck_net_network_shutdown_stop_acceptor_admission(
		ck_net_iocp_network_shutdown_t *shutdown)
{
	DWORD index;
	int first_error = 0;

	/*
	 * Set every dispatcher to STOPPING and close every listening socket
	 * before closing runtime admission. An ACCEPT callback which is already
	 * publishing can then observe STOPPING and avoid treating the subsequent
	 * WSAESHUTDOWN admission rejection as an unexpected dispatcher failure.
	 */
	for (index = 0; index < shutdown->route_count; index++)
	{
		ck_net_iocp_network_shutdown_route_t *route =
				&shutdown->routes[index];
		int result;

		if (route->stop_complete)
		{
			continue;
		}
		result = ck_net_iocp_accept_dispatch_stop(route->dispatch);
		if (result == 0)
		{
			route->stop_complete = 1;
		}
		else if (first_error == 0)
		{
			first_error = result;
		}
	}
	return first_error;
}

static int ck_net_network_shutdown_wait_acceptors(
		ck_net_iocp_network_shutdown_t *shutdown)
{
	DWORD index;
	int pending = 0;

	{
		DWORD error = ck_net_iocp_completion_router_error(shutdown->router);
		if (error != ERROR_SUCCESS)
		{
			ck_net_network_shutdown_record_error(shutdown, error);
			return -(int)error;
		}
	}
	for (index = 0; index < shutdown->route_count; index++)
	{
		DWORD error = ck_net_iocp_accept_dispatch_error(
				shutdown->routes[index].dispatch);
		if (error != ERROR_SUCCESS)
		{
			ck_net_network_shutdown_record_error(shutdown, error);
			return -(int)error;
		}
	}

	for (index = 0; index < shutdown->route_count; index++)
	{
		ck_net_iocp_network_shutdown_route_t *route =
				&shutdown->routes[index];
		int result;

		result = ck_net_iocp_accept_dispatch_wait_idle(route->dispatch, 0);
		if (result == -ERROR_TIMEOUT)
		{
			pending = 1;
			continue;
		}
		if (result != 0)
		{
			return result;
		}

		if (!route->cleanup_complete)
		{
			result = ck_net_iocp_accept_dispatch_retry_cleanup(
					route->dispatch);
			if (result == -ERROR_BUSY)
			{
				pending = 1;
				continue;
			}
			if (result != 0)
			{
				return result;
			}
			route->cleanup_complete = 1;
		}
	}
	if (pending)
	{
		return -ERROR_BUSY;
	}

	for (index = 0; index < shutdown->route_count; index++)
	{
		DWORD error = ck_net_iocp_accept_dispatch_error(
				shutdown->routes[index].dispatch);
		if (error != ERROR_SUCCESS)
		{
			ck_net_network_shutdown_record_error(shutdown, error);
			return -(int)error;
		}
	}
	{
		DWORD error = ck_net_iocp_completion_router_error(shutdown->router);
		if (error != ERROR_SUCCESS)
		{
			ck_net_network_shutdown_record_error(shutdown, error);
			return -(int)error;
		}
	}
	return 0;
}

static int ck_net_network_shutdown_destroy_routes(
		ck_net_iocp_network_shutdown_t *shutdown)
{
	DWORD index;

	for (index = 0; index < shutdown->route_count; index++)
	{
		ck_net_iocp_network_shutdown_route_t *route =
				&shutdown->routes[index];
		int result;

		if (!route->dispatch_destroyed)
		{
			result = ck_net_iocp_accept_dispatch_destroy(route->dispatch);
			if (result != 0)
			{
				return result;
			}
			route->dispatch_destroyed = 1;
		}
		if (!route->listener_destroyed)
		{
			result = ck_net_listener_destroy(route->listener);
			if (result != 0)
			{
				return result;
			}
			route->listener_destroyed = 1;
		}
	}
	return 0;
}

int ck_net_iocp_network_shutdown_register_tls_transport(
		ck_net_iocp_network_shutdown_t *shutdown,
		ck_net_iocp_tls_transport_t *transport)
{
	ck_net_connection_t *connection;
	DWORD index;
	int valid;

	if (shutdown == NULL || transport == NULL)
	{
		return -ERROR_INVALID_PARAMETER;
	}
	if (InterlockedCompareExchange(&shutdown->active_calls, 1, 0) != 0)
	{
		return -ERROR_BUSY;
	}
	if (!shutdown->initialized || shutdown->run_started
			|| shutdown->acceptors_stopped || shutdown->admission_closed
			|| shutdown->acceptors_drained
			|| shutdown->tls_transports_drained || shutdown->complete
			|| shutdown->tls_owners == NULL
			|| shutdown->tls_owner_count >= shutdown->tls_owner_capacity)
	{
		InterlockedExchange(&shutdown->active_calls, 0);
		return -ERROR_INVALID_STATE;
	}
	if (!transport->initialized)
	{
		InterlockedExchange(&shutdown->active_calls, 0);
		return -ERROR_INVALID_PARAMETER;
	}

	EnterCriticalSection(&transport->lock);
	connection = transport->lease.connection;
	valid = transport->initialized && transport->lease.active
			&& transport->lease.registry == shutdown->registry
			&& connection != NULL
			&& transport->lease.slot_index < shutdown->registry->capacity
			&& transport->lease.generation != 0
			&& transport->state != CK_NET_TLS_TRANSPORT_READY
			&& transport->session.initialized
			&& connection->initialized
			&& connection->runtime == shutdown->runtime;
	if (valid)
	{
		EnterCriticalSection(&connection->lock);
		valid = connection->completion_handler
					== ck_net_iocp_tls_transport_completion
				&& connection->completion_handler_context == transport;
		LeaveCriticalSection(&connection->lock);
	}
	if (valid)
	{
		for (index = 0; index < shutdown->protocol_owner_count; index++)
		{
			ck_net_iocp_network_shutdown_protocol_owner_t *existing =
					&shutdown->protocol_owners[index];
			if (existing->owner != NULL
					&& (&existing->owner->transport == transport
					|| (existing->owner->handle.slot_index
							== transport->lease.slot_index
					&& existing->owner->handle.generation
							== transport->lease.generation)))
			{
				valid = 0;
				break;
			}
		}
	}
	if (valid)
	{
		for (index = 0; index < shutdown->tls_owner_count; index++)
		{
			ck_net_iocp_network_shutdown_tls_owner_t *existing =
					&shutdown->tls_owners[index];
			if (existing->transport == transport
					|| (existing->handle.slot_index
							== transport->lease.slot_index
					&& existing->handle.generation
							== transport->lease.generation))
			{
					valid = 0;
					break;
			}
		}
	}
	if (valid)
	{
		ck_net_iocp_network_shutdown_tls_owner_t *owner =
				&shutdown->tls_owners[shutdown->tls_owner_count];
		memset(owner, 0, sizeof(*owner));
		owner->transport = transport;
		owner->handle.slot_index = transport->lease.slot_index;
		owner->handle.generation = transport->lease.generation;
		shutdown->tls_owner_count++;
	}
	LeaveCriticalSection(&transport->lock);
	InterlockedExchange(&shutdown->active_calls, 0);
	return valid ? 0 : -ERROR_INVALID_STATE;
}


int ck_net_iocp_network_shutdown_register_tls_http_ingress(
		ck_net_iocp_network_shutdown_t *shutdown,
		ck_net_iocp_tls_http_ingress_t *owner)
{
	ck_net_connection_t *connection;
	ck_net_iocp_tls_transport_t *transport;
	DWORD index;
	DWORD slot_index;
	int valid;

	if (shutdown == NULL || owner == NULL)
	{
		return -ERROR_INVALID_PARAMETER;
	}
	if (InterlockedCompareExchange(&shutdown->active_calls, 1, 0) != 0)
	{
		return -ERROR_BUSY;
	}
	if (!shutdown->initialized || shutdown->run_started
			|| shutdown->acceptors_stopped || shutdown->admission_closed
			|| shutdown->acceptors_drained || shutdown->protocol_owners_drained
			|| shutdown->complete || shutdown->protocol_owners == NULL
			|| shutdown->protocol_owner_count
					> shutdown->protocol_owner_capacity
			|| !owner->initialized || owner->closing
			|| owner->registry != shutdown->registry
			|| !owner->transport.initialized)
	{
		InterlockedExchange(&shutdown->active_calls, 0);
		return -ERROR_INVALID_STATE;
	}

	transport = &owner->transport;
	EnterCriticalSection(&transport->lock);
	connection = transport->lease.connection;
	valid = transport->initialized && transport->lease.active
			&& transport->lease.registry == shutdown->registry
			&& connection != NULL
			&& transport->lease.slot_index < shutdown->registry->capacity
			&& transport->lease.generation != 0
			&& owner->handle.slot_index == transport->lease.slot_index
			&& owner->handle.generation == transport->lease.generation
			&& transport->state != CK_NET_TLS_TRANSPORT_READY
			&& transport->session.initialized
			&& connection->initialized
			&& connection->runtime == shutdown->runtime;
	if (valid)
	{
		EnterCriticalSection(&connection->lock);
		valid = connection->completion_handler
					== ck_net_iocp_tls_transport_completion
				&& connection->completion_handler_context == transport;
		LeaveCriticalSection(&connection->lock);
	}
	if (valid)
	{
		for (index = 0; index < shutdown->protocol_owner_count; index++)
		{
			ck_net_iocp_network_shutdown_protocol_owner_t *existing =
					&shutdown->protocol_owners[index];
			if (existing->owner != NULL
					&& (existing->owner == owner
					|| (existing->owner->handle.slot_index
							== owner->handle.slot_index
					&& existing->owner->handle.generation
							== owner->handle.generation)))
			{
				valid = 0;
				break;
			}
		}
	}
	if (valid)
	{
		for (index = 0; index < shutdown->tls_owner_count; index++)
		{
			ck_net_iocp_network_shutdown_tls_owner_t *existing =
					&shutdown->tls_owners[index];
			if (existing->transport == transport
					|| (existing->handle.slot_index == owner->handle.slot_index
					&& existing->handle.generation == owner->handle.generation))
			{
				valid = 0;
				break;
			}
		}
	}
	slot_index = shutdown->protocol_owner_count;
	if (valid)
	{
		for (index = 0; index < shutdown->protocol_owner_count; index++)
		{
			if (shutdown->protocol_owners[index].owner == NULL)
			{
				slot_index = index;
				break;
			}
		}
		if (slot_index == shutdown->protocol_owner_count)
		{
			if (shutdown->protocol_owner_count
					>= shutdown->protocol_owner_capacity)
			{
				valid = 0;
			}
			else
			{
				shutdown->protocol_owner_count++;
			}
		}
	}
	if (valid)
	{
		ck_net_iocp_network_shutdown_protocol_owner_t *entry =
				&shutdown->protocol_owners[slot_index];
		memset(entry, 0, sizeof(*entry));
		entry->owner = owner;
	}
	LeaveCriticalSection(&transport->lock);
	InterlockedExchange(&shutdown->active_calls, 0);
	return valid ? 0 : -ERROR_INVALID_STATE;
}

int ck_net_iocp_network_shutdown_unregister_tls_http_ingress(
		ck_net_iocp_network_shutdown_t *shutdown,
		ck_net_iocp_tls_http_ingress_t *owner)
{
	ck_net_iocp_network_shutdown_protocol_owner_t *entry = NULL;
	DWORD index;
	int result;

	if (shutdown == NULL || owner == NULL)
	{
		return -ERROR_INVALID_PARAMETER;
	}
	if (InterlockedCompareExchange(&shutdown->active_calls, 1, 0) != 0)
	{
		return -ERROR_BUSY;
	}
	if (!shutdown->initialized || shutdown->run_started
			|| shutdown->acceptors_stopped || shutdown->admission_closed
			|| shutdown->acceptors_drained || shutdown->protocol_owners_drained
			|| shutdown->complete || shutdown->protocol_owners == NULL)
	{
		result = -ERROR_INVALID_STATE;
		goto unregister_exit;
	}

	/*
	 * Compare the supplied address before dereferencing it. A pointer whose
	 * storage was reclaimed after a prior successful unregister is simply
	 * not a member of this table.
	 */
	for (index = 0; index < shutdown->protocol_owner_count; index++)
	{
		if (shutdown->protocol_owners[index].owner == owner)
		{
			entry = &shutdown->protocol_owners[index];
			break;
		}
	}
	if (entry == NULL)
	{
		result = -ERROR_NOT_FOUND;
		goto unregister_exit;
	}

	/*
	 * The exclusive coordinator gate excludes run/register/destroy. BUSY and
	 * all other errors retain the pointer; only success zeroes the owner.
	 */
	result = ck_net_iocp_tls_http_ingress_shutdown(entry->owner);
	if (result == 0)
	{
		entry->owner = NULL;
		entry->shutdown_complete = 1;
		while (shutdown->protocol_owner_count > 0
				&& shutdown->protocol_owners[
						shutdown->protocol_owner_count - 1U].owner == NULL)
		{
			shutdown->protocol_owner_count--;
		}
	}

unregister_exit:
	InterlockedExchange(&shutdown->active_calls, 0);
	return result;
}

static int ck_net_network_shutdown_drain_protocol_owners(
		ck_net_iocp_network_shutdown_t *shutdown)
{
	DWORD index;
	int pending = 0;

	for (index = 0; index < shutdown->protocol_owner_count; index++)
	{
		ck_net_iocp_network_shutdown_protocol_owner_t *entry =
				&shutdown->protocol_owners[index];
		int result;

		if (entry->owner == NULL || entry->shutdown_complete)
		{
			continue;
		}
		result = ck_net_iocp_tls_http_ingress_shutdown(entry->owner);
		if (result == -ERROR_BUSY)
		{
			pending = 1;
			continue;
		}
		if (result != 0)
		{
			ck_net_network_shutdown_record_error(shutdown,
					(DWORD)(-result));
			return result;
		}
		entry->owner = NULL;
		entry->shutdown_complete = 1;
	}
	if (pending)
	{
		return -ERROR_BUSY;
	}
	shutdown->protocol_owners_drained = 1;
	return 0;
}

static int ck_net_network_shutdown_drain_tls_transports(
		ck_net_iocp_network_shutdown_t *shutdown)
{
	DWORD index;
	int pending = 0;

	for (index = 0; index < shutdown->tls_owner_count; index++)
	{
		ck_net_iocp_network_shutdown_tls_owner_t *owner =
				&shutdown->tls_owners[index];
		int result;

		if (owner->connection_destroyed)
		{
			continue;
		}
		if (!owner->abort_requested)
		{
			result = ck_net_iocp_tls_transport_abort(owner->transport,
					ERROR_OPERATION_ABORTED,
					"network shutdown cancelled TLS transport");
			if (result == -ERROR_BUSY)
			{
				pending = 1;
				continue;
			}
			if (result != 0)
			{
				ck_net_network_shutdown_record_error(shutdown,
						(DWORD)(-result));
				return result;
			}
			owner->abort_requested = 1;
		}
		if (!owner->transport_destroyed)
		{
			result = ck_net_iocp_tls_transport_destroy(owner->transport);
			if (result == -ERROR_BUSY)
			{
				pending = 1;
				continue;
			}
			if (result != 0)
			{
				ck_net_network_shutdown_record_error(shutdown,
						(DWORD)(-result));
				return result;
			}
			owner->transport_destroyed = 1;
		}
		if (owner->cleanup_connection == NULL)
		{
			result = ck_net_connection_registry_retire(shutdown->registry,
					&owner->handle, &owner->cleanup_connection);
			if (result == -ERROR_BUSY)
			{
				pending = 1;
				continue;
			}
			if (result != 0)
			{
				ck_net_network_shutdown_record_error(shutdown,
						(DWORD)(-result));
				return result;
			}
		}
		result = ck_net_connection_destroy(owner->cleanup_connection);
		if (result == -ERROR_BUSY)
		{
			pending = 1;
			continue;
		}
		if (result != 0)
		{
			ck_net_network_shutdown_record_error(shutdown,
					(DWORD)(-result));
			return result;
		}
		free(owner->cleanup_connection);
		owner->cleanup_connection = NULL;
		owner->connection_destroyed = 1;
	}
	if (pending)
	{
		return -ERROR_BUSY;
	}
	shutdown->tls_transports_drained = 1;
	return 0;
}

int ck_net_iocp_network_shutdown_run(
		ck_net_iocp_network_shutdown_t *shutdown)
{
	int result = 0;
	LONG first_error;

	if (shutdown == NULL)
	{
		return -ERROR_INVALID_PARAMETER;
	}
	if (InterlockedCompareExchange(&shutdown->active_calls, 1, 0) != 0)
	{
		return -ERROR_BUSY;
	}
	if (!shutdown->initialized)
	{
		InterlockedExchange(&shutdown->active_calls, 0);
		return -ERROR_INVALID_PARAMETER;
	}
	if (shutdown->complete)
	{
		first_error = InterlockedCompareExchange(&shutdown->first_error, 0, 0);
		InterlockedExchange(&shutdown->active_calls, 0);
		return first_error == 0 ? 0 : -(int)first_error;
	}

	shutdown->run_started = 1;
	if (!shutdown->acceptors_stopped)
	{
		result = ck_net_network_shutdown_stop_acceptor_admission(shutdown);
		if (result != 0)
		{
			goto shutdown_exit;
		}
		shutdown->acceptors_stopped = 1;
	}

	if (!shutdown->admission_closed)
	{
		result = ck_net_runtime_begin_shutdown(shutdown->runtime);
		if (result != 0)
		{
			goto shutdown_exit;
		}
		shutdown->admission_closed = 1;
	}

	if (!shutdown->acceptors_drained)
	{
		result = ck_net_network_shutdown_wait_acceptors(shutdown);
		if (result != 0)
		{
			goto shutdown_exit;
		}
		shutdown->acceptors_drained = 1;
	}

	if (!shutdown->protocol_owners_drained)
	{
		result = ck_net_network_shutdown_drain_protocol_owners(shutdown);
		if (result != 0)
		{
			goto shutdown_exit;
		}
	}

	if (!shutdown->tls_transports_drained)
	{
		result = ck_net_network_shutdown_drain_tls_transports(shutdown);
		if (result != 0)
		{
			goto shutdown_exit;
		}
	}

	if (!shutdown->consumer_drained)
	{
		result = ck_net_iocp_connection_consumer_drain(shutdown->consumer);
		if (result != 0)
		{
			goto shutdown_exit;
		}
		shutdown->consumer_drained = 1;
	}

	if (!ck_net_network_shutdown_runtime_is_drained(shutdown->runtime))
	{
		result = -ERROR_BUSY;
		goto shutdown_exit;
	}

	/*
	 * Listener objects intentionally remain alive through worker join because
	 * each accept dispatcher borrows its listener. The listening SOCKET and
	 * every ACCEPT operation are already closed/retired, so the workers no
	 * longer need an active listener object to remain safe.
	 */
	if (!shutdown->workers_stopped)
	{
		result = ck_net_iocp_worker_pool_stop(shutdown->workers);
		if (shutdown->workers->initialized)
		{
			goto shutdown_exit;
		}
		shutdown->workers_stopped = 1;
		if (result != 0)
		{
			ck_net_network_shutdown_record_error(shutdown,
					(DWORD)(-result));
		}
	}
	if (InterlockedCompareExchange(
			&shutdown->runtime->active_workers, 0, 0) != 0)
	{
		result = -ERROR_BUSY;
		goto shutdown_exit;
	}

	if (!shutdown->router_destroyed)
	{
		result = ck_net_iocp_completion_router_destroy(shutdown->router);
		if (result != 0)
		{
			goto shutdown_exit;
		}
		shutdown->router_destroyed = 1;
	}

	result = ck_net_network_shutdown_destroy_routes(shutdown);
	if (result != 0)
	{
		goto shutdown_exit;
	}

	if (!shutdown->consumer_destroyed)
	{
		result = ck_net_iocp_connection_consumer_destroy(shutdown->consumer);
		if (result != 0)
		{
			goto shutdown_exit;
		}
		shutdown->consumer_destroyed = 1;
	}
	if (!shutdown->registry_destroyed)
	{
		result = ck_net_connection_registry_destroy(shutdown->registry);
		if (result != 0)
		{
			goto shutdown_exit;
		}
		shutdown->registry_destroyed = 1;
	}
	if (!shutdown->runtime_destroyed)
	{
		result = ck_net_runtime_destroy(shutdown->runtime);
		if (result != 0)
		{
			goto shutdown_exit;
		}
		shutdown->runtime_destroyed = 1;
	}

	shutdown->complete = 1;
	first_error = InterlockedCompareExchange(&shutdown->first_error, 0, 0);
	result = first_error == 0 ? 0 : -(int)first_error;

shutdown_exit:
	InterlockedExchange(&shutdown->active_calls, 0);
	return result;
}

DWORD ck_net_iocp_network_shutdown_error(
		const ck_net_iocp_network_shutdown_t *shutdown)
{
	return shutdown == NULL ? ERROR_INVALID_PARAMETER
			: (DWORD)InterlockedCompareExchange(
					(volatile LONG *)&shutdown->first_error, 0, 0);
}

int ck_net_iocp_network_shutdown_destroy(
		ck_net_iocp_network_shutdown_t *shutdown)
{
	if (shutdown == NULL)
	{
		return -ERROR_INVALID_PARAMETER;
	}
	if (InterlockedCompareExchange(&shutdown->active_calls, 1, 0) != 0)
	{
		return -ERROR_BUSY;
	}
	if (!shutdown->initialized)
	{
		InterlockedExchange(&shutdown->active_calls, 0);
		return -ERROR_INVALID_PARAMETER;
	}
	if (!shutdown->complete)
	{
		InterlockedExchange(&shutdown->active_calls, 0);
		return -ERROR_BUSY;
	}
	free(shutdown->routes);
	free(shutdown->tls_owners);
	free(shutdown->protocol_owners);
	memset(shutdown, 0, sizeof(*shutdown));
	return 0;
}
