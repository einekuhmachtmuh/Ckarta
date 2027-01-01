#ifndef CKARTA_NET_IOCP_TLS_HTTP_INGRESS_H
#define CKARTA_NET_IOCP_TLS_HTTP_INGRESS_H

#include "ck_iocp_connection_consumer.h"
#include "ck_iocp_tls_transport.h"
#include "../http/ck_http_input.h"
#include "../http/ck_http_tls_authority.h"

#define CK_NET_TLS_HTTP_STAGING_CAPACITY (64U * 1024U)

typedef enum ck_net_tls_http_ingress_event
{
	CK_NET_TLS_HTTP_EVENT_NEED_INPUT = 0,
	CK_NET_TLS_HTTP_EVENT_REQUEST_HEADERS = 1,
	CK_NET_TLS_HTTP_EVENT_BODY = 2,
	CK_NET_TLS_HTTP_EVENT_MESSAGE_COMPLETE = 3,
	CK_NET_TLS_HTTP_EVENT_PEER_EOF = 4,
	CK_NET_TLS_HTTP_EVENT_PROTOCOL_ERROR = 5,
	CK_NET_TLS_HTTP_EVENT_AUTHORITY_REJECTED = 6,
	CK_NET_TLS_HTTP_EVENT_TRANSPORT_ERROR = 7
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
	int authority_checked;
	int headers_reported;
	int registry_retired;
	int closing;
	int protocol_failed;
	int initialized;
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

int ck_net_iocp_tls_http_ingress_ack_body(
		ck_net_iocp_tls_http_ingress_t *owner);

/* Release the current completed request and advance to preserved pipeline bytes. */
int ck_net_iocp_tls_http_ingress_next_request(
		ck_net_iocp_tls_http_ingress_t *owner);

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
