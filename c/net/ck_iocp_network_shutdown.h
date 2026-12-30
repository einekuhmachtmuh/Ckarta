#ifndef CKARTA_NET_IOCP_NETWORK_SHUTDOWN_H
#define CKARTA_NET_IOCP_NETWORK_SHUTDOWN_H

#include "ck_iocp_completion_router.h"

typedef struct ck_net_iocp_network_shutdown_route
{
	ck_net_listener_t *listener;
	ck_net_iocp_accept_dispatch_t *dispatch;
	int stop_complete;
	int cleanup_complete;
	int dispatch_destroyed;
	int listener_destroyed;
} ck_net_iocp_network_shutdown_route_t;

typedef struct ck_net_iocp_network_shutdown
{
	ck_net_runtime_t *runtime;
	ck_net_iocp_worker_pool_t *workers;
	ck_net_iocp_completion_router_t *router;
	ck_net_iocp_connection_consumer_t *consumer;
	ck_net_connection_registry_t *registry;
	ck_net_iocp_network_shutdown_route_t *routes;
	DWORD route_count;
	volatile LONG active_calls;
	volatile LONG first_error;
	int acceptors_stopped;
	int admission_closed;
	int acceptors_drained;
	int consumer_drained;
	int workers_stopped;
	int router_destroyed;
	int consumer_destroyed;
	int registry_destroyed;
	int runtime_destroyed;
	int complete;
	int initialized;
} ck_net_iocp_network_shutdown_t;

/*
 * Initializes a process-level shutdown owner for an already-running network
 * stack. The sealed router, worker pool, consumer, registry, listeners and
 * accept dispatchers are borrowed. The worker callback must be the router
 * callback, and every router route must belong to the supplied runtime and
 * registry. Storage must be zero-initialized.
 *
 * Before run(), the process must stop admitting new external consumer API
 * callers. Every active runtime listener must be registered in the sealed
 * router, and each dispatcher must publish accepted connections to the
 * supplied consumer. Any other runtime connection owner must be retired by
 * its owner before the coordinator can finish its global counter checks.
 * Existing body borrowers may still call ack_body() while drain is pending.
 * The coordinator owns teardown after initialization; do not destroy
 * or mutate any borrowed component independently.
 */
int ck_net_iocp_network_shutdown_init(
		ck_net_iocp_network_shutdown_t *shutdown,
		ck_net_runtime_t *runtime,
		ck_net_iocp_worker_pool_t *workers,
		ck_net_iocp_completion_router_t *router,
		ck_net_iocp_connection_consumer_t *consumer,
		ck_net_connection_registry_t *registry);

/*
 * Advances the shutdown state machine. Returns 0 only after every listener,
 * dispatcher, queued/active connection, consumer, registry, worker and runtime
 * has been retired. Returns -ERROR_BUSY while AcceptEx/connection completions
 * or consumer borrowers still need the live workers. Safe to retry.
 *
 * A nonzero router/dispatcher error fails closed and leaves the remaining
 * owners pinned for diagnosis; an unknown ACCEPT route may own a live
 * OVERLAPPED record that cannot be safely reclaimed by this coordinator.
 */
int ck_net_iocp_network_shutdown_run(
		ck_net_iocp_network_shutdown_t *shutdown);

DWORD ck_net_iocp_network_shutdown_error(
		const ck_net_iocp_network_shutdown_t *shutdown);

/* Release coordinator bookkeeping only after run() has completed teardown. */
int ck_net_iocp_network_shutdown_destroy(
		ck_net_iocp_network_shutdown_t *shutdown);

#endif
