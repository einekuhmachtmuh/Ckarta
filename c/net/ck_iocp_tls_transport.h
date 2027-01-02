#ifndef CKARTA_NET_IOCP_TLS_TRANSPORT_H
#define CKARTA_NET_IOCP_TLS_TRANSPORT_H

#include "ck_iocp_connection_registry.h"
#include "../tls/ck_tls_context_set.h"

#include <stddef.h>
#include <stdint.h>

#define CK_NET_TLS_PLAINTEXT_CAPACITY (64U * 1024U)

typedef enum ck_net_tls_transport_state
{
	CK_NET_TLS_TRANSPORT_READY = 0,
	CK_NET_TLS_TRANSPORT_HANDSHAKING = 1,
	CK_NET_TLS_TRANSPORT_OPEN = 2,
	CK_NET_TLS_TRANSPORT_PEER_CLOSED = 3,
	CK_NET_TLS_TRANSPORT_LOCAL_CLOSING = 4,
	CK_NET_TLS_TRANSPORT_FAILED = 5
} ck_net_tls_transport_state_t;

/*
 * One transport is bound to one registry handle and owns one registry lease.
 * The TLS server context and registry are borrowed. The connection remains
 * owned by the registry and must not be retired until this transport is
 * destroyed. Storage must be zero-initialized and unused before init.
 */
typedef struct ck_net_iocp_tls_transport
{
	ck_net_connection_lease_t lease;
	ck_tls_session_t session;
	CRITICAL_SECTION lock;
	HANDLE plaintext_event;
	HANDLE write_event;
	unsigned char *plaintext;
	size_t plaintext_head;
	size_t plaintext_size;
	unsigned char ciphertext[CK_NET_RECEIVE_BUFFER_SIZE];
	size_t ciphertext_offset;
	size_t ciphertext_size;
	volatile LONG active_callbacks;
	DWORD last_error;
	ck_net_tls_transport_state_t state;
	int receive_pending;
	int handshake_complete_pending;
	int handshake_event_enabled;
	int send_pending;
	DWORD send_pending_size;
	uint64_t ciphertext_submitted_bytes;
	uint64_t ciphertext_completed_bytes;
	uint64_t outbound_fence;
	const void *application_write_buffer;
	size_t application_write_size;
	int application_write_retry_pending;
	int outbound_fence_pending;
#if defined(CKARTA_TEST_BUILD)
	DWORD test_partial_send_completions;
#endif
	int want_read;
	/* TCP EOF waits for the HTTP consumer to drain available TLS plaintext. */
	int transport_eof_pending;
	/* Set after the pending TCP EOF is forwarded to the TLS BIO. */
	int transport_eof_signalled;
	int shutdown_complete;
	int local_shutdown_complete;
	int close_after_send;
	int socket_close_started;
	int initialized;
	char error[256];
} ck_net_iocp_tls_transport_t;

/* Acquire a registry lease, initialize a server-side TLS session, and
 * register this transport as the connection's native RECEIVE/SEND handler.
 */
int ck_net_iocp_tls_transport_init(
		ck_net_iocp_tls_transport_t *transport,
		ck_tls_server_t *server,
		ck_net_connection_registry_t *registry,
		const ck_net_connection_handle_t *handle);

/*
 * Initialize from a lease transferred by a protocol-specific accept path.
 * Ownership of the lease moves into transport only on success; on failure
 * the caller retains the active lease and must release or retire it.
 */
int ck_net_iocp_tls_transport_init_with_lease(
		ck_net_iocp_tls_transport_t *transport,
		ck_tls_server_t *server,
		ck_net_connection_lease_t *lease);

/*
 * Initialize a listener-scoped TLS session for an accepted connection.
 * listener_index must be the index owned by the AcceptEx dispatcher that
 * accepted this connection; this transport does not infer listener identity
 * from the SOCKET. The context set is borrowed, and its session owner pin is
 * retained until transport destruction releases the TLS session.
 */
int ck_net_iocp_tls_transport_init_for_listener(
		ck_net_iocp_tls_transport_t *transport,
		ck_tls_context_set_t *context_set, size_t listener_index,
		ck_net_connection_registry_t *registry,
		const ck_net_connection_handle_t *handle);

/*
 * Lease variant for a protocol-specific accept consumer. As with the legacy
 * initializer, the caller retains the active lease on failure; ownership
 * moves into the transport only on success.
 */
int ck_net_iocp_tls_transport_init_for_listener_with_lease(
		ck_net_iocp_tls_transport_t *transport,
		ck_tls_context_set_t *context_set, size_t listener_index,
		ck_net_connection_lease_t *lease);

/* Start the TLS handshake and submit the first tracked WSARecv as required. */
/*
 * Opt in to receiving the one-shot HANDSHAKING-to-OPEN notification on the
 * borrowed plaintext event. Call before start; legacy transport consumers
 * retain the plaintext/terminal-only event contract by default.
 */
int ck_net_iocp_tls_transport_enable_handshake_event(
		ck_net_iocp_tls_transport_t *transport);

int ck_net_iocp_tls_transport_start(
		ck_net_iocp_tls_transport_t *transport);

/*
 * Registered with the connection owner and invoked by the shared completion
 * router for this connection's RECEIVE/SEND completions. Every accepted
 * move-only result released exactly once. The callback never invokes JNI,
 * HTTP application code, or Servlet code.
 */
int ck_net_iocp_tls_transport_completion(
		void *context, const ck_net_iocp_completion_t *completion);

/*
 * Copy decrypted application bytes from the bounded plaintext queue.
 * Returns zero on success; bytes_read may be zero when no plaintext is ready.
 * After queued plaintext has been drained, a failed transport returns the
 * negative stored Win32 error. PEER_CLOSED returns zero with no bytes.
 */
int ck_net_iocp_tls_transport_read_plaintext(
		ck_net_iocp_tls_transport_t *transport,
		void *buffer, size_t capacity, size_t *bytes_read);

/*
 * Submit one serialized application plaintext write after the TLS transport
 * reaches OPEN. The caller owns buffer and must keep the exact same pointer,
 * size and unchanged bytes alive while WANT_READ/WANT_WRITE is returned; wait
 * on write_event() and retry this function with that exact tuple. CK_TLS_OK
 * means OpenSSL accepted the complete plaintext block, not that local
 * Winsock send completion or peer receipt has occurred. The returned fence is
 * the cumulative ciphertext byte
 * boundary that must complete before the response is wire-drained. A single
 * fence must be released before another application write can begin.
 */
ck_tls_result_t ck_net_iocp_tls_transport_write_plaintext(
		ck_net_iocp_tls_transport_t *transport,
		const void *buffer, size_t size, uint64_t *outbound_fence);

/* Borrowed manual-reset event for WANT retry progress or fence drain. */
HANDLE ck_net_iocp_tls_transport_write_event(
		ck_net_iocp_tls_transport_t *transport);

/*
 * Query the exact active fence. is_drained is true only after every logical
 * encrypted SEND through its boundary has completed successfully through
 * local Winsock/IOCP retirement; this does not prove peer receipt. Returns a
 * negative Win32 error after terminal transport failure.
 */
int ck_net_iocp_tls_transport_outbound_fence_drained(
		ck_net_iocp_tls_transport_t *transport,
		uint64_t outbound_fence, int *is_drained);

/* Acknowledge a drained fence and permit the next application write. */
int ck_net_iocp_tls_transport_release_outbound_fence(
		ck_net_iocp_tls_transport_t *transport, uint64_t outbound_fence);

/* Borrowed manual-reset event; it remains valid until transport_destroy. */
HANDLE ck_net_iocp_tls_transport_event(
		ck_net_iocp_tls_transport_t *transport);

ck_net_tls_transport_state_t ck_net_iocp_tls_transport_state(
		ck_net_iocp_tls_transport_t *transport);

/* Copy the current diagnostic into caller-owned storage. */
int ck_net_iocp_tls_transport_get_error(
		ck_net_iocp_tls_transport_t *transport,
		char *buffer, size_t capacity);
/* Return the synchronized raw terminal Win32 status, or ERROR_SUCCESS. */
DWORD ck_net_iocp_tls_transport_last_error(
		ck_net_iocp_tls_transport_t *transport);

/*
 * Initiate server-side close_notify after all application writes and outbound
 * fences have drained and the caller has established that no more peer
 * application data is expected. The transport sends the alert through its
 * existing serialized SEND owner, closes the SOCKET after local SEND
 * completion, and retires any cancelled RECEIVE completion before destroy.
 * This does not wait for a peer close_notify and the connection cannot be reused.
 */
int ck_net_iocp_tls_transport_graceful_close(
		ck_net_iocp_tls_transport_t *transport);

/*
 * Fail closed and initiate socket cancellation. Returns -ERROR_BUSY if
 * closesocket could not yet be initiated; retry before treating abort as done.
 * Retire all resulting packets before destruction.
 */
int ck_net_iocp_tls_transport_abort(
		ck_net_iocp_tls_transport_t *transport, DWORD error,
		const char *detail);

/*
 * Requires a terminal state, no pending RECEIVE/SEND/result/callback, a closed
 * SOCKET, and external API/event-waiter quiescence. Removes the connection
 * completion handler before releasing the TLS session,
 * registry lease, event and plaintext storage; it does not destroy the
 * connection or registry.
 */
int ck_net_iocp_tls_transport_destroy(
		ck_net_iocp_tls_transport_t *transport);

#endif
