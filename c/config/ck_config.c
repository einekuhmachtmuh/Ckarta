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

static int ck_config_validate_tls_paths(const ck_config_t *config,
		char *error, size_t error_size)
{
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

	if (result == 0 && ck_config_validate_tls_paths(&staged,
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

int ck_config_dump(const ck_config_t *config)
{
	if (config == NULL || config->class_path == NULL ||
			config->tls_certificate_chain_path == NULL ||
			config->tls_private_key_path == NULL)
	{
		return -1;
	}

	printf("class_path \"%s\";\n", config->class_path);
	printf("tls_certificate_chain \"%s\";\n",
			config->tls_certificate_chain_path);
	printf("tls_private_key \"[redacted]\";\n");
	if (config->tls_server_dns_name != NULL)
	{
		printf("tls_server_dns_name \"%s\";\n",
				config->tls_server_dns_name);
	}
	if (config->tls_server_ip_address != NULL)
	{
		printf("tls_server_ip_address \"%s\";\n",
				config->tls_server_ip_address);
	}
	printf("tls_client_auth \"%s\";\n",
			config->tls_client_auth_required ? "required" : "none");
	if (config->tls_client_ca_path != NULL)
	{
		printf("tls_client_ca \"%s\";\n", config->tls_client_ca_path);
	}
	if (config->tls_client_crl_path != NULL)
	{
		printf("tls_client_crl \"%s\";\n", config->tls_client_crl_path);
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
	config->class_path = NULL;
	config->class_path_configured = 0;
	config->tls_certificate_chain_path = NULL;
	config->tls_certificate_chain_configured = 0;
	config->tls_private_key_path = NULL;
	config->tls_private_key_configured = 0;
	config->tls_server_dns_name = NULL;
	config->tls_server_dns_name_configured = 0;
	config->tls_server_ip_address = NULL;
	config->tls_server_ip_address_configured = 0;
	config->tls_client_ca_path = NULL;
	config->tls_client_ca_configured = 0;
	config->tls_client_crl_path = NULL;
	config->tls_client_crl_configured = 0;
	config->tls_client_auth_required = 0;
	config->tls_client_auth_configured = 0;
	config->tls_client_verify_depth = 0;
	config->tls_client_verify_depth_configured = 0;
}
