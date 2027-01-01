#ifndef CKARTA_NET_IOCP_CONNECTION_CONSUMER_H
#define CKARTA_NET_IOCP_CONNECTION_CONSUMER_H

#include "ck_iocp_connection_registry.h"
#include "ck_iocp_http_input.h"
#include "ck_iocp_worker.h"

typedef struct ck_net_connection_consumer_item
{
	ck_net_connection_handle_t handle;
	ck_net_connection_lease_t lease;
	ck_net_connection_t *cleanup_connection;
} ck_net_connection_consumer_item_t;

typedef struct ck_net_connection_consumer_entry
{
	ck_net_connection_handle_t handle;
	ck_net_connection_lease_t lease;
	ck_net_http_input_t input;
	HANDLE input_event;
	ck_net_connection_t *cleanup_connection;
	LONG waiters;
	int active;
	int receive_pending;
	int closing;
} ck_net_connection_consumer_entry_t;

typedef struct ck_net_iocp_connection_consumer
{
	ck_net_runtime_t *runtime;
	ck_net_connection_registry_t *registry;
	ck_net_connection_consumer_item_t *items;
	ck_net_connection_consumer_entry_t *entries;
	CRITICAL_SECTION lock;
	HANDLE queued_event;
	DWORD capacity;
	DWORD head;
	DWORD count;
	volatile LONG active_callbacks;
	volatile LONG active_waiters;
	int shutting_down;
	int drain_in_progress;
	ck_net_iocp_dispatch_fn fallback;
	void *fallback_context;
	int initialized;
} ck_net_iocp_connection_consumer_t;

/*
 * The registry and runtime are borrowed and must outlive this consumer.
 * Capacity is fixed to the registry capacity. Storage must be zeroed.
 */
int ck_net_iocp_connection_consumer_init(
		ck_net_iocp_connection_consumer_t *consumer,
		ck_net_connection_registry_t *registry,
		ck_net_iocp_dispatch_fn fallback,
		void *fallback_context);

/*
 * Use as ck_net_accept_publish_fn. The accept dispatcher calls this while it
 * holds runtime admission. This callback acquires the registry lease before
 * placing {handle, lease} in the bounded queue, so a queued item remains
 * reclaimable after begin_shutdown closes new admission. It uses a try-lock
 * for queue insertion and performs no socket I/O or application callbacks.
 */
int ck_net_iocp_connection_consumer_publish(
		void *context, const ck_net_connection_handle_t *handle);

/*
 * Wait for queue availability only: 1 signalled, 0 timed out, negative error.
 * This does not wait for the accept notifier to return or for the dispatcher
 * to commit its pending-publication state transition.
 */
int ck_net_iocp_connection_consumer_wait_queued(
		ck_net_iocp_connection_consumer_t *consumer, DWORD timeout_ms);

/*
 * Move one queued lease into its slot and post the first WSARecv.
 * Returns 1 when a connection was installed, 0 when the queue is empty,
 * or a negative native error. A receive submission failure is stored in the
 * input adapter and is reported by next_input as TRANSPORT_ERROR.
 */
int ck_net_iocp_connection_consumer_accept_next(
		ck_net_iocp_connection_consumer_t *consumer,
		ck_net_connection_handle_t *handle);

/*
 * Transfer one queued registry lease and its AcceptEx listener index to a
 * protocol-specific owner without initializing HTTP input or posting
 * WSARecv. The caller provides zero-initialized lease storage and becomes
 * responsible for close, lease release, registry retirement and destruction.
 */
int ck_net_iocp_connection_consumer_take_next_for_listener(
		ck_net_iocp_connection_consumer_t *consumer,
		ck_net_connection_handle_t *handle,
		ck_net_connection_lease_t *lease,
		DWORD *listener_index);
/* Returns 1 when transferred, 0 when empty, or a negative native error. */

/* Compatibility form for callers that do not need listener provenance. */
int ck_net_iocp_connection_consumer_take_next(
		ck_net_iocp_connection_consumer_t *consumer,
		ck_net_connection_handle_t *handle,
		ck_net_connection_lease_t *lease);

/* Use as the accept dispatcher's fallback for this consumer's RECEIVE packets. */
int ck_net_iocp_connection_consumer_completion(
		void *context, const ck_net_iocp_completion_t *completion);

/*
 * Reads the connection's incremental HTTP input. NEED_RECEIVE posts one
 * tracked WSARecv if none is pending. The returned request/body pointers are
 * borrowed from this entry; BODY storage remains valid until ack_body.
 */
int ck_net_iocp_connection_consumer_next_input(
		ck_net_iocp_connection_consumer_t *consumer,
		const ck_net_connection_handle_t *handle,
		ck_net_http_input_event_t *event,
		const ck_http_request_t **request,
		const unsigned char **body_data,
		size_t *body_length,
		DWORD *transport_error);

int ck_net_iocp_connection_consumer_wait_input(
		ck_net_iocp_connection_consumer_t *consumer,
		const ck_net_connection_handle_t *handle,
		DWORD timeout_ms);

int ck_net_iocp_connection_consumer_ack_body(
		ck_net_iocp_connection_consumer_t *consumer,
		const ck_net_connection_handle_t *handle);
int ck_net_iocp_connection_consumer_next_request(
		ck_net_iocp_connection_consumer_t *consumer,
		const ck_net_connection_handle_t *handle);

/*
 * Close the socket and retire the handle. Returns -ERROR_BUSY while a RECEIVE,
 * body span, waiter, I/O result, or other registry lease remains. Retry after
 * those references have retired. The caller must stop using returned request
 * pointers before close.
 */
int ck_net_iocp_connection_consumer_close(
		ck_net_iocp_connection_consumer_t *consumer,
		const ck_net_connection_handle_t *handle);

/* Retire one not-yet-consumed queued connection without posting WSARecv. */
int ck_net_iocp_connection_consumer_discard_next(
		ck_net_iocp_connection_consumer_t *consumer);

/*
 * Begin retryable consumer drain after runtime admission is closed and all
 * runtime submitters have left. New publication/dequeue/waiters are rejected;
 * existing waiters are signalled, queued leases are discarded and active
 * entries are closed. Returns -ERROR_BUSY while I/O completions, body borrows
 * or waiters remain. Retry while network IOCP workers continue to run.
 * The caller must exclude new external consumer API entrants, except existing
 * wait_input waiters and ack_body calls needed to retire body spans.
 */
int ck_net_iocp_connection_consumer_drain(
		ck_net_iocp_connection_consumer_t *consumer);

/*
 * Requires an empty queue, all entries closed, all waiters/callbacks retired,
 * all worker threads joined, and external API-call quiescence.
 */
int ck_net_iocp_connection_consumer_destroy(
		ck_net_iocp_connection_consumer_t *consumer);

#endif
