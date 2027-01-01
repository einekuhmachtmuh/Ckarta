#ifndef CKARTA_NET_IOCP_ACCEPT_DISPATCH_H
#define CKARTA_NET_IOCP_ACCEPT_DISPATCH_H

#include "ck_iocp_worker.h"
#include "ck_iocp_connection_registry.h"

typedef int (*ck_net_accept_publish_fn)(
		void *context, const ck_net_connection_handle_t *handle);

typedef enum ck_net_accept_dispatch_state
{
	CK_NET_ACCEPT_DISPATCH_READY = 0,
	CK_NET_ACCEPT_DISPATCH_RUNNING = 1,
	CK_NET_ACCEPT_DISPATCH_STOPPING = 2,
	CK_NET_ACCEPT_DISPATCH_FAILED = 3
} ck_net_accept_dispatch_state_t;

typedef enum ck_net_accept_cleanup_kind
{
	CK_NET_ACCEPT_CLEANUP_NONE = 0,
	CK_NET_ACCEPT_CLEANUP_SOCKET = 1,
	CK_NET_ACCEPT_CLEANUP_CONNECTION = 2,
	CK_NET_ACCEPT_CLEANUP_HANDLE = 3
} ck_net_accept_cleanup_kind_t;

#define CK_NET_ACCEPT_DISPATCH_RETRY_INITIAL_DELAY_MS 1U
#define CK_NET_ACCEPT_DISPATCH_RETRY_MAX_DELAY_MS 64U

typedef struct ck_net_iocp_accept_dispatch
{
	ck_net_runtime_t *runtime;
	ck_net_listener_t *listener;
	ck_net_connection_registry_t *registry;
	ck_net_accept_publish_fn publish;
	void *publish_context;
	ck_net_iocp_dispatch_fn fallback;
	void *fallback_context;
	CRITICAL_SECTION lock;
	HANDLE idle_event;
	PTP_TIMER retry_timer;
	DWORD retry_delay_ms;
	DWORD listener_index;
	volatile LONG active_accept_callbacks;
	volatile LONG first_error;
	ck_net_accept_cleanup_kind_t cleanup_kind;
	SOCKET cleanup_socket;
	ck_net_connection_t *cleanup_connection;
	ck_net_connection_handle_t cleanup_handle;
	ck_net_connection_handle_t pending_publish_handle;
	int pending_publish;
	int publish_retry_in_progress;
	int cleanup_in_progress;
	int accept_pending;
	ck_net_accept_dispatch_state_t state;
	int initialized;
} ck_net_iocp_accept_dispatch_t;

/*
 * Borrows listener/registry/runtime, all of which must already be initialized
 * for the same runtime and outlive this object. Storage must be zeroed first
 * and its address must remain stable from init through destroy.
 * The notifier receives a value-only handle: return zero only after accepting
 * it into a bounded queue; on error, do not retain it. The callback runs
 * inside runtime admission, so begin_shutdown waits for it to return. It must
 * be a bounded nonblocking enqueue; it must not call JNI or Servlet code,
 * or call stop() on this dispatcher (stop waits for timer-callback quiescence).
 * Return -ERROR_BUSY only for transient try-lock contention. The dispatcher
 * retains one deferred handle per listener and pauses new AcceptEx while a
 * per-dispatcher one-shot timer retries publication with bounded backoff.
 * stop() disarms the timer and waits for every queued/running timer callback
 * before closing the listener. Shutdown cleanup retires any untransferred
 * handle after the dispatcher has stopped and runtime admission is closed.
 */
int ck_net_iocp_accept_dispatch_init(
		ck_net_iocp_accept_dispatch_t *dispatch,
		ck_net_listener_t *listener,
		ck_net_connection_registry_t *registry,
		ck_net_accept_publish_fn publish,
		void *publish_context,
		ck_net_iocp_dispatch_fn fallback,
		void *fallback_context);

/*
 * Set the immutable context-set listener index associated with this accept
 * route. Call only while READY, before start(); zero is the default index.
 */
int ck_net_iocp_accept_dispatch_set_listener_index(
		ck_net_iocp_accept_dispatch_t *dispatch, DWORD listener_index);

/* Posts one AcceptEx. Use completion() as the worker-pool dispatch callback. */
int ck_net_iocp_accept_dispatch_start(
		ck_net_iocp_accept_dispatch_t *dispatch);

/* Routes this listener's ACCEPT completions; forwards other kinds and foreign
 * listener completions to fallback. A shared IOCP with multiple listeners
 * must provide a router fallback for correct owner dispatch. */
int ck_net_iocp_accept_dispatch_completion(
		void *context, const ck_net_iocp_completion_t *completion);

/*
 * Stop admission before ck_net_runtime_begin_shutdown(): sets STOPPING and closes
 * the listener so in-flight ACCEPT callbacks can observe the stop before a
 * later WSAESHUTDOWN publication rejection. After every dispatcher is
 * stopped, close runtime admission, then wait for idle and retry cleanup.
 */
int ck_net_iocp_accept_dispatch_stop(
		ck_net_iocp_accept_dispatch_t *dispatch);

/*
 * Waits for the pending AcceptEx and all active ACCEPT/retry callbacks to
 * retire, including a retry callback's next-AcceptEx submission attempt.
 * A queued but not yet started timer callback is not covered; stop() is
 * required to quiesce the timer before dispatch destruction.
 */
int ck_net_iocp_accept_dispatch_wait_idle(
		ck_net_iocp_accept_dispatch_t *dispatch, DWORD timeout_ms);

/*
 * Retries retained cleanup resources. After stop and wait_idle, this also
 * retires a deferred publish handle that was never transferred to the notifier.
 */
int ck_net_iocp_accept_dispatch_retry_cleanup(
		ck_net_iocp_accept_dispatch_t *dispatch);

DWORD ck_net_iocp_accept_dispatch_error(
		const ck_net_iocp_accept_dispatch_t *dispatch);

/*
 * Requires stop (which quiesces timer callbacks), wait_idle, successful
 * cleanup, and external quiescence: every worker capable of invoking
 * completion() must have been joined.
 */
int ck_net_iocp_accept_dispatch_destroy(
		ck_net_iocp_accept_dispatch_t *dispatch);

#endif
