#include "ck_config.h"
#include "../tls/ck_tls_policy.h"

#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CK_CONFIG_LINE_SIZE 4096
#define CK_CONFIG_MAX_ARGS 8
#define CK_CONFIG_DEFAULT_CLASS_PATH "build/classes"

static int ck_config_set_error(char *error, size_t error_size,
		size_t line, const char *message)
{
	if (error != NULL && error_size > 0)
	{
		(void)snprintf(error, error_size, "line %zu: %s", line, message);
	}

	return -1;
}

static char *ck_config_copy_string(const char *value, size_t length)
{
	char *copy;

	copy = malloc(length + 1);
	if (copy == NULL)
	{
		return NULL;
	}

	memcpy(copy, value, length);
	copy[length] = '\0';
	return copy;
}

/*
 * Keep this copy synchronized with every owning field in ck_config_t.
 * Directive handlers operate on the copy so failed loads cannot mutate the
 * caller's current configuration.
 */
static int ck_config_clone(ck_config_t *destination,
		const ck_config_t *source)
{
	if (destination == NULL || source == NULL || source->class_path == NULL)
	{
		return -1;
	}

	memset(destination, 0, sizeof(*destination));
	destination->class_path = ck_config_copy_string(
			source->class_path, strlen(source->class_path));
	if (destination->class_path == NULL)
	{
		return -1;
	}

	destination->class_path_configured = source->class_path_configured;
	if (source->tls_certificate_chain_path != NULL)
	{
		destination->tls_certificate_chain_path = ck_config_copy_string(
				source->tls_certificate_chain_path,
				strlen(source->tls_certificate_chain_path));
		if (destination->tls_certificate_chain_path == NULL)
		{
			goto failed;
		}
	}
	if (source->tls_private_key_path != NULL)
	{
		destination->tls_private_key_path = ck_config_copy_string(
				source->tls_private_key_path,
				strlen(source->tls_private_key_path));
		if (destination->tls_private_key_path == NULL)
		{
			goto failed;
		}
	}
	if (source->tls_server_dns_name != NULL)
	{
		destination->tls_server_dns_name = ck_config_copy_string(
				source->tls_server_dns_name,
				strlen(source->tls_server_dns_name));
		if (destination->tls_server_dns_name == NULL)
		{
			goto failed;
		}
	}
	if (source->tls_server_ip_address != NULL)
	{
		destination->tls_server_ip_address = ck_config_copy_string(
				source->tls_server_ip_address,
				strlen(source->tls_server_ip_address));
		if (destination->tls_server_ip_address == NULL)
		{
			goto failed;
		}
	}
	if (source->tls_client_ca_path != NULL)
	{
		destination->tls_client_ca_path = ck_config_copy_string(
				source->tls_client_ca_path,
				strlen(source->tls_client_ca_path));
		if (destination->tls_client_ca_path == NULL)
		{
			goto failed;
		}
	}
	if (source->tls_client_crl_path != NULL)
	{
		destination->tls_client_crl_path = ck_config_copy_string(
				source->tls_client_crl_path,
				strlen(source->tls_client_crl_path));
		if (destination->tls_client_crl_path == NULL)
		{
			goto failed;
		}
	}
	destination->tls_server_dns_name_configured =
			source->tls_server_dns_name_configured;
	destination->tls_server_ip_address_configured =
			source->tls_server_ip_address_configured;
	destination->tls_client_ca_configured = source->tls_client_ca_configured;
	destination->tls_client_crl_configured = source->tls_client_crl_configured;
	destination->tls_client_auth_required = source->tls_client_auth_required;
	destination->tls_client_auth_configured = source->tls_client_auth_configured;
	destination->tls_client_verify_depth = source->tls_client_verify_depth;
	destination->tls_client_verify_depth_configured =
			source->tls_client_verify_depth_configured;
	destination->tls_certificate_chain_configured =
			source->tls_certificate_chain_configured;
	destination->tls_private_key_configured =
			source->tls_private_key_configured;
	if (source->listener_count > CK_CONFIG_MAX_LISTENERS ||
			source->virtual_host_count > CK_CONFIG_MAX_VIRTUAL_HOSTS ||
			(source->listener_count > 0 &&
			(source->listeners == NULL ||
			 source->listener_capacity < source->listener_count)) ||
			(source->virtual_host_count > 0 &&
			(source->virtual_hosts == NULL ||
			 source->virtual_host_capacity < source->virtual_host_count)))
	{
		goto failed;
	}
	if (source->listener_count > 0)
	{
		destination->listeners = (ck_config_listener_t *)malloc(
				source->listener_count * sizeof(*destination->listeners));
		if (destination->listeners == NULL)
		{
			goto failed;
		}
		memcpy(destination->listeners, source->listeners,
				source->listener_count * sizeof(*destination->listeners));
		destination->listener_count = source->listener_count;
		destination->listener_capacity = source->listener_count;
	}
	if (source->virtual_host_count > 0)
	{
		destination->virtual_hosts = (ck_config_virtual_host_t *)malloc(
				source->virtual_host_count * sizeof(*destination->virtual_hosts));
		if (destination->virtual_hosts == NULL)
		{
			goto failed;
		}
		memcpy(destination->virtual_hosts, source->virtual_hosts,
				source->virtual_host_count * sizeof(*destination->virtual_hosts));
		destination->virtual_host_count = source->virtual_host_count;
		destination->virtual_host_capacity = source->virtual_host_count;
	}
	return 0;

failed:
	ck_config_destroy(destination);
	return -1;
}

int ck_config_set_class_path(ck_config_t *config, const char *value,
		char *error, size_t error_size)
{
	char *path;

	if (config == NULL || value == NULL || value[0] == '\0')
	{
		if (error != NULL && error_size > 0)
		{
			(void)snprintf(error, error_size,
					"class_path requires a non-empty value");
		}
		return -1;
	}

	if (config->class_path_configured)
	{
		if (error != NULL && error_size > 0)
		{
			(void)snprintf(error, error_size,
					"duplicate class_path directive");
		}
		return -1;
	}

	path = ck_config_copy_string(value, strlen(value));
	if (path == NULL)
	{
		if (error != NULL && error_size > 0)
		{
			(void)snprintf(error, error_size, "out of memory");
		}
		return -1;
	}

	free(config->class_path);
	config->class_path = path;
	config->class_path_configured = 1;
	return 0;
}

static int ck_config_set_unique_path(char **path_slot, int *configured,
		const char *value, const char *name, char *error, size_t error_size)
{
	char *path;

	if (path_slot == NULL || configured == NULL || value == NULL ||
			value[0] == '\0')
	{
		if (error != NULL && error_size > 0)
		{
			(void)snprintf(error, error_size,
					"%s requires a non-empty value", name);
		}
		return -1;
	}
	if (*configured)
	{
		if (error != NULL && error_size > 0)
		{
			(void)snprintf(error, error_size, "duplicate %s directive", name);
		}
		return -1;
	}

	path = ck_config_copy_string(value, strlen(value));
	if (path == NULL)
	{
		if (error != NULL && error_size > 0)
		{
			(void)snprintf(error, error_size, "out of memory");
		}
		return -1;
	}

	free(*path_slot);
	*path_slot = path;
	*configured = 1;
	return 0;
}

int ck_config_set_tls_certificate_chain(ck_config_t *config,
		const char *value, char *error, size_t error_size)
{
	if (config == NULL)
	{
		return -1;
	}
	return ck_config_set_unique_path(&config->tls_certificate_chain_path,
			&config->tls_certificate_chain_configured, value,
			"tls_certificate_chain", error, error_size);
}

int ck_config_set_tls_private_key(ck_config_t *config,
		const char *value, char *error, size_t error_size)
{
	if (config == NULL)
	{
		return -1;
	}
	return ck_config_set_unique_path(&config->tls_private_key_path,
			&config->tls_private_key_configured, value,
			"tls_private_key", error, error_size);
}

int ck_config_set_tls_server_dns_name(ck_config_t *config,
		const char *value, char *error, size_t error_size)
{
	char *name;

	if (config == NULL || !ck_tls_server_dns_name_is_valid(value))
	{
		if (error != NULL && error_size > 0)
		{
			(void)snprintf(error, error_size,
					"tls_server_dns_name must be an ASCII DNS name in A-label form");
		}
		return -1;
	}
	if (config->tls_server_dns_name_configured)
	{
		if (error != NULL && error_size > 0)
		{
			(void)snprintf(error, error_size,
					"duplicate tls_server_dns_name directive");
		}
		return -1;
	}
	name = ck_config_copy_string(value, strlen(value));
	if (name == NULL)
	{
		if (error != NULL && error_size > 0)
		{
			(void)snprintf(error, error_size, "out of memory");
		}
		return -1;
	}
	free(config->tls_server_dns_name);
	config->tls_server_dns_name = name;
	config->tls_server_dns_name_configured = 1;
	return 0;
}

int ck_config_set_tls_server_ip_address(ck_config_t *config,
		const char *value, char *error, size_t error_size)
{
	char *address;
	size_t length;

	if (config == NULL || value == NULL || value[0] == '\0' ||
			(length = strlen(value)) > 45)
	{
		if (error != NULL && error_size > 0)
		{
			(void)snprintf(error, error_size,
					"tls_server_ip_address must be a non-empty IPv4 or IPv6 literal of at most 45 characters");
		}
		return -1;
	}
	if (config->tls_server_ip_address_configured)
	{
		if (error != NULL && error_size > 0)
		{
			(void)snprintf(error, error_size,
					"duplicate tls_server_ip_address directive");
		}
		return -1;
	}
	address = ck_config_copy_string(value, length);
	if (address == NULL)
	{
		if (error != NULL && error_size > 0)
		{
			(void)snprintf(error, error_size, "out of memory");
		}
		return -1;
	}
	free(config->tls_server_ip_address);
	config->tls_server_ip_address = address;
	config->tls_server_ip_address_configured = 1;
	return 0;
}

int ck_config_set_tls_client_ca(ck_config_t *config,
		const char *value, char *error, size_t error_size)
{
	if (config == NULL)
	{
		return -1;
	}
	return ck_config_set_unique_path(&config->tls_client_ca_path,
			&config->tls_client_ca_configured, value,
			"tls_client_ca", error, error_size);
}

int ck_config_set_tls_client_crl(ck_config_t *config,
		const char *value, char *error, size_t error_size)
{
	if (config == NULL)
	{
		return -1;
	}
	return ck_config_set_unique_path(&config->tls_client_crl_path,
			&config->tls_client_crl_configured, value,
			"tls_client_crl", error, error_size);
}

int ck_config_set_tls_client_auth(ck_config_t *config,
		const char *value, char *error, size_t error_size)
{
	if (config == NULL || value == NULL)
	{
		return -1;
	}
	if (config->tls_client_auth_configured)
	{
		if (error != NULL && error_size > 0)
		{
			(void)snprintf(error, error_size,
					"duplicate tls_client_auth directive");
		}
		return -1;
	}
	if (strcmp(value, "none") == 0)
	{
		config->tls_client_auth_required = 0;
	}
	else if (strcmp(value, "required") == 0)
	{
		config->tls_client_auth_required = 1;
	}
	else
	{
		if (error != NULL && error_size > 0)
		{
			(void)snprintf(error, error_size,
					"tls_client_auth must be none or required");
		}
		return -1;
	}
	config->tls_client_auth_configured = 1;
	return 0;
}

int ck_config_set_tls_client_verify_depth(ck_config_t *config,
		const char *value, char *error, size_t error_size)
{
	const unsigned char *cursor;
	int depth = 0;

	if (config == NULL || value == NULL || value[0] == '\0')
	{
		if (error != NULL && error_size > 0)
		{
			(void)snprintf(error, error_size,
					"tls_client_verify_depth must be an integer from 0 to %d",
					CK_TLS_CLIENT_VERIFY_DEPTH_MAX);
		}
		return -1;
	}
	if (config->tls_client_verify_depth_configured)
	{
		if (error != NULL && error_size > 0)
		{
			(void)snprintf(error, error_size,
					"duplicate tls_client_verify_depth directive");
		}
		return -1;
	}

	for (cursor = (const unsigned char *)value; *cursor != '\0'; cursor++)
	{
		int digit;

		if (*cursor < '0' || *cursor > '9')
		{
			if (error != NULL && error_size > 0)
			{
				(void)snprintf(error, error_size,
						"tls_client_verify_depth must be an integer from 0 to %d",
						CK_TLS_CLIENT_VERIFY_DEPTH_MAX);
			}
			return -1;
		}
		digit = (int)(*cursor - '0');
		if (depth > (CK_TLS_CLIENT_VERIFY_DEPTH_MAX - digit) / 10)
		{
			if (error != NULL && error_size > 0)
			{
				(void)snprintf(error, error_size,
						"tls_client_verify_depth must be between 0 and %d",
						CK_TLS_CLIENT_VERIFY_DEPTH_MAX);
			}
			return -1;
		}
		depth = depth * 10 + digit;
	}

	config->tls_client_verify_depth = depth;
	config->tls_client_verify_depth_configured = 1;
	return 0;
}


static int ck_config_set_message(char *error, size_t error_size,
		const char *message)
{
	if (error != NULL && error_size > 0)
	{
		(void)snprintf(error, error_size, "%s", message);
	}
	return -1;
}

static int ck_config_parse_unsigned(const char *text, unsigned int minimum,
		unsigned int maximum, unsigned int *value)
{
	const unsigned char *cursor;
	unsigned int parsed = 0;

	if (text == NULL || text[0] == '\0' || value == NULL)
	{
		return -1;
	}
	for (cursor = (const unsigned char *)text; *cursor != '\0'; cursor++)
	{
		unsigned int digit;

		if (*cursor < '0' || *cursor > '9')
		{
			return -1;
		}
		digit = (unsigned int)(*cursor - '0');
		if (parsed > (maximum - digit) / 10U)
		{
			return -1;
		}
		parsed = parsed * 10U + digit;
	}
	if (parsed < minimum || parsed > maximum)
	{
		return -1;
	}
	*value = parsed;
	return 0;
}

static int ck_config_normalize_identifier(const char *input,
		char output[CK_CONFIG_IDENTIFIER_CAPACITY])
{
	size_t length;
	size_t index;

	if (input == NULL)
	{
		return -1;
	}
	length = strlen(input);
	if (length == 0 || length >= CK_CONFIG_IDENTIFIER_CAPACITY)
	{
		return -1;
	}
	for (index = 0; index < length; index++)
	{
		unsigned char ch = (unsigned char)input[index];

		if (!((ch >= 'A' && ch <= 'Z') ||
				(ch >= 'a' && ch <= 'z') ||
				(ch >= '0' && ch <= '9') ||
				(index > 0 && (ch == '_' || ch == '-'))))
		{
			return -1;
		}
		if (ch >= 'A' && ch <= 'Z')
		{
			ch = (unsigned char)(ch - 'A' + 'a');
		}
		output[index] = (char)ch;
	}
	output[length] = '\0';
	return 0;
}

static int ck_config_parse_ipv4_bytes(const char *text, size_t length,
		unsigned char address[4])
{
	size_t position = 0;
	size_t part;

	for (part = 0; part < 4U; part++)
	{
		size_t start = position;
		unsigned int octet = 0;

		while (position < length &&
				text[position] >= '0' && text[position] <= '9')
		{
			unsigned int digit =
					(unsigned int)(text[position] - '0');

			if (octet > (255U - digit) / 10U)
			{
				return -1;
			}
			octet = octet * 10U + digit;
			position++;
		}
		if (position == start ||
				(position - start > 1U && text[start] == '0'))
		{
			return -1;
		}
		address[part] = (unsigned char)octet;
		if (part < 3U)
		{
			if (position >= length || text[position] != '.')
			{
				return -1;
			}
			position++;
		}
	}
	return position == length ? 0 : -1;
}

static int ck_config_parse_ipv6_part(const char *text, size_t length,
		int allow_ipv4_tail, uint16_t groups[8], size_t *group_count)
{
	size_t position = 0;

	while (position < length)
	{
		size_t start = position;
		size_t token_length;
		size_t index;
		unsigned int value = 0;

		while (position < length && text[position] != ':')
		{
			position++;
		}
		token_length = position - start;
		if (token_length == 0)
		{
			return -1;
		}
		if (memchr(text + start, '.', token_length) != NULL)
		{
			unsigned char ipv4[4];

			if (!allow_ipv4_tail || position != length ||
					*group_count > 6U ||
					ck_config_parse_ipv4_bytes(text + start, token_length,
							ipv4) != 0)
			{
				return -1;
			}
			groups[(*group_count)++] =
					(uint16_t)(((uint16_t)ipv4[0] << 8) | ipv4[1]);
			groups[(*group_count)++] =
					(uint16_t)(((uint16_t)ipv4[2] << 8) | ipv4[3]);
		}
		else
		{
			if (token_length > 4U || *group_count >= 8U)
			{
				return -1;
			}
			for (index = 0; index < token_length; index++)
			{
				unsigned char ch = (unsigned char)text[start + index];
				unsigned int digit;

				if (ch >= '0' && ch <= '9')
				{
					digit = (unsigned int)(ch - '0');
				}
				else if (ch >= 'a' && ch <= 'f')
				{
					digit = (unsigned int)(ch - 'a' + 10);
				}
				else if (ch >= 'A' && ch <= 'F')
				{
					digit = (unsigned int)(ch - 'A' + 10);
				}
				else
				{
					return -1;
				}
				value = (value << 4) | digit;
			}
			groups[(*group_count)++] = (uint16_t)value;
		}
		if (position < length)
		{
			position++;
			if (position == length)
			{
				return -1;
			}
		}
	}
	return 0;
}

static int ck_config_parse_ipv6_bytes(const char *text,
		unsigned char address[16])
{
	const char *compression = NULL;
	const char *cursor;
	uint16_t left[8] = { 0 };
	uint16_t right[8] = { 0 };
	uint16_t groups[8] = { 0 };
	size_t left_count = 0;
	size_t right_count = 0;
	size_t total = 0;
	size_t index;

	for (cursor = text; cursor[0] != '\0'; cursor++)
	{
		if (cursor[0] == ':' && cursor[1] == ':')
		{
			if (compression != NULL)
			{
				return -1;
			}
			compression = cursor;
			cursor++;
		}
	}
	if (compression == NULL)
	{
		if (ck_config_parse_ipv6_part(text, strlen(text), 1,
				groups, &total) != 0 || total != 8U)
		{
			return -1;
		}
	}
	else
	{
		size_t left_length = (size_t)(compression - text);
		const char *right_text = compression + 2;
		size_t right_length = strlen(right_text);

		if (ck_config_parse_ipv6_part(text, left_length, 0,
				left, &left_count) != 0 ||
				ck_config_parse_ipv6_part(right_text, right_length, 1,
						right, &right_count) != 0)
		{
			return -1;
		}
		total = left_count + right_count;
		if (total >= 8U)
		{
			return -1;
		}
		for (index = 0; index < left_count; index++)
		{
			groups[index] = left[index];
		}
		for (index = 0; index < 8U - total; index++)
		{
			groups[left_count + index] = 0;
		}
		for (index = 0; index < right_count; index++)
		{
			groups[8U - right_count + index] = right[index];
		}
	}
	for (index = 0; index < 8U; index++)
	{
		address[index * 2U] = (unsigned char)(groups[index] >> 8);
		address[index * 2U + 1U] =
				(unsigned char)(groups[index] & 0xffU);
	}
	return 0;
}

static int ck_config_parse_ip_address(const char *text,
		unsigned char address[16], size_t *address_length)
{
	size_t length;
	size_t index;
	int all_zero = 1;

	if (text == NULL || address == NULL || address_length == NULL)
	{
		return -1;
	}
	length = strlen(text);
	if (length == 0 || length >= CK_CONFIG_ADDRESS_TEXT_CAPACITY ||
			strchr(text, '%') != NULL)
	{
		return -1;
	}
	memset(address, 0, 16U);
	if (strchr(text, ':') == NULL)
	{
		if (ck_config_parse_ipv4_bytes(text, length, address) != 0 ||
				address[0] == 0U || address[0] >= 224U)
		{
			return -1;
		}
		*address_length = 4U;
		return 0;
	}
	if (ck_config_parse_ipv6_bytes(text, address) != 0)
	{
		return -1;
	}
	for (index = 0; index < 16U; index++)
	{
		if (address[index] != 0U)
		{
			all_zero = 0;
			break;
		}
	}
	if (all_zero || address[0] == 0xffU ||
			(address[0] == 0xfeU && (address[1] & 0xc0U) == 0x80U))
	{
		return -1;
	}
	*address_length = 16U;
	return 0;
}

static ck_config_listener_t *ck_config_find_listener(
		ck_config_t *config, const char *id)
{
	char normalized[CK_CONFIG_IDENTIFIER_CAPACITY];
	size_t index;

	if (config == NULL ||
			ck_config_normalize_identifier(id, normalized) != 0)
	{
		return NULL;
	}
	for (index = 0; index < config->listener_count; index++)
	{
		if (strcmp(config->listeners[index].id, normalized) == 0)
		{
			return &config->listeners[index];
		}
	}
	return NULL;
}

static ck_config_virtual_host_t *ck_config_find_virtual_host(
		ck_config_t *config, const char *id)
{
	char normalized[CK_CONFIG_IDENTIFIER_CAPACITY];
	size_t index;

	if (config == NULL ||
			ck_config_normalize_identifier(id, normalized) != 0)
	{
		return NULL;
	}
	for (index = 0; index < config->virtual_host_count; index++)
	{
		if (strcmp(config->virtual_hosts[index].id, normalized) == 0)
		{
			return &config->virtual_hosts[index];
		}
	}
	return NULL;
}

static int ck_config_reserve_listeners(ck_config_t *config,
		char *error, size_t error_size)
{
	size_t capacity;
	ck_config_listener_t *listeners;

	if (config->listener_count >= CK_CONFIG_MAX_LISTENERS)
	{
		return ck_config_set_message(error, error_size,
				"listener count exceeds the configured maximum");
	}
	if (config->listener_count < config->listener_capacity)
	{
		return 0;
	}
	capacity = config->listener_capacity == 0 ? 4U :
			config->listener_capacity * 2U;
	if (capacity > CK_CONFIG_MAX_LISTENERS)
	{
		capacity = CK_CONFIG_MAX_LISTENERS;
	}
	listeners = (ck_config_listener_t *)realloc(config->listeners,
			capacity * sizeof(*listeners));
	if (listeners == NULL)
	{
		return ck_config_set_message(error, error_size, "out of memory");
	}
	memset(listeners + config->listener_capacity, 0,
			(capacity - config->listener_capacity) * sizeof(*listeners));
	config->listeners = listeners;
	config->listener_capacity = capacity;
	return 0;
}

static int ck_config_reserve_virtual_hosts(ck_config_t *config,
		char *error, size_t error_size)
{
	size_t capacity;
	ck_config_virtual_host_t *hosts;

	if (config->virtual_host_count >= CK_CONFIG_MAX_VIRTUAL_HOSTS)
	{
		return ck_config_set_message(error, error_size,
				"virtual host count exceeds the configured maximum");
	}
	if (config->virtual_host_count < config->virtual_host_capacity)
	{
		return 0;
	}
	capacity = config->virtual_host_capacity == 0 ? 4U :
			config->virtual_host_capacity * 2U;
	if (capacity > CK_CONFIG_MAX_VIRTUAL_HOSTS)
	{
		capacity = CK_CONFIG_MAX_VIRTUAL_HOSTS;
	}
	hosts = (ck_config_virtual_host_t *)realloc(config->virtual_hosts,
			capacity * sizeof(*hosts));
	if (hosts == NULL)
	{
		return ck_config_set_message(error, error_size, "out of memory");
	}
	memset(hosts + config->virtual_host_capacity, 0,
			(capacity - config->virtual_host_capacity) * sizeof(*hosts));
	config->virtual_hosts = hosts;
	config->virtual_host_capacity = capacity;
	return 0;
}

int ck_config_add_listener(ck_config_t *config, const char *id,
		const char *address, const char *port, const char *backlog,
		const char *max_connections, char *error, size_t error_size)
{
	ck_config_listener_t entry;
	unsigned int parsed_port;
	unsigned int parsed_backlog;
	unsigned int parsed_max_connections;
	size_t index;

	if (config == NULL)
	{
		return ck_config_set_message(error, error_size,
				"listen requires an initialized configuration");
	}
	memset(&entry, 0, sizeof(entry));
	if (ck_config_normalize_identifier(id, entry.id) != 0)
	{
		return ck_config_set_message(error, error_size,
				"listen requires a valid listener identifier");
	}
	if (ck_config_parse_ip_address(address, entry.address_bytes,
			&entry.address_length) != 0)
	{
		return ck_config_set_message(error, error_size,
				"listen address must be a concrete unicast IPv4 or IPv6 literal without a zone identifier");
	}
	if (ck_config_parse_unsigned(port, 1U, 65535U, &parsed_port) != 0)
	{
		return ck_config_set_message(error, error_size,
				"listen port must be an integer from 1 to 65535");
	}
	if (ck_config_parse_unsigned(backlog, 1U, 65535U,
			&parsed_backlog) != 0)
	{
		return ck_config_set_message(error, error_size,
				"listen backlog must be an integer from 1 to 65535");
	}
	if (ck_config_parse_unsigned(max_connections, 1U,
			CK_CONFIG_MAX_CONNECTIONS, &parsed_max_connections) != 0)
	{
		return ck_config_set_message(error, error_size,
				"listen max_connections must be an integer from 1 to 65535");
	}
	for (index = 0; index < config->listener_count; index++)
	{
		const ck_config_listener_t *existing = &config->listeners[index];

		if (strcmp(existing->id, entry.id) == 0)
		{
			return ck_config_set_message(error, error_size,
					"duplicate listener identifier");
		}
		if (existing->port == (uint16_t)parsed_port &&
				existing->address_length == entry.address_length &&
				memcmp(existing->address_bytes, entry.address_bytes,
						entry.address_length) == 0)
		{
			return ck_config_set_message(error, error_size,
					"duplicate listener endpoint");
		}
	}
	if (ck_config_reserve_listeners(config, error, error_size) != 0)
	{
		return -1;
	}
	(void)snprintf(entry.address_text, sizeof(entry.address_text), "%s",
			address);
	entry.port = (uint16_t)parsed_port;
	entry.backlog = (uint16_t)parsed_backlog;
	entry.max_connections = (uint32_t)parsed_max_connections;
	config->listeners[config->listener_count++] = entry;
	return 0;
}

int ck_config_add_virtual_host(ck_config_t *config,
		const char *listener_id, const char *virtual_host_id,
		const char *role, char *error, size_t error_size)
{
	ck_config_listener_t *listener;
	ck_config_virtual_host_t entry;
	size_t index;

	memset(&entry, 0, sizeof(entry));
	if (config == NULL ||
			ck_config_normalize_identifier(virtual_host_id, entry.id) != 0)
	{
		return ck_config_set_message(error, error_size,
				"virtual_host requires a valid virtual-host identifier");
	}
	listener = ck_config_find_listener(config, listener_id);
	if (listener == NULL)
	{
		return ck_config_set_message(error, error_size,
				"virtual_host references an unknown listener");
	}
	if (role == NULL ||
			(strcmp(role, "default") != 0 && strcmp(role, "named") != 0))
	{
		return ck_config_set_message(error, error_size,
				"virtual_host role must be default or named");
	}
	for (index = 0; index < config->virtual_host_count; index++)
	{
		if (strcmp(config->virtual_hosts[index].id, entry.id) == 0)
		{
			return ck_config_set_message(error, error_size,
					"duplicate virtual-host identifier");
		}
	}
	entry.listener_index = (size_t)(listener - config->listeners);
	entry.is_default = strcmp(role, "default") == 0;
	if (entry.is_default && listener->default_virtual_host_configured)
	{
		return ck_config_set_message(error, error_size,
				"listener has more than one default virtual host");
	}
	if (ck_config_reserve_virtual_hosts(config, error, error_size) != 0)
	{
		return -1;
	}
	config->virtual_hosts[config->virtual_host_count] = entry;
	if (entry.is_default)
	{
		listener = &config->listeners[entry.listener_index];
		listener->default_virtual_host_configured = 1;
		listener->default_virtual_host_index = config->virtual_host_count;
	}
	config->virtual_host_count++;
	return 0;
}

int ck_config_add_virtual_host_server_name(ck_config_t *config,
		const char *virtual_host_id, const char *server_name,
		char *error, size_t error_size)
{
	ck_config_virtual_host_t *host;
	char normalized[CK_CONFIG_SERVER_NAME_CAPACITY];
	size_t length;
	size_t host_index;
	size_t name_index;

	host = ck_config_find_virtual_host(config, virtual_host_id);
	if (host == NULL || !ck_tls_server_dns_name_is_valid(server_name))
	{
		return ck_config_set_message(error, error_size,
				"server_name requires a declared virtual host and an ASCII DNS A-label name without wildcard or trailing dot");
	}
	length = strlen(server_name);
	if (length >= sizeof(normalized))
	{
		return ck_config_set_message(error, error_size,
				"server_name is too long");
	}
	for (name_index = 0; name_index < length; name_index++)
	{
		unsigned char ch = (unsigned char)server_name[name_index];

		if (ch >= 'A' && ch <= 'Z')
		{
			ch = (unsigned char)(ch - 'A' + 'a');
		}
		normalized[name_index] = (char)ch;
	}
	normalized[length] = '\0';
	for (host_index = 0; host_index < config->virtual_host_count; host_index++)
	{
		const ck_config_virtual_host_t *other =
				&config->virtual_hosts[host_index];

		if (other->listener_index != host->listener_index)
		{
			continue;
		}
		for (name_index = 0; name_index < other->server_name_count;
				name_index++)
		{
			if (strcmp(other->server_names[name_index], normalized) == 0)
			{
				return ck_config_set_message(error, error_size,
						"duplicate server_name on one listener");
			}
		}
	}
	if (host->server_name_count >=
			CK_CONFIG_MAX_SERVER_NAMES_PER_VHOST)
	{
		return ck_config_set_message(error, error_size,
				"virtual host exceeds the server_name limit");
	}
	memcpy(host->server_names[host->server_name_count], normalized,
			length + 1U);
	host->server_name_count++;
	return 0;
}

static int ck_config_copy_virtual_host_path(char *destination,
		const char *value, char *error, size_t error_size)
{
	size_t length;
	size_t index;

	if (value == NULL)
	{
		return ck_config_set_message(error, error_size,
				"virtual-host TLS path must be non-empty");
	}
	length = strlen(value);
	if (length == 0 || length >= CK_CONFIG_PATH_CAPACITY)
	{
		return ck_config_set_message(error, error_size,
				"virtual-host TLS path is empty or too long");
	}
	for (index = 0; index < length; index++)
	{
		unsigned char ch = (unsigned char)value[index];

		if (ch < 0x20U || ch == 0x7fU)
		{
			return ck_config_set_message(error, error_size,
					"virtual-host TLS path contains a control character");
		}
	}
	memcpy(destination, value, length + 1U);
	return 0;
}

static int ck_config_set_virtual_host_path(ck_config_t *config,
		const char *virtual_host_id, const char *value, char *path_slot,
		int *configured, char *error, size_t error_size)
{
	if (ck_config_find_virtual_host(config, virtual_host_id) == NULL ||
			path_slot == NULL || configured == NULL)
	{
		return ck_config_set_message(error, error_size,
				"TLS directive references an unknown virtual host");
	}
	if (*configured)
	{
		return ck_config_set_message(error, error_size,
				"duplicate virtual-host TLS path directive");
	}
	if (ck_config_copy_virtual_host_path(path_slot, value,
			error, error_size) != 0)
	{
		return -1;
	}
	*configured = 1;
	return 0;
}

int ck_config_set_virtual_host_tls_certificate_chain(ck_config_t *config,
		const char *virtual_host_id, const char *value,
		char *error, size_t error_size)
{
	ck_config_virtual_host_t *host =
			ck_config_find_virtual_host(config, virtual_host_id);

	if (host == NULL)
	{
		return ck_config_set_message(error, error_size, "unknown virtual host");
	}
	return ck_config_set_virtual_host_path(config, virtual_host_id, value,
			host->tls_certificate_chain_path,
			&host->tls_certificate_chain_configured, error, error_size);
}

int ck_config_set_virtual_host_tls_private_key(ck_config_t *config,
		const char *virtual_host_id, const char *value,
		char *error, size_t error_size)
{
	ck_config_virtual_host_t *host =
			ck_config_find_virtual_host(config, virtual_host_id);

	if (host == NULL)
	{
		return ck_config_set_message(error, error_size, "unknown virtual host");
	}
	return ck_config_set_virtual_host_path(config, virtual_host_id, value,
			host->tls_private_key_path,
			&host->tls_private_key_configured, error, error_size);
}

int ck_config_set_virtual_host_tls_client_auth(ck_config_t *config,
		const char *virtual_host_id, const char *value,
		char *error, size_t error_size)
{
	ck_config_virtual_host_t *host =
			ck_config_find_virtual_host(config, virtual_host_id);

	if (host == NULL || value == NULL)
	{
		return ck_config_set_message(error, error_size,
				"virtual_host_tls_client_auth references an unknown host or has no value");
	}
	if (host->tls_client_auth_configured)
	{
		return ck_config_set_message(error, error_size,
				"duplicate virtual_host_tls_client_auth directive");
	}
	if (strcmp(value, "none") == 0)
	{
		host->tls_client_auth_required = 0;
	}
	else if (strcmp(value, "required") == 0)
	{
		host->tls_client_auth_required = 1;
	}
	else
	{
		return ck_config_set_message(error, error_size,
				"virtual_host_tls_client_auth must be none or required");
	}
	host->tls_client_auth_configured = 1;
	return 0;
}

int ck_config_set_virtual_host_tls_client_ca(ck_config_t *config,
		const char *virtual_host_id, const char *value,
		char *error, size_t error_size)
{
	ck_config_virtual_host_t *host =
			ck_config_find_virtual_host(config, virtual_host_id);

	if (host == NULL)
	{
		return ck_config_set_message(error, error_size, "unknown virtual host");
	}
	return ck_config_set_virtual_host_path(config, virtual_host_id, value,
			host->tls_client_ca_path, &host->tls_client_ca_configured,
			error, error_size);
}

int ck_config_set_virtual_host_tls_client_crl(ck_config_t *config,
		const char *virtual_host_id, const char *value,
		char *error, size_t error_size)
{
	ck_config_virtual_host_t *host =
			ck_config_find_virtual_host(config, virtual_host_id);

	if (host == NULL)
	{
		return ck_config_set_message(error, error_size, "unknown virtual host");
	}
	return ck_config_set_virtual_host_path(config, virtual_host_id, value,
			host->tls_client_crl_path, &host->tls_client_crl_configured,
			error, error_size);
}

int ck_config_set_virtual_host_tls_client_verify_depth(ck_config_t *config,
		const char *virtual_host_id, const char *value,
		char *error, size_t error_size)
{
	ck_config_virtual_host_t *host =
			ck_config_find_virtual_host(config, virtual_host_id);
	unsigned int depth;

	if (host == NULL)
	{
		return ck_config_set_message(error, error_size, "unknown virtual host");
	}
	if (host->tls_client_verify_depth_configured)
	{
		return ck_config_set_message(error, error_size,
				"duplicate virtual_host_tls_client_verify_depth directive");
	}
	if (ck_config_parse_unsigned(value, 0U,
			CK_TLS_CLIENT_VERIFY_DEPTH_MAX, &depth) != 0)
	{
		return ck_config_set_message(error, error_size,
				"virtual_host_tls_client_verify_depth must be an integer from 0 to 100");
	}
	host->tls_client_verify_depth = (int)depth;
	host->tls_client_verify_depth_configured = 1;
	return 0;
}

static int ck_config_has_nonempty_terminated_string(const char *value,
		size_t capacity)
{
	return value != NULL && capacity > 0 && value[0] != '\0' &&
			memchr(value, '\0', capacity) != NULL;
}

static int ck_config_validate_path_characters(const char *value,
		size_t capacity)
{
	size_t index;

	if (!ck_config_has_nonempty_terminated_string(value, capacity))
	{
		return -1;
	}
	for (index = 0; value[index] != '\0'; index++)
	{
		unsigned char ch = (unsigned char)value[index];

		if (ch < 0x20U || ch == 0x7fU)
		{
			return -1;
		}
	}
	return 0;
}

static int ck_config_validate_listener_configuration(const ck_config_t *config,
		char *error, size_t error_size)
{
	size_t listener_index;
	size_t host_index;

	if (config->listener_count == 0 ||
			config->virtual_host_count == 0 ||
			config->listener_count > CK_CONFIG_MAX_LISTENERS ||
			config->virtual_host_count > CK_CONFIG_MAX_VIRTUAL_HOSTS ||
			config->listeners == NULL || config->virtual_hosts == NULL ||
			config->listener_capacity < config->listener_count ||
			config->virtual_host_capacity < config->virtual_host_count)
	{
		return ck_config_set_message(error, error_size,
				"listener configuration requires bounded non-empty listener and virtual-host arrays");
	}
	if (config->tls_certificate_chain_path != NULL ||
			config->tls_private_key_path != NULL ||
			config->tls_server_dns_name != NULL ||
			config->tls_server_ip_address != NULL ||
			config->tls_client_ca_path != NULL ||
			config->tls_client_crl_path != NULL ||
			config->tls_certificate_chain_configured ||
			config->tls_private_key_configured ||
			config->tls_server_dns_name_configured ||
			config->tls_server_ip_address_configured ||
			config->tls_client_ca_configured ||
			config->tls_client_crl_configured ||
			config->tls_client_auth_configured ||
			config->tls_client_auth_required ||
			config->tls_client_verify_depth_configured ||
			config->tls_client_verify_depth != 0)
	{
		return ck_config_set_message(error, error_size,
				"legacy global TLS directives cannot be mixed with listener virtual-host configuration");
	}
	for (listener_index = 0; listener_index < config->listener_count;
			listener_index++)
	{
		const ck_config_listener_t *listener =
				&config->listeners[listener_index];
		unsigned char address[16];
		char normalized_id[CK_CONFIG_IDENTIFIER_CAPACITY];
		size_t address_length;
		size_t other_index;
		const ck_config_virtual_host_t *default_host;

		if (!ck_config_has_nonempty_terminated_string(listener->id,
				sizeof(listener->id)) ||
				!ck_config_has_nonempty_terminated_string(listener->address_text,
				sizeof(listener->address_text)) ||
				ck_config_normalize_identifier(listener->id, normalized_id) != 0 ||
				strcmp(normalized_id, listener->id) != 0 ||
				ck_config_parse_ip_address(listener->address_text, address,
						&address_length) != 0 ||
				address_length != listener->address_length ||
				memcmp(address, listener->address_bytes, address_length) != 0 ||
				listener->port == 0 || listener->backlog == 0 ||
				listener->max_connections == 0 ||
				listener->max_connections > CK_CONFIG_MAX_CONNECTIONS ||
				listener->default_virtual_host_configured != 1 ||
				listener->default_virtual_host_index >=
						config->virtual_host_count)
		{
			return ck_config_set_message(error, error_size,
					"listener contains invalid endpoint, capacity or default-host state");
		}
		for (other_index = 0; other_index < listener_index; other_index++)
		{
			const ck_config_listener_t *other =
					&config->listeners[other_index];

			if (strcmp(listener->id, other->id) == 0 ||
					(listener->port == other->port &&
					listener->address_length == other->address_length &&
					memcmp(listener->address_bytes, other->address_bytes,
							listener->address_length) == 0))
			{
				return ck_config_set_message(error, error_size,
						"duplicate listener identifier or endpoint");
			}
		}
		default_host = &config->virtual_hosts[
				listener->default_virtual_host_index];
		if (default_host->listener_index != listener_index ||
				default_host->is_default != 1)
		{
			return ck_config_set_message(error, error_size,
					"listener default virtual-host reference is inconsistent");
		}
	}
	for (host_index = 0; host_index < config->virtual_host_count; host_index++)
	{
		const ck_config_virtual_host_t *host =
				&config->virtual_hosts[host_index];
		char normalized_id[CK_CONFIG_IDENTIFIER_CAPACITY];
		size_t other_host_index;
		size_t name_index;

		if (!ck_config_has_nonempty_terminated_string(host->id,
				sizeof(host->id)) ||
				ck_config_normalize_identifier(host->id, normalized_id) != 0 ||
				strcmp(normalized_id, host->id) != 0 ||
				host->listener_index >= config->listener_count ||
				(host->is_default != 0 && host->is_default != 1) ||
				host->tls_certificate_chain_configured != 1 ||
				host->tls_private_key_configured != 1 ||
				ck_config_validate_path_characters(
					host->tls_certificate_chain_path,
					sizeof(host->tls_certificate_chain_path)) != 0 ||
				ck_config_validate_path_characters(
					host->tls_private_key_path,
					sizeof(host->tls_private_key_path)) != 0 ||
				host->tls_client_auth_configured < 0 ||
				host->tls_client_auth_configured > 1 ||
				host->server_name_count >
				CK_CONFIG_MAX_SERVER_NAMES_PER_VHOST ||
				(host->tls_client_auth_required != 0 &&
				host->tls_client_auth_required != 1) ||
				(host->tls_client_ca_configured != 0 &&
				host->tls_client_ca_configured != 1) ||
				(host->tls_client_crl_configured != 0 &&
				host->tls_client_crl_configured != 1) ||
				(host->tls_client_verify_depth_configured != 0 &&
				host->tls_client_verify_depth_configured != 1) ||
				(host->tls_client_ca_configured &&
				ck_config_validate_path_characters(host->tls_client_ca_path,
						sizeof(host->tls_client_ca_path)) != 0) ||
				(!host->tls_client_ca_configured &&
				host->tls_client_ca_path[0] != '\0') ||
				(host->tls_client_crl_configured &&
				ck_config_validate_path_characters(host->tls_client_crl_path,
						sizeof(host->tls_client_crl_path)) != 0) ||
				(!host->tls_client_crl_configured &&
				host->tls_client_crl_path[0] != '\0') ||
				(host->tls_client_verify_depth_configured &&
				(!host->tls_client_auth_required ||
				host->tls_client_verify_depth < 0 ||
				host->tls_client_verify_depth >
				CK_TLS_CLIENT_VERIFY_DEPTH_MAX)) ||
				(!host->tls_client_verify_depth_configured &&
				host->tls_client_verify_depth != 0))
		{
			return ck_config_set_message(error, error_size,
					"virtual-host TLS or name configuration has inconsistent fields");
		}
		if (!host->is_default && host->server_name_count == 0)
		{
			return ck_config_set_message(error, error_size,
					"every named virtual host requires at least one server_name");
		}
		if (host->tls_client_auth_required && !host->tls_client_ca_configured)
		{
			return ck_config_set_message(error, error_size,
					"virtual_host_tls_client_auth required needs virtual_host_tls_client_ca");
		}
		if (!host->tls_client_auth_required &&
				(host->tls_client_ca_configured ||
				host->tls_client_crl_configured ||
				host->tls_client_verify_depth_configured))
		{
			return ck_config_set_message(error, error_size,
					"virtual-host CA, CRL and verification depth require client auth required");
		}
		for (other_host_index = 0; other_host_index < host_index;
				other_host_index++)
		{
			if (strcmp(host->id,
					config->virtual_hosts[other_host_index].id) == 0)
			{
				return ck_config_set_message(error, error_size,
						"duplicate virtual-host identifier");
			}
		}
		for (name_index = 0; name_index < host->server_name_count;
				name_index++)
		{
			const char *name = host->server_names[name_index];
			size_t name_length = strlen(name);
			size_t other_index;
			char normalized[CK_CONFIG_SERVER_NAME_CAPACITY];

			if (!ck_config_has_nonempty_terminated_string(name,
						sizeof(host->server_names[name_index])) ||
					!ck_tls_server_dns_name_is_valid(name) ||
					name_length >= sizeof(normalized))
			{
				return ck_config_set_message(error, error_size,
						"virtual-host server_name is invalid");
			}
			for (other_index = 0; other_index < name_length; other_index++)
			{
				unsigned char ch = (unsigned char)name[other_index];
				normalized[other_index] = (char)(
						ch >= 'A' && ch <= 'Z' ?
						ch - 'A' + 'a' : ch);
			}
			normalized[name_length] = '\0';
			if (strcmp(normalized, name) != 0)
			{
				return ck_config_set_message(error, error_size,
						"virtual-host server_name is not normalized");
			}
			for (other_host_index = 0;
					other_host_index < config->virtual_host_count;
					other_host_index++)
			{
				const ck_config_virtual_host_t *other =
						&config->virtual_hosts[other_host_index];
				size_t other_name_index;

				if (other->listener_index != host->listener_index)
				{
					continue;
				}
				for (other_name_index = 0;
						other_name_index < other->server_name_count;
						other_name_index++)
				{
					if (other == host && other_name_index >= name_index)
					{
						break;
					}
					if (strcmp(name, other->server_names[other_name_index]) == 0)
					{
						return ck_config_set_message(error, error_size,
								"duplicate server_name on one listener");
					}
				}
			}
		}
	}
	for (listener_index = 0; listener_index < config->listener_count;
			listener_index++)
	{
		size_t default_count = 0;

		for (host_index = 0; host_index < config->virtual_host_count;
				host_index++)
		{
			if (config->virtual_hosts[host_index].listener_index ==
					listener_index &&
					config->virtual_hosts[host_index].is_default)
			{
				default_count++;
			}
		}
		if (default_count != 1U)
		{
			return ck_config_set_message(error, error_size,
					"every listener must have exactly one default virtual host");
		}
	}
	return 0;
}

static int ck_config_validate_tls_paths(const ck_config_t *config,
		char *error, size_t error_size)
{
	if (config->listener_count > 0 || config->virtual_host_count > 0)
	{
		return ck_config_validate_listener_configuration(config,
				error, error_size);
	}
	if ((config->tls_server_dns_name_configured != 0 &&
			config->tls_server_dns_name_configured != 1) ||
			(!config->tls_server_dns_name_configured &&
			config->tls_server_dns_name != NULL) ||
			(config->tls_server_dns_name_configured &&
			!ck_tls_server_dns_name_is_valid(config->tls_server_dns_name)))
	{
		if (error != NULL && error_size > 0)
		{
			(void)snprintf(error, error_size,
					"inconsistent or invalid tls_server_dns_name configuration");
		}
		return -1;
	}

	if ((config->tls_server_ip_address_configured != 0 &&
			config->tls_server_ip_address_configured != 1) ||
			(!config->tls_server_ip_address_configured &&
			config->tls_server_ip_address != NULL) ||
			(config->tls_server_ip_address_configured &&
			(config->tls_server_ip_address == NULL ||
			config->tls_server_ip_address[0] == '\0' ||
			strlen(config->tls_server_ip_address) > 45)))
	{
		if (error != NULL && error_size > 0)
		{
			(void)snprintf(error, error_size,
					"inconsistent or invalid tls_server_ip_address configuration");
		}
		return -1;
	}

	if ((config->tls_client_verify_depth_configured != 0 &&
			config->tls_client_verify_depth_configured != 1) ||
			(!config->tls_client_verify_depth_configured &&
			config->tls_client_verify_depth != 0) ||
			(config->tls_client_verify_depth_configured &&
			(!config->tls_client_auth_required ||
			config->tls_client_verify_depth < 0 ||
			config->tls_client_verify_depth >
			CK_TLS_CLIENT_VERIFY_DEPTH_MAX)))
	{
		if (error != NULL && error_size > 0)
		{
			(void)snprintf(error, error_size,
					"tls_client_verify_depth requires tls_client_auth required and a value from 0 to %d",
					CK_TLS_CLIENT_VERIFY_DEPTH_MAX);
		}
		return -1;
	}

	if (config->tls_certificate_chain_path == NULL ||
			config->tls_private_key_path == NULL ||
			!config->tls_certificate_chain_configured ||
			!config->tls_private_key_configured)
	{
		if (error != NULL && error_size > 0)
		{
			(void)snprintf(error, error_size,
					"TLS requires both tls_certificate_chain and tls_private_key");
		}
		return -1;
	}
	if (config->tls_client_auth_required &&
			(!config->tls_client_ca_configured ||
			config->tls_client_ca_path == NULL))
	{
		if (error != NULL && error_size > 0)
		{
			(void)snprintf(error, error_size,
					"tls_client_auth required needs tls_client_ca");
		}
		return -1;
	}
	if ((config->tls_client_crl_configured &&
			config->tls_client_crl_path == NULL) ||
			(!config->tls_client_crl_configured &&
			config->tls_client_crl_path != NULL))
	{
		if (error != NULL && error_size > 0)
		{
			(void)snprintf(error, error_size,
					"inconsistent tls_client_crl configuration");
		}
		return -1;
	}
	if (!config->tls_client_auth_required &&
			(config->tls_client_ca_configured ||
			config->tls_client_ca_path != NULL))
	{
		if (error != NULL && error_size > 0)
		{
			(void)snprintf(error, error_size,
					"tls_client_ca requires tls_client_auth required");
		}
		return -1;
	}
	if (!config->tls_client_auth_required &&
			(config->tls_client_crl_configured ||
			config->tls_client_crl_path != NULL))
	{
		if (error != NULL && error_size > 0)
		{
			(void)snprintf(error, error_size,
					"tls_client_crl requires tls_client_auth required");
		}
		return -1;
	}
	return 0;
}

int ck_config_validate(const ck_config_t *config,
		char *error, size_t error_size)
{
	if (config == NULL || config->class_path == NULL ||
			config->class_path[0] == '\0')
	{
		return ck_config_set_message(error, error_size,
				"configuration requires a non-empty class_path");
	}
	return ck_config_validate_tls_paths(config, error, error_size);
}

static int ck_config_parse_token(char **cursor, char *token,
		size_t token_size, size_t line, char *error, size_t error_size)
{
	char *p = *cursor;
	size_t length = 0;
	int quoted = 0;

	if (*p == '"')
	{
		quoted = 1;
		p++;
	}

	while (*p != '\0')
	{
		char ch = *p;

		if (quoted)
		{
			if (ch == '"')
			{
				p++;
				quoted = 0;
				break;
			}

			if (ch == '\\')
			{
				p++;
				if (*p == '\0')
				{
					return ck_config_set_error(error, error_size, line,
							"unterminated escape");
				}

				switch (*p)
				{
				case '"':
				case '\\':
					ch = *p;
					break;
				case 'n':
					ch = '\n';
					break;
				case 't':
					ch = '\t';
					break;
				default:
					return ck_config_set_error(error, error_size, line,
							"unsupported escape");
				}
			}

			if (length + 1 >= token_size)
			{
				return ck_config_set_error(error, error_size, line,
						"token is too long");
			}

			token[length++] = ch;
			p++;
			continue;
		}

		if (isspace((unsigned char)ch) || ch == ';' || ch == '#')
		{
			break;
		}

		if (length + 1 >= token_size)
		{
			return ck_config_set_error(error, error_size, line,
					"token is too long");
		}

		token[length++] = ch;
		p++;
	}

	if (quoted)
	{
		return ck_config_set_error(error, error_size, line,
				"unterminated quoted string");
	}

	token[length] = '\0';
	*cursor = p;
	return length == 0 ? -1 : 0;
}

static const ck_config_directive_t *
ck_config_find_directive(const ck_config_directive_t *directives,
		size_t directive_count, const char *name)
{
	size_t i;

	for (i = 0; i < directive_count; i++)
	{
		if (strcmp(directives[i].name, name) == 0)
		{
			return &directives[i];
		}
	}

	return NULL;
}

int ck_config_init(ck_config_t *config)
{
	if (config == NULL)
	{
		return -1;
	}
	memset(config, 0, sizeof(*config));

	config->tls_certificate_chain_path = NULL;
	config->tls_certificate_chain_configured = 0;
	config->tls_private_key_path = NULL;
	config->tls_private_key_configured = 0;
	config->tls_client_ca_path = NULL;
	config->tls_client_ca_configured = 0;
	config->tls_client_crl_path = NULL;
	config->tls_client_crl_configured = 0;
	config->tls_client_auth_required = 0;
	config->tls_client_auth_configured = 0;
	config->tls_client_verify_depth = 0;
	config->tls_client_verify_depth_configured = 0;
	config->tls_server_dns_name = NULL;
	config->tls_server_dns_name_configured = 0;
	config->tls_server_ip_address = NULL;
	config->tls_server_ip_address_configured = 0;
	config->class_path = ck_config_copy_string(
			CK_CONFIG_DEFAULT_CLASS_PATH,
			sizeof(CK_CONFIG_DEFAULT_CLASS_PATH) - 1);
	if (config->class_path == NULL)
	{
		return -1;
	}

	config->class_path_configured = 0;
	return 0;
}

int ck_config_load_file(ck_config_t *config, const char *path,
		const ck_config_directive_t *directives, size_t directive_count,
		char *error, size_t error_size)
{
	FILE *file = NULL;
	char line_buffer[CK_CONFIG_LINE_SIZE];
	size_t line = 0;
	ck_config_t staged;
	int result = -1;

	memset(&staged, 0, sizeof(staged));
	if (error != NULL && error_size > 0)
	{
		error[0] = '\0';
	}

	if (config == NULL || path == NULL || directives == NULL ||
			directive_count == 0)
	{
		return -1;
	}
	if (config->class_path == NULL)
	{
		if (error != NULL && error_size > 0)
		{
			(void)snprintf(error, error_size,
					"configuration is not initialized");
		}
		return -1;
	}

	file = fopen(path, "r");
	if (file == NULL)
	{
		if (error != NULL && error_size > 0)
		{
			(void)snprintf(error, error_size,
					"cannot open configuration: %s", strerror(errno));
		}
		return -1;
	}

	if (ck_config_clone(&staged, config) != 0)
	{
		if (error != NULL && error_size > 0)
		{
			(void)snprintf(error, error_size,
					"out of memory while staging configuration");
		}
		goto done;
	}

	while (fgets(line_buffer, sizeof(line_buffer), file) != NULL)
	{
		char *cursor = line_buffer;
		char *end;
		char directive_name[CK_CONFIG_LINE_SIZE];
		char argument_storage[CK_CONFIG_MAX_ARGS][CK_CONFIG_LINE_SIZE];
		const char *arguments[CK_CONFIG_MAX_ARGS];
		size_t argc = 0;
		const ck_config_directive_t *directive;
		size_t i;

		line++;
		end = strchr(line_buffer, '\n');
		if (end == NULL && !feof(file))
		{
			(void)ck_config_set_error(error, error_size, line,
					"configuration line is too long");
			goto done;
		}

		while (isspace((unsigned char)*cursor))
		{
			cursor++;
		}

		if (*cursor == '\0' || *cursor == '#')
		{
			continue;
		}

		if (*cursor == '{' || *cursor == '}')
		{
			(void)ck_config_set_error(error, error_size, line,
					"blocks are not supported in this configuration version");
			goto done;
		}

		if (ck_config_parse_token(&cursor, directive_name,
				sizeof(directive_name), line, error, error_size) != 0)
		{
			goto done;
		}

		while (1)
		{
			while (isspace((unsigned char)*cursor))
			{
				cursor++;
			}

			if (*cursor == '#')
			{
				(void)ck_config_set_error(error, error_size, line,
						"missing semicolon");
				goto done;
			}

			if (*cursor == ';')
			{
				cursor++;
				break;
			}

			if (*cursor == '\0')
			{
				(void)ck_config_set_error(error, error_size, line,
					"missing semicolon");
				goto done;
			}

			if (argc == CK_CONFIG_MAX_ARGS)
			{
				(void)ck_config_set_error(error, error_size, line,
						"too many directive arguments");
				goto done;
			}

			if (ck_config_parse_token(&cursor,
					argument_storage[argc],
					sizeof(argument_storage[argc]),
					line, error, error_size) != 0)
			{
				goto done;
			}

			arguments[argc] = argument_storage[argc];
			argc++;
		}

		while (isspace((unsigned char)*cursor))
		{
			cursor++;
		}

		if (*cursor != '\0' && *cursor != '#')
		{
			(void)ck_config_set_error(error, error_size, line,
					"unexpected characters after semicolon");
			goto done;
		}

		directive = ck_config_find_directive(directives,
				directive_count, directive_name);
		if (directive == NULL || directive->handler == NULL)
		{
			(void)ck_config_set_error(error, error_size, line,
					"unknown or invalid directive");
			goto done;
		}

		for (i = 0; i < argc; i++)
		{
			arguments[i] = argument_storage[i];
		}

		if (directive->handler(&staged, argc, arguments,
				line, error, error_size) != 0)
		{
			goto done;
		}
	}

	if (ferror(file))
	{
		(void)ck_config_set_error(error, error_size, line,
				"error while reading configuration");
		goto done;
	}

	result = 0;

done:
	if (file != NULL)
	{
		if (fclose(file) != 0 && result == 0)
		{
			if (error != NULL && error_size > 0)
			{
				(void)snprintf(error, error_size,
						"error closing configuration: %s", strerror(errno));
			}
			result = -1;
		}
	}

	if (result == 0 && ck_config_validate(&staged,
			error, error_size) != 0)
	{
		result = -1;
	}

	if (result == 0)
	{
		ck_config_t previous = *config;
		*config = staged;
		memset(&staged, 0, sizeof(staged));
		ck_config_destroy(&previous);
	}
	else
	{
		ck_config_destroy(&staged);
	}

	return result;
}

static void ck_config_print_quoted(const char *value)
{
	const unsigned char *cursor = (const unsigned char *)value;

	putchar('"');
	while (*cursor != '\0')
	{
		if (*cursor == '"' || *cursor == '\\')
		{
			putchar('\\');
			putchar((int)*cursor);
		}
		else if (*cursor == '\n')
		{
			fputs("\\n", stdout);
		}
		else if (*cursor == '\t')
		{
			fputs("\\t", stdout);
		}
		else
		{
			putchar((int)*cursor);
		}
		cursor++;
	}
	putchar('"');
}

int ck_config_dump(const ck_config_t *config)
{
	size_t index;

	if (config == NULL || config->class_path == NULL)
	{
		return -1;
	}
	printf("class_path ");
	ck_config_print_quoted(config->class_path);
	puts(";");
	if (config->listener_count > 0 || config->virtual_host_count > 0)
	{
		if (ck_config_validate_listener_configuration(config, NULL, 0) != 0)
		{
			return -1;
		}
		for (index = 0; index < config->listener_count; index++)
		{
			const ck_config_listener_t *listener =
					&config->listeners[index];

			printf("listen ");
			ck_config_print_quoted(listener->id);
			putchar(' ');
			ck_config_print_quoted(listener->address_text);
			printf(" \"%u\" \"%u\" \"%u\";\n",
					(unsigned int)listener->port,
					(unsigned int)listener->backlog,
					(unsigned int)listener->max_connections);
		}
		for (index = 0; index < config->virtual_host_count; index++)
		{
			const ck_config_virtual_host_t *host =
					&config->virtual_hosts[index];
			size_t name_index;

			printf("virtual_host ");
			ck_config_print_quoted(
					config->listeners[host->listener_index].id);
			putchar(' ');
			ck_config_print_quoted(host->id);
			printf(" %s;\n", host->is_default ? "default" : "named");
			for (name_index = 0; name_index < host->server_name_count;
					name_index++)
			{
				printf("server_name ");
				ck_config_print_quoted(host->id);
				putchar(' ');
				ck_config_print_quoted(host->server_names[name_index]);
				puts(";");
			}
			printf("virtual_host_tls_certificate_chain ");
			ck_config_print_quoted(host->id);
			putchar(' ');
			ck_config_print_quoted(host->tls_certificate_chain_path);
			puts(";");
			printf("virtual_host_tls_private_key ");
			ck_config_print_quoted(host->id);
			puts(" \"[redacted]\";");
			printf("virtual_host_tls_client_auth ");
			ck_config_print_quoted(host->id);
			printf(" \"%s\";\n",
					host->tls_client_auth_required ? "required" : "none");
			if (host->tls_client_ca_configured)
			{
				printf("virtual_host_tls_client_ca ");
				ck_config_print_quoted(host->id);
				putchar(' ');
				ck_config_print_quoted(host->tls_client_ca_path);
				puts(";");
			}
			if (host->tls_client_crl_configured)
			{
				printf("virtual_host_tls_client_crl ");
				ck_config_print_quoted(host->id);
				putchar(' ');
				ck_config_print_quoted(host->tls_client_crl_path);
				puts(";");
			}
			if (host->tls_client_verify_depth_configured)
			{
				printf("virtual_host_tls_client_verify_depth ");
				ck_config_print_quoted(host->id);
				printf(" \"%d\";\n", host->tls_client_verify_depth);
			}
		}
		return 0;
	}
	if (config->tls_certificate_chain_path == NULL ||
			config->tls_private_key_path == NULL)
	{
		return -1;
	}
	printf("tls_certificate_chain ");
	ck_config_print_quoted(config->tls_certificate_chain_path);
	puts(";");
	puts("tls_private_key \"[redacted]\";");
	if (config->tls_server_dns_name != NULL)
	{
		printf("tls_server_dns_name ");
		ck_config_print_quoted(config->tls_server_dns_name);
		puts(";");
	}
	if (config->tls_server_ip_address != NULL)
	{
		printf("tls_server_ip_address ");
		ck_config_print_quoted(config->tls_server_ip_address);
		puts(";");
	}
	printf("tls_client_auth \"%s\";\n",
			config->tls_client_auth_required ? "required" : "none");
	if (config->tls_client_ca_path != NULL)
	{
		printf("tls_client_ca ");
		ck_config_print_quoted(config->tls_client_ca_path);
		puts(";");
	}
	if (config->tls_client_crl_path != NULL)
	{
		printf("tls_client_crl ");
		ck_config_print_quoted(config->tls_client_crl_path);
		puts(";");
	}
	if (config->tls_client_verify_depth_configured)
	{
		printf("tls_client_verify_depth \"%d\";\n",
				config->tls_client_verify_depth);
	}
	return 0;
}

void ck_config_destroy(ck_config_t *config)
{
	if (config == NULL)
	{
		return;
	}
	free(config->class_path);
	free(config->tls_certificate_chain_path);
	free(config->tls_private_key_path);
	free(config->tls_server_dns_name);
	free(config->tls_server_ip_address);
	free(config->tls_client_ca_path);
	free(config->tls_client_crl_path);
	free(config->listeners);
	free(config->virtual_hosts);
	memset(config, 0, sizeof(*config));
}

