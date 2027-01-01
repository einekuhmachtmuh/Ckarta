#include "../../c/tls/ck_tls_engine.h"
#include "../../c/tls/ck_tls_context_set.h"

#include <openssl/err.h>
#include <openssl/pem.h>
#include <openssl/ssl.h>
#include <openssl/x509_vfy.h>
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define TEST_CERTIFICATE "tests/tls/fixtures/server-cert.pem"
#define TEST_IP_SERVER_CERTIFICATE "tests/tls/fixtures/ip-server-cert.pem"
#define TEST_PRIVATE_KEY "tests/tls/fixtures/server-key.pem"
#define TEST_MISMATCHED_KEY "tests/tls/fixtures/mismatch-key.pem"
#define TEST_ENCRYPTED_KEY "tests/tls/fixtures/encrypted-key.pem"
#define TEST_EXPIRED_CERTIFICATE "tests/tls/fixtures/expired-cert.pem"
#define TEST_NOT_YET_VALID_CERTIFICATE "tests/tls/fixtures/not-yet-valid-cert.pem"
#define TEST_CN_ONLY_SERVER_CERTIFICATE "tests/tls/fixtures/cn-only-server-cert.pem"
#define TEST_WILDCARD_SERVER_CERTIFICATE "tests/tls/fixtures/wildcard-server-cert.pem"
#define TEST_PARTIAL_WILDCARD_SERVER_CERTIFICATE "tests/tls/fixtures/partial-wildcard-server-cert.pem"
#define TEST_CLIENT_CA "tests/tls/fixtures/client-ca.pem"
#define TEST_CLIENT_DEPTH_CA "tests/tls/fixtures/client-depth-ca.pem"
#define TEST_CLIENT_DEPTH_CHAIN "tests/tls/fixtures/client-depth-chain.pem"
#define TEST_CLIENT_DEPTH_PRIVATE_KEY "tests/tls/fixtures/client-depth-key.pem"
#define TEST_CLIENT_CERTIFICATE "tests/tls/fixtures/client-cert.pem"
#define TEST_CLIENT_PRIVATE_KEY "tests/tls/fixtures/client-key.pem"
#define TEST_UNTRUSTED_CLIENT_CERTIFICATE "tests/tls/fixtures/untrusted-client-cert.pem"
#define TEST_UNTRUSTED_CLIENT_PRIVATE_KEY "tests/tls/fixtures/untrusted-client-key.pem"
#define TEST_CLIENT_CRL_CA "tests/tls/fixtures/client-crl-ca.pem"
#define TEST_CLIENT_CRL "tests/tls/fixtures/client-crl.pem"
#define TEST_CLIENT_CRL_VALID_CERT "tests/tls/fixtures/client-crl-valid-cert.pem"
#define TEST_CLIENT_CRL_VALID_KEY "tests/tls/fixtures/client-crl-valid-key.pem"
#define TEST_CLIENT_CRL_REVOKED_CERT "tests/tls/fixtures/client-crl-revoked-cert.pem"
#define TEST_CLIENT_CRL_REVOKED_KEY "tests/tls/fixtures/client-crl-revoked-key.pem"
#define TEST_EXPIRED_CLIENT_CRL "tests/tls/fixtures/expired-client-crl.pem"
#define TEST_FOREIGN_CLIENT_CRL "tests/tls/fixtures/foreign-client-crl.pem"
#define TEST_INVALID_CLIENT_CRL "tests/tls/fixtures/invalid-client-crl.pem"
#define TEST_MISSING_CLIENT_CRL "tests/tls/fixtures/missing-client-crl.pem"
#define TEST_TRANSFER_SIZE (16U * 1024U)

typedef struct test_peer
{
	SSL_CTX *context;
	SSL *ssl;
	BIO *read_bio;
	BIO *write_bio;
	int handshake_complete;
} test_peer_t;

static void test_peer_init_with_server_name(test_peer_t *peer,
		int minimum_version, int maximum_version,
		const unsigned char *alpn, unsigned int alpn_size,
		const char *server_name, const char *certificate_path,
		const char *private_key_path)
{
	memset(peer, 0, sizeof(*peer));
	peer->context = SSL_CTX_new(TLS_client_method());
	assert(peer->context != NULL);
	assert(SSL_CTX_set_min_proto_version(peer->context, minimum_version) == 1);
	assert(SSL_CTX_set_max_proto_version(peer->context, maximum_version) == 1);
	SSL_CTX_set_verify(peer->context, SSL_VERIFY_NONE, NULL);
	SSL_CTX_set_security_level(peer->context, 0);
	if (certificate_path != NULL || private_key_path != NULL)
	{
		assert(certificate_path != NULL && private_key_path != NULL);
		assert(SSL_CTX_use_certificate_chain_file(peer->context,
				certificate_path) == 1);
		assert(SSL_CTX_use_PrivateKey_file(peer->context,
				private_key_path, SSL_FILETYPE_PEM) == 1);
		assert(SSL_CTX_check_private_key(peer->context) == 1);
	}
	peer->ssl = SSL_new(peer->context);
	assert(peer->ssl != NULL);
	peer->read_bio = BIO_new(BIO_s_mem());
	peer->write_bio = BIO_new(BIO_s_mem());
	assert(peer->read_bio != NULL && peer->write_bio != NULL);
	SSL_set_bio(peer->ssl, peer->read_bio, peer->write_bio);
	SSL_set_connect_state(peer->ssl);
	if (server_name != NULL)
	{
		assert(SSL_set_tlsext_host_name(peer->ssl, server_name) == 1);
	}
	if (alpn != NULL)
	{
		assert(SSL_set_alpn_protos(peer->ssl, alpn, alpn_size) == 0);
	}
}

static void test_peer_init_with_identity(test_peer_t *peer,
		int minimum_version, int maximum_version,
		const unsigned char *alpn, unsigned int alpn_size,
		const char *certificate_path, const char *private_key_path)
{
	test_peer_init_with_server_name(peer, minimum_version, maximum_version,
			alpn, alpn_size, "localhost", certificate_path, private_key_path);
}

static void test_peer_init(test_peer_t *peer, int minimum_version,
		int maximum_version, const unsigned char *alpn, unsigned int alpn_size)
{
	test_peer_init_with_identity(peer, minimum_version, maximum_version,
			alpn, alpn_size, NULL, NULL);
}

static void test_peer_destroy(test_peer_t *peer)
{
	SSL_free(peer->ssl);
	SSL_CTX_free(peer->context);
	memset(peer, 0, sizeof(*peer));
}

static size_t test_transfer_client_to_server(test_peer_t *peer,
		ck_tls_session_t *server)
{
	unsigned char buffer[TEST_TRANSFER_SIZE];
	size_t total = 0;
	while (BIO_ctrl_pending(peer->write_bio) != 0)
	{
		long pending = BIO_ctrl_pending(peer->write_bio);
		int amount = pending > (long)sizeof(buffer) ?
				(int)sizeof(buffer) : (int)pending;
		int read_count = BIO_read(peer->write_bio, buffer, amount);
		size_t accepted = 0;
		ck_tls_result_t result;
		assert(read_count > 0);
		result = ck_tls_session_feed_ciphertext(server, buffer,
				(size_t)read_count, &accepted);
		assert(result == CK_TLS_OK && accepted == (size_t)read_count);
		total += accepted;
	}
	return total;
}

static size_t test_transfer_server_to_client(ck_tls_session_t *server,
		test_peer_t *peer)
{
	unsigned char buffer[TEST_TRANSFER_SIZE];
	size_t total = 0;
	while (ck_tls_session_pending_ciphertext(server) != 0)
	{
		size_t received = 0;
		ck_tls_result_t result = ck_tls_session_pull_ciphertext(server,
				buffer, sizeof(buffer), &received);
		assert(result == CK_TLS_OK && received != 0);
		assert(BIO_write(peer->read_bio, buffer, (int)received) ==
				(int)received);
		total += received;
	}
	return total;
}

static ck_tls_result_t test_server_handshake(ck_tls_session_t *server)
{
	return ck_tls_session_handshake(server);
}

static int test_peer_handshake_step(test_peer_t *peer)
{
	int result;
	int ssl_error;
	if (peer->handshake_complete)
	{
		return 1;
	}
	ERR_clear_error();
	result = SSL_do_handshake(peer->ssl);
	if (result == 1)
	{
		peer->handshake_complete = 1;
		return 1;
	}
	ssl_error = SSL_get_error(peer->ssl, result);
	if (ssl_error == SSL_ERROR_WANT_READ || ssl_error == SSL_ERROR_WANT_WRITE)
	{
		return 0;
	}
	return -1;
}

static int test_complete_handshake(test_peer_t *peer,
		ck_tls_session_t *server)
{
	unsigned int attempt;
	for (attempt = 0; attempt < 1000U; attempt++)
	{
		int client_result = test_peer_handshake_step(peer);
		ck_tls_result_t server_result;
		(void)test_transfer_client_to_server(peer, server);
		server_result = test_server_handshake(server);
		(void)test_transfer_server_to_client(server, peer);
		if (server_result == CK_TLS_ERROR)
		{
			(void)test_peer_handshake_step(peer);
			return -1;
		}
		assert(server_result == CK_TLS_COMPLETE ||
				server_result == CK_TLS_WANT_READ ||
				server_result == CK_TLS_WANT_WRITE);
		if (client_result == 1 && server_result == CK_TLS_COMPLETE)
		{
			return 0;
		}
		assert(client_result >= 0);
	}
	return -1;
}


static size_t test_transfer_client_to_server_limited(test_peer_t *peer,
		ck_tls_session_t *server, size_t byte_limit)
{
	unsigned char buffer[TEST_TRANSFER_SIZE];
	size_t total = 0;

	assert(byte_limit != 0);
	while (BIO_ctrl_pending(peer->write_bio) != 0)
	{
		long pending = BIO_ctrl_pending(peer->write_bio);
		int amount = pending > (long)sizeof(buffer) ?
				(int)sizeof(buffer) : (int)pending;
		size_t accepted = 0;
		ck_tls_result_t result;

		if ((size_t)amount > byte_limit)
		{
			amount = (int)byte_limit;
		}
		{
			int read_count = BIO_read(peer->write_bio, buffer, amount);
			assert(read_count > 0);
			result = ck_tls_session_feed_ciphertext(server, buffer,
					(size_t)read_count, &accepted);
			assert(result == CK_TLS_OK && accepted == (size_t)read_count);
			total += accepted;
		}
		break;
	}
	return total;
}

static int test_complete_handshake_fragmented(test_peer_t *peer,
		ck_tls_session_t *server, size_t fragment_size)
{
	unsigned int attempt;

	for (attempt = 0; attempt < 20000U; attempt++)
	{
		int client_result = test_peer_handshake_step(peer);
		ck_tls_result_t server_result;

		(void)test_transfer_client_to_server_limited(peer, server,
				fragment_size);
		server_result = test_server_handshake(server);
		(void)test_transfer_server_to_client(server, peer);
		if (server_result == CK_TLS_ERROR)
		{
			(void)test_peer_handshake_step(peer);
			return -1;
		}
		assert(server_result == CK_TLS_COMPLETE ||
				server_result == CK_TLS_WANT_READ ||
				server_result == CK_TLS_WANT_WRITE);
		if (client_result == 1 && server_result == CK_TLS_COMPLETE)
		{
			return 0;
		}
		assert(client_result >= 0);
	}
	return -1;
}

static void test_server_init(ck_tls_server_t *server, const char *key_path)
{
	memset(server, 0, sizeof(*server));
	assert(ck_tls_server_init(server, TEST_CERTIFICATE, key_path,
			CK_TLS_DEFAULT_BIO_BUFFER_SIZE) == CK_TLS_OK);
}

static void test_tls_early_data_policy_disabled(void)
{
	ck_tls_server_t server;
	ck_tls_session_t session;
	SSL_CTX *context;
	SSL *native_ssl;
	uint64_t required_options;

	memset(&session, 0, sizeof(session));
	test_server_init(&server, TEST_PRIVATE_KEY);
	context = (SSL_CTX *)server.native_context;
	assert(context != NULL);

	required_options = (uint64_t)(SSL_OP_NO_COMPRESSION |
			SSL_OP_NO_RENEGOTIATION | SSL_OP_NO_TICKET);
	assert((SSL_CTX_get_options(context) & required_options) ==
			required_options);
	assert(SSL_CTX_get_num_tickets(context) == 0U);
	assert(SSL_CTX_get_session_cache_mode(context) == SSL_SESS_CACHE_OFF);
	assert(SSL_CTX_get_max_early_data(context) == 0U);

	assert(ck_tls_session_init(&session, &server) == CK_TLS_OK);
	native_ssl = (SSL *)session.native_ssl;
	assert(native_ssl != NULL);
	assert(SSL_get_max_early_data(native_ssl) == 0U);

	assert(ck_tls_session_destroy(&session) == CK_TLS_OK);
	assert(ck_tls_server_destroy(&server) == CK_TLS_OK);
	printf("CKARTA_TLS_EARLY_DATA_DISABLED_OK\n");
}

static void test_reject_server_certificate_time(const char *certificate_path,
		const char *expected_detail)
{
	ck_tls_server_t server;
	int init_result;
	const char *diagnostic;

	memset(&server, 0, sizeof(server));
	init_result = ck_tls_server_init(&server, certificate_path, TEST_PRIVATE_KEY,
			CK_TLS_DEFAULT_BIO_BUFFER_SIZE);
	diagnostic = ck_tls_server_error(&server);
	if (init_result != CK_TLS_ERROR ||
			strstr(diagnostic, "X509_check_certificate_times") == NULL ||
			strstr(diagnostic, expected_detail) == NULL)
	{
		(void)fprintf(stderr,
				"TLS invalid certificate time was not rejected: result=%d diagnostic=%s\n",
				init_result, diagnostic);
		abort();
	}
}

static void test_reject_client_only_certificate_as_server(void)
{
	ck_tls_server_t server;
	int init_result;
	const char *diagnostic;

	memset(&server, 0, sizeof(server));
	init_result = ck_tls_server_init(&server, TEST_CLIENT_CERTIFICATE,
			TEST_CLIENT_PRIVATE_KEY, CK_TLS_DEFAULT_BIO_BUFFER_SIZE);
	diagnostic = ck_tls_server_error(&server);
	if (init_result != CK_TLS_ERROR ||
			strstr(diagnostic, "X509_PURPOSE_SSL_SERVER") == NULL)
	{
		(void)fprintf(stderr,
				"TLS client-only certificate was accepted as a server credential: "
				"result=%d diagnostic=%s\n",
				init_result, diagnostic);
		abort();
	}
	printf("CKARTA_TLS_SERVER_CERT_PURPOSE_OK\n");
}

static void test_context_and_certificate_validation(void)
{
	ck_tls_server_t server;
	int init_result;
	const char *diagnostic;

	memset(&server, 0, sizeof(server));
	init_result = ck_tls_server_init(&server, TEST_CERTIFICATE,
			TEST_MISMATCHED_KEY, CK_TLS_DEFAULT_BIO_BUFFER_SIZE);
	diagnostic = ck_tls_server_error(&server);
	if (init_result != CK_TLS_ERROR ||
			(strstr(diagnostic, "SSL_CTX_check_private_key") == NULL &&
			strstr(diagnostic, "SSL_CTX_use_PrivateKey_file") == NULL))
	{
		(void)fprintf(stderr,
				"TLS mismatched certificate/key fixture failed: result=%d diagnostic=%s\n",
				init_result, diagnostic);
		abort();
	}
	memset(&server, 0, sizeof(server));
	assert(ck_tls_server_init(&server, TEST_CERTIFICATE, TEST_ENCRYPTED_KEY,
			CK_TLS_DEFAULT_BIO_BUFFER_SIZE) == CK_TLS_ERROR);
	assert(strstr(ck_tls_server_error(&server),
			"SSL_CTX_use_PrivateKey_file") != NULL);
	test_reject_server_certificate_time(TEST_EXPIRED_CERTIFICATE,
			"certificate has expired");
	test_reject_server_certificate_time(TEST_NOT_YET_VALID_CERTIFICATE,
			"certificate is not yet valid");
	memset(&server, 0, sizeof(server));
	assert(ck_tls_server_init(&server, TEST_CERTIFICATE, TEST_PRIVATE_KEY,
			CK_TLS_MIN_BIO_BUFFER_SIZE - 1U) == CK_TLS_INVALID);
	memset(&server, 0, sizeof(server));
	test_server_init(&server, TEST_PRIVATE_KEY);
	assert(ck_tls_server_destroy(&server) == CK_TLS_OK);
	printf("CKARTA_TLS_CERTIFICATE_VALIDATION_OK\n");
}

static int test_server_init_with_identity(ck_tls_server_t *server,
		const char *certificate_path, const char *server_dns_name,
		const char *server_ip_address)
{
	ck_tls_server_options_t options;

	memset(server, 0, sizeof(*server));
	memset(&options, 0, sizeof(options));
	options.certificate_chain_path = certificate_path;
	options.private_key_path = TEST_PRIVATE_KEY;
	options.server_dns_name = server_dns_name;
	options.server_ip_address = server_ip_address;
	options.bio_buffer_size = CK_TLS_DEFAULT_BIO_BUFFER_SIZE;
	return ck_tls_server_init_with_options(server, &options);
}

static int test_server_init_with_dns_name(ck_tls_server_t *server,
		const char *certificate_path, const char *server_dns_name)
{
	return test_server_init_with_identity(server, certificate_path,
			server_dns_name, NULL);
}

static int test_server_init_with_ip_address(ck_tls_server_t *server,
		const char *certificate_path, const char *server_ip_address)
{
	return test_server_init_with_identity(server, certificate_path,
			NULL, server_ip_address);
}

static void test_server_init_with_client_auth(ck_tls_server_t *server,
		int require_client_certificate, const char *client_ca_path)
{
	ck_tls_server_options_t options;

	memset(server, 0, sizeof(*server));
	memset(&options, 0, sizeof(options));
	options.certificate_chain_path = TEST_CERTIFICATE;
	options.private_key_path = TEST_PRIVATE_KEY;
	options.client_ca_path = client_ca_path;
	options.bio_buffer_size = CK_TLS_DEFAULT_BIO_BUFFER_SIZE;
	options.require_client_certificate = require_client_certificate;
	assert(ck_tls_server_init_with_options(server, &options) == CK_TLS_OK);
}

static int test_server_init_with_verify_depth(ck_tls_server_t *server,
		int require_client_certificate, int depth_configured, int depth)
{
	ck_tls_server_options_t options;

	memset(server, 0, sizeof(*server));
	memset(&options, 0, sizeof(options));
	options.certificate_chain_path = TEST_CERTIFICATE;
	options.private_key_path = TEST_PRIVATE_KEY;
	options.client_ca_path = require_client_certificate ? TEST_CLIENT_CA : NULL;
	options.bio_buffer_size = CK_TLS_DEFAULT_BIO_BUFFER_SIZE;
	options.require_client_certificate = require_client_certificate;
	options.client_verify_depth = depth;
	options.client_verify_depth_configured = depth_configured;
	return ck_tls_server_init_with_options(server, &options);
}

static void assert_effective_client_verify_depth(SSL_CTX *context,
		int expected_depth)
{
	BIO *certificate_bio;
	X509 *certificate;
	X509_STORE_CTX *verify_context;
	X509_VERIFY_PARAM *verify_param;

	certificate_bio = BIO_new_file(TEST_CLIENT_CERTIFICATE, "rb");
	assert(certificate_bio != NULL);
	certificate = PEM_read_bio_X509(certificate_bio, NULL, NULL, NULL);
	BIO_free(certificate_bio);
	assert(certificate != NULL);

	verify_context = X509_STORE_CTX_new();
	assert(verify_context != NULL);
	assert(X509_STORE_CTX_init(verify_context, SSL_CTX_get_cert_store(context),
			certificate, NULL) == 1);
	verify_param = X509_STORE_CTX_get0_param(verify_context);
	assert(verify_param != NULL);
	assert(X509_VERIFY_PARAM_get_depth(verify_param) == expected_depth);

	X509_STORE_CTX_free(verify_context);
	X509_free(certificate);
}

static void test_tls_client_certificate_verify_depth(void)
{
	ck_tls_server_t server;
	SSL_CTX *context;
	X509_VERIFY_PARAM *verify_param;

	assert(test_server_init_with_verify_depth(&server, 1, 0, 0) == CK_TLS_OK);
	context = (SSL_CTX *)server.native_context;
	verify_param = SSL_CTX_get0_param(context);
	assert(verify_param != NULL);
	/* -1 means unset on SSL_CTX; X509_STORE_CTX applies OpenSSL's default 100. */
	assert(X509_VERIFY_PARAM_get_depth(verify_param) == -1);
	assert_effective_client_verify_depth(context, 100);
	assert(ck_tls_server_destroy(&server) == CK_TLS_OK);

	assert(test_server_init_with_verify_depth(&server, 1, 1, 0) == CK_TLS_OK);
	context = (SSL_CTX *)server.native_context;
	verify_param = SSL_CTX_get0_param(context);
	assert(verify_param != NULL);
	assert(X509_VERIFY_PARAM_get_depth(verify_param) == 0);
	assert(ck_tls_server_destroy(&server) == CK_TLS_OK);

	assert(test_server_init_with_verify_depth(&server, 1, 1, 1) == CK_TLS_OK);
	context = (SSL_CTX *)server.native_context;
	verify_param = SSL_CTX_get0_param(context);
	assert(verify_param != NULL);
	assert(X509_VERIFY_PARAM_get_depth(verify_param) == 1);
	assert(ck_tls_server_destroy(&server) == CK_TLS_OK);

	assert(test_server_init_with_verify_depth(&server, 1, 1,
			CK_TLS_CLIENT_VERIFY_DEPTH_MAX + 1) == CK_TLS_INVALID);
	assert(server.native_context == NULL && !server.initialized);
	assert(test_server_init_with_verify_depth(&server, 1, 1, -1) ==
			CK_TLS_INVALID);
	assert(server.native_context == NULL && !server.initialized);
	assert(test_server_init_with_verify_depth(&server, 0, 1, 1) ==
			CK_TLS_INVALID);
	assert(server.native_context == NULL && !server.initialized);
	assert(test_server_init_with_verify_depth(&server, 1, 0, 1) ==
			CK_TLS_INVALID);
	assert(server.native_context == NULL && !server.initialized);
	assert(test_server_init_with_verify_depth(&server, 1, 2, 1) ==
			CK_TLS_INVALID);
	assert(server.native_context == NULL && !server.initialized);
	printf("CKARTA_TLS_CLIENT_CERT_VERIFY_DEPTH_OK\n");
}

static int test_required_client_certificate_handshake(
		const char *client_certificate_path, const char *client_private_key_path)
{
	ck_tls_server_t server;
	ck_tls_session_t tls_session;
	test_peer_t peer;
	unsigned char alpn[] = { 8, 'h', 't', 't', 'p', '/', '1', '.', '1' };
	int handshake_result;

	memset(&tls_session, 0, sizeof(tls_session));
	test_server_init_with_client_auth(&server, 1, TEST_CLIENT_CA);
	assert(ck_tls_session_init(&tls_session, &server) == CK_TLS_OK);
	test_peer_init_with_identity(&peer, TLS1_3_VERSION, TLS1_3_VERSION,
			alpn, sizeof(alpn), client_certificate_path, client_private_key_path);
	handshake_result = test_complete_handshake(&peer, &tls_session);
	if (client_certificate_path == NULL)
	{
		assert(handshake_result == -1);
	}
	else if (strcmp(client_certificate_path, TEST_CLIENT_CERTIFICATE) == 0)
	{
		X509 *peer_certificate;
		assert(handshake_result == 0);
		peer_certificate = SSL_get1_peer_certificate(
				(SSL *)tls_session.native_ssl);
		assert(peer_certificate != NULL);
		assert(SSL_get_verify_result((SSL *)tls_session.native_ssl) == X509_V_OK);
		X509_free(peer_certificate);
	}
	else
	{
		assert(handshake_result == -1);
	}

	assert(ck_tls_session_destroy(&tls_session) == CK_TLS_OK);
	assert(ck_tls_server_destroy(&server) == CK_TLS_OK);
	test_peer_destroy(&peer);
	return handshake_result;
}

static void test_server_dns_name_preflight(void)
{
	ck_tls_server_t server;
	int init_result;
	const char *diagnostic;

	init_result = test_server_init_with_dns_name(&server, TEST_CERTIFICATE,
			"localhost");
	assert(init_result == CK_TLS_OK);
	assert(ck_tls_server_destroy(&server) == CK_TLS_OK);

	init_result = test_server_init_with_dns_name(&server, TEST_CERTIFICATE,
			"wrong.example");
	diagnostic = ck_tls_server_error(&server);
	assert(init_result == CK_TLS_ERROR);
	assert(strstr(diagnostic, "tls_server_dns_name") != NULL);
	assert(strstr(diagnostic, "wrong.example") != NULL);

	init_result = test_server_init_with_dns_name(&server,
			TEST_WILDCARD_SERVER_CERTIFICATE, "one.example.com");
	assert(init_result == CK_TLS_OK);
	assert(ck_tls_server_destroy(&server) == CK_TLS_OK);

	init_result = test_server_init_with_dns_name(&server,
			TEST_WILDCARD_SERVER_CERTIFICATE, "deep.one.example.com");
	diagnostic = ck_tls_server_error(&server);
	assert(init_result == CK_TLS_ERROR);
	assert(strstr(diagnostic, "tls_server_dns_name") != NULL);

	init_result = test_server_init_with_dns_name(&server,
			TEST_PARTIAL_WILDCARD_SERVER_CERTIFICATE, "www1.example.com");
	diagnostic = ck_tls_server_error(&server);
	assert(init_result == CK_TLS_ERROR);
	assert(strstr(diagnostic, "subjectAltName dNSName") != NULL);

	init_result = test_server_init_with_dns_name(&server,
			TEST_CN_ONLY_SERVER_CERTIFICATE, "localhost");
	diagnostic = ck_tls_server_error(&server);
	assert(init_result == CK_TLS_ERROR);
	assert(strstr(diagnostic, "subjectAltName dNSName") != NULL);
	assert(strstr(diagnostic, "tls_server_dns_name") != NULL);

	init_result = test_server_init_with_dns_name(&server, TEST_CERTIFICATE,
			"*.example.com");
	diagnostic = ck_tls_server_error(&server);
	assert(init_result == CK_TLS_INVALID);
	assert(strstr(diagnostic, "ASCII DNS name") != NULL);

	printf("CKARTA_TLS_SERVER_DNS_NAME_PREFLIGHT_OK\n");
}

static void test_server_ip_address_preflight(void)
{
	ck_tls_server_t server;
	int init_result;
	const char *diagnostic;

	init_result = test_server_init_with_ip_address(&server,
			TEST_IP_SERVER_CERTIFICATE, "127.0.0.1");
	assert(init_result == CK_TLS_OK);
	assert(ck_tls_server_destroy(&server) == CK_TLS_OK);

	init_result = test_server_init_with_ip_address(&server,
			TEST_IP_SERVER_CERTIFICATE, "::1");
	assert(init_result == CK_TLS_OK);
	assert(ck_tls_server_destroy(&server) == CK_TLS_OK);

	init_result = test_server_init_with_ip_address(&server,
			TEST_IP_SERVER_CERTIFICATE, "0:0:0:0:0:0:0:1");
	assert(init_result == CK_TLS_OK);
	assert(ck_tls_server_destroy(&server) == CK_TLS_OK);

	init_result = test_server_init_with_ip_address(&server,
			TEST_IP_SERVER_CERTIFICATE, "127.0.0.2");
	diagnostic = ck_tls_server_error(&server);
	assert(init_result == CK_TLS_ERROR);
	assert(strstr(diagnostic, "subjectAltName iPAddress") != NULL);
	assert(strstr(diagnostic, "tls_server_ip_address") != NULL);

	init_result = test_server_init_with_ip_address(&server,
			TEST_IP_SERVER_CERTIFICATE, "localhost");
	diagnostic = ck_tls_server_error(&server);
	assert(init_result == CK_TLS_ERROR);
	assert(strstr(diagnostic, "valid IPv4 or IPv6 literal") != NULL);

	init_result = test_server_init_with_identity(&server,
			TEST_IP_SERVER_CERTIFICATE, "localhost", "127.0.0.1");
	assert(init_result == CK_TLS_OK);
	assert(ck_tls_server_destroy(&server) == CK_TLS_OK);

	init_result = test_server_init_with_identity(&server,
			TEST_IP_SERVER_CERTIFICATE, "localhost", "127.0.0.2");
	diagnostic = ck_tls_server_error(&server);
	assert(init_result == CK_TLS_ERROR);
	assert(strstr(diagnostic, "tls_server_ip_address") != NULL);

	init_result = test_server_init_with_identity(&server,
			TEST_IP_SERVER_CERTIFICATE, "wrong.example", "127.0.0.1");
	diagnostic = ck_tls_server_error(&server);
	assert(init_result == CK_TLS_ERROR);
	assert(strstr(diagnostic, "tls_server_dns_name") != NULL);

	init_result = test_server_init_with_ip_address(&server,
			TEST_IP_SERVER_CERTIFICATE, "fe80::1%eth0");
	diagnostic = ck_tls_server_error(&server);
	assert(init_result == CK_TLS_ERROR);
	assert(strstr(diagnostic, "valid IPv4 or IPv6 literal") != NULL);

	printf("CKARTA_TLS_SERVER_IP_ADDRESS_PREFLIGHT_OK\n");
}

static int test_server_certificate_matches_ip_id(X509 *certificate,
		const char *ip_address)
{
	X509_STORE *store = NULL;
	X509_STORE_CTX *verify_context = NULL;
	X509_VERIFY_PARAM *verify_parameters;
	int result = 0;

	/*
	 * Trust only the observed leaf for this component-level SAN check.
	 * PARTIAL_CHAIN deliberately does not establish issuer-chain trust.
	 */
	ERR_clear_error();
	store = X509_STORE_new();
	verify_context = X509_STORE_CTX_new();
	if (store == NULL || verify_context == NULL)
	{
		goto done;
	}
	if (X509_STORE_add_cert(store, certificate) != 1 ||
			X509_STORE_CTX_init(verify_context, store, certificate, NULL) != 1)
	{
		goto done;
	}
	verify_parameters = X509_STORE_CTX_get0_param(verify_context);
	if (verify_parameters == NULL ||
			X509_VERIFY_PARAM_set1_ip_asc(verify_parameters, ip_address) != 1 ||
			X509_VERIFY_PARAM_set_flags(verify_parameters,
				X509_V_FLAG_PARTIAL_CHAIN) != 1)
	{
		goto done;
	}
	result = X509_verify_cert(verify_context);

done:
	X509_STORE_CTX_free(verify_context);
	X509_STORE_free(store);
	return result;
}

static void test_tls_server_ip_id_without_sni_for_address(
		const char *ip_address)
{
	ck_tls_server_t server;
	ck_tls_session_t tls_session;
	test_peer_t peer;
	ck_tls_session_info_t session_info;
	X509 *server_certificate;

	memset(&tls_session, 0, sizeof(tls_session));
	assert(test_server_init_with_ip_address(&server,
			TEST_IP_SERVER_CERTIFICATE, ip_address) == CK_TLS_OK);
	assert(ck_tls_session_init(&tls_session, &server) == CK_TLS_OK);

	/*
	 * An IP reference identity is not sent as a DNS SNI name. Passing NULL
	 * leaves the ClientHello without the server_name extension.
	 */
	test_peer_init_with_server_name(&peer, TLS1_3_VERSION, TLS1_3_VERSION,
			NULL, 0U, NULL, NULL, NULL);
	assert(test_complete_handshake(&peer, &tls_session) == 0);
	assert(ck_tls_session_get_info(&tls_session, &session_info) == CK_TLS_OK);
	assert(session_info.server_name[0] == '\0');

	server_certificate = SSL_get1_peer_certificate(peer.ssl);
	assert(server_certificate != NULL);
	assert(test_server_certificate_matches_ip_id(server_certificate,
			ip_address) == 1);
	X509_free(server_certificate);

	assert(ck_tls_session_destroy(&tls_session) == CK_TLS_OK);
	assert(ck_tls_server_destroy(&server) == CK_TLS_OK);
	test_peer_destroy(&peer);
}

static void test_tls_server_ip_id_without_sni(void)
{
	test_tls_server_ip_id_without_sni_for_address("127.0.0.1");
	test_tls_server_ip_id_without_sni_for_address("::1");
	printf("CKARTA_TLS_SERVER_IP_ID_NO_SNI_OK\n");
}

static void test_tls_client_certificate_policy(void)
{
	ck_tls_server_t server;
	ck_tls_server_options_t options;

	memset(&server, 0, sizeof(server));
	memset(&options, 0, sizeof(options));
	options.certificate_chain_path = TEST_CERTIFICATE;
	options.private_key_path = TEST_PRIVATE_KEY;
	options.require_client_certificate = 1;
	options.bio_buffer_size = CK_TLS_DEFAULT_BIO_BUFFER_SIZE;
	assert(ck_tls_server_init_with_options(&server, &options) == CK_TLS_INVALID);

	memset(&server, 0, sizeof(server));
	options.require_client_certificate = 0;
	options.client_ca_path = TEST_CLIENT_CA;
	assert(ck_tls_server_init_with_options(&server, &options) == CK_TLS_INVALID);

	memset(&server, 0, sizeof(server));
	options.client_ca_path = NULL;
	options.client_crl_path = TEST_CLIENT_CRL;
	assert(ck_tls_server_init_with_options(&server, &options) == CK_TLS_INVALID);

	assert(test_required_client_certificate_handshake(NULL, NULL) == -1);
	assert(test_required_client_certificate_handshake(
			TEST_CLIENT_CERTIFICATE, TEST_CLIENT_PRIVATE_KEY) == 0);
	assert(test_required_client_certificate_handshake(
			TEST_UNTRUSTED_CLIENT_CERTIFICATE,
			TEST_UNTRUSTED_CLIENT_PRIVATE_KEY) == -1);
	printf("CKARTA_TLS_CLIENT_CERT_AUTH_REQUIRED_OK\n");
}

static int test_client_certificate_crl_handshake(const char *certificate_path,
		const char *private_key_path, const char *crl_path,
		long expected_verify_result)
{
	ck_tls_server_t server;
	ck_tls_server_options_t options;
	ck_tls_session_t tls_session;
	test_peer_t peer;
	unsigned char alpn[] = { 8, 'h', 't', 't', 'p', '/', '1', '.', '1' };
	int handshake_result;
	long verify_result;

	memset(&server, 0, sizeof(server));
	memset(&options, 0, sizeof(options));
	memset(&tls_session, 0, sizeof(tls_session));
	options.certificate_chain_path = TEST_CERTIFICATE;
	options.private_key_path = TEST_PRIVATE_KEY;
	options.client_ca_path = TEST_CLIENT_CRL_CA;
	options.client_crl_path = crl_path;
	options.bio_buffer_size = CK_TLS_DEFAULT_BIO_BUFFER_SIZE;
	options.require_client_certificate = 1;
	assert(ck_tls_server_init_with_options(&server, &options) == CK_TLS_OK);
	assert(ck_tls_session_init(&tls_session, &server) == CK_TLS_OK);
	test_peer_init_with_identity(&peer, TLS1_3_VERSION, TLS1_3_VERSION,
			alpn, sizeof(alpn), certificate_path, private_key_path);
	handshake_result = test_complete_handshake(&peer, &tls_session);
	verify_result = SSL_get_verify_result((SSL *)tls_session.native_ssl);
	assert(verify_result == expected_verify_result);
	if (expected_verify_result == X509_V_OK)
	{
		assert(handshake_result == 0);
	}
	else
	{
		assert(handshake_result == -1);
	}

	assert(ck_tls_session_destroy(&tls_session) == CK_TLS_OK);
	assert(ck_tls_server_destroy(&server) == CK_TLS_OK);
	test_peer_destroy(&peer);
	return handshake_result;
}

static void test_reject_client_crl_file(const char *crl_path)
{
	ck_tls_server_t server;
	ck_tls_server_options_t options;
	int result;

	memset(&server, 0, sizeof(server));
	memset(&options, 0, sizeof(options));
	options.certificate_chain_path = TEST_CERTIFICATE;
	options.private_key_path = TEST_PRIVATE_KEY;
	options.client_ca_path = TEST_CLIENT_CRL_CA;
	options.client_crl_path = crl_path;
	options.bio_buffer_size = CK_TLS_DEFAULT_BIO_BUFFER_SIZE;
	options.require_client_certificate = 1;
	result = ck_tls_server_init_with_options(&server, &options);
	assert(result == CK_TLS_ERROR);
	assert(server.initialized == 0 && server.native_context == NULL);
	assert(strstr(ck_tls_server_error(&server), "X509_LOOKUP_load_file") != NULL);
}

static void test_tls_client_certificate_crl_policy(void)
{
	ck_tls_server_t server;
	ck_tls_server_options_t options;

	assert(test_client_certificate_crl_handshake(TEST_CLIENT_CRL_VALID_CERT,
			TEST_CLIENT_CRL_VALID_KEY, TEST_CLIENT_CRL, X509_V_OK) == 0);
	assert(test_client_certificate_crl_handshake(TEST_CLIENT_CRL_REVOKED_CERT,
			TEST_CLIENT_CRL_REVOKED_KEY, TEST_CLIENT_CRL,
			X509_V_ERR_CERT_REVOKED) == -1);
	assert(test_client_certificate_crl_handshake(TEST_CLIENT_CRL_VALID_CERT,
			TEST_CLIENT_CRL_VALID_KEY, TEST_EXPIRED_CLIENT_CRL,
			X509_V_ERR_CRL_HAS_EXPIRED) == -1);
	assert(test_client_certificate_crl_handshake(TEST_CLIENT_CRL_VALID_CERT,
			TEST_CLIENT_CRL_VALID_KEY, TEST_FOREIGN_CLIENT_CRL,
			X509_V_ERR_UNABLE_TO_GET_CRL) == -1);

	test_reject_client_crl_file(TEST_INVALID_CLIENT_CRL);
	test_reject_client_crl_file(TEST_MISSING_CLIENT_CRL);

	memset(&server, 0, sizeof(server));
	memset(&options, 0, sizeof(options));
	options.certificate_chain_path = TEST_CERTIFICATE;
	options.private_key_path = TEST_PRIVATE_KEY;
	options.client_crl_path = TEST_CLIENT_CRL;
	options.bio_buffer_size = CK_TLS_DEFAULT_BIO_BUFFER_SIZE;
	assert(ck_tls_server_init_with_options(&server, &options) == CK_TLS_INVALID);
	printf("CKARTA_TLS_CLIENT_CERT_CRL_CHECK_OK\n");
}

static int test_client_certificate_chain_depth_handshake(int depth,
		long expected_verify_result)
{
	ck_tls_server_t server;
	ck_tls_server_options_t options;
	ck_tls_session_t tls_session;
	test_peer_t peer;
	unsigned char alpn[] = { 8, 'h', 't', 't', 'p', '/', '1', '.', '1' };
	int handshake_result;
	long verify_result;

	memset(&server, 0, sizeof(server));
	memset(&options, 0, sizeof(options));
	memset(&tls_session, 0, sizeof(tls_session));
	options.certificate_chain_path = TEST_CERTIFICATE;
	options.private_key_path = TEST_PRIVATE_KEY;
	options.client_ca_path = TEST_CLIENT_DEPTH_CA;
	options.bio_buffer_size = CK_TLS_DEFAULT_BIO_BUFFER_SIZE;
	options.require_client_certificate = 1;
	options.client_verify_depth = depth;
	options.client_verify_depth_configured = 1;
	assert(ck_tls_server_init_with_options(&server, &options) == CK_TLS_OK);
	assert(ck_tls_session_init(&tls_session, &server) == CK_TLS_OK);
	test_peer_init_with_identity(&peer, TLS1_3_VERSION, TLS1_3_VERSION,
			alpn, sizeof(alpn), TEST_CLIENT_DEPTH_CHAIN,
			TEST_CLIENT_DEPTH_PRIVATE_KEY);

	handshake_result = test_complete_handshake(&peer, &tls_session);
	verify_result = SSL_get_verify_result((SSL *)tls_session.native_ssl);
	assert(verify_result == expected_verify_result);
	if (expected_verify_result == X509_V_OK)
	{
		assert(handshake_result == 0);
	}
	else
	{
		assert(handshake_result == -1);
	}

	assert(ck_tls_session_destroy(&tls_session) == CK_TLS_OK);
	assert(ck_tls_server_destroy(&server) == CK_TLS_OK);
	test_peer_destroy(&peer);
	return handshake_result;
}

static void test_tls_client_certificate_chain_depth(void)
{
	assert(test_client_certificate_chain_depth_handshake(
			0, X509_V_ERR_CERT_CHAIN_TOO_LONG) == -1);
	assert(test_client_certificate_chain_depth_handshake(
			1, X509_V_OK) == 0);
	printf("CKARTA_TLS_CLIENT_CERT_CHAIN_DEPTH_OK\n");
}

static void test_tls_round_trip(int protocol_version, const char *expected_name,
		int offer_alpn)
{
	ck_tls_server_t server;
	ck_tls_session_t tls_session;
	test_peer_t peer;
	unsigned char alpn[] = { 8, 'h', 't', 't', 'p', '/', '1', '.', '1' };
	ck_tls_session_info_t info;
	const char request[] = "GET /tls HTTP/1.1\r\nHost: localhost\r\n\r\n";
	const char response[] = "HTTP/1.1 200 OK\r\nContent-Length: 2\r\n\r\nOK";
	char plaintext[128];
	size_t bytes = 0;
	ck_tls_result_t result;

	memset(&tls_session, 0, sizeof(tls_session));
	test_server_init(&server, TEST_PRIVATE_KEY);
	assert(ck_tls_session_init(&tls_session, &server) == CK_TLS_OK);
	test_peer_init(&peer, protocol_version, protocol_version,
			offer_alpn ? alpn : NULL, offer_alpn ? sizeof(alpn) : 0U);
	assert(test_complete_handshake(&peer, &tls_session) == 0);
	assert(ck_tls_session_get_info(&tls_session, &info) == CK_TLS_OK);
	assert(info.protocol_version == protocol_version);
	assert(strcmp(info.server_name, expected_name) == 0);
	if (offer_alpn)
	{
		assert(strcmp(info.alpn, "http/1.1") == 0);
	}
	else
	{
		assert(info.alpn[0] == '\0');
	}

	assert(SSL_write_ex(peer.ssl, request, sizeof(request) - 1U, &bytes) == 1);
	assert(bytes == sizeof(request) - 1U);
	(void)test_transfer_client_to_server(&peer, &tls_session);
	memset(plaintext, 0, sizeof(plaintext));
	bytes = 0;
	result = ck_tls_session_read_plaintext(&tls_session, plaintext,
			sizeof(plaintext), &bytes);
	assert(result == CK_TLS_OK);
	assert(bytes == sizeof(request) - 1U);
	assert(memcmp(plaintext, request, bytes) == 0);

	bytes = 0;
	result = ck_tls_session_write_plaintext(&tls_session, response,
			sizeof(response) - 1U, &bytes);
	assert(result == CK_TLS_OK && bytes == sizeof(response) - 1U);
	(void)test_transfer_server_to_client(&tls_session, &peer);
	memset(plaintext, 0, sizeof(plaintext));
	bytes = 0;
	assert(SSL_read_ex(peer.ssl, plaintext, sizeof(plaintext), &bytes) == 1);
	assert(bytes == sizeof(response) - 1U);
	assert(memcmp(plaintext, response, bytes) == 0);

	/* An authenticated close_notify must be distinguishable from TCP EOF. */
	assert(SSL_shutdown(peer.ssl) == 0);
	(void)test_transfer_client_to_server(&peer, &tls_session);
	bytes = 0;
	result = ck_tls_session_read_plaintext(&tls_session, plaintext,
			sizeof(plaintext), &bytes);
	assert(result == CK_TLS_PEER_CLOSED);
	result = ck_tls_session_shutdown(&tls_session);
	assert(result == CK_TLS_COMPLETE);
	(void)test_transfer_server_to_client(&tls_session, &peer);
	bytes = 0;
	assert(SSL_read_ex(peer.ssl, plaintext, sizeof(plaintext), &bytes) == 0);
	assert(SSL_get_error(peer.ssl, 0) == SSL_ERROR_ZERO_RETURN);
	assert(SSL_shutdown(peer.ssl) == 1);

	assert(ck_tls_server_destroy(&server) == CK_TLS_BUSY);
	{
		ck_tls_session_t rejected_session;
		memset(&rejected_session, 0, sizeof(rejected_session));
		assert(ck_tls_session_init(&rejected_session, &server) == CK_TLS_BUSY);
	}
	assert(ck_tls_session_destroy(&tls_session) == CK_TLS_OK);
	assert(ck_tls_server_destroy(&server) == CK_TLS_OK);
	test_peer_destroy(&peer);
	printf("CKARTA_TLS_ROUND_TRIP_OK protocol=0x%x alpn=%d\n",
			(unsigned int)protocol_version, offer_alpn);
}

static size_t test_read_available_peer_plaintext(test_peer_t *peer,
		unsigned char *destination, size_t capacity)
{
	size_t total = 0;
	for (;;)
	{
		size_t received = 0;
		int result;
		int ssl_error;
		ERR_clear_error();
		result = SSL_read_ex(peer->ssl, destination + total,
				capacity - total, &received);
		if (result == 1)
		{
			total += received;
			if (total == capacity)
			{
				return total;
			}
			continue;
		}
		ssl_error = SSL_get_error(peer->ssl, result);
		assert(ssl_error == SSL_ERROR_WANT_READ);
		return total;
	}
}

static void test_large_write_backpressure(void)
{
	ck_tls_server_t server;
	ck_tls_session_t tls_session;
	test_peer_t peer;
	unsigned char alpn[] = { 8, 'h', 't', 't', 'p', '/', '1', '.', '1' };
	unsigned char *payload;
	unsigned char *received;
	size_t total_received = 0;
	size_t length = 256U * 1024U;
	unsigned int attempt;
	int blocked = 0;
	int write_complete = 0;

	memset(&tls_session, 0, sizeof(tls_session));
	test_server_init(&server, TEST_PRIVATE_KEY);
	assert(ck_tls_session_init(&tls_session, &server) == CK_TLS_OK);
	test_peer_init(&peer, TLS1_3_VERSION, TLS1_3_VERSION,
			alpn, sizeof(alpn));
	assert(test_complete_handshake(&peer, &tls_session) == 0);
	payload = (unsigned char *)malloc(length);
	received = (unsigned char *)malloc(length);
	assert(payload != NULL && received != NULL);
	for (attempt = 0; attempt < length; attempt++)
	{
		payload[attempt] = (unsigned char)((attempt * 37U + 11U) & 0xffU);
	}

	for (attempt = 0; attempt < 1000U && !write_complete; attempt++)
	{
		size_t written = 0;
		ck_tls_result_t result = ck_tls_session_write_plaintext(&tls_session,
				payload, length, &written);
		if (result == CK_TLS_OK)
		{
			assert(written == length);
			write_complete = 1;
			break;
		}
		assert(result == CK_TLS_WANT_WRITE || result == CK_TLS_WANT_READ);
		blocked = 1;
		assert(written == 0);
		assert(ck_tls_session_shutdown(&tls_session) == CK_TLS_BUSY);
		assert(ck_tls_session_write_plaintext(&tls_session, payload + 1,
				length - 1U, &written) == CK_TLS_BUSY);
		(void)test_transfer_server_to_client(&tls_session, &peer);
		total_received += test_read_available_peer_plaintext(&peer,
				received + total_received, length - total_received);
	}
	assert(blocked);
	assert(write_complete);
	while (total_received < length)
	{
		(void)test_transfer_server_to_client(&tls_session, &peer);
		total_received += test_read_available_peer_plaintext(&peer,
				received + total_received, length - total_received);
		assert(total_received <= length);
	}
	assert(memcmp(payload, received, length) == 0);
	free(received);
	free(payload);
	assert(ck_tls_session_destroy(&tls_session) == CK_TLS_OK);
	assert(ck_tls_server_destroy(&server) == CK_TLS_OK);
	test_peer_destroy(&peer);
	printf("CKARTA_TLS_BOUNDED_WRITE_BACKPRESSURE_OK\n");
}

static void test_unsupported_alpn_rejected(void)
{
	ck_tls_server_t server;
	ck_tls_session_t tls_session;
	test_peer_t peer;
	unsigned char alpn[] = { 2, 'h', '2' };
	memset(&tls_session, 0, sizeof(tls_session));
	test_server_init(&server, TEST_PRIVATE_KEY);
	assert(ck_tls_session_init(&tls_session, &server) == CK_TLS_OK);
	test_peer_init(&peer, TLS1_3_VERSION, TLS1_3_VERSION,
			alpn, sizeof(alpn));
	assert(test_complete_handshake(&peer, &tls_session) == -1);
	assert(strstr(ck_tls_session_error(&tls_session),
			"SSL_do_handshake") != NULL);
	assert(ck_tls_session_destroy(&tls_session) == CK_TLS_OK);
	assert(ck_tls_server_destroy(&server) == CK_TLS_OK);
	test_peer_destroy(&peer);
	printf("CKARTA_TLS_UNSUPPORTED_ALPN_REJECTED_OK\n");
}

static void test_malformed_and_truncated_input(void)
{
	ck_tls_server_t server;
	ck_tls_session_t tls_session;
	unsigned char invalid_record[] = { 'N', 'O', 'P', 'E', 0 };
	unsigned char client_hello_prefix[5];
	test_peer_t peer;
	size_t accepted = 0;

	memset(&tls_session, 0, sizeof(tls_session));
	test_server_init(&server, TEST_PRIVATE_KEY);
	assert(ck_tls_session_init(&tls_session, &server) == CK_TLS_OK);
	assert(ck_tls_session_feed_ciphertext(&tls_session, invalid_record,
			sizeof(invalid_record), &accepted) == CK_TLS_OK);
	assert(accepted == sizeof(invalid_record));
	assert(ck_tls_session_handshake(&tls_session) == CK_TLS_ERROR);
	assert(ck_tls_session_destroy(&tls_session) == CK_TLS_OK);
	assert(ck_tls_server_destroy(&server) == CK_TLS_OK);

	memset(&tls_session, 0, sizeof(tls_session));
	test_server_init(&server, TEST_PRIVATE_KEY);
	assert(ck_tls_session_init(&tls_session, &server) == CK_TLS_OK);
	test_peer_init(&peer, TLS1_3_VERSION, TLS1_3_VERSION, NULL, 0);
	assert(test_peer_handshake_step(&peer) == 0);
	assert(BIO_read(peer.write_bio, client_hello_prefix,
			(int)sizeof(client_hello_prefix)) == (int)sizeof(client_hello_prefix));
	assert(ck_tls_session_feed_ciphertext(&tls_session, client_hello_prefix,
			sizeof(client_hello_prefix), &accepted) == CK_TLS_OK);
	assert(accepted == sizeof(client_hello_prefix));
	assert(ck_tls_session_notify_transport_eof(&tls_session) == CK_TLS_OK);
	assert(ck_tls_session_handshake(&tls_session) == CK_TLS_ERROR);
	assert(ck_tls_session_destroy(&tls_session) == CK_TLS_OK);
	assert(ck_tls_server_destroy(&server) == CK_TLS_OK);
	test_peer_destroy(&peer);
	printf("CKARTA_TLS_MALFORMED_AND_TRUNCATED_INPUT_REJECTED_OK\n");
}

static void test_minimum_protocol_version(void)
{
	ck_tls_server_t server;
	ck_tls_session_t tls_session;
	test_peer_t peer;

	memset(&tls_session, 0, sizeof(tls_session));
	test_server_init(&server, TEST_PRIVATE_KEY);
	assert(ck_tls_session_init(&tls_session, &server) == CK_TLS_OK);
	test_peer_init(&peer, TLS1_VERSION, TLS1_VERSION, NULL, 0);
	assert(test_complete_handshake(&peer, &tls_session) == -1);
	assert(strstr(ck_tls_session_error(&tls_session),
			"SSL_do_handshake") != NULL);
	assert(ck_tls_session_destroy(&tls_session) == CK_TLS_OK);
	assert(ck_tls_server_destroy(&server) == CK_TLS_OK);
	test_peer_destroy(&peer);
	printf("CKARTA_TLS_MINIMUM_PROTOCOL_VERSION_OK\n");
}

static void test_local_shutdown(void)
{
	ck_tls_server_t server;
	ck_tls_session_t tls_session;
	test_peer_t peer;
	char plaintext[16];
	size_t bytes = 0;
	int read_result;

	memset(&tls_session, 0, sizeof(tls_session));
	test_server_init(&server, TEST_PRIVATE_KEY);
	assert(ck_tls_session_init(&tls_session, &server) == CK_TLS_OK);
	test_peer_init(&peer, TLS1_3_VERSION, TLS1_3_VERSION, NULL, 0);
	assert(test_complete_handshake(&peer, &tls_session) == 0);
	assert(ck_tls_session_shutdown(&tls_session) == CK_TLS_WANT_READ);
	(void)test_transfer_server_to_client(&tls_session, &peer);
	read_result = SSL_read_ex(peer.ssl, plaintext, sizeof(plaintext), &bytes);
	assert(read_result == 0);
	assert(SSL_get_error(peer.ssl, read_result) == SSL_ERROR_ZERO_RETURN);
	assert(SSL_shutdown(peer.ssl) == 1);
	(void)test_transfer_client_to_server(&peer, &tls_session);
	assert(ck_tls_session_shutdown(&tls_session) == CK_TLS_COMPLETE);
	assert(ck_tls_session_destroy(&tls_session) == CK_TLS_OK);
	assert(ck_tls_server_destroy(&server) == CK_TLS_OK);
	test_peer_destroy(&peer);
	printf("CKARTA_TLS_LOCAL_CLOSE_NOTIFY_EXCHANGE_OK\n");
}

static void test_unexpected_transport_eof_rejected(void)
{
	ck_tls_server_t server;
	ck_tls_session_t tls_session;
	test_peer_t peer;
	unsigned char alpn[] = { 8, 'h', 't', 't', 'p', '/', '1', '.', '1' };
	char plaintext[16];
	size_t bytes = 0;
	ck_tls_result_t result;

	memset(&tls_session, 0, sizeof(tls_session));
	test_server_init(&server, TEST_PRIVATE_KEY);
	assert(ck_tls_session_init(&tls_session, &server) == CK_TLS_OK);
	test_peer_init(&peer, TLS1_3_VERSION, TLS1_3_VERSION,
			alpn, sizeof(alpn));
	assert(test_complete_handshake(&peer, &tls_session) == 0);
	assert(ck_tls_session_notify_transport_eof(&tls_session) == CK_TLS_OK);
	result = ck_tls_session_read_plaintext(&tls_session, plaintext,
				sizeof(plaintext), &bytes);
	assert(result == CK_TLS_ERROR);
	assert(strstr(ck_tls_session_error(&tls_session), "SSL_read_ex") != NULL);
	assert(ck_tls_session_destroy(&tls_session) == CK_TLS_OK);
	assert(ck_tls_server_destroy(&server) == CK_TLS_OK);
	test_peer_destroy(&peer);
	printf("CKARTA_TLS_UNEXPECTED_TRANSPORT_EOF_REJECTED_OK\n");
}


static void test_tls_sni_context_selection(void)
{
	ck_config_t config;
	ck_tls_context_set_t set;
	ck_tls_session_t session;
	test_peer_t peer;
	unsigned char alpn[] = { 8, 'h', 't', 't', 'p', '/', '1', '.', '1' };
	char error[256];
	X509 *peer_certificate;
	SSL *server_ssl;
	SSL_CTX *selected_context;

	memset(&set, 0, sizeof(set));
	memset(&session, 0, sizeof(session));
	assert(ck_config_init(&config) == 0);
	assert(ck_config_add_listener(&config, "public4", "127.0.0.1",
			"8443", "128", "4096", error, sizeof(error)) == 0);
	assert(ck_config_add_virtual_host(&config, "public4", "default4",
			"default", error, sizeof(error)) == 0);
	assert(ck_config_set_virtual_host_tls_certificate_chain(&config,
			"default4", TEST_IP_SERVER_CERTIFICATE,
			error, sizeof(error)) == 0);
	assert(ck_config_set_virtual_host_tls_private_key(&config, "default4",
			TEST_PRIVATE_KEY, error, sizeof(error)) == 0);
	assert(ck_config_add_virtual_host(&config, "public4", "app4",
			"named", error, sizeof(error)) == 0);
	assert(ck_config_add_virtual_host_server_name(&config, "app4",
			"www.example.com", error, sizeof(error)) == 0);
	assert(ck_config_add_virtual_host_server_name(&config, "app4",
			"api.example.com", error, sizeof(error)) == 0);
	assert(ck_config_set_virtual_host_tls_certificate_chain(&config,
			"app4", TEST_WILDCARD_SERVER_CERTIFICATE,
			error, sizeof(error)) == 0);
	assert(ck_config_set_virtual_host_tls_private_key(&config, "app4",
			TEST_PRIVATE_KEY, error, sizeof(error)) == 0);
	assert(ck_config_set_virtual_host_tls_client_auth(&config, "app4",
			"required", error, sizeof(error)) == 0);
	assert(ck_config_set_virtual_host_tls_client_ca(&config, "app4",
			TEST_CLIENT_CRL_CA, error, sizeof(error)) == 0);
	assert(ck_config_set_virtual_host_tls_client_crl(&config, "app4",
			TEST_CLIENT_CRL, error, sizeof(error)) == 0);
	assert(ck_config_set_virtual_host_tls_client_verify_depth(&config, "app4",
			"1", error, sizeof(error)) == 0);

	assert(ck_config_add_listener(&config, "public6", "::1",
			"9443", "64", "2048", error, sizeof(error)) == 0);
	assert(ck_config_add_virtual_host(&config, "public6", "default6",
			"default", error, sizeof(error)) == 0);
	assert(ck_config_set_virtual_host_tls_certificate_chain(&config,
			"default6", TEST_IP_SERVER_CERTIFICATE,
			error, sizeof(error)) == 0);
	assert(ck_config_set_virtual_host_tls_private_key(&config, "default6",
			TEST_PRIVATE_KEY, error, sizeof(error)) == 0);
	assert(ck_config_validate(&config, error, sizeof(error)) == 0);
	assert(ck_tls_context_set_init(&set, &config, 0) == CK_TLS_OK);
	assert(set.server_count == 3U);
	assert(set.listener_count == 2U);
	ck_config_destroy(&config);

	/* SNI absent means the explicit listener default, not an arbitrary host. */
	assert(ck_tls_session_init_for_listener(&set, 0, &session) == CK_TLS_OK);
	test_peer_init_with_server_name(&peer, TLS1_2_VERSION, TLS1_2_VERSION,
			alpn, sizeof(alpn), NULL, NULL, NULL);
	assert(test_complete_handshake(&peer, &session) == 0);
	assert(session.selected_virtual_host_index == 0U);
	assert(session.server == &set.servers[0]);
	peer_certificate = SSL_get1_peer_certificate(peer.ssl);
	assert(peer_certificate != NULL);
	assert(X509_cmp(peer_certificate,
			SSL_CTX_get0_certificate((SSL_CTX *)set.servers[0].native_context)) == 0);
	X509_free(peer_certificate);
	assert(ck_tls_session_destroy(&session) == CK_TLS_OK);
	test_peer_destroy(&peer);

	/* Case-insensitive exact lookup selects app4 and its mandatory mTLS policy. */
	memset(&session, 0, sizeof(session));
	assert(ck_tls_session_init_for_listener(&set, 0, &session) == CK_TLS_OK);
	test_peer_init_with_server_name(&peer, TLS1_2_VERSION, TLS1_2_VERSION,
			alpn, sizeof(alpn), "WWW.EXAMPLE.COM", NULL, NULL);
	assert(test_complete_handshake(&peer, &session) == -1);
	assert(session.selected_virtual_host_index == 1U);
	assert(session.server == &set.servers[1]);
	server_ssl = (SSL *)session.native_ssl;
	assert((SSL_get_verify_mode(server_ssl) &
			SSL_VERIFY_FAIL_IF_NO_PEER_CERT) != 0);
	assert(SSL_get_verify_depth(server_ssl) == 1);
	assert(SSL_get_verify_callback(server_ssl) != NULL);
	assert(SSL_get_client_CA_list(server_ssl) != NULL);
	selected_context = SSL_get_SSL_CTX(server_ssl);
	assert(selected_context == (SSL_CTX *)set.servers[1].native_context);
	assert(SSL_CTX_get_session_cache_mode(selected_context) ==
			SSL_SESS_CACHE_OFF);
	assert(SSL_CTX_get_num_tickets(selected_context) == 0U);
	assert(ck_tls_session_destroy(&session) == CK_TLS_OK);
	test_peer_destroy(&peer);

	/* TLS 1.2 mTLS uses the selected host's trust and CRL stores. */
	memset(&session, 0, sizeof(session));
	assert(ck_tls_session_init_for_listener(&set, 0, &session) == CK_TLS_OK);
	test_peer_init_with_server_name(&peer, TLS1_2_VERSION, TLS1_2_VERSION,
			alpn, sizeof(alpn), "www.example.com",
			TEST_CLIENT_CRL_VALID_CERT, TEST_CLIENT_CRL_VALID_KEY);
	assert(test_complete_handshake(&peer, &session) == 0);
	assert(session.selected_virtual_host_index == 1U);
	assert(SSL_get_verify_result((SSL *)session.native_ssl) == X509_V_OK);
	assert(ck_tls_session_destroy(&session) == CK_TLS_OK);
	test_peer_destroy(&peer);

	/* TLS 1.3 and one-byte ciphertext delivery exercise WANT_READ resumption. */
	memset(&session, 0, sizeof(session));
	assert(ck_tls_session_init_for_listener(&set, 0, &session) == CK_TLS_OK);
	test_peer_init_with_server_name(&peer, TLS1_3_VERSION, TLS1_3_VERSION,
			alpn, sizeof(alpn), "api.example.com",
			TEST_CLIENT_CRL_VALID_CERT, TEST_CLIENT_CRL_VALID_KEY);
	assert(test_complete_handshake_fragmented(&peer, &session, 1U) == 0);
	assert(session.selected_virtual_host_index == 1U);
	assert(SSL_get_verify_result((SSL *)session.native_ssl) == X509_V_OK);
	assert(ck_tls_session_destroy(&session) == CK_TLS_OK);
	test_peer_destroy(&peer);

	/* A revoked client certificate is rejected using app4's CRL. */
	memset(&session, 0, sizeof(session));
	assert(ck_tls_session_init_for_listener(&set, 0, &session) == CK_TLS_OK);
	test_peer_init_with_server_name(&peer, TLS1_3_VERSION, TLS1_3_VERSION,
			alpn, sizeof(alpn), "www.example.com",
			TEST_CLIENT_CRL_REVOKED_CERT, TEST_CLIENT_CRL_REVOKED_KEY);
	assert(test_complete_handshake(&peer, &session) == -1);
	assert(session.selected_virtual_host_index == 1U);
	assert(SSL_get_verify_result((SSL *)session.native_ssl) ==
			X509_V_ERR_CERT_REVOKED);
	assert(ck_tls_session_destroy(&session) == CK_TLS_OK);
	test_peer_destroy(&peer);

	/* Unknown SNI is fatal and cannot fall back to the listener default. */
	memset(&session, 0, sizeof(session));
	assert(ck_tls_session_init_for_listener(&set, 0, &session) == CK_TLS_OK);
	test_peer_init_with_server_name(&peer, TLS1_3_VERSION, TLS1_3_VERSION,
			alpn, sizeof(alpn), "unknown.example.net", NULL, NULL);
	assert(test_complete_handshake(&peer, &session) == -1);
	assert(session.selected_virtual_host_index == 0U);
	assert(session.server == &set.servers[0]);
	assert(SSL_get_SSL_CTX((SSL *)session.native_ssl) ==
			(SSL_CTX *)set.servers[0].native_context);
	assert(ck_tls_session_destroy(&session) == CK_TLS_OK);
	test_peer_destroy(&peer);

	/* Names known to another listener are not known on public6. */
	memset(&session, 0, sizeof(session));
	assert(ck_tls_session_init_for_listener(&set, 1, &session) == CK_TLS_OK);
	test_peer_init_with_server_name(&peer, TLS1_3_VERSION, TLS1_3_VERSION,
			alpn, sizeof(alpn), "www.example.com", NULL, NULL);
	assert(test_complete_handshake(&peer, &session) == -1);
	assert(session.selected_virtual_host_index == 2U);
	assert(session.server == &set.servers[2]);
	assert(SSL_get_SSL_CTX((SSL *)session.native_ssl) ==
			(SSL_CTX *)set.servers[2].native_context);
	assert(ck_tls_session_destroy(&session) == CK_TLS_OK);
	test_peer_destroy(&peer);

	/* The context set remains pinned until the last admitted session retires. */
	memset(&session, 0, sizeof(session));
	assert(ck_tls_session_init_for_listener(&set, 0, &session) == CK_TLS_OK);
	assert(ck_tls_context_set_destroy(&set) == CK_TLS_BUSY);
	assert(ck_tls_session_destroy(&session) == CK_TLS_OK);
	assert(ck_tls_context_set_destroy(&set) == CK_TLS_OK);
	printf("CKARTA_TLS_SNI_SELECTION_POLICY_OK\n");
}


int main(void)
{
	test_reject_client_only_certificate_as_server();
	test_context_and_certificate_validation();
	test_server_dns_name_preflight();
	test_server_ip_address_preflight();
	test_tls_server_ip_id_without_sni();
	test_tls_client_certificate_policy();
	test_tls_client_certificate_verify_depth();
	test_tls_client_certificate_chain_depth();
	test_tls_client_certificate_crl_policy();
	test_tls_early_data_policy_disabled();
	test_tls_sni_context_selection();
	test_tls_round_trip(TLS1_2_VERSION, "localhost", 1);
	test_tls_round_trip(TLS1_3_VERSION, "localhost", 0);
	test_minimum_protocol_version();
	test_large_write_backpressure();
	test_unsupported_alpn_rejected();
	test_malformed_and_truncated_input();
	test_local_shutdown();
	test_unexpected_transport_eof_rejected();
	printf("CKARTA_TLS_ENGINE_TEST_OK\n");
	return 0;
}
