#include "ck_tls_context_set.h"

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
		result = ck_tls_server_destroy(server);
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
	set->closing = 0;
	set->initialized = 0;
	return CK_TLS_OK;
}

int ck_tls_context_set_init(ck_tls_context_set_t *set,
		const ck_config_t *config, size_t bio_buffer_size)
{
	char config_error[256];
	size_t host_index;

	if (set == NULL || config == NULL || set->servers != NULL ||
			set->server_count != 0 || set->closing || set->initialized)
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
			config->virtual_host_count > CK_CONFIG_MAX_VIRTUAL_HOSTS ||
			config->virtual_host_count >
					((size_t)-1) / sizeof(*set->servers))
	{
		ck_tls_context_set_set_error(set,
				"TLS context preparation requires a bounded listener/vhost configuration");
		return CK_TLS_INVALID;
	}
	set->servers = (ck_tls_server_t *)calloc(config->virtual_host_count,
			sizeof(*set->servers));
	if (set->servers == NULL)
	{
		ck_tls_context_set_set_error(set,
				"out of memory allocating TLS context set");
		return CK_TLS_ERROR;
	}
	set->server_count = config->virtual_host_count;

	for (host_index = 0; host_index < config->virtual_host_count;
			host_index++)
	{
		const ck_config_virtual_host_t *host =
				&config->virtual_hosts[host_index];
		const ck_config_listener_t *listener;
		const char *server_names[CK_CONFIG_MAX_SERVER_NAMES_PER_VHOST];
		ck_tls_server_options_t options;
		size_t name_index;
		int result;

		if (host->listener_index >= config->listener_count ||
				host->server_name_count >
				CK_CONFIG_MAX_SERVER_NAMES_PER_VHOST)
		{
			(void)snprintf(set->error, sizeof(set->error),
					"virtual host '%s' has an invalid listener or name count",
					host->id);
			goto failed;
		}
		listener = &config->listeners[host->listener_index];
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
	}

	set->initialized = 1;
	return CK_TLS_OK;

failed:
	set->closing = 1;
	{
		char saved_error[sizeof(set->error)];
		int cleanup_result;

		memcpy(saved_error, set->error, sizeof(saved_error));
		cleanup_result = ck_tls_context_set_release(set);
		memcpy(set->error, saved_error, sizeof(set->error));
		if (cleanup_result != CK_TLS_OK)
		{
			size_t length = strlen(set->error);

			if (length < sizeof(set->error) - 1U)
			{
				(void)snprintf(set->error + length,
						sizeof(set->error) - length,
						"; rollback is pending (%s)",
						cleanup_result == CK_TLS_BUSY
						? "active TLS sessions" : "context destruction error");
			}
		}
	}
	return CK_TLS_ERROR;
}

int ck_tls_context_set_destroy(ck_tls_context_set_t *set)
{
	int result;

	if (set == NULL)
	{
		return CK_TLS_INVALID;
	}
	if (set->servers == NULL && set->server_count == 0)
	{
		set->initialized = 0;
		set->closing = 0;
		return CK_TLS_OK;
	}
	if (set->servers == NULL || set->server_count == 0)
	{
		ck_tls_context_set_set_error(set,
				"TLS context set has inconsistent ownership state");
		return CK_TLS_INVALID;
	}
	set->closing = 1;
	result = ck_tls_context_set_release(set);
	if (result == CK_TLS_BUSY)
	{
		ck_tls_context_set_set_error(set,
				"TLS context set still has active sessions; destruction may be retried");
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
