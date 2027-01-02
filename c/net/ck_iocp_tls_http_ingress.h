#ifndef CKARTA_NET_IOCP_TLS_HTTP_INGRESS_H
#define CKARTA_NET_IOCP_TLS_HTTP_INGRESS_H

#include <stdint.h>

#include "ck_iocp_connection_consumer.h"
#include "ck_iocp_tls_transport.h"
#include "../http/ck_http_input.h"
#include "../http/ck_http_tls_authority.h"

struct ck_request;

#define CK_NET_TLS_HTTP_STAGING_CAPACITY (64U * 1024U)
#define CK_NET_TLS_HTTP_OWNER_MEMORY_RESERVATION_BYTES \
	((uint64_t)CK_NET_TLS_HTTP_STAGING_CAPACITY \
		+ (uint64_t)CK_NET_TLS_PLAINTEXT_CAPACITY)

typedef enum ck_net_tls_http_deadline_phase
{
	CK_NET_TLS_HTTP_DEADLINE_NONE = 0,
	CK_NET_TLS_HTTP_DEADLINE_HANDSHAKE = 1,
	CK_NET_TLS_HTTP_DEADLINE_HEADERS = 2,
	CK_NET_TLS_HTTP_DEADLINE_BODY_TOTAL = 3,
	CK_NET_TLS_HTTP_DEADLINE_BODY_IDLE = 4,
	CK_NET_TLS_HTTP_DEADLINE_KEEP_ALIVE = 5
} ck_net_tls_http_deadline_phase_t;

typedef struct ck_net_tls_http_ingress_policy
{
	uint64_t handshake_timeout_ms;
	uint64_t header_timeout_ms;
	uint64_t body_total_timeout_ms;
	uint64_t body_idle_timeout_ms;
	uint64_t keep_alive_timeout_ms;
	uint64_t maximum_request_body_bytes;
	/* Zero pauses body-total time while a BODY span is borrowed. */
	int body_total_counts_backpressure;
} ck_net_tls_http_ingress_policy_t;

typedef struct ck_net_tls_http_memory_budget
{
	volatile LONG64 reserved_bytes;
	uint64_t maximum_bytes;
	int initialized;
} ck_net_tls_http_memory_budget_t;

typedef struct ck_net_tls_http_drain_policy
{
	uint64_t total_timeout_ms;
	uint64_t idle_timeout_ms;
	uint64_t maximum_discard_bytes;
} ck_net_tls_http_drain_policy_t;

typedef struct ck_net_tls_http_drain_budget
{
	volatile LONG active_drains;
	LONG maximum_active_drains;
	int initialized;
} ck_net_tls_http_drain_budget_t;

typedef enum ck_net_tls_http_ingress_event
{
	CK_NET_TLS_HTTP_EVENT_NEED_INPUT = 0,
	CK_NET_TLS_HTTP_EVENT_REQUEST_HEADERS = 1,
	CK_NET_TLS_HTTP_EVENT_BODY = 2,
	CK_NET_TLS_HTTP_EVENT_MESSAGE_COMPLETE = 3,
	CK_NET_TLS_HTTP_EVENT_PEER_EOF = 4,
	CK_NET_TLS_HTTP_EVENT_PROTOCOL_ERROR = 5,
	CK_NET_TLS_HTTP_EVENT_AUTHORITY_REJECTED = 6,
	CK_NET_TLS_HTTP_EVENT_TRANSPORT_ERROR = 7,
	CK_NET_TLS_HTTP_EVENT_TIMEOUT = 8,
	CK_NET_TLS_HTTP_EVENT_WAIT_ERROR = 9
} ck_net_tls_http_ingress_event_t;

/*
 * One single-consumer owner for one accepted TLS connection and its HTTP/1.1
 * input state. The consumer is used only during initialization; the registry
 * is borrowed from it and must outlive this owner. The context set is borrowed
 * and must also outlive successful shutdown. The owner takes the queued lease
 * and AcceptEx listener index, then owns the TLS transport and parser staging.
 *
 * Owner storage must be zero-initialized and unused before initialization.
 * All public calls must be externally serialized. Request pointers remain valid
 * until next_request() or release_request_for_shutdown(); BODY pointers remain
 * valid until ack_body(). Shutdown is retryable and refuses to reclaim either
 * kind of outstanding borrow.
 */
typedef struct ck_net_iocp_tls_http_ingress
{
	ck_net_iocp_tls_transport_t transport;
	ck_net_connection_lease_t pending_lease;
	ck_net_connection_registry_t *registry;
	ck_tls_context_set_t *context_set;
	ck_net_connection_handle_t handle;
	ck_net_connection_t *retired_connection;
	ck_http_input_t input;
	unsigned char *staging;
	size_t staging_size;
	size_t body_prefix_consumed;
	DWORD listener_index;
	DWORD last_transport_error;
	int body_borrowed;
	int request_exposed;
	int request_bound;
	uint64_t request_sequence;
	int authority_checked;
	int headers_reported;
	int registry_retired;
	int closing;
	int protocol_failed;
	int initialized;
	ck_net_tls_http_ingress_policy_t policy;
	ck_net_tls_http_memory_budget_t *memory_budget;
	uint64_t memory_reservation_bytes;
	uint64_t handshake_deadline_ms;
	uint64_t header_deadline_ms;
	uint64_t body_total_deadline_ms;
	uint64_t body_idle_deadline_ms;
	uint64_t keep_alive_deadline_ms;
	uint64_t body_borrow_started_ms;
	int managed;
	int managed_started;
	int memory_reserved;
	int body_total_paused;
	int timeout_pending;
	ck_net_tls_http_deadline_phase_t pending_timeout_phase;
	DWORD last_wait_error;
	int response_pending;
#ifdef CKARTA_TEST_BUILD
	/* One-shot scheduling hook; absent from product builds and ABI. */
	void (*test_before_wait)(void *context, HANDLE event_handle);
	void *test_before_wait_context;
#endif
} ck_net_iocp_tls_http_ingress_t;

/*
 * Move one queued {handle, lease, listener_index} out of consumer. On success,
 * the owner initializes a listener-scoped TLS session but does not start I/O.
 * If an error occurs after the queue lease has moved, the owner remains
 * initialized and owns the lease; call shutdown() to roll it back.
 */
int ck_net_iocp_tls_http_ingress_init_from_consumer(
		ck_net_iocp_tls_http_ingress_t *owner,
		ck_tls_context_set_t *context_set,
		ck_net_iocp_connection_consumer_t *consumer);

int ck_net_iocp_tls_http_ingress_start(
		ck_net_iocp_tls_http_ingress_t *owner);

/*
 * Managed owners reserve the fixed TLS-ring + HTTP-staging allocation before
 * initialization. The budget must outlive every owner admitted through it.
 * All timeout and byte limits are supplied by the caller; timeout durations
 * must be positive, while a zero body-byte ceiling is valid. No defaults are
 * selected by this component. Owner storage and budget storage are zeroed
 * before their first initialization.
 */
int ck_net_tls_http_memory_budget_init(
		ck_net_tls_http_memory_budget_t *budget, uint64_t maximum_bytes);
int ck_net_tls_http_memory_budget_destroy(
		ck_net_tls_http_memory_budget_t *budget);
uint64_t ck_net_tls_http_memory_budget_reserved(
		const ck_net_tls_http_memory_budget_t *budget);
int ck_net_tls_http_memory_budget_reserve(
		ck_net_tls_http_memory_budget_t *budget, uint64_t bytes);
int ck_net_tls_http_memory_budget_release(
		ck_net_tls_http_memory_budget_t *budget, uint64_t bytes);

/* Caller-owned immutable drain policy; no operational defaults are selected. */
int ck_net_tls_http_drain_policy_validate(
		const ck_net_tls_http_drain_policy_t *policy);

/* Process-wide active-drain admission budget; storage is zeroed before init. */
int ck_net_tls_http_drain_budget_init(
		ck_net_tls_http_drain_budget_t *budget,
		uint64_t maximum_active_drains);
int ck_net_tls_http_drain_budget_destroy(
		ck_net_tls_http_drain_budget_t *budget);
int ck_net_tls_http_drain_budget_reserve(
		ck_net_tls_http_drain_budget_t *budget);
int ck_net_tls_http_drain_budget_release(
		ck_net_tls_http_drain_budget_t *budget);

int ck_net_iocp_tls_http_ingress_init_managed_from_consumer(
		ck_net_iocp_tls_http_ingress_t *owner,
		ck_tls_context_set_t *context_set,
		ck_net_iocp_connection_consumer_t *consumer,
		const ck_net_tls_http_ingress_policy_t *policy,
		ck_net_tls_http_memory_budget_t *budget);

/*
 * Advance one request. NEED_INPUT means wait on event() and call again.
 * REQUEST_HEADERS exposes the parsed request only after TLS-authority MATCH.
 * BODY exposes a borrowed span which must be acknowledged before the next
 * call. MESSAGE_COMPLETE remains current until next_request() is called.
 * HTTP status is nonzero for protocol/authority errors; transport_error is a
 * native Win32 error for transport failure.
 */
int ck_net_iocp_tls_http_ingress_next_event(
		ck_net_iocp_tls_http_ingress_t *owner,
		ck_net_tls_http_ingress_event_t *event,
		const ck_http_request_t **request,
		const unsigned char **body_data,
		size_t *body_length,
		unsigned *http_status,
		DWORD *transport_error);

/*
 * Managed single-consumer operation. It drains events first and only waits
 * after NEED_INPUT. TIMEOUT and WAIT_ERROR are returned as events; timeout_phase
 * identifies the expired phase. A body/header quota rejection is PROTOCOL_ERROR
 * with HTTP 413 before the offending body span is exposed.
 */
int ck_net_iocp_tls_http_ingress_next_event_wait(
		ck_net_iocp_tls_http_ingress_t *owner,
		ck_net_tls_http_ingress_event_t *event,
		const ck_http_request_t **request,
		const unsigned char **body_data,
		size_t *body_length,
		unsigned *http_status,
		DWORD *transport_error,
		ck_net_tls_http_deadline_phase_t *timeout_phase);

/*
 * Build a caller-owned request from this managed owner's exact current parser
 * request. The request storage must be fresh and exclusively owned by the
 * caller. A nonempty body must be application-owned storage that remains
 * valid for the complete request/Java borrow lifetime; ingress staging memory
 * is rejected. Success leaves the request PENDING. No request/parser pointer
 * is retained by this owner.
 */
int ck_net_iocp_tls_http_ingress_bind_request(
		ck_net_iocp_tls_http_ingress_t *owner,
		struct ck_request *request,
		const unsigned char *body,
		size_t body_length,
		uint64_t request_id,
		uint64_t owner_token,
		uint64_t lifetime_token);

int ck_net_iocp_tls_http_ingress_ack_body(
		ck_net_iocp_tls_http_ingress_t *owner);

/* Release the current completed request and advance to preserved pipeline bytes. */
int ck_net_iocp_tls_http_ingress_next_request(
		ck_net_iocp_tls_http_ingress_t *owner);

/*
 * Declare response completion only after all response bytes have drained.
 * Returns 0 when keep-alive is admitted, 1 when the connection must close,
 * or a negative Win32 error. Managed owners may advance only through this API.
 */
int ck_net_iocp_tls_http_ingress_response_drained(
		ck_net_iocp_tls_http_ingress_t *owner, int allow_keep_alive);

/*
 * Begin shutdown and release a request pointer after shutdown has returned
 * ERROR_BUSY. This is permitted only after closing is set and no BODY span is
 * borrowed; it may release an incomplete request because the connection is
 * being closed rather than reused.
 */
int ck_net_iocp_tls_http_ingress_release_request_for_shutdown(
		ck_net_iocp_tls_http_ingress_t *owner);

/* Borrowed TLS plaintext/terminal event; valid until shutdown succeeds. */
HANDLE ck_net_iocp_tls_http_ingress_event(
		ck_net_iocp_tls_http_ingress_t *owner);

/*
 * Stop admission, wait for request/body borrowers, abort/drain TLS if needed,
 * release the transport or pre-init lease, retire the saved registry handle,
 * destroy/free the connection, then free staging. Returns ERROR_BUSY while
 * IOCP operations/results/callbacks or external borrowers remain; retry while
 * workers are still running. Caller must exclude concurrent API entrants.
 */
int ck_net_iocp_tls_http_ingress_shutdown(
		ck_net_iocp_tls_http_ingress_t *owner);

#endif
