#ifndef CKARTA_NET_IOCP_NETWORK_SHUTDOWN_H
#define CKARTA_NET_IOCP_NETWORK_SHUTDOWN_H

#include "ck_iocp_completion_router.h"
#include "ck_iocp_tls_http_ingress.h"

typedef struct ck_net_iocp_network_shutdown_route
{
	ck_net_listener_t *listener;
	ck_net_iocp_accept_dispatch_t *dispatch;
	int stop_complete;
	int cleanup_complete;
	int dispatch_destroyed;
	int listener_destroyed;
} ck_net_iocp_network_shutdown_route_t;

typedef struct ck_net_iocp_network_shutdown_tls_owner
{
	ck_net_iocp_tls_transport_t *transport;
	ck_net_connection_handle_t handle;
	ck_net_connection_t *cleanup_connection;
	int abort_requested;
	int transport_destroyed;
	int connection_destroyed;
} ck_net_iocp_network_shutdown_tls_owner_t;

typedef struct ck_net_iocp_network_shutdown_protocol_owner
{
	ck_net_iocp_tls_http_ingress_t *owner;
	int shutdown_complete;
} ck_net_iocp_network_shutdown_protocol_owner_t;

typedef struct ck_net_iocp_network_shutdown
{
	ck_net_runtime_t *runtime;
	ck_net_iocp_worker_pool_t *workers;
	ck_net_iocp_completion_router_t *router;
	ck_net_iocp_connection_consumer_t *consumer;
	ck_net_connection_registry_t *registry;
	ck_net_iocp_network_shutdown_route_t *routes;
	ck_net_iocp_network_shutdown_tls_owner_t *tls_owners;
	ck_net_iocp_network_shutdown_protocol_owner_t *protocol_owners;
	DWORD route_count;
	DWORD tls_owner_count;
	DWORD tls_owner_capacity;
	DWORD protocol_owner_count;
	DWORD protocol_owner_capacity;
	volatile LONG active_calls;
	volatile LONG first_error;
	int run_started;
	int acceptors_stopped;
	int admission_closed;
	int acceptors_drained;
	int protocol_owners_drained;
	int tls_transports_drained;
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
 * Before run(), stop admitting new external protocol/consumer API callers and
 * register every TLS transport which has taken a lease out of the consumer
 * queue. The caller must then relinquish those transports to this coordinator.
 * Every active runtime listener must be registered in the sealed router, and
 * each dispatcher must publish new accepted handles to the supplied consumer.
 * The coordinator drains registered TLS owners before the remaining consumer
 * entries. Existing HTTP body borrowers may still call ack_body() while drain
 * is pending. No borrowed component may be independently destroyed or mutated.
 */
int ck_net_iocp_network_shutdown_init(
		ck_net_iocp_network_shutdown_t *shutdown,
		ck_net_runtime_t *runtime,
		ck_net_iocp_worker_pool_t *workers,
		ck_net_iocp_completion_router_t *router,
		ck_net_iocp_connection_consumer_t *consumer,
		ck_net_connection_registry_t *registry);

/*
 * Transfer exclusive shutdown ownership of one active per-connection TLS
 * transport to the coordinator. Call only after transport start and before
 * the first run(); duplicate transports/connections and late registration
 * are rejected. On success the caller must not use or destroy the transport.
 */
int ck_net_iocp_network_shutdown_register_tls_transport(
		ck_net_iocp_network_shutdown_t *shutdown,
		ck_net_iocp_tls_transport_t *transport);

/*
 * Transfer exclusive shutdown ownership of one TLS/HTTP ingress owner. Its
 * shutdown callback is driven before generic TLS transports so HTTP request
 * and BODY borrows are released before the embedded TLS transport/lease and
 * registry connection are retired. Do not separately register its transport.
 */
int ck_net_iocp_network_shutdown_register_tls_http_ingress(
		ck_net_iocp_network_shutdown_t *shutdown,
		ck_net_iocp_tls_http_ingress_t *owner);

/*
 * Advances the shutdown state machine. Returns 0 only after every listener,
 * dispatcher, registered TLS transport/connection, queued/active consumer
 * connection, consumer, registry, worker and runtime has been retired.
 * Returns -ERROR_BUSY while AcceptEx/connection completions, TLS callbacks,
 * or consumer borrowers still need the live workers. Safe to retry.
 *
 * A nonzero router/dispatcher/TLS teardown error fails closed and leaves the
 * remaining owners pinned for diagnosis; an unknown ACCEPT route may own a
 * live OVERLAPPED record that cannot be safely reclaimed by this coordinator.
 */
int ck_net_iocp_network_shutdown_run(
		ck_net_iocp_network_shutdown_t *shutdown);

DWORD ck_net_iocp_network_shutdown_error(
		const ck_net_iocp_network_shutdown_t *shutdown);

/* Release coordinator bookkeeping only after run() has completed teardown. */
int ck_net_iocp_network_shutdown_destroy(
		ck_net_iocp_network_shutdown_t *shutdown);

#endif
