#ifndef CKARTA_TLS_CONTEXT_SET_H
#define CKARTA_TLS_CONTEXT_SET_H

#include <stddef.h>

#include "ck_tls_engine.h"
#include "../config/ck_config.h"

struct ck_tls_context_set;

typedef struct ck_tls_context_set_callback_arg
{
	struct ck_tls_context_set *set;
	size_t listener_index;
} ck_tls_context_set_callback_arg_t;

typedef struct ck_tls_context_set
{
	ck_tls_server_t *servers;
	size_t server_count;
	ck_config_listener_t *listeners;
	size_t listener_count;
	ck_config_virtual_host_t *virtual_hosts;
	size_t virtual_host_count;
	ck_tls_context_set_callback_arg_t *callback_args;
	size_t callback_arg_count;
	CRITICAL_SECTION lock;
	LONG active_sessions;
	int lock_initialized;
	int closing;
	int initialized;
	char error[512];
} ck_tls_context_set_t;

/*
 * Prepare one immutable TLS context per configured virtual host. The set
 * copies the bounded routing records and owns every SSL_CTX and ClientHello
 * callback argument. Storage must be zero-initialized.
 */
int ck_tls_context_set_init(ck_tls_context_set_t *set,
		const ck_config_t *config, size_t bio_buffer_size);

/*
 * Admit a server session on the listener's default context. The set-level
 * reservation pins every host context, route record and callback argument
 * until ck_tls_session_destroy() releases the owner.
 */
int ck_tls_session_init_for_listener(ck_tls_context_set_t *set,
		size_t listener_index, ck_tls_session_t *session);

/*
 * Stop session admission and destroy all owned contexts. Returns CK_TLS_BUSY
 * while set-owned sessions remain; retry only after their destroy calls have
 * returned. The caller must exclude concurrent access to the set object while
 * performing final destruction.
 */
int ck_tls_context_set_destroy(ck_tls_context_set_t *set);
const char *ck_tls_context_set_error(const ck_tls_context_set_t *set);

#endif
