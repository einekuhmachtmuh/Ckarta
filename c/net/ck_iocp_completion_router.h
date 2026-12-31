#ifndef CKARTA_NET_IOCP_COMPLETION_ROUTER_H
#define CKARTA_NET_IOCP_COMPLETION_ROUTER_H

#include "ck_iocp_accept_dispatch.h"
#include "ck_iocp_connection_consumer.h"

typedef struct ck_net_iocp_completion_route
{
	ck_net_listener_t *listener;
	ck_net_iocp_accept_dispatch_t *dispatch;
} ck_net_iocp_completion_route_t;

typedef struct ck_net_iocp_completion_router
{
	ck_net_runtime_t *runtime;
	ck_net_connection_registry_t *registry;
	ck_net_iocp_connection_consumer_t *consumer;
	ck_net_iocp_completion_route_t *routes;
	CRITICAL_SECTION lock;
	DWORD route_capacity;
	DWORD route_count;
	volatile LONG active_callbacks;
	volatile LONG first_error;
	int sealed;
	int initialized;
} ck_net_iocp_completion_router_t;

/*
 * The router borrows the runtime, registry and shared consumer. The consumer
 * must provide a SEND fallback that retires/releases every SEND completion.
 * Storage must be zero-initialized and unused.
 */
int ck_net_iocp_completion_router_init(
		ck_net_iocp_completion_router_t *router,
		ck_net_iocp_connection_consumer_t *consumer,
		DWORD listener_capacity);

/*
 * Register every listener's READY accept dispatcher before sealing the
 * router or starting any AcceptEx operation/worker. Dispatchers must share
 * this router's runtime and registry. A listener may be registered once.
 */
int ck_net_iocp_completion_router_register_accept_dispatch(
		ck_net_iocp_completion_router_t *router,
		ck_net_iocp_accept_dispatch_t *dispatch);

/* Freeze the route table. Start the worker pool and listeners only afterward. */
int ck_net_iocp_completion_router_seal(
		ck_net_iocp_completion_router_t *router);

/*
 * Use as the single network worker-pool callback. ACCEPT is routed by the
 * listener pointer retained in its AcceptEx operation. RECEIVE/SEND first go
 * to a registered per-connection native transport handler under a connection
 * lifetime pin; when no handler is registered, the shared connection consumer
 * path and its required SEND fallback remain in force. All owners remain live
 * until workers are joined.
 */
int ck_net_iocp_completion_router_completion(
		void *context, const ck_net_iocp_completion_t *completion);

DWORD ck_net_iocp_completion_router_error(
		const ck_net_iocp_completion_router_t *router);

/*
 * A sealed router requires every registered dispatcher STOPPING and idle.
 * An unsealed router may be destroyed only while every registered dispatcher
 * remains READY and no ACCEPT has been posted. Both paths require zero active
 * callbacks and external quiescence: no worker/API caller may still enter.
 */
int ck_net_iocp_completion_router_destroy(
		ck_net_iocp_completion_router_t *router);

#endif
