#ifndef CKARTA_HTTP_TLS_AUTHORITY_H
#define CKARTA_HTTP_TLS_AUTHORITY_H

#include "../tls/ck_tls_context_set.h"
#include "ck_http_parser.h"

typedef enum ck_http_tls_authority_result
{
	CK_HTTP_TLS_AUTHORITY_MATCH = 0,
	CK_HTTP_TLS_AUTHORITY_BAD_REQUEST = -1,
	CK_HTTP_TLS_AUTHORITY_MISDIRECTED = -2,
	CK_HTTP_TLS_AUTHORITY_NOT_IMPLEMENTED = -3,
	CK_HTTP_TLS_AUTHORITY_INVALID_SESSION = -4
} ck_http_tls_authority_result_t;

/*
 * Validate one parsed HTTP request against the virtual host selected by the
 * successful TLS handshake and the accepted connection's listener.
 *
 * The function consumes request->effective_authority synchronously and never
 * retains parser/input storage. Call it before the HTTP input owner advances
 * or resets that request. The session and context set must remain alive for
 * the duration of the call.
 *
 * MATCH permits routing. BAD_REQUEST maps to HTTP 400, MISDIRECTED to 421,
 * and NOT_IMPLEMENTED to 501. INVALID_SESSION is an internal fail-closed
 * condition and must not be dispatched as an application request.
 */
ck_http_tls_authority_result_t ck_http_tls_authority_validate(
		const ck_tls_context_set_t *context_set,
		ck_tls_session_t *session,
		const ck_http_request_t *request);

#endif
