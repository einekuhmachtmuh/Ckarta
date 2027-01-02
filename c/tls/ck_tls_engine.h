#ifndef CKARTA_TLS_ENGINE_H
#define CKARTA_TLS_ENGINE_H

#include <stddef.h>
#include <stdint.h>
#include <windows.h>
#include "ck_tls_policy.h"

#define CK_TLS_DEFAULT_BIO_BUFFER_SIZE (64U * 1024U)
#define CK_TLS_MIN_BIO_BUFFER_SIZE (17U * 1024U)
#define CK_TLS_MAX_BIO_BUFFER_SIZE (1024U * 1024U)
#define CK_TLS_SERVER_NAME_SIZE 256U
#define CK_TLS_MAX_SERVER_DNS_NAMES 16U
#define CK_TLS_MAX_WRITE_SIZE (16U * 1024U * 1024U)
#define CK_TLS_ALPN_SIZE 32U

typedef enum ck_tls_result
{
	CK_TLS_OK = 0,
	CK_TLS_WANT_READ = 1,
	CK_TLS_WANT_WRITE = 2,
	CK_TLS_AGAIN = 3,
	CK_TLS_PEER_CLOSED = 4,
	CK_TLS_COMPLETE = 5,
	CK_TLS_ERROR = -1,
	CK_TLS_INVALID = -2,
	CK_TLS_BUSY = -3
} ck_tls_result_t;

typedef struct ck_tls_server
{
	void *native_context;
	CRITICAL_SECTION lock;
	LONG active_sessions;
	size_t bio_buffer_size;
	int require_client_certificate;
	int closing;
	int lock_initialized;
	int initialized;
	void *context_set_owner;
	int context_set_owned;
	char error[256];
} ck_tls_server_t;

typedef struct ck_tls_server_options
{
	const char *certificate_chain_path;
	const char *private_key_path;
	const char *server_dns_name;
	const char *const *server_dns_names;
	size_t server_dns_name_count;
	const char *server_ip_address;
	const char *client_ca_path;
	const char *client_crl_path;
	size_t bio_buffer_size;
	int require_client_certificate;
	int client_verify_depth;
	int client_verify_depth_configured;
} ck_tls_server_options_t;


typedef void (*ck_tls_session_owner_release_pt)(void *owner);

typedef struct ck_tls_session
{
	ck_tls_server_t *server;
	ck_tls_server_t *reservation_server;
	void *context_set_owner;
	ck_tls_session_owner_release_pt context_set_release;
	size_t selected_virtual_host_index;
	void *native_ssl;
	void *transport_bio;
	CRITICAL_SECTION lock;
	const void *pending_write_buffer;
	size_t pending_write_size;
	unsigned long openssl_error_code;
	int openssl_error_kind;
	int handshake_complete;
	int transport_eof;
	int peer_closed;
	int local_shutdown_started;
	int local_shutdown_complete;
	int write_pending;
	int failed;
	int lock_initialized;
	int initialized;
	int protocol_version;
	char server_name[CK_TLS_SERVER_NAME_SIZE];
	char alpn[CK_TLS_ALPN_SIZE];
	char error[256];
} ck_tls_session_t;

typedef struct ck_tls_session_info
{
	int protocol_version;
	char server_name[CK_TLS_SERVER_NAME_SIZE];
	char alpn[CK_TLS_ALPN_SIZE];
} ck_tls_session_info_t;

/*
 * Create an immutable server context from a PEM certificate-chain file and an
 * unencrypted PEM private-key file. Storage must be zero-initialized. The
 * bounded BIO capacity applies independently to inbound and outbound TLS
 * ciphertext and must be between 17 KiB and 1 MiB. A value of zero selects
 * CK_TLS_DEFAULT_BIO_BUFFER_SIZE.
 *
 * The configured leaf certificate must be valid at the current system time;
 * initialization rejects malformed, not-yet-valid or expired validity dates.
 * The optional server_dns_name or server_dns_names list requires every
 * configured name to match a subjectAltName dNSName on the local leaf; the
 * subject CN is never used. The list is bounded by
 * CK_TLS_MAX_SERVER_DNS_NAMES and accepts ASCII DNS names
 * in A-label form, not an IP address or wildcard. The optional server_ip_address
 * requires an exact subjectAltName iPAddress match and accepts one IPv4 or IPv6
 * literal without a zone identifier. When both are configured, both identities
 * must match the same local leaf. These startup preflights are not SNI
 * certificate selection, client authentication or HTTP authority binding.
 * Without them, no corresponding server identity check is performed.
 *
 * The local leaf-time check does not verify the certificate chain or revocation
 * status.
 *
 * The context requires TLS 1.2 or later, disables compression, renegotiation,
 * session resumption and TLS early data, and supports HTTP/1.1 ALPN only. A
 * client that omits ALPN is accepted as HTTP/1.1; an ALPN list with no
 * http/1.1 overlap is rejected. When require_client_certificate is nonzero,
 * client certificates must chain to client_ca_path and are mandatory. The CA
 * file is a PEM bundle. An optional client_crl_path is accepted only with
 * required client authentication; it names a PEM CRL bundle and enables
 * fail-closed CRL checking for the verified chain. CRLs are loaded into the
 * context at initialization and are not refreshed. An optional client verify
 * depth is also accepted only with required client authentication; its range
 * is 0..CK_TLS_CLIENT_VERIFY_DEPTH_MAX intermediate CA certificates. When
 * not configured, OpenSSL's default depth is preserved. OCSP and application-
 * principal mapping are not provided by this engine API.
 */
int ck_tls_server_init_with_options(ck_tls_server_t *server,
		const ck_tls_server_options_t *options);
/* Compatibility entry point: initializes a server without client auth. */
int ck_tls_server_init(ck_tls_server_t *server,
		const char *certificate_chain_path, const char *private_key_path,
		size_t bio_buffer_size);

/*
 * Stop new session creation and destroy the context after all sessions have
 * been destroyed. Returns CK_TLS_BUSY while sessions remain; retry after
 * their owners have retired them. No server/session-init caller may race the
 * final successful destroy.
 */
int ck_tls_server_destroy(ck_tls_server_t *server);
/* Only the exact context-set owner may destroy a set-owned server. */
int ck_tls_server_destroy_owned(ck_tls_server_t *server, void *owner);
const char *ck_tls_server_error(const ck_tls_server_t *server);

/*
 * Create one server-side TLS session. Every session operation is internally
 * serialized, but its owner must still retire outstanding transport I/O and
 * all borrowed plaintext buffers before destroy. The server context must
 * outlive the session. Storage must be zero-initialized.
 */
int ck_tls_session_init(ck_tls_session_t *session, ck_tls_server_t *server);
/* Context-set-only session constructor; owner_release runs after SSL retirement. */
int ck_tls_session_init_with_owner(ck_tls_session_t *session,
		ck_tls_server_t *server, void *owner,
		ck_tls_session_owner_release_pt owner_release);
/* ClientHello-only selection for a session created with the matching owner. */
int ck_tls_session_select_server_for_ssl(void *native_ssl,
		ck_tls_server_t *server, size_t virtual_host_index);

/* Advance the nonblocking TLS handshake. Always drain pending ciphertext
 * with pull_ciphertext() before waiting for another socket receive. */
ck_tls_result_t ck_tls_session_handshake(ck_tls_session_t *session);

/* Copy received socket bytes into the bounded inbound BIO. accepted_bytes may
 * be smaller than size; retain and retry the unaccepted suffix. AGAIN means
 * the bounded BIO has no remaining write capacity. */
ck_tls_result_t ck_tls_session_feed_ciphertext(ck_tls_session_t *session,
		const void *data, size_t size, size_t *accepted_bytes);

/* Copy queued outbound ciphertext into the caller's send buffer. AGAIN means
 * no TLS output is currently queued. */
ck_tls_result_t ck_tls_session_pull_ciphertext(ck_tls_session_t *session,
		void *buffer, size_t capacity, size_t *bytes_read);
size_t ck_tls_session_pending_ciphertext(ck_tls_session_t *session);

/* Read decrypted application bytes. PEER_CLOSED is returned only after an
 * authenticated TLS close_notify has been processed. */
ck_tls_result_t ck_tls_session_read_plaintext(ck_tls_session_t *session,
		void *buffer, size_t capacity, size_t *bytes_read);

/* Write application bytes. If WANT_READ/WANT_WRITE is returned, retry with
 * the exact same pointer, size and unchanged bytes until the call succeeds or
 * fails; the source buffer remains borrowed by the session in the meantime. */
ck_tls_result_t ck_tls_session_write_plaintext(ck_tls_session_t *session,
		const void *buffer, size_t size, size_t *bytes_written);

/* Signal TCP EOF after all bytes already received have been fed. A transport
 * EOF without a TLS close_notify is a TLS error, not authenticated EOF. */
ck_tls_result_t ck_tls_session_notify_transport_eof(
		ck_tls_session_t *session);

/*
 * Start a server-initiated local TLS shutdown. CK_TLS_OK means the local
 * close_notify has been accepted by the TLS output BIO; it does not wait for
 * the peer alert or close the SOCKET. Drain pending ciphertext before the
 * caller closes the underlying connection. WANT results must be retried after
 * the corresponding transport progress, with no application writes in between.
 */
ck_tls_result_t ck_tls_session_shutdown_local(ck_tls_session_t *session);

/* Perform the peer-close TLS shutdown exchange. COMPLETE means both directions
 * have exchanged close_notify; the caller still owns the underlying SOCKET. */
ck_tls_result_t ck_tls_session_shutdown(ck_tls_session_t *session);

/* Negotiated metadata is available only after a successful handshake. */
int ck_tls_session_get_info(ck_tls_session_t *session,
		ck_tls_session_info_t *info);
/* Available only after a successful listener-scoped TLS handshake. */
int ck_tls_session_get_virtual_host_index(ck_tls_session_t *session,
		size_t *virtual_host_index);
const char *ck_tls_session_error(const ck_tls_session_t *session);

/* Destroy only after the connection owner has cancelled/drained all socket
 * I/O and no thread can enter another session operation. */
int ck_tls_session_destroy(ck_tls_session_t *session);

#endif
