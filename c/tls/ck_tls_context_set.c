#include "ck_tls_context_set.h"

#include <openssl/ssl.h>
#include <openssl/tls1.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void ck_tls_context_set_set_error(ck_tls_context_set_t *set,
		const char *message)
{
	if (set != NULL)
	{
		(void)snprintf(set->error, sizeof(set->error), "%s",
				message == NULL ? "TLS context set error" : message);
	}
}

static void ck_tls_context_set_release_session(void *owner)
{
	ck_tls_context_set_t *set = (ck_tls_context_set_t *)owner;

	EnterCriticalSection(&set->lock);
	if (set->active_sessions > 0)
	{
		set->active_sessions--;
	}
	LeaveCriticalSection(&set->lock);
}

static int ck_tls_context_set_release(ck_tls_context_set_t *set)
{
	size_t index;
	int busy = 0;
	int failed = 0;

	for (index = set->server_count; index > 0; index--)
	{
		ck_tls_server_t *server = &set->servers[index - 1U];
		int result;

		if (!server->initialized)
		{
			continue;
		}
		result = ck_tls_server_destroy_owned(server, set);
		if (result == CK_TLS_BUSY)
		{
			busy = 1;
		}
		else if (result != CK_TLS_OK)
		{
			failed = 1;
		}
	}
	if (busy)
	{
		return CK_TLS_BUSY;
	}
	if (failed)
	{
		return CK_TLS_ERROR;
	}

	free(set->servers);
	set->servers = NULL;
	set->server_count = 0;
	free(set->listeners);
	set->listeners = NULL;
	set->listener_count = 0;
	free(set->virtual_hosts);
	set->virtual_hosts = NULL;
	set->virtual_host_count = 0;
	free(set->callback_args);
	set->callback_args = NULL;
	set->callback_arg_count = 0;
	set->active_sessions = 0;
	set->closing = 0;
	set->initialized = 0;
	if (set->lock_initialized)
	{
		DeleteCriticalSection(&set->lock);
		set->lock_initialized = 0;
	}
	return CK_TLS_OK;
}

/*
 * Normalize a DNS A-label from the wire into the same lowercase ASCII form
 * used by the configuration parser. Embedded NULs and IP literals are not
 * valid SNI host_name values.
 */
static int ck_tls_normalize_client_hello_name(const unsigned char *name,
		size_t name_size, char output[CK_TLS_SERVER_NAME_SIZE])
{
	size_t index;

	if (name == NULL || name_size == 0 ||
			name_size > CK_TLS_SERVER_DNS_NAME_MAX ||
			name_size >= CK_TLS_SERVER_NAME_SIZE ||
			memchr(name, '\0', name_size) != NULL)
	{
		return -1;
	}
	for (index = 0; index < name_size; index++)
	{
		unsigned char ch = name[index];

		if (ch > 0x7fU)
		{
			return -1;
		}
		output[index] = (char)(ch >= 'A' && ch <= 'Z' ?
				ch - 'A' + 'a' : ch);
	}
	output[name_size] = '\0';
	return ck_tls_server_dns_name_is_valid(output) ? 0 : -1;
}

/*
 * Return 0 for one valid host_name, 1 for a structurally valid list without
 * host_name, and -1 for a malformed list.
 */
static int ck_tls_parse_server_name_extension(const unsigned char *extension,
		size_t extension_size,
		char output[CK_TLS_SERVER_NAME_SIZE])
{
	unsigned char name_types_seen[256] = { 0 };
	size_t list_size;
	size_t offset = 2U;
	int host_name_seen = 0;

	if (extension == NULL || extension_size < 2U ||
			extension_size > 65535U)
	{
		return -1;
	}
	list_size = ((size_t)extension[0] << 8) | extension[1];
	if (list_size == 0 || list_size != extension_size - 2U)
	{
		return -1;
	}
	while (offset < extension_size)
	{
		unsigned int name_type;
		size_t name_size;

		if (extension_size - offset < 3U)
		{
			return -1;
		}
		name_type = extension[offset++];
		name_size = ((size_t)extension[offset] << 8) |
				extension[offset + 1U];
		offset += 2U;
		if (name_types_seen[name_type] || name_size == 0 ||
				name_size > extension_size - offset)
		{
			return -1;
		}
		name_types_seen[name_type] = 1;
		if (name_type == TLSEXT_NAMETYPE_host_name)
		{
			if (host_name_seen ||
					ck_tls_normalize_client_hello_name(extension + offset,
						name_size, output) != 0)
			{
				return -1;
			}
			host_name_seen = 1;
		}
		offset += name_size;
	}
	if (offset != extension_size)
	{
		return -1;
	}
	return host_name_seen ? 0 : 1;
}

static size_t ck_tls_context_set_find_host(const ck_tls_context_set_t *set,
		size_t listener_index, const char *server_name)
{
	size_t host_index;

	for (host_index = 0; host_index < set->virtual_host_count; host_index++)
	{
		const ck_config_virtual_host_t *host =
				&set->virtual_hosts[host_index];
		size_t name_index;

		if (host->listener_index != listener_index)
		{
			continue;
		}
		for (name_index = 0; name_index < host->server_name_count;
				name_index++)
		{
			if (strcmp(host->server_names[name_index], server_name) == 0)
			{
				return host_index;
			}
		}
	}
	return (size_t)-1;
}

static int ck_tls_context_set_client_hello_cb(SSL *ssl, int *alert,
		void *argument)
{
	ck_tls_context_set_callback_arg_t *callback_arg =
			(ck_tls_context_set_callback_arg_t *)argument;
	ck_tls_context_set_t *set;
	ck_tls_session_t *session;
	const unsigned char *extension = NULL;
	size_t extension_size = 0;
	size_t selected_host_index;
	int extension_present;
	int parse_result;
	char server_name[CK_TLS_SERVER_NAME_SIZE];

	if (ssl == NULL || alert == NULL || callback_arg == NULL ||
			callback_arg->set == NULL)
	{
		if (alert != NULL)
		{
			*alert = SSL_AD_INTERNAL_ERROR;
		}
		return SSL_CLIENT_HELLO_ERROR;
	}
	set = callback_arg->set;
	session = (ck_tls_session_t *)SSL_get_app_data(ssl);
	if (session == NULL || session->context_set_owner != set ||
			!set->initialized ||
			callback_arg->listener_index >= set->listener_count)
	{
		*alert = SSL_AD_INTERNAL_ERROR;
		return SSL_CLIENT_HELLO_ERROR;
	}

	selected_host_index =
		set->listeners[callback_arg->listener_index].default_virtual_host_index;
	extension_present = SSL_client_hello_get0_ext(ssl,
			TLSEXT_TYPE_server_name, &extension, &extension_size);
	if (extension_present == 1)
	{
		parse_result = ck_tls_parse_server_name_extension(
				extension, extension_size, server_name);
		if (parse_result < 0)
		{
			*alert = SSL_AD_DECODE_ERROR;
			return SSL_CLIENT_HELLO_ERROR;
		}
		if (parse_result != 0)
		{
			*alert = SSL_AD_UNRECOGNIZED_NAME;
			return SSL_CLIENT_HELLO_ERROR;
		}
		selected_host_index = ck_tls_context_set_find_host(set,
				callback_arg->listener_index, server_name);
		if (selected_host_index == (size_t)-1)
		{
			*alert = SSL_AD_UNRECOGNIZED_NAME;
			return SSL_CLIENT_HELLO_ERROR;
		}
	}
	else if (extension_present != 0)
	{
		*alert = SSL_AD_DECODE_ERROR;
		return SSL_CLIENT_HELLO_ERROR;
	}

	if (selected_host_index >= set->server_count ||
			ck_tls_session_select_server_for_ssl(ssl,
				&set->servers[selected_host_index],
				selected_host_index) != 0)
	{
		*alert = SSL_AD_INTERNAL_ERROR;
		return SSL_CLIENT_HELLO_ERROR;
	}
	return SSL_CLIENT_HELLO_SUCCESS;
}

int ck_tls_context_set_init(ck_tls_context_set_t *set,
		const ck_config_t *config, size_t bio_buffer_size)
{
	char config_error[256];
	size_t host_index;
	DWORD win_error;

	if (set == NULL || config == NULL || set->servers != NULL ||
			set->server_count != 0 || set->listeners != NULL ||
			set->virtual_hosts != NULL || set->callback_args != NULL ||
			set->lock_initialized || set->initialized || set->closing)
	{
		if (set != NULL)
		{
			ck_tls_context_set_set_error(set,
					"TLS context set must be zero-initialized and unused");
		}
		return CK_TLS_INVALID;
	}
	memset(set->error, 0, sizeof(set->error));
	memset(config_error, 0, sizeof(config_error));
	if (ck_config_validate(config, config_error,
			sizeof(config_error)) != 0)
	{
		(void)snprintf(set->error, sizeof(set->error),
				"invalid configuration: %s", config_error);
		return CK_TLS_INVALID;
	}
	if (config->listener_count == 0 || config->virtual_host_count == 0 ||
			config->listener_count > CK_CONFIG_MAX_LISTENERS ||
			config->virtual_host_count > CK_CONFIG_MAX_VIRTUAL_HOSTS ||
			config->listener_count >
				((size_t)-1) / sizeof(*set->listeners) ||
			config->virtual_host_count >
				((size_t)-1) / sizeof(*set->virtual_hosts) ||
			config->virtual_host_count >
				((size_t)-1) / sizeof(*set->servers))
	{
		ck_tls_context_set_set_error(set,
				"TLS context preparation requires bounded listener/vhost arrays");
		return CK_TLS_INVALID;
	}
	if (!InitializeCriticalSectionEx(&set->lock, 0, 0))
	{
		win_error = GetLastError();
		(void)snprintf(set->error, sizeof(set->error),
				"InitializeCriticalSectionEx failed: Win32 error %lu",
				(unsigned long)win_error);
		return CK_TLS_ERROR;
	}
	set->lock_initialized = 1;
	set->listeners = (ck_config_listener_t *)malloc(
			config->listener_count * sizeof(*set->listeners));
	set->virtual_hosts = (ck_config_virtual_host_t *)malloc(
			config->virtual_host_count * sizeof(*set->virtual_hosts));
	set->servers = (ck_tls_server_t *)calloc(
			config->virtual_host_count, sizeof(*set->servers));
	set->callback_args =
			(ck_tls_context_set_callback_arg_t *)calloc(
				config->listener_count, sizeof(*set->callback_args));
	if (set->listeners == NULL || set->virtual_hosts == NULL ||
			set->servers == NULL || set->callback_args == NULL)
	{
		ck_tls_context_set_set_error(set,
				"out of memory allocating TLS routing snapshot and contexts");
		goto failed;
	}
	memcpy(set->listeners, config->listeners,
			config->listener_count * sizeof(*set->listeners));
	memcpy(set->virtual_hosts, config->virtual_hosts,
			config->virtual_host_count * sizeof(*set->virtual_hosts));
	set->listener_count = config->listener_count;
	set->virtual_host_count = config->virtual_host_count;
	set->server_count = config->virtual_host_count;
	set->callback_arg_count = config->listener_count;
	for (host_index = 0; host_index < set->callback_arg_count; host_index++)
	{
		set->callback_args[host_index].set = set;
		set->callback_args[host_index].listener_index = host_index;
	}

	for (host_index = 0; host_index < set->server_count; host_index++)
	{
		const ck_config_virtual_host_t *host =
				&set->virtual_hosts[host_index];
		const ck_config_listener_t *listener;
		const char *server_names[CK_CONFIG_MAX_SERVER_NAMES_PER_VHOST];
		ck_tls_server_options_t options;
		size_t name_index;
		int result;

		if (host->listener_index >= set->listener_count ||
				host->server_name_count >
				CK_CONFIG_MAX_SERVER_NAMES_PER_VHOST)
		{
			(void)snprintf(set->error, sizeof(set->error),
					"virtual host '%s' has an invalid listener or name count",
					host->id);
			goto failed;
		}
		listener = &set->listeners[host->listener_index];
		for (name_index = 0; name_index < host->server_name_count;
				name_index++)
		{
			server_names[name_index] = host->server_names[name_index];
		}

		memset(&options, 0, sizeof(options));
		options.certificate_chain_path = host->tls_certificate_chain_path;
		options.private_key_path = host->tls_private_key_path;
		if (host->server_name_count != 0)
		{
			options.server_dns_names = server_names;
			options.server_dns_name_count = host->server_name_count;
		}
		if (host->is_default)
		{
			options.server_ip_address = listener->address_text;
		}
		if (host->tls_client_ca_configured)
		{
			options.client_ca_path = host->tls_client_ca_path;
		}
		if (host->tls_client_crl_configured)
		{
			options.client_crl_path = host->tls_client_crl_path;
		}
		options.require_client_certificate = host->tls_client_auth_required;
		options.client_verify_depth = host->tls_client_verify_depth;
		options.client_verify_depth_configured =
				host->tls_client_verify_depth_configured;
		options.bio_buffer_size = bio_buffer_size;

		result = ck_tls_server_init_with_options(
				&set->servers[host_index], &options);
		if (result != CK_TLS_OK)
		{
			(void)snprintf(set->error, sizeof(set->error),
					"virtual host '%s' TLS preparation failed: %s",
					host->id,
					ck_tls_server_error(&set->servers[host_index]));
			goto failed;
		}
		set->servers[host_index].context_set_owner = set;
		set->servers[host_index].context_set_owned = 1;
	}
	for (host_index = 0; host_index < set->server_count; host_index++)
	{
		const ck_config_virtual_host_t *host =
				&set->virtual_hosts[host_index];
		SSL_CTX *context =
				(SSL_CTX *)set->servers[host_index].native_context;

		SSL_CTX_set_client_hello_cb(context,
				ck_tls_context_set_client_hello_cb,
				&set->callback_args[host->listener_index]);
	}
	set->initialized = 1;
	return CK_TLS_OK;

failed:
	set->closing = 1;
	{
		char saved_error[sizeof(set->error)];
		int cleanup_result;

		memcpy(saved_error, set->error, sizeof(set->error));
		cleanup_result = ck_tls_context_set_release(set);
		if (cleanup_result != CK_TLS_OK)
		{
			size_t length;

			memcpy(set->error, saved_error, sizeof(set->error));
			length = strlen(set->error);
			if (length < sizeof(set->error) - 1U)
			{
				(void)snprintf(set->error + length,
						sizeof(set->error) - length,
						"; rollback is pending (%s)",
						cleanup_result == CK_TLS_BUSY ?
						"active TLS sessions" : "context destruction error");
			}
		}
	}
	return CK_TLS_ERROR;
}

int ck_tls_session_init_for_listener(ck_tls_context_set_t *set,
		size_t listener_index, ck_tls_session_t *session)
{
	size_t default_host_index;
	int result;

	if (set == NULL || session == NULL || !set->lock_initialized)
	{
		return CK_TLS_INVALID;
	}
	EnterCriticalSection(&set->lock);
	if (!set->initialized || set->closing ||
			set->active_sessions == LONG_MAX)
	{
		LeaveCriticalSection(&set->lock);
		return CK_TLS_BUSY;
	}
	if (listener_index >= set->listener_count)
	{
		LeaveCriticalSection(&set->lock);
		return CK_TLS_INVALID;
	}
	default_host_index =
		set->listeners[listener_index].default_virtual_host_index;
	if (default_host_index >= set->server_count)
	{
		LeaveCriticalSection(&set->lock);
		return CK_TLS_INVALID;
	}
	set->active_sessions++;
	LeaveCriticalSection(&set->lock);

	result = ck_tls_session_init_with_owner(session,
			&set->servers[default_host_index], set,
			ck_tls_context_set_release_session);
	if (result != CK_TLS_OK)
	{
		ck_tls_context_set_release_session(set);
		return result;
	}
	session->selected_virtual_host_index = default_host_index;
	return CK_TLS_OK;
}

int ck_tls_context_set_destroy(ck_tls_context_set_t *set)
{
	int result;

	if (set == NULL)
	{
		return CK_TLS_INVALID;
	}
	if (!set->lock_initialized)
	{
		return set->servers == NULL && set->server_count == 0 &&
				set->listeners == NULL && set->virtual_hosts == NULL &&
				set->callback_args == NULL ? CK_TLS_OK : CK_TLS_INVALID;
	}
	EnterCriticalSection(&set->lock);
	set->closing = 1;
	if (set->active_sessions != 0)
	{
		LeaveCriticalSection(&set->lock);
		ck_tls_context_set_set_error(set,
				"TLS context set still has active sessions; destruction may be retried after they retire");
		return CK_TLS_BUSY;
	}
	LeaveCriticalSection(&set->lock);

	result = ck_tls_context_set_release(set);
	if (result == CK_TLS_BUSY)
	{
		ck_tls_context_set_set_error(set,
				"TLS context set still has active direct server sessions; destruction may be retried");
	}
	else if (result != CK_TLS_OK)
	{
		ck_tls_context_set_set_error(set,
				"TLS context set destruction failed; ownership is retained for retry");
	}
	else
	{
		set->error[0] = '\0';
	}
	return result;
}

const char *ck_tls_context_set_error(const ck_tls_context_set_t *set)
{
	return set == NULL ? "invalid TLS context set" : set->error;
}
