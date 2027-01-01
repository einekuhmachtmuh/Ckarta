#ifndef CKARTA_TLS_CONTEXT_SET_H
#define CKARTA_TLS_CONTEXT_SET_H

#include <stddef.h>

#include "ck_tls_engine.h"
#include "../config/ck_config.h"

typedef struct ck_tls_context_set
{
	ck_tls_server_t *servers;
	size_t server_count;
	int closing;
	int initialized;
	char error[512];
} ck_tls_context_set_t;

/*
 * Prepare one independent immutable TLS server context for every configured
 * virtual host. The server array index matches config->virtual_hosts[index].
 * Every configured DNS name must match the host certificate's SAN dNSName;
 * each listener's default host must also match the listener's concrete
 * address as a SAN iPAddress. No socket, listener or TLS session is created.
 *
 * Storage must be zero-initialized. On failure, prepared contexts are
 * destroyed in reverse order. If rollback cannot finish, the partially
 * initialized set remains owned by the caller and must be passed to destroy().
 */
int ck_tls_context_set_init(ck_tls_context_set_t *set,
		const ck_config_t *config, size_t bio_buffer_size);

/*
 * Stop future session creation through the contained servers and destroy all
 * contexts. Returns CK_TLS_BUSY while any context still has active sessions;
 * retry after those sessions have been retired. The caller must exclude
 * concurrent access to the set object itself while destroying it.
 */
int ck_tls_context_set_destroy(ck_tls_context_set_t *set);
const char *ck_tls_context_set_error(const ck_tls_context_set_t *set);

#endif
