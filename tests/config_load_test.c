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


typedef int (*ck_config_vhost_setter_pt)(ck_config_t *, const char *,
		const char *, char *, size_t);

static int apply_listener(void *data, size_t argc,
		const char *const *argv, size_t line, char *error, size_t error_size)
{
	(void)line;
	if (argc != 5)
	{
		if (error != NULL && error_size > 0)
		{
			(void)snprintf(error, error_size, "listen requires five values");
		}
		return -1;
	}
	return ck_config_add_listener(data, argv[0], argv[1], argv[2],
			argv[3], argv[4], error, error_size);
}

static int apply_virtual_host(void *data, size_t argc,
		const char *const *argv, size_t line, char *error, size_t error_size)
{
	(void)line;
	if (argc != 3)
	{
		if (error != NULL && error_size > 0)
		{
			(void)snprintf(error, error_size,
					"virtual_host requires three values");
		}
		return -1;
	}
	return ck_config_add_virtual_host(data, argv[0], argv[1], argv[2],
			error, error_size);
}

static int apply_server_name(void *data, size_t argc,
		const char *const *argv, size_t line, char *error, size_t error_size)
{
	(void)line;
	if (argc != 2)
	{
		if (error != NULL && error_size > 0)
		{
			(void)snprintf(error, error_size,
					"server_name requires two values");
		}
		return -1;
	}
	return ck_config_add_virtual_host_server_name(data, argv[0], argv[1],
			error, error_size);
}

static int apply_virtual_host_path(void *data, size_t argc,
		const char *const *argv, size_t line, char *error, size_t error_size,
		ck_config_vhost_setter_pt setter, const char *name)
{
	(void)line;
	if (argc != 2)
	{
		if (error != NULL && error_size > 0)
		{
			(void)snprintf(error, error_size,
					"%s requires host id and value", name);
		}
		return -1;
	}
	return setter(data, argv[0], argv[1], error, error_size);
}

static int apply_virtual_host_tls_certificate_chain(void *data, size_t argc,
		const char *const *argv, size_t line, char *error, size_t error_size)
{
	return apply_virtual_host_path(data, argc, argv, line, error, error_size,
			ck_config_set_virtual_host_tls_certificate_chain,
			"virtual_host_tls_certificate_chain");
}

static int apply_virtual_host_tls_private_key(void *data, size_t argc,
		const char *const *argv, size_t line, char *error, size_t error_size)
{
	return apply_virtual_host_path(data, argc, argv, line, error, error_size,
			ck_config_set_virtual_host_tls_private_key,
			"virtual_host_tls_private_key");
}

static int apply_virtual_host_tls_client_auth(void *data, size_t argc,
		const char *const *argv, size_t line, char *error, size_t error_size)
{
	return apply_virtual_host_path(data, argc, argv, line, error, error_size,
			ck_config_set_virtual_host_tls_client_auth,
			"virtual_host_tls_client_auth");
}

static int apply_virtual_host_tls_client_ca(void *data, size_t argc,
		const char *const *argv, size_t line, char *error, size_t error_size)
{
	return apply_virtual_host_path(data, argc, argv, line, error, error_size,
			ck_config_set_virtual_host_tls_client_ca,
			"virtual_host_tls_client_ca");
}

static int apply_virtual_host_tls_client_crl(void *data, size_t argc,
		const char *const *argv, size_t line, char *error, size_t error_size)
{
	return apply_virtual_host_path(data, argc, argv, line, error, error_size,
			ck_config_set_virtual_host_tls_client_crl,
			"virtual_host_tls_client_crl");
}

static int apply_virtual_host_tls_client_verify_depth(void *data,
		size_t argc, const char *const *argv, size_t line,
		char *error, size_t error_size)
{
	return apply_virtual_host_path(data, argc, argv, line, error, error_size,
			ck_config_set_virtual_host_tls_client_verify_depth,
			"virtual_host_tls_client_verify_depth");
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
	{ "tls_server_ip_address", apply_tls_server_ip_address },
	{ "listen", apply_listener },
	{ "virtual_host", apply_virtual_host },
	{ "server_name", apply_server_name },
	{ "virtual_host_tls_certificate_chain", apply_virtual_host_tls_certificate_chain },
	{ "virtual_host_tls_private_key", apply_virtual_host_tls_private_key },
	{ "virtual_host_tls_client_auth", apply_virtual_host_tls_client_auth },
	{ "virtual_host_tls_client_ca", apply_virtual_host_tls_client_ca },
	{ "virtual_host_tls_client_crl", apply_virtual_host_tls_client_crl },
	{ "virtual_host_tls_client_verify_depth", apply_virtual_host_tls_client_verify_depth }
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


static void assert_listener_snapshot(const ck_config_t *config)
{
	static const unsigned char ipv4[4] = { 192, 0, 2, 10 };
	static const unsigned char ipv6[16] = {
		0x20, 0x01, 0x0d, 0xb8, 0, 0, 0, 0,
		0, 0, 0, 0, 0, 0, 0, 0x10
	};
	const ck_config_virtual_host_t *host;

	assert(strcmp(config->class_path, "listener/classes") == 0);
	assert(config->listener_count == 2U);
	assert(config->virtual_host_count == 3U);
	assert(config->listeners[0].address_length == 4U);
	assert(memcmp(config->listeners[0].address_bytes, ipv4, 4U) == 0);
	assert(config->listeners[0].port == 8443U);
	assert(config->listeners[0].backlog == 128U);
	assert(config->listeners[0].max_connections == 4096U);
	assert(config->listeners[0].default_virtual_host_configured == 1);
	assert(strcmp(config->listeners[0].id, "public4") == 0);
	assert(config->listeners[0].default_virtual_host_index == 0U);
	assert(config->listeners[1].address_length == 16U);
	assert(memcmp(config->listeners[1].address_bytes, ipv6, 16U) == 0);
	assert(config->listeners[1].port == 9443U);
	assert(config->listeners[1].backlog == 64U);
	assert(config->listeners[1].max_connections == 2048U);
	assert(config->listeners[1].default_virtual_host_configured == 1);
	assert(strcmp(config->listeners[1].id, "public6") == 0);
	assert(config->listeners[1].default_virtual_host_index == 2U);
	assert(strcmp(config->virtual_hosts[0].id, "default4") == 0);
	assert(config->virtual_hosts[0].is_default == 1);
	assert(config->virtual_hosts[0].listener_index == 0U);
	assert(config->virtual_hosts[0].tls_certificate_chain_configured == 1);
	assert(config->virtual_hosts[0].tls_private_key_configured == 1);
	assert(config->virtual_hosts[0].tls_client_auth_required == 0);

	host = &config->virtual_hosts[1];
	assert(strcmp(host->id, "app4") == 0);
	assert(host->is_default == 0);
	assert(host->listener_index == 0U);
	assert(host->server_name_count == 1U);
	assert(strcmp(host->server_names[0], "www.example.com") == 0);
	assert(host->tls_certificate_chain_configured == 1);
	assert(host->tls_private_key_configured == 1);
	assert(host->tls_client_auth_required == 1);
	assert(host->tls_client_ca_configured == 1);
	assert(host->tls_client_crl_configured == 1);
	assert(host->tls_client_verify_depth_configured == 1);
	assert(host->tls_client_verify_depth == 1);

	host = &config->virtual_hosts[2];
	assert(strcmp(host->id, "default6") == 0);
	assert(host->is_default == 1);
	assert(host->listener_index == 1U);
	assert(host->server_name_count == 1U);
	assert(strcmp(host->server_names[0], "v6.example.net") == 0);
}

static void test_listener_capacity_and_name_policy(void)
{
	ck_config_t config;
	char id[CK_CONFIG_IDENTIFIER_CAPACITY];
	char address[CK_CONFIG_ADDRESS_TEXT_CAPACITY];
	char error[256];
	unsigned int index;

	memset(&config, 0, sizeof(config));
	assert(ck_config_init(&config) == 0);
	for (index = 1; index <= CK_CONFIG_MAX_LISTENERS; index++)
	{
		(void)snprintf(id, sizeof(id), "l%u", index);
		(void)snprintf(address, sizeof(address), "10.0.0.%u", index);
		assert(ck_config_add_listener(&config, id, address, "8000",
				"128", "1024", error, sizeof(error)) == 0);
	}
	assert(ck_config_add_listener(&config, "overflow", "10.0.1.1",
			"8000", "128", "1024", error, sizeof(error)) != 0);
	assert(config.listener_count == CK_CONFIG_MAX_LISTENERS);
	assert(ck_config_add_listener(&config, "zero", "10.0.1.2",
			"0", "128", "1024", error, sizeof(error)) != 0);
	assert(ck_config_add_listener(&config, "wildcard", "0.0.0.0",
			"8001", "128", "1024", error, sizeof(error)) != 0);
	ck_config_destroy(&config);

	memset(&config, 0, sizeof(config));
	assert(ck_config_init(&config) == 0);
	assert(ck_config_add_listener(&config, "edge", "127.0.0.1",
			"8443", "128", "4096", error, sizeof(error)) == 0);
	assert(ck_config_add_virtual_host(&config, "edge", "default",
			"default", error, sizeof(error)) == 0);
	assert(ck_config_add_virtual_host_server_name(&config, "default",
			"*.example.com", error, sizeof(error)) != 0);
	assert(ck_config_add_virtual_host_server_name(&config, "default",
			"www.example.com.", error, sizeof(error)) != 0);
	assert(ck_config_add_virtual_host_server_name(&config, "default",
			"WWW.Example.com", error, sizeof(error)) == 0);
	assert(strcmp(config.virtual_hosts[0].server_names[0],
			"www.example.com") == 0);
	ck_config_destroy(&config);
}

int main(void)
{
	ck_config_t config;
	ck_config_t incomplete_config;
	ck_config_t listener_config;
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

	memset(&listener_config, 0, sizeof(listener_config));
	assert(ck_config_init(&listener_config) == 0);
	assert(ck_config_load_file(&listener_config,
			"tests/config/listener-valid.conf", directives,
			sizeof(directives) / sizeof(directives[0]),
			error, sizeof(error)) == 0);
	assert_listener_snapshot(&listener_config);

	expect_load_failure(&listener_config,
			"tests/config/listener-duplicate-endpoint.conf",
			error, sizeof(error));
	assert_listener_snapshot(&listener_config);
	expect_load_failure(&listener_config,
			"tests/config/listener-invalid-ipv6.conf",
			error, sizeof(error));
	assert_listener_snapshot(&listener_config);
	expect_load_failure(&listener_config,
			"tests/config/listener-missing-default.conf",
			error, sizeof(error));
	assert_listener_snapshot(&listener_config);
	expect_load_failure(&listener_config,
			"tests/config/listener-duplicate-name.conf",
			error, sizeof(error));
	assert_listener_snapshot(&listener_config);
	expect_load_failure(&listener_config,
			"tests/config/listener-missing-name.conf",
			error, sizeof(error));
	assert_listener_snapshot(&listener_config);
	expect_load_failure(&listener_config,
			"tests/config/listener-client-auth-missing-ca.conf",
			error, sizeof(error));
	assert_listener_snapshot(&listener_config);
	expect_load_failure(&listener_config,
			"tests/config/listener-client-ca-without-auth.conf",
			error, sizeof(error));
	assert_listener_snapshot(&listener_config);
	expect_load_failure(&listener_config,
			"tests/config/listener-depth-without-auth.conf",
			error, sizeof(error));
	assert_listener_snapshot(&listener_config);
	expect_load_failure(&listener_config,
			"tests/config/listener-global-tls-mix.conf",
			error, sizeof(error));
	assert_listener_snapshot(&listener_config);
	ck_config_destroy(&listener_config);

	test_listener_capacity_and_name_policy();
	printf("CKARTA_CONFIG_LOAD_TRANSACTION_OK\n");
	printf("CKARTA_CONFIG_LISTENER_VHOST_TRANSACTION_OK\n");
	return 0;
}
