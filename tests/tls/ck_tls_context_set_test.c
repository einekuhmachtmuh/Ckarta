#include "../../c/config/ck_config.h"
#include "../../c/tls/ck_tls_context_set.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

static void set_host_certificate(ck_config_t *config, const char *host_id,
		const char *certificate_path)
{
	char error[256];

	assert(ck_config_set_virtual_host_tls_certificate_chain(config,
			host_id, certificate_path, error, sizeof(error)) == 0);
	assert(ck_config_set_virtual_host_tls_private_key(config, host_id,
			"tests/tls/fixtures/server-key.pem", error, sizeof(error)) == 0);
}

static void build_valid_config(ck_config_t *config)
{
	char error[256];

	assert(ck_config_init(config) == 0);
	assert(ck_config_add_listener(config, "public4", "127.0.0.1",
			"8443", "128", "4096", error, sizeof(error)) == 0);
	assert(ck_config_add_listener(config, "public6", "::1",
			"9443", "64", "2048", error, sizeof(error)) == 0);

	assert(ck_config_add_virtual_host(config, "public4", "default4",
			"default", error, sizeof(error)) == 0);
	set_host_certificate(config, "default4",
			"tests/tls/fixtures/ip-server-cert.pem");

	assert(ck_config_add_virtual_host(config, "public4", "app4",
			"named", error, sizeof(error)) == 0);
	assert(ck_config_add_virtual_host_server_name(config, "app4",
			"www.example.com", error, sizeof(error)) == 0);
	assert(ck_config_add_virtual_host_server_name(config, "app4",
			"api.example.com", error, sizeof(error)) == 0);
	set_host_certificate(config, "app4",
			"tests/tls/fixtures/wildcard-server-cert.pem");
	assert(ck_config_set_virtual_host_tls_client_auth(config, "app4",
			"required", error, sizeof(error)) == 0);
	assert(ck_config_set_virtual_host_tls_client_ca(config, "app4",
			"tests/tls/fixtures/client-crl-ca.pem",
			error, sizeof(error)) == 0);
	assert(ck_config_set_virtual_host_tls_client_crl(config, "app4",
			"tests/tls/fixtures/client-crl.pem",
			error, sizeof(error)) == 0);
	assert(ck_config_set_virtual_host_tls_client_verify_depth(config, "app4",
			"1", error, sizeof(error)) == 0);

	assert(ck_config_add_virtual_host(config, "public6", "default6",
			"default", error, sizeof(error)) == 0);
	set_host_certificate(config, "default6",
			"tests/tls/fixtures/ip-server-cert.pem");

	assert(ck_config_validate(config, error, sizeof(error)) == 0);
}

static void test_context_set_prepare_and_retryable_destroy(void)
{
	ck_config_t config;
	ck_tls_context_set_t set;
	ck_tls_session_t session;

	memset(&set, 0, sizeof(set));
	memset(&session, 0, sizeof(session));
	build_valid_config(&config);

	assert(ck_tls_context_set_init(&set, &config, 0) == CK_TLS_OK);
	assert(set.initialized == 1);
	assert(set.server_count == 3U);
	assert(set.servers[0].initialized == 1);
	assert(set.servers[0].require_client_certificate == 0);
	assert(set.servers[1].initialized == 1);
	assert(set.servers[1].require_client_certificate == 1);
	assert(set.servers[2].initialized == 1);
	assert(set.servers[2].require_client_certificate == 0);

	assert(ck_tls_session_init(&session, &set.servers[0]) == CK_TLS_INVALID);
	assert(ck_tls_server_destroy(&set.servers[0]) == CK_TLS_INVALID);
	assert(ck_tls_session_init_for_listener(&set, 0, &session) == CK_TLS_OK);
	assert(ck_tls_context_set_destroy(&set) == CK_TLS_BUSY);
	assert(set.servers != NULL);
	assert(ck_tls_session_destroy(&session) == CK_TLS_OK);
	assert(ck_tls_context_set_destroy(&set) == CK_TLS_OK);
	assert(set.servers == NULL);
	assert(set.server_count == 0U);
	assert(set.initialized == 0);

	ck_config_destroy(&config);
}

static void test_dns_san_failure_rolls_back_prior_contexts(void)
{
	ck_config_t config;
	ck_tls_context_set_t set;
	char error[256];

	memset(&set, 0, sizeof(set));
	build_valid_config(&config);
	(void)snprintf(config.virtual_hosts[1].server_names[1],
			sizeof(config.virtual_hosts[1].server_names[0]),
			"outside.invalid");
	assert(ck_config_validate(&config, error, sizeof(error)) == 0);
	assert(ck_tls_context_set_init(&set, &config, 0) != CK_TLS_OK);
	assert(strstr(ck_tls_context_set_error(&set), "app4") != NULL);
	assert(set.servers == NULL);
	assert(set.server_count == 0U);
	assert(set.initialized == 0);
	ck_config_destroy(&config);
}

static void test_default_ip_san_failure(void)
{
	ck_config_t config;
	ck_tls_context_set_t set;
	char error[256];

	memset(&set, 0, sizeof(set));
	assert(ck_config_init(&config) == 0);
	assert(ck_config_add_listener(&config, "public", "192.0.2.10",
			"8443", "128", "1024", error, sizeof(error)) == 0);
	assert(ck_config_add_virtual_host(&config, "public", "default",
			"default", error, sizeof(error)) == 0);
	set_host_certificate(&config, "default",
			"tests/tls/fixtures/ip-server-cert.pem");
	assert(ck_config_validate(&config, error, sizeof(error)) == 0);
	assert(ck_tls_context_set_init(&set, &config, 0) != CK_TLS_OK);
	assert(strstr(ck_tls_context_set_error(&set), "default") != NULL);
	assert(set.servers == NULL);
	assert(set.server_count == 0U);
	ck_config_destroy(&config);
}

int main(void)
{
	test_context_set_prepare_and_retryable_destroy();
	test_dns_san_failure_rolls_back_prior_contexts();
	test_default_ip_san_failure();
	printf("CKARTA_TLS_CONTEXT_SET_TEST_OK\n");
	return 0;
}
