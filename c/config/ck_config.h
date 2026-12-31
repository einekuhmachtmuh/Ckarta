#ifndef CKARTA_CONFIG_H
#define CKARTA_CONFIG_H

#include <stddef.h>

typedef struct ck_config
{
	char *class_path;
	int class_path_configured;
	char *tls_certificate_chain_path;
	int tls_certificate_chain_configured;
	char *tls_private_key_path;
	int tls_private_key_configured;
	char *tls_server_dns_name;
	int tls_server_dns_name_configured;
	char *tls_server_ip_address;
	int tls_server_ip_address_configured;
	char *tls_client_ca_path;
	int tls_client_ca_configured;
	char *tls_client_crl_path;
	int tls_client_crl_configured;
	int tls_client_auth_required;
	int tls_client_auth_configured;
	int tls_client_verify_depth;
	int tls_client_verify_depth_configured;
} ck_config_t;

typedef int (*ck_config_directive_handler_pt)(
		void *data, size_t argc, const char *const *argv,
		size_t line, char *error, size_t error_size);

typedef struct ck_config_directive
{
	const char *name;
	ck_config_directive_handler_pt handler;
} ck_config_directive_t;

int ck_config_init(ck_config_t *config);
int ck_config_set_class_path(ck_config_t *config, const char *value,
		char *error, size_t error_size);
int ck_config_set_tls_certificate_chain(ck_config_t *config,
		const char *value, char *error, size_t error_size);
int ck_config_set_tls_private_key(ck_config_t *config,
		const char *value, char *error, size_t error_size);
int ck_config_set_tls_server_dns_name(ck_config_t *config,
		const char *value, char *error, size_t error_size);
int ck_config_set_tls_server_ip_address(ck_config_t *config,
		const char *value, char *error, size_t error_size);
int ck_config_set_tls_client_ca(ck_config_t *config,
		const char *value, char *error, size_t error_size);
int ck_config_set_tls_client_crl(ck_config_t *config,
		const char *value, char *error, size_t error_size);
int ck_config_set_tls_client_auth(ck_config_t *config,
		const char *value, char *error, size_t error_size);
int ck_config_set_tls_client_verify_depth(ck_config_t *config,
		const char *value, char *error, size_t error_size);
/*
 * Apply directives to a private configuration copy and commit only after the
 * whole file has been read and every directive succeeds. On failure, config
 * is unchanged. Directive handlers must only mutate their supplied config
 * data; they must not perform external side effects.
 */
int ck_config_load_file(ck_config_t *config, const char *path,
		const ck_config_directive_t *directives, size_t directive_count,
		char *error, size_t error_size);
int ck_config_dump(const ck_config_t *config);
void ck_config_destroy(ck_config_t *config);

#endif
