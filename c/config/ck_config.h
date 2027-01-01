#ifndef CKARTA_CONFIG_H
#define CKARTA_CONFIG_H

#include <stddef.h>
#include <stdint.h>

#define CK_CONFIG_IDENTIFIER_CAPACITY 33U
#define CK_CONFIG_ADDRESS_TEXT_CAPACITY 46U
#define CK_CONFIG_SERVER_NAME_CAPACITY 254U
#define CK_CONFIG_PATH_CAPACITY 4096U
#define CK_CONFIG_MAX_LISTENERS 16U
#define CK_CONFIG_MAX_VIRTUAL_HOSTS 64U
#define CK_CONFIG_MAX_SERVER_NAMES_PER_VHOST 16U
#define CK_CONFIG_MAX_CONNECTIONS 65535U

typedef struct ck_config_listener
{
	char id[CK_CONFIG_IDENTIFIER_CAPACITY];
	char address_text[CK_CONFIG_ADDRESS_TEXT_CAPACITY];
	unsigned char address_bytes[16];
	size_t address_length;
	uint16_t port;
	uint16_t backlog;
	uint32_t max_connections;
	size_t default_virtual_host_index;
	int default_virtual_host_configured;
} ck_config_listener_t;

typedef struct ck_config_virtual_host
{
	char id[CK_CONFIG_IDENTIFIER_CAPACITY];
	size_t listener_index;
	int is_default;
	char server_names[CK_CONFIG_MAX_SERVER_NAMES_PER_VHOST]
			[CK_CONFIG_SERVER_NAME_CAPACITY];
	size_t server_name_count;
	char tls_certificate_chain_path[CK_CONFIG_PATH_CAPACITY];
	int tls_certificate_chain_configured;
	char tls_private_key_path[CK_CONFIG_PATH_CAPACITY];
	int tls_private_key_configured;
	int tls_client_auth_required;
	int tls_client_auth_configured;
	char tls_client_ca_path[CK_CONFIG_PATH_CAPACITY];
	int tls_client_ca_configured;
	char tls_client_crl_path[CK_CONFIG_PATH_CAPACITY];
	int tls_client_crl_configured;
	int tls_client_verify_depth;
	int tls_client_verify_depth_configured;
} ck_config_virtual_host_t;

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
	ck_config_listener_t *listeners;
	size_t listener_count;
	size_t listener_capacity;
	ck_config_virtual_host_t *virtual_hosts;
	size_t virtual_host_count;
	size_t virtual_host_capacity;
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
int ck_config_validate(const ck_config_t *config,
		char *error, size_t error_size);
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

int ck_config_add_listener(ck_config_t *config, const char *id,
		const char *address, const char *port, const char *backlog,
		const char *max_connections, char *error, size_t error_size);
int ck_config_add_virtual_host(ck_config_t *config,
		const char *listener_id, const char *virtual_host_id,
		const char *role, char *error, size_t error_size);
int ck_config_add_virtual_host_server_name(ck_config_t *config,
		const char *virtual_host_id, const char *server_name,
		char *error, size_t error_size);
int ck_config_set_virtual_host_tls_certificate_chain(ck_config_t *config,
		const char *virtual_host_id, const char *value,
		char *error, size_t error_size);
int ck_config_set_virtual_host_tls_private_key(ck_config_t *config,
		const char *virtual_host_id, const char *value,
		char *error, size_t error_size);
int ck_config_set_virtual_host_tls_client_auth(ck_config_t *config,
		const char *virtual_host_id, const char *value,
		char *error, size_t error_size);
int ck_config_set_virtual_host_tls_client_ca(ck_config_t *config,
		const char *virtual_host_id, const char *value,
		char *error, size_t error_size);
int ck_config_set_virtual_host_tls_client_crl(ck_config_t *config,
		const char *virtual_host_id, const char *value,
		char *error, size_t error_size);
int ck_config_set_virtual_host_tls_client_verify_depth(ck_config_t *config,
		const char *virtual_host_id, const char *value,
		char *error, size_t error_size);

/*
 * Load is a startup-time transaction. New listener and virtual-host records
 * are staging-only data: handlers must not initialize Winsock, open sockets,
 * read certificates or create TLS contexts.
 */
int ck_config_load_file(ck_config_t *config, const char *path,
		const ck_config_directive_t *directives, size_t directive_count,
		char *error, size_t error_size);
int ck_config_dump(const ck_config_t *config);
void ck_config_destroy(ck_config_t *config);

#endif
