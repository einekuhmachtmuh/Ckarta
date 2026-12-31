#include "../c/config/ck_config.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

static int apply_class_path(void *data, size_t argc,
		const char *const *argv, size_t line, char *error, size_t error_size)
{
	(void)line;

	if (argc != 1)
	{
		if (error != NULL && error_size > 0)
		{
			(void)snprintf(error, error_size, "class_path requires one value");
		}
		return -1;
	}

	return ck_config_set_class_path(data, argv[0], error, error_size);
}

static int apply_tls_certificate_chain(void *data, size_t argc,
		const char *const *argv, size_t line, char *error, size_t error_size)
{
	(void)line;
	if (argc != 1)
	{
		if (error != NULL && error_size > 0)
		{
			(void)snprintf(error, error_size,
					"tls_certificate_chain requires one value");
		}
		return -1;
	}
	return ck_config_set_tls_certificate_chain(data, argv[0],
			error, error_size);
}

static int apply_tls_private_key(void *data, size_t argc,
		const char *const *argv, size_t line, char *error, size_t error_size)
{
	(void)line;
	if (argc != 1)
	{
		if (error != NULL && error_size > 0)
		{
			(void)snprintf(error, error_size,
					"tls_private_key requires one value");
		}
		return -1;
	}
	return ck_config_set_tls_private_key(data, argv[0],
			error, error_size);
}

static int apply_tls_client_ca(void *data, size_t argc,
		const char *const *argv, size_t line, char *error, size_t error_size)
{
	(void)line;
	if (argc != 1)
	{
		if (error != NULL && error_size > 0)
		{
			(void)snprintf(error, error_size, "tls_client_ca requires one value");
		}
		return -1;
	}
	return ck_config_set_tls_client_ca(data, argv[0], error, error_size);
}

static int apply_tls_client_crl(void *data, size_t argc,
		const char *const *argv, size_t line, char *error, size_t error_size)
{
	(void)line;
	if (argc != 1)
	{
		if (error != NULL && error_size > 0)
		{
			(void)snprintf(error, error_size, "tls_client_crl requires one value");
		}
		return -1;
	}
	return ck_config_set_tls_client_crl(data, argv[0], error, error_size);
}

static int apply_tls_client_verify_depth(void *data, size_t argc,
		const char *const *argv, size_t line, char *error, size_t error_size)
{
	(void)line;
	if (argc != 1)
	{
		if (error != NULL && error_size > 0)
		{
			(void)snprintf(error, error_size,
					"tls_client_verify_depth requires one value");
		}
		return -1;
	}
	return ck_config_set_tls_client_verify_depth(data, argv[0],
			error, error_size);
}

static int apply_tls_client_auth(void *data, size_t argc,
		const char *const *argv, size_t line, char *error, size_t error_size)
{
	(void)line;
	if (argc != 1)
	{
		if (error != NULL && error_size > 0)
		{
			(void)snprintf(error, error_size, "tls_client_auth requires one value");
		}
		return -1;
	}
	return ck_config_set_tls_client_auth(data, argv[0], error, error_size);
}

static int apply_tls_server_dns_name(void *data, size_t argc,
		const char *const *argv, size_t line, char *error, size_t error_size)
{
	(void)line;
	if (argc != 1)
	{
		if (error != NULL && error_size > 0)
		{
			(void)snprintf(error, error_size,
					"tls_server_dns_name requires one value");
		}
		return -1;
	}
	return ck_config_set_tls_server_dns_name(data, argv[0], error, error_size);
}

static int apply_tls_server_ip_address(void *data, size_t argc,
		const char *const *argv, size_t line, char *error, size_t error_size)
{
	(void)line;
	if (argc != 1)
	{
		if (error != NULL && error_size > 0)
		{
			(void)snprintf(error, error_size,
					"tls_server_ip_address requires one value");
		}
		return -1;
	}
	return ck_config_set_tls_server_ip_address(data, argv[0], error, error_size);
}

static const ck_config_directive_t directives[] = {
	{ "class_path", apply_class_path },
	{ "tls_certificate_chain", apply_tls_certificate_chain },
	{ "tls_private_key", apply_tls_private_key },
	{ "tls_client_ca", apply_tls_client_ca },
	{ "tls_client_crl", apply_tls_client_crl },
	{ "tls_client_auth", apply_tls_client_auth },
	{ "tls_client_verify_depth", apply_tls_client_verify_depth },
	{ "tls_server_dns_name", apply_tls_server_dns_name },
	{ "tls_server_ip_address", apply_tls_server_ip_address }
};

static void assert_config(const ck_config_t *config, const char *class_path,
		int configured, const char *certificate_chain, const char *private_key,
		const char *client_ca, const char *client_crl,
		int client_auth_configured, int client_auth_required,
		int client_verify_depth_configured, int client_verify_depth)
{
	assert(config->class_path != NULL);
	assert(strcmp(config->class_path, class_path) == 0);
	assert(config->class_path_configured == configured);
	assert((config->tls_certificate_chain_path != NULL) ==
			(certificate_chain != NULL));
	assert((config->tls_private_key_path != NULL) == (private_key != NULL));
	assert((config->tls_client_ca_path != NULL) == (client_ca != NULL));
	assert((config->tls_client_crl_path != NULL) == (client_crl != NULL));
	assert(config->tls_certificate_chain_configured ==
			(certificate_chain != NULL));
	assert(config->tls_private_key_configured == (private_key != NULL));
	assert(config->tls_client_ca_configured == (client_ca != NULL));
	assert(config->tls_client_crl_configured == (client_crl != NULL));
	assert(config->tls_client_auth_configured == client_auth_configured);
	assert(config->tls_client_auth_required == client_auth_required);
	assert(config->tls_client_verify_depth_configured ==
			client_verify_depth_configured);
	assert(config->tls_client_verify_depth == client_verify_depth);
	if (certificate_chain != NULL)
	{
		assert(strcmp(config->tls_certificate_chain_path,
				certificate_chain) == 0);
	}
	if (private_key != NULL)
	{
		assert(strcmp(config->tls_private_key_path, private_key) == 0);
	}
	if (client_ca != NULL)
	{
		assert(strcmp(config->tls_client_ca_path, client_ca) == 0);
	}
	if (client_crl != NULL)
	{
		assert(strcmp(config->tls_client_crl_path, client_crl) == 0);
	}
}

static void assert_server_dns_name(const ck_config_t *config, const char *expected)
{
	assert(config->tls_server_dns_name_configured == (expected != NULL));
	assert((config->tls_server_dns_name != NULL) == (expected != NULL));
	if (expected != NULL)
	{
		assert(strcmp(config->tls_server_dns_name, expected) == 0);
	}
}

static void assert_server_ip_address(const ck_config_t *config,
		const char *expected)
{
	assert(config->tls_server_ip_address_configured == (expected != NULL));
	assert((config->tls_server_ip_address != NULL) == (expected != NULL));
	if (expected != NULL)
	{
		assert(strcmp(config->tls_server_ip_address, expected) == 0);
	}
}

static void expect_load_failure(ck_config_t *config, const char *path,
		char *error, size_t error_size)
{
	memset(error, 0, error_size);
	assert(ck_config_load_file(config, path, directives,
			sizeof(directives) / sizeof(directives[0]),
			error, error_size) != 0);
	assert(error[0] != '\0');
}

int main(void)
{
	ck_config_t config;
	ck_config_t incomplete_config;
	char error[256];

	memset(&config, 0, sizeof(config));
	memset(error, 0, sizeof(error));
	assert(ck_config_init(&config) == 0);
	assert_config(&config, "build/classes", 0, NULL, NULL, NULL, NULL, 0, 0, 0, 0);
	assert_server_dns_name(&config, NULL);
	assert_server_ip_address(&config, NULL);

	memset(&incomplete_config, 0, sizeof(incomplete_config));
	assert(ck_config_init(&incomplete_config) == 0);
	{
		ck_config_t duplicate_config;
		memset(&duplicate_config, 0, sizeof(duplicate_config));
		assert(ck_config_init(&duplicate_config) == 0);
		assert(ck_config_set_tls_server_ip_address(&duplicate_config,
				"127.0.0.1", error, sizeof(error)) == 0);
		assert(ck_config_set_tls_server_ip_address(&duplicate_config,
				"::1", error, sizeof(error)) != 0);
		assert_server_ip_address(&duplicate_config, "127.0.0.1");
		ck_config_destroy(&duplicate_config);
	}
	assert(ck_config_set_tls_server_dns_name(&incomplete_config,
			"*.example.com", error, sizeof(error)) != 0);
	assert(ck_config_set_tls_server_dns_name(&incomplete_config,
			"127.0.0.1", error, sizeof(error)) != 0);
	assert(ck_config_set_tls_server_ip_address(&incomplete_config,
			"", error, sizeof(error)) != 0);
	assert(ck_config_set_tls_server_ip_address(&incomplete_config,
			"abcdefghijklmnopqrstuvwxyzabcdefghijklmnopqrstuvwx123", error,
			sizeof(error)) != 0);
	assert_server_dns_name(&incomplete_config, NULL);
	expect_load_failure(&incomplete_config, "tests/config/missing-tls.conf",
			error, sizeof(error));
	assert_config(&incomplete_config, "build/classes", 0, NULL, NULL, NULL, NULL, 0, 0, 0, 0);
	assert_server_dns_name(&incomplete_config, NULL);
	expect_load_failure(&incomplete_config, "tests/config/partial-tls.conf",
			error, sizeof(error));
	assert_config(&incomplete_config, "build/classes", 0, NULL, NULL, NULL, NULL, 0, 0, 0, 0);
	assert_server_dns_name(&incomplete_config, NULL);
	expect_load_failure(&incomplete_config,
			"tests/config/client-auth-missing-ca.conf", error, sizeof(error));
	assert_config(&incomplete_config, "build/classes", 0, NULL, NULL, NULL, NULL, 0, 0, 0, 0);
	assert_server_dns_name(&incomplete_config, NULL);
	expect_load_failure(&incomplete_config,
			"tests/config/client-ca-without-auth.conf", error, sizeof(error));
	assert_config(&incomplete_config, "build/classes", 0, NULL, NULL, NULL, NULL, 0, 0, 0, 0);
	assert_server_dns_name(&incomplete_config, NULL);
	expect_load_failure(&incomplete_config,
			"tests/config/client-crl-without-auth.conf", error, sizeof(error));
	expect_load_failure(&incomplete_config,
			"tests/config/client-verify-depth-without-auth.conf",
			error, sizeof(error));
	expect_load_failure(&incomplete_config,
			"tests/config/client-verify-depth-invalid.conf",
			error, sizeof(error));
	expect_load_failure(&incomplete_config,
			"tests/config/client-verify-depth-over-limit.conf",
			error, sizeof(error));
	expect_load_failure(&incomplete_config,
			"tests/config/client-verify-depth-duplicate.conf",
			error, sizeof(error));
	expect_load_failure(&incomplete_config,
			"tests/config/tls-server-dns-name-invalid.conf",
			error, sizeof(error));
	expect_load_failure(&incomplete_config,
			"tests/config/tls-server-dns-name-duplicate.conf",
			error, sizeof(error));
	expect_load_failure(&incomplete_config,
			"tests/config/tls-server-dns-name-ip.conf",
			error, sizeof(error));
	assert_config(&incomplete_config, "build/classes", 0, NULL, NULL, NULL, NULL, 0, 0, 0, 0);
	assert_server_dns_name(&incomplete_config, NULL);

	/* Duplicate directives must be rejected on a live configuration object. */
	expect_load_failure(&incomplete_config,
			"tests/config/tls-server-ip-address-duplicate.conf",
			error, sizeof(error));
	assert_config(&incomplete_config, "build/classes", 0,
			NULL, NULL, NULL, NULL, 0, 0, 0, 0);
	assert_server_dns_name(&incomplete_config, NULL);
	assert_server_ip_address(&incomplete_config, NULL);
	ck_config_destroy(&incomplete_config);

	/* A valid first directive must not leak through a later unknown one. */
	expect_load_failure(&config, "tests/config/late-invalid.conf",
			error, sizeof(error));
	assert_config(&config, "build/classes", 0, NULL, NULL, NULL, NULL, 0, 0, 0, 0);
	assert_server_dns_name(&config, NULL);

	/* Syntax and file-open failures must preserve the same configuration. */
	expect_load_failure(&config, "tests/config/invalid.conf",
			error, sizeof(error));
	assert_config(&config, "build/classes", 0, NULL, NULL, NULL, NULL, 0, 0, 0, 0);
	assert_server_dns_name(&config, NULL);
	expect_load_failure(&config, "tests/config/missing.conf",
			error, sizeof(error));
	assert_config(&config, "build/classes", 0, NULL, NULL, NULL, NULL, 0, 0, 0, 0);
	assert_server_dns_name(&config, NULL);

	/* A fully valid file commits its new value and configured flag. */
	assert(ck_config_load_file(&config, "tests/config/valid.conf", directives,
			sizeof(directives) / sizeof(directives[0]),
			error, sizeof(error)) == 0);
	assert_config(&config, "configured/classes", 1,
			"tests/tls/fixtures/ip-server-cert.pem",
			"tests/tls/fixtures/server-key.pem",
			"tests/tls/fixtures/client-crl-ca.pem",
			"tests/tls/fixtures/client-crl.pem", 1, 1, 1, 1);
	assert_server_dns_name(&config, "localhost");
	assert_server_ip_address(&config, "127.0.0.1");

	/* A failed subsequent load cannot damage an already committed snapshot. */
	expect_load_failure(&config, "tests/config/late-invalid.conf",
			error, sizeof(error));
	assert_config(&config, "configured/classes", 1,
			"tests/tls/fixtures/ip-server-cert.pem",
			"tests/tls/fixtures/server-key.pem",
			"tests/tls/fixtures/client-crl-ca.pem",
			"tests/tls/fixtures/client-crl.pem", 1, 1, 1, 1);
	assert_server_dns_name(&config, "localhost");
	assert_server_ip_address(&config, "127.0.0.1");

	ck_config_destroy(&config);
	printf("CKARTA_CONFIG_LOAD_TRANSACTION_OK\n");
	return 0;
}
