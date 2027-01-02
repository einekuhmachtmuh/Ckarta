#include "ck_tls_engine.h"

#include <openssl/err.h>
#include <openssl/ssl.h>
#include <openssl/x509_vfy.h>
#include <openssl/x509v3.h>
#include <openssl/x509.h>
#include <stdio.h>
#include <string.h>

#define CK_TLS_HTTP11_ALPN "http/1.1"
#define CK_TLS_HTTP11_ALPN_SIZE (sizeof(CK_TLS_HTTP11_ALPN) - 1U)

static int ck_tls_verify_client_certificate(int preverify_ok,
		X509_STORE_CTX *store_context)
{
	(void)store_context;
	return preverify_ok;
}

static int ck_tls_reject_private_key_password(char *buffer, int size,
		int writing, void *data)
{
	(void)writing;
	(void)data;
	if (buffer != NULL && size > 0)
	{
		buffer[0] = '\0';
	}
	return 0;
}

static int ck_tls_select_alpn(SSL *ssl, const unsigned char **selected,
		unsigned char *selected_size, const unsigned char *offered,
		unsigned int offered_size, void *data)
{
	unsigned int offset = 0;
	(void)ssl;
	(void)data;

	while (offset < offered_size)
	{
		unsigned int protocol_size = offered[offset++];
		if (protocol_size == 0 || protocol_size > offered_size - offset)
		{
			return SSL_TLSEXT_ERR_ALERT_FATAL;
		}
		if (protocol_size == CK_TLS_HTTP11_ALPN_SIZE &&
				memcmp(offered + offset, CK_TLS_HTTP11_ALPN,
					CK_TLS_HTTP11_ALPN_SIZE) == 0)
		{
			*selected = offered + offset;
			*selected_size = (unsigned char)protocol_size;
			return SSL_TLSEXT_ERR_OK;
		}
		offset += protocol_size;
	}

	return SSL_TLSEXT_ERR_ALERT_FATAL;
}

static unsigned long ck_tls_format_openssl_error(char *buffer,
		size_t buffer_size, const char *operation, int ssl_error)
{
	unsigned long error_code;
	char detail[160];

	error_code = ERR_get_error();
	if (error_code != 0)
	{
		ERR_error_string_n(error_code, detail, sizeof(detail));
		(void)snprintf(buffer, buffer_size, "%s failed (SSL error %d): %s",
				operation, ssl_error, detail);
	}
	else
	{
		(void)snprintf(buffer, buffer_size,
				"%s failed (SSL error %d; no OpenSSL error detail)",
				operation, ssl_error);
	}

	while (ERR_get_error() != 0)
	{
		/* Drain the thread-local queue so a later SSL_get_error is unambiguous. */
	}
	return error_code;
}

static ck_tls_result_t ck_tls_map_ssl_failure(ck_tls_session_t *session,
		int result, const char *operation)
{
	SSL *ssl = (SSL *)session->native_ssl;
	int ssl_error;

	/* SSL_get_error must immediately follow the failed SSL I/O on this thread. */
	ssl_error = SSL_get_error(ssl, result);
	session->openssl_error_kind = ssl_error;

	if (ssl_error == SSL_ERROR_WANT_READ)
	{
		return CK_TLS_WANT_READ;
	}
	if (ssl_error == SSL_ERROR_WANT_WRITE)
	{
		return CK_TLS_WANT_WRITE;
	}
	if (ssl_error == SSL_ERROR_ZERO_RETURN)
	{
		session->peer_closed = 1;
		return CK_TLS_PEER_CLOSED;
	}

	session->failed = 1;
	session->openssl_error_code = ck_tls_format_openssl_error(
			session->error, sizeof(session->error), operation, ssl_error);
	return CK_TLS_ERROR;
}

static void ck_tls_format_context_error(ck_tls_server_t *server,
		const char *operation)
{
	unsigned long error_code = ERR_get_error();
	char detail[160];

	if (error_code != 0)
	{
		ERR_error_string_n(error_code, detail, sizeof(detail));
		(void)snprintf(server->error, sizeof(server->error),
				"%s failed: %s", operation, detail);
	}
	else
	{
		(void)snprintf(server->error, sizeof(server->error),
				"%s failed without OpenSSL error detail", operation);
	}
	while (ERR_get_error() != 0)
	{
	}
}

static int ck_tls_validate_server_certificate_time(ck_tls_server_t *server,
		SSL_CTX *context)
{
	X509 *certificate = SSL_CTX_get0_certificate(context);
	int verify_error = X509_V_OK;
	const char *detail;

	if (certificate == NULL)
	{
		(void)snprintf(server->error, sizeof(server->error),
				"SSL_CTX_get0_certificate returned no leaf certificate");
		return 0;
	}
	if (X509_check_certificate_times(NULL, certificate, &verify_error) != 1)
	{
		detail = X509_verify_cert_error_string(verify_error);
		(void)snprintf(server->error, sizeof(server->error),
				"X509_check_certificate_times failed: %s (verification error %d)",
				detail, verify_error);
		return 0;
	}
	return 1;
}

static int ck_tls_validate_server_certificate_purpose(
		ck_tls_server_t *server, SSL_CTX *context)
{
	X509 *certificate = SSL_CTX_get0_certificate(context);
	int purpose_result;

	if (certificate == NULL)
	{
		(void)snprintf(server->error, sizeof(server->error),
				"SSL_CTX_get0_certificate returned no leaf certificate");
		return 0;
	}

	ERR_clear_error();
	purpose_result = X509_check_purpose(certificate,
			X509_PURPOSE_SSL_SERVER, 0);
	if (purpose_result == 1)
	{
		return 1;
	}
	if (purpose_result < 0)
	{
		ck_tls_format_context_error(server,
				"X509_check_purpose(X509_PURPOSE_SSL_SERVER)");
	}
	else
	{
		(void)snprintf(server->error, sizeof(server->error),
				"server certificate is not suitable for TLS server authentication "
				"(X509_PURPOSE_SSL_SERVER)");
	}
	return 0;
}

static int ck_tls_validate_server_certificate_identity(ck_tls_server_t *server,
		SSL_CTX *context, const char *server_dns_name,
		const char *server_ip_address)
{
	X509 *certificate;
	X509_STORE *store = NULL;
	X509_STORE_CTX *verify_context = NULL;
	X509_VERIFY_PARAM *verify_parameters;
	int verify_result;
	int verify_error;

	if (server_dns_name == NULL && server_ip_address == NULL)
	{
		return 1;
	}
	certificate = SSL_CTX_get0_certificate(context);
	if (certificate == NULL)
	{
		(void)snprintf(server->error, sizeof(server->error),
				"SSL_CTX_get0_certificate returned no leaf certificate");
		return 0;
	}

	/*
	 * OpenSSL 4.1 deprecates X509_check_host(). Use the supported verification
	 * parameter API. The temporary store trusts only this leaf and PARTIAL_CHAIN
	 * makes it the verification endpoint; configured DNS-ID/IP-ID checks therefore
	 * apply only to this leaf and do not assert trust in its issuer chain. No setting
	 * is applied to the server SSL_CTX or its eventual peer-verification policy.
	 */
	ERR_clear_error();
	store = X509_STORE_new();
	verify_context = X509_STORE_CTX_new();
	if (store == NULL || verify_context == NULL)
	{
		ck_tls_format_context_error(server, "X509_STORE_CTX allocation");
		goto failed;
	}
	if (X509_STORE_add_cert(store, certificate) != 1)
	{
		ck_tls_format_context_error(server, "X509_STORE_add_cert");
		goto failed;
	}
	if (X509_STORE_CTX_init(verify_context, store, certificate, NULL) != 1)
	{
		ck_tls_format_context_error(server, "X509_STORE_CTX_init");
		goto failed;
	}
	verify_parameters = X509_STORE_CTX_get0_param(verify_context);
	if (verify_parameters == NULL)
	{
		(void)snprintf(server->error, sizeof(server->error),
				"X509_STORE_CTX_get0_param returned no verification parameters");
		goto failed;
	}
	if (server_dns_name != NULL)
	{
		X509_VERIFY_PARAM_set_hostflags(verify_parameters,
				X509_CHECK_FLAG_NEVER_CHECK_SUBJECT |
				X509_CHECK_FLAG_NO_PARTIAL_WILDCARDS);
		if (X509_VERIFY_PARAM_set1_host(verify_parameters,
				server_dns_name, 0) != 1)
		{
			ck_tls_format_context_error(server,
					"X509_VERIFY_PARAM_set1_host");
			goto failed;
		}
	}
	if (server_ip_address != NULL &&
			X509_VERIFY_PARAM_set1_ip_asc(verify_parameters,
				server_ip_address) != 1)
	{
		(void)snprintf(server->error, sizeof(server->error),
				"tls_server_ip_address must be a valid IPv4 or IPv6 literal");
		goto failed;
	}
	if (X509_VERIFY_PARAM_set_flags(verify_parameters,
			X509_V_FLAG_PARTIAL_CHAIN) != 1)
	{
		ck_tls_format_context_error(server, "X509_VERIFY_PARAM_set_flags");
		goto failed;
	}

	verify_result = X509_verify_cert(verify_context);
	if (verify_result == 1)
	{
		X509_STORE_CTX_free(verify_context);
		X509_STORE_free(store);
		return 1;
	}
	verify_error = X509_STORE_CTX_get_error(verify_context);
	if (verify_error == X509_V_ERR_HOSTNAME_MISMATCH)
	{
		(void)snprintf(server->error, sizeof(server->error),
				"server certificate has no matching subjectAltName dNSName "
				"for tls_server_dns_name '%s'", server_dns_name);
	}
	else if (verify_error == X509_V_ERR_IP_ADDRESS_MISMATCH)
	{
		(void)snprintf(server->error, sizeof(server->error),
				"server certificate has no matching subjectAltName iPAddress "
				"for tls_server_ip_address '%s'", server_ip_address);
	}
	else if (verify_result < 0)
	{
		ck_tls_format_context_error(server, "X509_verify_cert");
	}
	else
	{
		(void)snprintf(server->error, sizeof(server->error),
				"X509_verify_cert failed during server certificate identity "
				"preflight (verification error %d: %s)",
				verify_error, X509_verify_cert_error_string(verify_error));
	}
failed:
	X509_STORE_CTX_free(verify_context);
	X509_STORE_free(store);
	return 0;
}

static int ck_tls_validate_server_certificate_identities(
		ck_tls_server_t *server, SSL_CTX *context,
		const char *server_dns_name,
		const char *const *server_dns_names,
		size_t server_dns_name_count, const char *server_ip_address)
{
	size_t index;

	if (server_dns_name != NULL && server_dns_name_count != 0)
	{
		(void)snprintf(server->error, sizeof(server->error),
				"configure either one server_dns_name or a server_dns_names list, not both");
		return 0;
	}
	if (server_dns_name_count > CK_TLS_MAX_SERVER_DNS_NAMES ||
			(server_dns_name_count != 0 && server_dns_names == NULL) ||
			(server_dns_name_count == 0 && server_dns_names != NULL))
	{
		(void)snprintf(server->error, sizeof(server->error),
				"server_dns_names has an invalid pointer/count combination or exceeds its limit");
		return 0;
	}
	if (server_dns_name_count == 0)
	{
		return ck_tls_validate_server_certificate_identity(server, context,
				server_dns_name, server_ip_address);
	}
	for (index = 0; index < server_dns_name_count; index++)
	{
		if (!ck_tls_server_dns_name_is_valid(server_dns_names[index]))
		{
			(void)snprintf(server->error, sizeof(server->error),
					"server_dns_names contains an invalid ASCII DNS name");
			return 0;
		}
		if (!ck_tls_validate_server_certificate_identity(server, context,
				server_dns_names[index], server_ip_address))
		{
			return 0;
		}
	}
	return 1;
}

static int ck_tls_load_client_crl(ck_tls_server_t *server, SSL_CTX *context,
		const char *client_crl_path)
{
	X509_STORE *store;
	X509_LOOKUP *lookup;
	int loaded_count;

	store = SSL_CTX_get_cert_store(context);
	if (store == NULL)
	{
		(void)snprintf(server->error, sizeof(server->error),
				"SSL_CTX_get_cert_store returned no verification store");
		return 0;
	}
	lookup = X509_STORE_add_lookup(store, X509_LOOKUP_file());
	if (lookup == NULL)
	{
		ck_tls_format_context_error(server, "X509_STORE_add_lookup");
		return 0;
	}
	loaded_count = X509_LOOKUP_load_file(lookup, client_crl_path,
			X509_FILETYPE_PEM);
	if (loaded_count <= 0)
	{
		ck_tls_format_context_error(server, "X509_LOOKUP_load_file");
		return 0;
	}
	if (X509_STORE_set_flags(store,
			X509_V_FLAG_CRL_CHECK | X509_V_FLAG_CRL_CHECK_ALL) != 1)
	{
		ck_tls_format_context_error(server, "X509_STORE_set_flags(CRL_CHECK)");
		return 0;
	}
	return 1;
}

static void ck_tls_release_session_reservation(ck_tls_server_t *server)
{
	EnterCriticalSection(&server->lock);
	if (server->active_sessions > 0)
	{
		server->active_sessions--;
	}
	LeaveCriticalSection(&server->lock);
}

int ck_tls_server_init_with_options(ck_tls_server_t *server,
		const ck_tls_server_options_t *options)
{
	SSL_CTX *context;
	STACK_OF(X509_NAME) *client_ca_names = NULL;
	const char *certificate_chain_path;
	const char *private_key_path;
	const char *client_ca_path;
	const char *client_crl_path;
	const char *server_dns_name;
	const char *const *server_dns_names;
	size_t server_dns_name_count;
	const char *server_ip_address;
	size_t dns_name_index;
	size_t bio_buffer_size;
	int require_client_certificate;
	int client_verify_depth;
	int client_verify_depth_configured;
	unsigned long required_options;
	DWORD win_error;

	if (server == NULL || options == NULL)
	{
		return CK_TLS_INVALID;
	}
	certificate_chain_path = options->certificate_chain_path;
	private_key_path = options->private_key_path;
	client_ca_path = options->client_ca_path;
	client_crl_path = options->client_crl_path;
	server_dns_name = options->server_dns_name;
	server_dns_names = options->server_dns_names;
	server_dns_name_count = options->server_dns_name_count;
	server_ip_address = options->server_ip_address;
	bio_buffer_size = options->bio_buffer_size;
	require_client_certificate = options->require_client_certificate;
	client_verify_depth = options->client_verify_depth;
	client_verify_depth_configured =
			options->client_verify_depth_configured;
	if ((server_dns_name != NULL &&
			!ck_tls_server_dns_name_is_valid(server_dns_name)) ||
			(server_dns_name != NULL && server_dns_name_count != 0) ||
			server_dns_name_count > CK_TLS_MAX_SERVER_DNS_NAMES ||
			(server_dns_name_count != 0 && server_dns_names == NULL) ||
			(server_dns_name_count == 0 && server_dns_names != NULL))
	{
		(void)snprintf(server->error, sizeof(server->error),
				"tls_server_dns_name must be an ASCII DNS name in A-label form");
		return CK_TLS_INVALID;
	}
	for (dns_name_index = 0; dns_name_index < server_dns_name_count;
			dns_name_index++)
	{
		if (!ck_tls_server_dns_name_is_valid(server_dns_names[dns_name_index]))
		{
			(void)snprintf(server->error, sizeof(server->error),
					"server_dns_names contains an invalid ASCII DNS name");
			return CK_TLS_INVALID;
		}
	}
	if (server_ip_address != NULL &&
			(server_ip_address[0] == '\0' || strlen(server_ip_address) > 45))
	{
		(void)snprintf(server->error, sizeof(server->error),
				"tls_server_ip_address must be a non-empty IPv4 or IPv6 literal of at most 45 characters");
		return CK_TLS_INVALID;
	}
	if (certificate_chain_path == NULL || private_key_path == NULL ||
			certificate_chain_path[0] == '\0' || private_key_path[0] == '\0' ||
			server->initialized || server->native_context != NULL ||
			(require_client_certificate != 0 && require_client_certificate != 1) ||
			(client_verify_depth_configured != 0 &&
			client_verify_depth_configured != 1) ||
			(client_verify_depth_configured &&
			(!require_client_certificate || client_verify_depth < 0 ||
			client_verify_depth > CK_TLS_CLIENT_VERIFY_DEPTH_MAX)) ||
			(!client_verify_depth_configured && client_verify_depth != 0) ||
			(require_client_certificate &&
				(client_ca_path == NULL || client_ca_path[0] == '\0')) ||
			(client_crl_path != NULL && client_crl_path[0] == '\0') ||
			(!require_client_certificate &&
				((client_ca_path != NULL && client_ca_path[0] != '\0') ||
				(client_crl_path != NULL && client_crl_path[0] != '\0'))))
	{
		(void)snprintf(server->error, sizeof(server->error),
				"invalid TLS server options or client-certificate policy");
		return CK_TLS_INVALID;
	}
	if (bio_buffer_size == 0)
	{
		bio_buffer_size = CK_TLS_DEFAULT_BIO_BUFFER_SIZE;
	}
	if (bio_buffer_size < CK_TLS_MIN_BIO_BUFFER_SIZE ||
			bio_buffer_size > CK_TLS_MAX_BIO_BUFFER_SIZE)
	{
		(void)snprintf(server->error, sizeof(server->error),
				"BIO buffer size must be between %u and %u bytes",
				(unsigned int)CK_TLS_MIN_BIO_BUFFER_SIZE,
				(unsigned int)CK_TLS_MAX_BIO_BUFFER_SIZE);
		return CK_TLS_INVALID;
	}

	memset(server->error, 0, sizeof(server->error));
	ERR_clear_error();
	if (OPENSSL_init_ssl(0, NULL) != 1)
	{
		ck_tls_format_context_error(server, "OPENSSL_init_ssl");
		return CK_TLS_ERROR;
	}

	context = SSL_CTX_new(TLS_server_method());
	if (context == NULL)
	{
		ck_tls_format_context_error(server, "SSL_CTX_new");
		return CK_TLS_ERROR;
	}

	if (SSL_CTX_set_min_proto_version(context, TLS1_2_VERSION) != 1)
	{
		ck_tls_format_context_error(server, "SSL_CTX_set_min_proto_version");
		goto failed;
	}

	required_options = SSL_OP_NO_COMPRESSION | SSL_OP_NO_RENEGOTIATION |
			SSL_OP_NO_TICKET;
	if ((SSL_CTX_set_options(context, required_options) & required_options)
			!= required_options)
	{
		ck_tls_format_context_error(server, "SSL_CTX_set_options");
		goto failed;
	}

	SSL_CTX_set_default_passwd_cb(context,
			ck_tls_reject_private_key_password);
	if (require_client_certificate)
	{
		if (SSL_CTX_load_verify_locations(context, client_ca_path, NULL) != 1)
		{
			ck_tls_format_context_error(server,
					"SSL_CTX_load_verify_locations");
			goto failed;
		}
		if (client_crl_path != NULL &&
				!ck_tls_load_client_crl(server, context, client_crl_path))
		{
			goto failed;
		}
		client_ca_names = SSL_load_client_CA_file(client_ca_path);
		if (client_ca_names == NULL)
		{
			ck_tls_format_context_error(server, "SSL_load_client_CA_file");
			goto failed;
		}
		SSL_CTX_set_client_CA_list(context, client_ca_names);
		client_ca_names = NULL;
		SSL_CTX_set_verify(context,
				SSL_VERIFY_PEER | SSL_VERIFY_FAIL_IF_NO_PEER_CERT,
				ck_tls_verify_client_certificate);
	}
	else
	{
		SSL_CTX_set_verify(context, SSL_VERIFY_NONE,
				ck_tls_verify_client_certificate);
	}
	if (client_verify_depth_configured)
	{
		X509_VERIFY_PARAM *verify_param = SSL_CTX_get0_param(context);

		if (verify_param == NULL)
		{
			(void)snprintf(server->error, sizeof(server->error),
					"SSL_CTX_get0_param returned no verification parameters");
			goto failed;
		}
		X509_VERIFY_PARAM_set_depth(verify_param, client_verify_depth);
		if (X509_VERIFY_PARAM_get_depth(verify_param) != client_verify_depth)
		{
			(void)snprintf(server->error, sizeof(server->error),
					"OpenSSL did not retain the client verification depth");
			goto failed;
		}
	}
	SSL_CTX_set_session_cache_mode(context, SSL_SESS_CACHE_OFF);
	if (SSL_CTX_set_num_tickets(context, 0) != 1)
	{
		ck_tls_format_context_error(server, "SSL_CTX_set_num_tickets");
		goto failed;
	}
	if (SSL_CTX_set_max_early_data(context, 0) != 1)
	{
		ck_tls_format_context_error(server, "SSL_CTX_set_max_early_data");
		goto failed;
	}
	SSL_CTX_set_alpn_select_cb(context, ck_tls_select_alpn, NULL);

	if (SSL_CTX_use_certificate_chain_file(context,
			certificate_chain_path) != 1)
	{
		ck_tls_format_context_error(server,
				"SSL_CTX_use_certificate_chain_file");
		goto failed;
	}
	if (SSL_CTX_use_PrivateKey_file(context, private_key_path,
			SSL_FILETYPE_PEM) != 1)
	{
		ck_tls_format_context_error(server, "SSL_CTX_use_PrivateKey_file");
		goto failed;
	}
	if (SSL_CTX_check_private_key(context) != 1)
	{
		ck_tls_format_context_error(server, "SSL_CTX_check_private_key");
		goto failed;
	}

	if (!ck_tls_validate_server_certificate_purpose(server, context))
	{
		goto failed;
	}
	if (!ck_tls_validate_server_certificate_time(server, context))
	{
		goto failed;
	}
	if (!ck_tls_validate_server_certificate_identities(server, context,
			server_dns_name, server_dns_names, server_dns_name_count,
			server_ip_address))
	{
		goto failed;
	}

	if (!InitializeCriticalSectionEx(&server->lock, 0, 0))
	{
		win_error = GetLastError();
		(void)snprintf(server->error, sizeof(server->error),
				"InitializeCriticalSectionEx failed: Win32 error %lu",
				(unsigned long)win_error);
		goto failed;
	}

	server->native_context = context;
	server->bio_buffer_size = bio_buffer_size;
	server->require_client_certificate = require_client_certificate;
	server->active_sessions = 0;
	server->closing = 0;
	server->lock_initialized = 1;
	server->initialized = 1;
	return CK_TLS_OK;

failed:
	if (client_ca_names != NULL)
	{
		sk_X509_NAME_pop_free(client_ca_names, X509_NAME_free);
	}
	SSL_CTX_free(context);
	return CK_TLS_ERROR;
}

int ck_tls_server_init(ck_tls_server_t *server,
		const char *certificate_chain_path, const char *private_key_path,
		size_t bio_buffer_size)
{
	ck_tls_server_options_t options;

	memset(&options, 0, sizeof(options));
	options.certificate_chain_path = certificate_chain_path;
	options.private_key_path = private_key_path;
	options.bio_buffer_size = bio_buffer_size;
	return ck_tls_server_init_with_options(server, &options);
}

static int ck_tls_server_destroy_internal(ck_tls_server_t *server,
		void *owner)
{
	SSL_CTX *context;

	if (server == NULL || !server->initialized ||
			!server->lock_initialized || server->native_context == NULL ||
			(server->context_set_owned ?
			owner != server->context_set_owner : owner != NULL))
	{
		return CK_TLS_INVALID;
	}

	EnterCriticalSection(&server->lock);
	server->closing = 1;
	if (server->active_sessions != 0)
	{
		LeaveCriticalSection(&server->lock);
		return CK_TLS_BUSY;
	}
	context = (SSL_CTX *)server->native_context;
	server->native_context = NULL;
	LeaveCriticalSection(&server->lock);

	DeleteCriticalSection(&server->lock);
	SSL_CTX_free(context);
	memset(server, 0, sizeof(*server));
	return CK_TLS_OK;
}

int ck_tls_server_destroy(ck_tls_server_t *server)
{
	return ck_tls_server_destroy_internal(server, NULL);
}

int ck_tls_server_destroy_owned(ck_tls_server_t *server, void *owner)
{
	if (owner == NULL)
	{
		return CK_TLS_INVALID;
	}
	return ck_tls_server_destroy_internal(server, owner);
}

const char *ck_tls_server_error(const ck_tls_server_t *server)
{
	return server == NULL ? "invalid TLS server" : server->error;
}

static int ck_tls_session_init_internal(ck_tls_session_t *session,
		ck_tls_server_t *server, void *owner,
		ck_tls_session_owner_release_pt owner_release)
{
	SSL *ssl = NULL;
	BIO *internal_bio = NULL;
	BIO *transport_bio = NULL;
	SSL_CTX *context;
	DWORD win_error;

	if (session == NULL || server == NULL || !server->initialized ||
			!server->lock_initialized || session->initialized ||
			(server->context_set_owned ?
			(owner != server->context_set_owner || owner_release == NULL) :
			(owner != NULL || owner_release != NULL)))
	{
		return CK_TLS_INVALID;
	}
	memset(session->error, 0, sizeof(session->error));

	EnterCriticalSection(&server->lock);
	if (server->closing || !server->initialized ||
			server->native_context == NULL)
	{
		LeaveCriticalSection(&server->lock);
		return CK_TLS_BUSY;
	}
	server->active_sessions++;
	context = (SSL_CTX *)server->native_context;
	LeaveCriticalSection(&server->lock);

	ERR_clear_error();
	ssl = SSL_new(context);
	if (ssl == NULL)
	{
		ck_tls_format_openssl_error(session->error, sizeof(session->error),
				"SSL_new", SSL_ERROR_SSL);
		goto failed;
	}
	if (BIO_new_bio_pair(&internal_bio, server->bio_buffer_size,
			&transport_bio, server->bio_buffer_size) != 1)
	{
		ck_tls_format_openssl_error(session->error, sizeof(session->error),
				"BIO_new_bio_pair", SSL_ERROR_SSL);
		goto failed;
	}

	/* SSL owns internal_bio; the session owns the application-side BIO. */
	SSL_set_bio(ssl, internal_bio, internal_bio);
	internal_bio = NULL;
	SSL_set_accept_state(ssl);
	if (SSL_set_app_data(ssl, session) != 1)
	{
		ck_tls_format_openssl_error(session->error, sizeof(session->error),
				"SSL_set_app_data", SSL_ERROR_SSL);
		goto failed;
	}

	if (!InitializeCriticalSectionEx(&session->lock, 0, 0))
	{
		win_error = GetLastError();
		(void)snprintf(session->error, sizeof(session->error),
				"InitializeCriticalSectionEx failed: Win32 error %lu",
				(unsigned long)win_error);
		goto failed;
	}

	session->server = server;
	session->reservation_server = server;
	session->context_set_owner = owner;
	session->context_set_release = owner_release;
	session->selected_virtual_host_index = (size_t)-1;
	session->native_ssl = ssl;
	session->transport_bio = transport_bio;
	session->lock_initialized = 1;
	session->initialized = 1;
	return CK_TLS_OK;

failed:
	if (internal_bio != NULL)
	{
		BIO_free(internal_bio);
	}
	if (transport_bio != NULL)
	{
		BIO_free(transport_bio);
	}
	if (ssl != NULL)
	{
		SSL_free(ssl);
	}
	ck_tls_release_session_reservation(server);
	return CK_TLS_ERROR;
}

int ck_tls_session_init(ck_tls_session_t *session, ck_tls_server_t *server)
{
	return ck_tls_session_init_internal(session, server, NULL, NULL);
}

int ck_tls_session_init_with_owner(ck_tls_session_t *session,
		ck_tls_server_t *server, void *owner,
		ck_tls_session_owner_release_pt owner_release)
{
	return ck_tls_session_init_internal(session, server, owner, owner_release);
}


int ck_tls_session_select_server_for_ssl(void *native_ssl,
		ck_tls_server_t *server, size_t virtual_host_index)
{
	SSL *ssl = (SSL *)native_ssl;
	SSL_CTX *context;
	X509_VERIFY_PARAM *verify_parameters;
	ck_tls_session_t *session;

	if (ssl == NULL || server == NULL || !server->initialized ||
			!server->context_set_owned || server->native_context == NULL)
	{
		return -1;
	}
	session = (ck_tls_session_t *)SSL_get_app_data(ssl);
	if (session == NULL || !session->initialized ||
			session->native_ssl != ssl || session->context_set_owner == NULL ||
			session->context_set_owner != server->context_set_owner ||
			session->reservation_server == NULL)
	{
		return -1;
	}

	context = (SSL_CTX *)server->native_context;
	verify_parameters = SSL_CTX_get0_param(context);
	if (verify_parameters == NULL ||
			SSL_set_SSL_CTX(ssl, context) == NULL)
	{
		return -1;
	}
	if (SSL_set1_param(ssl, verify_parameters) != 1)
	{
		return -1;
	}
	SSL_set_verify(ssl, SSL_CTX_get_verify_mode(context),
			ck_tls_verify_client_certificate);
	SSL_set_verify_depth(ssl, SSL_CTX_get_verify_depth(context));
	SSL_clear_options(ssl,
			SSL_get_options(ssl) & ~SSL_CTX_get_options(context));
	SSL_set_options(ssl, SSL_CTX_get_options(context));

	session->server = server;
	session->selected_virtual_host_index = virtual_host_index;
	return 0;
}

ck_tls_result_t ck_tls_session_handshake(ck_tls_session_t *session)
{
	SSL *ssl;
	int result;
	ck_tls_result_t mapped;

	if (session == NULL || !session->initialized ||
			!session->lock_initialized)
	{
		return CK_TLS_INVALID;
	}
	EnterCriticalSection(&session->lock);
	if (session->failed)
	{
		LeaveCriticalSection(&session->lock);
		return CK_TLS_ERROR;
	}
	if (session->handshake_complete)
	{
		LeaveCriticalSection(&session->lock);
		return CK_TLS_COMPLETE;
	}
	ssl = (SSL *)session->native_ssl;
	ERR_clear_error();
	result = SSL_do_handshake(ssl);
	if (result == 1)
	{
		if (session->server->require_client_certificate)
		{
			X509 *peer_certificate = SSL_get1_peer_certificate(ssl);
			long verify_result = SSL_get_verify_result(ssl);
			if (peer_certificate == NULL || verify_result != X509_V_OK)
			{
				if (peer_certificate != NULL)
				{
					X509_free(peer_certificate);
				}
				(void)snprintf(session->error, sizeof(session->error),
						"client certificate verification failed: %s (verify result %ld)",
						X509_verify_cert_error_string(verify_result),
						verify_result);
				session->failed = 1;
				LeaveCriticalSection(&session->lock);
				return CK_TLS_ERROR;
			}
			X509_free(peer_certificate);
		}
		session->handshake_complete = 1;
		session->protocol_version = SSL_version(ssl);
		LeaveCriticalSection(&session->lock);
		return CK_TLS_COMPLETE;
	}
	mapped = ck_tls_map_ssl_failure(session, result, "SSL_do_handshake");
	LeaveCriticalSection(&session->lock);
	return mapped;
}

ck_tls_result_t ck_tls_session_feed_ciphertext(ck_tls_session_t *session,
		const void *data, size_t size, size_t *accepted_bytes)
{
	BIO *transport_bio;
	size_t accepted = 0;
	int result;

	if (accepted_bytes != NULL)
	{
		*accepted_bytes = 0;
	}
	if (session == NULL || !session->initialized || accepted_bytes == NULL ||
			(data == NULL && size != 0))
	{
		return CK_TLS_INVALID;
	}
	if (size == 0)
	{
		return CK_TLS_OK;
	}
	EnterCriticalSection(&session->lock);
	if (session->failed || session->transport_eof)
	{
		LeaveCriticalSection(&session->lock);
		return CK_TLS_INVALID;
	}
	transport_bio = (BIO *)session->transport_bio;
	result = BIO_write_ex(transport_bio, data, size, &accepted);
	*accepted_bytes = accepted;
	if (result == 1)
	{
		LeaveCriticalSection(&session->lock);
		return CK_TLS_OK;
	}
	if (BIO_should_retry(transport_bio))
	{
		LeaveCriticalSection(&session->lock);
		return accepted == 0 ? CK_TLS_AGAIN : CK_TLS_OK;
	}
	(void)snprintf(session->error, sizeof(session->error),
			"BIO_write_ex failed while feeding TLS ciphertext");
	session->failed = 1;
	LeaveCriticalSection(&session->lock);
	return CK_TLS_ERROR;
}

ck_tls_result_t ck_tls_session_pull_ciphertext(ck_tls_session_t *session,
		void *buffer, size_t capacity, size_t *bytes_read)
{
	BIO *transport_bio;
	size_t received = 0;
	int result;

	if (bytes_read != NULL)
	{
		*bytes_read = 0;
	}
	if (session == NULL || !session->initialized || bytes_read == NULL ||
			(buffer == NULL && capacity != 0))
	{
		return CK_TLS_INVALID;
	}
	if (capacity == 0)
	{
		return CK_TLS_AGAIN;
	}
	EnterCriticalSection(&session->lock);
	transport_bio = (BIO *)session->transport_bio;
	result = BIO_read_ex(transport_bio, buffer, capacity, &received);
	*bytes_read = received;
	if (result == 1 && received != 0)
	{
		LeaveCriticalSection(&session->lock);
		return CK_TLS_OK;
	}
	if (BIO_should_retry(transport_bio))
	{
		LeaveCriticalSection(&session->lock);
		return CK_TLS_AGAIN;
	}
	if (result == 0 && received == 0 && BIO_eof(transport_bio))
	{
		LeaveCriticalSection(&session->lock);
		return CK_TLS_AGAIN;
	}
	(void)snprintf(session->error, sizeof(session->error),
			"BIO_read_ex failed while draining TLS ciphertext");
	session->failed = 1;
	LeaveCriticalSection(&session->lock);
	return CK_TLS_ERROR;
}

size_t ck_tls_session_pending_ciphertext(ck_tls_session_t *session)
{
	size_t pending;
	if (session == NULL || !session->initialized || !session->lock_initialized)
	{
		return 0;
	}
	EnterCriticalSection(&session->lock);
	pending = BIO_ctrl_pending((BIO *)session->transport_bio);
	LeaveCriticalSection(&session->lock);
	return pending;
}

ck_tls_result_t ck_tls_session_read_plaintext(ck_tls_session_t *session,
		void *buffer, size_t capacity, size_t *bytes_read)
{
	SSL *ssl;
	size_t received = 0;
	int result;
	ck_tls_result_t mapped;

	if (bytes_read != NULL)
	{
		*bytes_read = 0;
	}
	if (session == NULL || !session->initialized || bytes_read == NULL ||
			buffer == NULL || capacity == 0)
	{
		return CK_TLS_INVALID;
	}
	EnterCriticalSection(&session->lock);
	if (session->failed || !session->handshake_complete)
	{
		LeaveCriticalSection(&session->lock);
		return CK_TLS_INVALID;
	}
	ssl = (SSL *)session->native_ssl;
	ERR_clear_error();
	result = SSL_read_ex(ssl, buffer, capacity, &received);
	if (result == 1)
	{
		*bytes_read = received;
		LeaveCriticalSection(&session->lock);
		return CK_TLS_OK;
	}
	mapped = ck_tls_map_ssl_failure(session, result, "SSL_read_ex");
	LeaveCriticalSection(&session->lock);
	return mapped;
}

ck_tls_result_t ck_tls_session_write_plaintext(ck_tls_session_t *session,
		const void *buffer, size_t size, size_t *bytes_written)
{
	SSL *ssl;
	size_t written = 0;
	int result;
	ck_tls_result_t mapped;

	if (bytes_written != NULL)
	{
		*bytes_written = 0;
	}
	if (session == NULL || !session->initialized || bytes_written == NULL ||
			(buffer == NULL && size != 0) || size > CK_TLS_MAX_WRITE_SIZE)
	{
		return CK_TLS_INVALID;
	}
	if (size == 0)
	{
		return CK_TLS_OK;
	}
	EnterCriticalSection(&session->lock);
	if (session->failed || !session->handshake_complete ||
			session->local_shutdown_started)
	{
		LeaveCriticalSection(&session->lock);
		return CK_TLS_INVALID;
	}
	if (session->write_pending &&
			(session->pending_write_buffer != buffer ||
			session->pending_write_size != size))
	{
		LeaveCriticalSection(&session->lock);
		return CK_TLS_BUSY;
	}

	ssl = (SSL *)session->native_ssl;
	ERR_clear_error();
	result = SSL_write_ex(ssl, buffer, size, &written);
	if (result == 1)
	{
		*bytes_written = written;
		session->write_pending = 0;
		session->pending_write_buffer = NULL;
		session->pending_write_size = 0;
		LeaveCriticalSection(&session->lock);
		return CK_TLS_OK;
	}
	mapped = ck_tls_map_ssl_failure(session, result, "SSL_write_ex");
	if (mapped == CK_TLS_WANT_READ || mapped == CK_TLS_WANT_WRITE)
	{
		session->write_pending = 1;
		session->pending_write_buffer = buffer;
		session->pending_write_size = size;
	}
	else
	{
		session->write_pending = 0;
		session->pending_write_buffer = NULL;
		session->pending_write_size = 0;
	}
	LeaveCriticalSection(&session->lock);
	return mapped;
}

ck_tls_result_t ck_tls_session_notify_transport_eof(
		ck_tls_session_t *session)
{
	int result;
	if (session == NULL || !session->initialized)
	{
		return CK_TLS_INVALID;
	}
	EnterCriticalSection(&session->lock);
	if (session->transport_eof || session->failed)
	{
		LeaveCriticalSection(&session->lock);
		return CK_TLS_INVALID;
	}
	result = BIO_shutdown_wr((BIO *)session->transport_bio);
	if (result != 1)
	{
		(void)snprintf(session->error, sizeof(session->error),
				"BIO_shutdown_wr failed while signalling transport EOF");
		session->failed = 1;
		LeaveCriticalSection(&session->lock);
		return CK_TLS_ERROR;
	}
	session->transport_eof = 1;
	LeaveCriticalSection(&session->lock);
	return CK_TLS_OK;
}

ck_tls_result_t ck_tls_session_shutdown_local(ck_tls_session_t *session)
{
	SSL *ssl;
	int result;
	ck_tls_result_t mapped;

	if (session == NULL || !session->initialized)
	{
		return CK_TLS_INVALID;
	}
	EnterCriticalSection(&session->lock);
	if (session->local_shutdown_complete)
	{
		LeaveCriticalSection(&session->lock);
		return CK_TLS_OK;
	}
	if (session->write_pending)
	{
		LeaveCriticalSection(&session->lock);
		return CK_TLS_BUSY;
	}
	if (session->failed || !session->handshake_complete)
	{
		LeaveCriticalSection(&session->lock);
		return CK_TLS_INVALID;
	}

	ssl = (SSL *)session->native_ssl;
	session->local_shutdown_started = 1;
	ERR_clear_error();
	result = SSL_shutdown(ssl);
	if (result >= 0)
	{
		/* Zero means our close_notify is sent; do not wait for the peer. */
		session->local_shutdown_complete = 1;
		if (result == 1)
		{
			session->peer_closed = 1;
		}
		LeaveCriticalSection(&session->lock);
		return CK_TLS_OK;
	}

	mapped = ck_tls_map_ssl_failure(session, result, "SSL_shutdown(local)");
	if (mapped == CK_TLS_WANT_READ
			&& (SSL_get_shutdown(ssl) & SSL_SENT_SHUTDOWN) != 0)
	{
		/* The local alert is already in the output BIO; only peer input is
		 * missing, which is irrelevant when the connection will not be reused. */
		session->local_shutdown_complete = 1;
		mapped = CK_TLS_OK;
	}
	LeaveCriticalSection(&session->lock);
	return mapped;
}

ck_tls_result_t ck_tls_session_shutdown(ck_tls_session_t *session)
{
	SSL *ssl;
	int result;
	ck_tls_result_t mapped;

	if (session == NULL || !session->initialized)
	{
		return CK_TLS_INVALID;
	}
	EnterCriticalSection(&session->lock);
	if (session->write_pending)
	{
		LeaveCriticalSection(&session->lock);
		return CK_TLS_BUSY;
	}
	if (session->failed || !session->handshake_complete)
	{
		LeaveCriticalSection(&session->lock);
		return CK_TLS_INVALID;
	}
	ssl = (SSL *)session->native_ssl;
	ERR_clear_error();
	result = SSL_shutdown(ssl);
	if (result == 1)
	{
		session->local_shutdown_started = 1;
		session->peer_closed = 1;
		LeaveCriticalSection(&session->lock);
		return CK_TLS_COMPLETE;
	}
	session->local_shutdown_started = 1;
	if (result == 0)
	{
		/* Zero is an in-progress shutdown, not an SSL_get_error input. */
		LeaveCriticalSection(&session->lock);
		return CK_TLS_WANT_READ;
	}
	mapped = ck_tls_map_ssl_failure(session, result, "SSL_shutdown");
	LeaveCriticalSection(&session->lock);
	return mapped;
}

int ck_tls_session_get_info(ck_tls_session_t *session,
		ck_tls_session_info_t *info)
{
	SSL *ssl;
	const char *server_name;
	const unsigned char *alpn = NULL;
	unsigned int alpn_size = 0;
	size_t server_name_size = 0;

	if (session == NULL || !session->initialized || info == NULL)
	{
		return CK_TLS_INVALID;
	}
	EnterCriticalSection(&session->lock);
	if (!session->handshake_complete || session->failed)
	{
		LeaveCriticalSection(&session->lock);
		return CK_TLS_INVALID;
	}
	ssl = (SSL *)session->native_ssl;
	session->server_name[0] = '\0';
	session->alpn[0] = '\0';
	server_name = SSL_get_servername(ssl, TLSEXT_NAMETYPE_host_name);
	if (server_name != NULL)
	{
		while (server_name_size < sizeof(session->server_name) - 1U &&
				server_name[server_name_size] != '\0')
		{
			server_name_size++;
		}
		if (server_name[server_name_size] != '\0')
		{
			(void)snprintf(session->error, sizeof(session->error),
					"negotiated SNI name exceeds the supported length");
			session->failed = 1;
			LeaveCriticalSection(&session->lock);
			return CK_TLS_ERROR;
		}
		memcpy(session->server_name, server_name, server_name_size);
		session->server_name[server_name_size] = '\0';
	}
	SSL_get0_alpn_selected(ssl, &alpn, &alpn_size);
	if (alpn_size >= sizeof(session->alpn))
	{
		(void)snprintf(session->error, sizeof(session->error),
				"negotiated ALPN value exceeds the supported length");
		session->failed = 1;
		LeaveCriticalSection(&session->lock);
		return CK_TLS_ERROR;
	}
	if (alpn_size != 0)
	{
		memcpy(session->alpn, alpn, alpn_size);
		session->alpn[alpn_size] = '\0';
	}
	session->protocol_version = SSL_version(ssl);
	info->protocol_version = session->protocol_version;
	memcpy(info->server_name, session->server_name,
			sizeof(info->server_name));
	memcpy(info->alpn, session->alpn, sizeof(info->alpn));
	LeaveCriticalSection(&session->lock);
	return CK_TLS_OK;
}

int ck_tls_session_get_virtual_host_index(ck_tls_session_t *session,
		size_t *virtual_host_index)
{
	if (session == NULL || !session->initialized
			|| !session->lock_initialized || virtual_host_index == NULL)
	{
		return CK_TLS_INVALID;
	}
	EnterCriticalSection(&session->lock);
	if (!session->handshake_complete || session->failed
			|| session->context_set_owner == NULL
			|| session->selected_virtual_host_index == (size_t)-1)
	{
		LeaveCriticalSection(&session->lock);
		return CK_TLS_INVALID;
	}
	*virtual_host_index = session->selected_virtual_host_index;
	LeaveCriticalSection(&session->lock);
	return CK_TLS_OK;
}

const char *ck_tls_session_error(const ck_tls_session_t *session)
{
	return session == NULL ? "invalid TLS session" : session->error;
}

int ck_tls_session_destroy(ck_tls_session_t *session)
{
	ck_tls_server_t *reservation_server;
	void *context_set_owner;
	ck_tls_session_owner_release_pt context_set_release;
	SSL *ssl;
	BIO *transport_bio;

	if (session == NULL || !session->initialized ||
			!session->lock_initialized || session->server == NULL ||
			session->reservation_server == NULL)
	{
		return CK_TLS_INVALID;
	}
	reservation_server = session->reservation_server;
	context_set_owner = session->context_set_owner;
	context_set_release = session->context_set_release;
	ssl = (SSL *)session->native_ssl;
	transport_bio = (BIO *)session->transport_bio;
	DeleteCriticalSection(&session->lock);
	SSL_free(ssl);
	BIO_free(transport_bio);
	memset(session, 0, sizeof(*session));
	ck_tls_release_session_reservation(reservation_server);
	if (context_set_release != NULL)
	{
		context_set_release(context_set_owner);
	}
	return CK_TLS_OK;
}
