#ifndef CKARTA_NET_IOCP_WORKER_H
#define CKARTA_NET_IOCP_WORKER_H

#include "ck_iocp_listener.h"

#define CK_NET_IOCP_STOP_COMPLETION_KEY ((ULONG_PTR)0x434B5354UL)

typedef int (*ck_net_iocp_dispatch_fn)(
		void *context, const ck_net_iocp_completion_t *completion);

typedef struct ck_net_iocp_worker_pool
{
	ck_net_runtime_t *runtime;
	HANDLE *thread_handles;
	void *worker_arguments;
	HANDLE callbacks_idle_event;
	DWORD worker_count;
	DWORD stop_packets_posted;
	volatile LONG active_callbacks;
	volatile LONG first_error;
	ck_net_iocp_dispatch_fn dispatch;
	void *context;
	int initialized;
} ck_net_iocp_worker_pool_t;

/*
 * Start a fixed native worker set on the runtime's network IOCP. The pool
 * only dispatches native completions; callbacks must retire the operation
 * before returning and must not run JNI or Servlet code on these workers.
 * If thread creation partially fails, the created workers remain owned by
 * pool and must be stopped after begin_shutdown and normal resource drain.
 */
int ck_net_iocp_worker_pool_start(ck_net_iocp_worker_pool_t *pool,
		ck_net_runtime_t *runtime, DWORD worker_count,
		ck_net_iocp_dispatch_fn dispatch, void *context);

#if defined(CKARTA_TEST_BUILD)
/* Hold a new worker before its first IOCP read for runtime-lifetime tests. */
int ck_net_iocp_worker_pool_test_start(ck_net_iocp_worker_pool_t *pool,
		ck_net_runtime_t *runtime, DWORD worker_count,
		ck_net_iocp_dispatch_fn dispatch, void *context,
		HANDLE worker_start_gate);
#endif

/*
 * Stop is fail-closed: runtime admission must be closed and every operation,
 * socket and connection must already be drained. Closed listener objects may
 * remain alive because accept dispatchers borrow them through worker join;
 * runtime_destroy remains responsible for requiring active_listeners == 0.
 * It posts one private stop packet per worker, joins all threads and releases
 * the pool.
 */
int ck_net_iocp_worker_pool_stop(ck_net_iocp_worker_pool_t *pool);

DWORD ck_net_iocp_worker_pool_error(
		const ck_net_iocp_worker_pool_t *pool);

#endif
