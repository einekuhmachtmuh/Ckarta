#ifndef CKARTA_NET_IOCP_TLS_HTTP_RESPONSE_OWNER_H
#define CKARTA_NET_IOCP_TLS_HTTP_RESPONSE_OWNER_H

#include "ck_iocp_tls_http_ingress.h"
#include "../output/ck_http_response.h"
#include "../jni/ck_request.h"

#include <stddef.h>
#include <stdint.h>

#define CK_NET_TLS_HTTP_RESPONSE_OWNER_BUFFER_BYTES \
	((size_t)CK_HTTP_RESPONSE_HEADER_BUFFER_BYTES \
		+ (size_t)CK_HTTP_RESPONSE_BODY_BUFFER_BYTES)
#define CK_NET_TLS_HTTP_RESPONSE_OWNER_MEMORY_RESERVATION_BYTES \
	((uint64_t)CK_NET_TLS_HTTP_RESPONSE_OWNER_BUFFER_BYTES)

typedef enum ck_net_tls_http_response_owner_state
{
	CK_NET_TLS_HTTP_RESPONSE_OWNER_IDLE = 0,
	CK_NET_TLS_HTTP_RESPONSE_OWNER_PREPARED = 1,
	CK_NET_TLS_HTTP_RESPONSE_OWNER_WRITE_RETRY = 2,
	CK_NET_TLS_HTTP_RESPONSE_OWNER_FENCE_PENDING = 3,
	CK_NET_TLS_HTTP_RESPONSE_OWNER_DRAINED_KEEP_ALIVE = 4,
	CK_NET_TLS_HTTP_RESPONSE_OWNER_CLOSE_REQUIRED = 5,
	CK_NET_TLS_HTTP_RESPONSE_OWNER_FAILED = 6
} ck_net_tls_http_response_owner_state_t;

enum
{
	CK_NET_TLS_HTTP_RESPONSE_PROGRESS_KEEP_ALIVE = 0,
	CK_NET_TLS_HTTP_RESPONSE_PROGRESS_WAIT_FOR_EVENT = 1,
	CK_NET_TLS_HTTP_RESPONSE_PROGRESS_CLOSE_REQUIRED = 2
};

/*
 * One caller-serialized response owner for one managed TLS/HTTP ingress.
 * The owner contains the only serialized plaintext source used by TLS write
 * retries. It stores request identity values only; it never retains a
 * ck_request_t pointer, parser pointer, ingress pointer or transport pointer.
 *
 * Storage must be zero-initialized and unused before init. The associated
 * memory budget must outlive this owner. All public operations are
 * externally serialized with the ingress owner and its request lifecycle.
 */
typedef struct ck_net_iocp_tls_http_response_owner
{
	unsigned char serialized[CK_NET_TLS_HTTP_RESPONSE_OWNER_BUFFER_BYTES];
	size_t serialized_length;
	uint64_t request_id;
	uint64_t owner_token;
	uint64_t lifetime_token;
	uint64_t connection_generation;
	uint64_t ingress_request_sequence;
	uint64_t outbound_fence;
	ck_net_tls_http_memory_budget_t *memory_budget;
	uint64_t memory_reservation_bytes;
	ck_net_tls_http_response_owner_state_t state;
	int close_after_response;
	int write_buffer_borrowed;
	int initialized;
} ck_net_iocp_tls_http_response_owner_t;

/* Reserve the fixed response buffer from the same process-local ingress budget. */
int ck_net_iocp_tls_http_response_owner_init(
		ck_net_iocp_tls_http_response_owner_t *owner,
		ck_net_tls_http_memory_budget_t *budget);

/*
 * Bind only a RUNNING request to a FINISHED response. For HEAD, the response
 * must be COMMITTED; after validating the current parser method and identity,
 * this function calls ck_http_response_finish_head() before serializing.
 * Output is copied into immutable owner storage before any TLS write begins.
 */
int ck_net_iocp_tls_http_response_owner_prepare(
		ck_net_iocp_tls_http_response_owner_t *owner,
		ck_net_iocp_tls_http_ingress_t *ingress,
		const ck_request_t *request,
		ck_http_response_t *response);

/*
 * Drive the exact immutable source through TLS WANT retries and the matching
 * outbound fence. Returns KEEP_ALIVE (0), WAIT_FOR_EVENT (1), or
 * CLOSE_REQUIRED (2); negative values are Win32 errors. CLOSE_REQUIRED
 * means ingress has been closed to parser reuse. It does not initiate local
 * TLS/TCP close; staged TCP read-drain remains the caller's separate policy.
 */
int ck_net_iocp_tls_http_response_owner_progress(
		ck_net_iocp_tls_http_response_owner_t *owner,
		ck_net_iocp_tls_http_ingress_t *ingress);

/* Borrowed progress event; valid while a write retry or fence is pending. */
HANDLE ck_net_iocp_tls_http_response_owner_write_event(
		const ck_net_iocp_tls_http_response_owner_t *owner,
		ck_net_iocp_tls_http_ingress_t *ingress);

/* Reset only after a successful response_drained(keep-alive) transition. */
int ck_net_iocp_tls_http_response_owner_reset(
		ck_net_iocp_tls_http_response_owner_t *owner);

/*
 * Release the fixed budget reservation. An OpenSSL retry buffer or active
 * outbound fence must first drain or be cleared by terminal transport failure.
 */
int ck_net_iocp_tls_http_response_owner_destroy(
		ck_net_iocp_tls_http_response_owner_t *owner,
		ck_net_iocp_tls_http_ingress_t *ingress);

ck_net_tls_http_response_owner_state_t
ck_net_iocp_tls_http_response_owner_state(
		const ck_net_iocp_tls_http_response_owner_t *owner);

#endif
