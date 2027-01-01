#include "../config/ck_config.h"
#include "../jni/ck_jni_runtime.h"
#include "../http/ck_http_parser.h"
#include "../tls/ck_tls_engine.h"
#include "../tls/ck_tls_context_set.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

#define CKARTA_DEFAULT_CONFIG_PATH "conf/ckarta.conf"

static int check_result(const char *name, int result)
{
	if (result == 0) return 0;
	fprintf(stderr, "CKARTA_%s_ERROR=%d\n", name, result);
	return 1;
}

static void print_usage(const char *program)
{
	printf("Usage: %s [-c config] [-t|-T] [-h]\n", program);
	printf("  -c config  use an alternative configuration file\n");
	printf("  -t         test configuration and exit\n");
	printf("  -T         test configuration, dump it, and exit\n");
	printf("  -h         print this help\n");
}

static int parse_arguments(int argc, char **argv,
	const char **config_path, int *test_only, int *dump_config)
{
	int i;
	for (i = 1; i < argc; i++)
	{
		if (strcmp(argv[i], "-c") == 0)
		{
			if (i + 1 >= argc) return -1;
			*config_path = argv[++i];
			continue;
		}
		if (strcmp(argv[i], "-t") == 0)
		{
			*test_only = 1;
			continue;
		}
		if (strcmp(argv[i], "-T") == 0)
		{
			*test_only = 1;
			*dump_config = 1;
			continue;
		}
		if (strcmp(argv[i], "-h") == 0 || strcmp(argv[i], "--help") == 0)
			return 1;
		return -1;
	}
	return 0;
}

static int destroy_tls_server(ck_tls_server_t *tls_server)
{
	int result;

	if (!tls_server->initialized)
	{
		return 0;
	}
	result = ck_tls_server_destroy(tls_server);
	if (result != CK_TLS_OK)
	{
		fprintf(stderr, "CKARTA_TLS_DESTROY_ERROR=%d diagnostic=%s\n",
				result, ck_tls_server_error(tls_server));
		return -1;
	}
	return 0;
}

static int cleanup_tls_configuration(ck_tls_server_t *tls_server,
		ck_config_t *config)
{
	int result = destroy_tls_server(tls_server);
	ck_config_destroy(config);
	return result;
}

static int cleanup_runtime_if_safe(ck_runtime_t *runtime,
		ck_tls_server_t *tls_server, ck_config_t *config)
{
	int result = 0;

	ck_runtime_destroy(runtime);
	if (destroy_tls_server(tls_server) != 0)
	{
		result = -1;
	}
	/*
	 * config.class_path is borrowed by the bootstrap/runtime path. Keep the
	 * config allocation alive whenever the runtime itself remains pinned.
	 */
	if (!runtime->sync_initialized)
	{
		ck_config_destroy(config);
	}
	return result;
}

static int apply_config_path(void *data, size_t argc,
		const char *const *argv, size_t line, char *error,
		size_t error_size,
		int (*setter)(ck_config_t *, const char *, char *, size_t),
		const char *name)
{
	if (argc != 1)
	{
		if (error != NULL && error_size > 0)
		{
			(void)snprintf(error, error_size,
					"line %zu: %s requires one value", line, name);
		}
		return -1;
	}
	if (setter(data, argv[0], error, error_size) != 0)
	{
		if (error != NULL && error_size > 0)
		{
			char message[512];
			(void)snprintf(message, sizeof(message), "%s", error);
			(void)snprintf(error, error_size, "line %zu: %s", line, message);
		}
		return -1;
	}
	return 0;
}

static int apply_class_path(void *data, size_t argc,
		const char *const *argv, size_t line, char *error, size_t error_size)
{
	return apply_config_path(data, argc, argv, line, error, error_size,
			ck_config_set_class_path, "class_path");
}

static int apply_tls_certificate_chain(void *data, size_t argc,
		const char *const *argv, size_t line, char *error, size_t error_size)
{
	return apply_config_path(data, argc, argv, line, error, error_size,
			ck_config_set_tls_certificate_chain, "tls_certificate_chain");
}

static int apply_tls_private_key(void *data, size_t argc,
		const char *const *argv, size_t line, char *error, size_t error_size)
{
	return apply_config_path(data, argc, argv, line, error, error_size,
			ck_config_set_tls_private_key, "tls_private_key");
}

static int apply_tls_client_ca(void *data, size_t argc,
		const char *const *argv, size_t line, char *error, size_t error_size)
{
	return apply_config_path(data, argc, argv, line, error, error_size,
			ck_config_set_tls_client_ca, "tls_client_ca");
}

static int apply_tls_client_crl(void *data, size_t argc,
		const char *const *argv, size_t line, char *error, size_t error_size)
{
	return apply_config_path(data, argc, argv, line, error, error_size,
			ck_config_set_tls_client_crl, "tls_client_crl");
}

static int apply_tls_client_verify_depth(void *data, size_t argc,
		const char *const *argv, size_t line, char *error, size_t error_size)
{
	return apply_config_path(data, argc, argv, line, error, error_size,
			ck_config_set_tls_client_verify_depth, "tls_client_verify_depth");
}

static int apply_tls_server_dns_name(void *data, size_t argc,
		const char *const *argv, size_t line, char *error, size_t error_size)
{
	return apply_config_path(data, argc, argv, line, error, error_size,
			ck_config_set_tls_server_dns_name, "tls_server_dns_name");
}

static int apply_tls_server_ip_address(void *data, size_t argc,
		const char *const *argv, size_t line, char *error, size_t error_size)
{
	return apply_config_path(data, argc, argv, line, error, error_size,
			ck_config_set_tls_server_ip_address, "tls_server_ip_address");
}

static int apply_tls_client_auth(void *data, size_t argc,
		const char *const *argv, size_t line, char *error, size_t error_size)
{
	return apply_config_path(data, argc, argv, line, error, error_size,
			ck_config_set_tls_client_auth, "tls_client_auth");
}


static int apply_listener(void *data, size_t argc,
		const char *const *argv, size_t line, char *error, size_t error_size)
{
	(void)line;
	if (argc != 5)
	{
		if (error != NULL && error_size > 0)
		{
			(void)snprintf(error, error_size,
					"listen requires id, address, port, backlog and max_connections");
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
					"virtual_host requires listener id, host id and role");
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
					"server_name requires host id and DNS name");
		}
		return -1;
	}
	return ck_config_add_virtual_host_server_name(data, argv[0], argv[1],
			error, error_size);
}

static int apply_virtual_host_path(void *data, size_t argc,
		const char *const *argv, size_t line, char *error, size_t error_size,
		int (*setter)(ck_config_t *, const char *, const char *, char *, size_t),
		const char *name)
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

int main(int argc, char **argv)
{
	static const char request_one[] =
			"GET /handoff-one HTTP/1.1\r\nHost: x\r\n\r\n";
	static const char request_two[] =
			"GET /handoff-two HTTP/1.1\r\nHost: x\r\n\r\n";
	const char *config_path = CKARTA_DEFAULT_CONFIG_PATH;
	static ck_config_t config;
	static ck_runtime_t runtime;
	static ck_tls_server_t tls_server;
	static ck_tls_context_set_t tls_context_set;
	static ck_request_t requests[2];
	ck_tls_server_options_t tls_options;
	char config_error[512];
	int test_only = 0;
	int dump_config = 0;
	int result;
	int wait_result;
	int completion_result;
	int completed_count = 0;

	result = parse_arguments(argc, argv, &config_path, &test_only, &dump_config);
	if (result > 0)
	{
		print_usage(argv[0]);
		return EXIT_SUCCESS;
	}
	if (result < 0)
	{
		print_usage(argv[0]);
		return EXIT_FAILURE;
	}

	memset(&config, 0, sizeof(config));
	memset(&runtime, 0, sizeof(runtime));
	memset(&tls_server, 0, sizeof(tls_server));
	memset(&tls_context_set, 0, sizeof(tls_context_set));
	memset(config_error, 0, sizeof(config_error));
	result = ck_config_init(&config);
	if (check_result("CONFIG_INIT", result) != 0)
		return EXIT_FAILURE;

	{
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
		result = ck_config_load_file(&config, config_path, directives,
				sizeof(directives) / sizeof(directives[0]),
				config_error, sizeof(config_error));
	}
	if (result != 0)
	{
		fprintf(stderr, "CKARTA_CONFIG_ERROR=%s\n", config_error);
		ck_config_destroy(&config);
		return EXIT_FAILURE;
	}
	if (config.listener_count > 0)
	{
		result = ck_tls_context_set_init(&tls_context_set, &config,
				CK_TLS_DEFAULT_BIO_BUFFER_SIZE);
		if (result != CK_TLS_OK)
		{
			fprintf(stderr, "CKARTA_TLS_CONTEXT_SET_ERROR=%s\n",
					ck_tls_context_set_error(&tls_context_set));
			(void)ck_tls_context_set_destroy(&tls_context_set);
			ck_config_destroy(&config);
			return EXIT_FAILURE;
		}
		printf("CKARTA_TLS_CONTEXT_SET_OK hosts=%zu\n",
				tls_context_set.server_count);
		if (dump_config)
		{
			result = ck_config_dump(&config);
			if (ck_tls_context_set_destroy(&tls_context_set) != CK_TLS_OK)
			{
				result = -1;
			}
			ck_config_destroy(&config);
			return check_result("CONFIG_DUMP", result) == 0
					? EXIT_SUCCESS : EXIT_FAILURE;
		}
		if (test_only)
		{
			result = ck_tls_context_set_destroy(&tls_context_set);
			ck_config_destroy(&config);
			if (result != CK_TLS_OK)
			{
				fprintf(stderr,
						"CKARTA_TLS_CONTEXT_SET_ERROR=destruction failed during configuration test\n");
				return EXIT_FAILURE;
			}
			printf("CKARTA_CONFIG_OK\n");
			return EXIT_SUCCESS;
		}
		fprintf(stderr,
				"CKARTA_STARTUP_BLOCKED=TLS contexts are prepared, but production SNI selection and listener startup are not implemented\n");
		result = ck_tls_context_set_destroy(&tls_context_set);
		if (result != CK_TLS_OK)
		{
			fprintf(stderr, "CKARTA_TLS_CONTEXT_SET_ERROR=%s\n",
					ck_tls_context_set_error(&tls_context_set));
		}
		ck_config_destroy(&config);
		return EXIT_FAILURE;
	}
	memset(&tls_options, 0, sizeof(tls_options));
	tls_options.certificate_chain_path = config.tls_certificate_chain_path;
	tls_options.private_key_path = config.tls_private_key_path;
	tls_options.server_dns_name = config.tls_server_dns_name;
	tls_options.server_ip_address = config.tls_server_ip_address;
	tls_options.client_ca_path = config.tls_client_ca_path;
	tls_options.client_crl_path = config.tls_client_crl_path;
	tls_options.require_client_certificate = config.tls_client_auth_required;
	tls_options.client_verify_depth = config.tls_client_verify_depth;
	tls_options.client_verify_depth_configured =
			config.tls_client_verify_depth_configured;
	tls_options.bio_buffer_size = CK_TLS_DEFAULT_BIO_BUFFER_SIZE;
	result = ck_tls_server_init_with_options(&tls_server, &tls_options);
	if (result != CK_TLS_OK)
	{
		fprintf(stderr, "CKARTA_TLS_CONFIG_ERROR=%s\n",
				ck_tls_server_error(&tls_server));
		ck_config_destroy(&config);
		return EXIT_FAILURE;
	}
	printf("CKARTA_TLS_CONFIGURATION_OK\n");

	if (dump_config)
	{
		result = ck_config_dump(&config);
		if (cleanup_tls_configuration(&tls_server, &config) != 0)
		{
			result = -1;
		}
		return check_result("CONFIG_DUMP", result) == 0
				? EXIT_SUCCESS : EXIT_FAILURE;
	}
	if (test_only)
	{
		if (cleanup_tls_configuration(&tls_server, &config) != 0)
		{
			return EXIT_FAILURE;
		}
		printf("CKARTA_CONFIG_OK\n");
		return EXIT_SUCCESS;
	}

	{
		ck_http_parser_t parser;
		ck_http_request_t parsed;
		size_t consumed = 0;

		ck_http_parser_init(&parser);
		result = ck_http_parser_feed(&parser, request_one,
				sizeof(request_one) - 1, &consumed, &parsed);
		if (result != CK_HTTP_PARSE_COMPLETE
				|| consumed != sizeof(request_one) - 1)
		{
			(void)check_result("REQUEST_PARSE_1", -1);
			(void)cleanup_tls_configuration(&tls_server, &config);
			return EXIT_FAILURE;
		}
		result = ck_request_init_http(&requests[0], &parsed,
				NULL, 0, UINT64_C(0xC4A7A), 1, 11);
		if (check_result("REQUEST_INIT_1", result) != 0)
		{
			(void)cleanup_tls_configuration(&tls_server, &config);
			return EXIT_FAILURE;
		}

		ck_http_parser_init(&parser);
		result = ck_http_parser_feed(&parser, request_two,
				sizeof(request_two) - 1, &consumed, &parsed);
		if (result != CK_HTTP_PARSE_COMPLETE
				|| consumed != sizeof(request_two) - 1)
		{
			(void)check_result("REQUEST_PARSE_2", -1);
			(void)cleanup_tls_configuration(&tls_server, &config);
			return EXIT_FAILURE;
		}
		result = ck_request_init_http(&requests[1], &parsed,
				NULL, 0, UINT64_C(0xC4A7B), 2, 22);
		if (check_result("REQUEST_INIT_2", result) != 0)
		{
			(void)cleanup_tls_configuration(&tls_server, &config);
			return EXIT_FAILURE;
		}
	}

	result = ck_runtime_init(&runtime, config.class_path);
	if (check_result("INIT", result) != 0)
	{
		if (runtime.bootstrap_thread_started)
		{
			int shutdown_result = ck_runtime_shutdown(&runtime);
			if (shutdown_result != 0)
			{
				(void)check_result("INIT_SHUTDOWN", shutdown_result);
			}
		}
		cleanup_runtime_if_safe(&runtime, &tls_server, &config);
		/*
		 * runtime/config/request storage has static duration. If bootstrap
		 * could not be joined, keep the borrowed class path and all state
		 * referenced by that thread alive until process termination.
		 */
		return EXIT_FAILURE;
	}
	result = ck_runtime_dispatch_async_smoke(&runtime, requests, 2);
	if (check_result("DISPATCH_SUBMIT", result) != 0)
	{
		(void)ck_runtime_shutdown(&runtime);
		cleanup_runtime_if_safe(&runtime, &tls_server, &config);
		return EXIT_FAILURE;
	}

	while (completed_count < 2)
	{
		wait_result = ck_runtime_wait_for_completions(&runtime, UINT32_MAX);
		if (wait_result < 0)
		{
			(void)check_result("COMPLETION_WAIT", wait_result);
			break;
		}
		if (wait_result == 0) continue;

		while (wait_result-- > 0)
		{
			completion_result = ck_runtime_poll_completion(&runtime, requests, 2);
			if (completion_result == 1) completed_count++;
			else if (completion_result < 0)
			{
				(void)check_result("COMPLETION_ROUTE", completion_result);
				completed_count = -1;
				break;
			}
		}
		if (completed_count < 0) break;
	}

	result = completed_count == 2 ? 0 : -1;
	if (check_result("DISPATCH", result) != 0)
	{
		(void)ck_runtime_shutdown(&runtime);
		cleanup_runtime_if_safe(&runtime, &tls_server, &config);
		return EXIT_FAILURE;
	}

	result = ck_runtime_shutdown(&runtime);
	if (check_result("SHUTDOWN", result) != 0)
	{
		cleanup_runtime_if_safe(&runtime, &tls_server, &config);
		return EXIT_FAILURE;
	}
	result = ck_runtime_shutdown(&runtime);
	if (check_result("SHUTDOWN_AGAIN", result) != 0)
	{
		cleanup_runtime_if_safe(&runtime, &tls_server, &config);
		return EXIT_FAILURE;
	}

	if (cleanup_runtime_if_safe(&runtime, &tls_server, &config) != 0)
	{
		return EXIT_FAILURE;
	}
	printf("CKARTA_SMOKE_OK\n");
	return EXIT_SUCCESS;
}
