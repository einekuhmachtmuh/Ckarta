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
 * Before run(), stop admitting new external protocol/consumer API callers.
 * Register each TLS/HTTP ingress owner with register_tls_http_ingress(); register
 * standalone TLS transports with register_tls_transport(). Never register an
 * ingress owner's embedded transport separately. The caller relinquishes
 * teardown ownership after successful registration. Existing request/body
 * borrowers may release/ack after the first run() marks their protocol owner
 * closing and returns BUSY; ingress calls must remain externally serialized
 * with run(). Exclude event waiters and other API entrants before reclamation.
 * Every active listener must be in the sealed router, and each dispatcher must
 * publish accepted handles to the supplied consumer. No borrowed component may
 * be independently destroyed or mutated.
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
 * Transfer exclusive shutdown ownership of one started TLS/HTTP ingress
 * owner before the first run(). On success, the caller must not independently
 * abort/destroy the owner or its embedded transport. The coordinator calls
 * ingress shutdown before generic TLS drain; if it returns BUSY for an exposed
 * request/body borrow, the existing caller may release/ack that borrow while
 * serializing all ingress calls with run(). Do not separately register the
 * embedded transport.
 */
int ck_net_iocp_network_shutdown_register_tls_http_ingress(
		ck_net_iocp_network_shutdown_t *shutdown,
		ck_net_iocp_tls_http_ingress_t *owner);

/*
 * Retire one registered TLS/HTTP ingress owner while the process-wide
 * coordinator remains active. The caller must stop the owner's protocol loop
 * and quiesce its event waiters/API entrants before calling. BUSY and other
 * errors retain the table entry. Success shuts down and zeroes the owner,
 * clears its table slot, and transfers storage reclamation to the caller.
 * NOT_FOUND means this exact pointer is not registered. INVALID_STATE means
 * process-wide run() has already started.
 */
int ck_net_iocp_network_shutdown_unregister_tls_http_ingress(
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
