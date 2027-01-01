#include <winsock2.h>
#include <ws2tcpip.h>

#include "ck_http_tls_authority.h"

#include <string.h>

#define CK_HTTP_TLS_DEFAULT_PORT 443U
#define CK_HTTP_TLS_AUTHORITY_PARSE_UNSUPPORTED (-2)

typedef struct ck_http_tls_authority_value
{
	unsigned char address[16];
	size_t address_length;
	char dns_name[CK_TLS_SERVER_DNS_NAME_MAX + 1U];
	uint16_t port;
	int is_ip_address;
} ck_http_tls_authority_value_t;

static int ck_http_tls_authority_span_equal(
		ck_http_span_t span, const char *literal)
{
	size_t length = strlen(literal);
	size_t index;

	if (span.data == NULL || span.length != length)
	{
		return 0;
	}
	for (index = 0; index < length; index++)
	{
		if (span.data[index] != literal[index])
		{
			return 0;
		}
	}
	return 1;
}

static int ck_http_tls_authority_is_unreserved(unsigned char ch)
{
	return (ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z')
			|| (ch >= '0' && ch <= '9') || ch == '-'
			|| ch == '.' || ch == '_' || ch == '~';
}

static int ck_http_tls_authority_hex_value(unsigned char ch)
{
	if (ch >= '0' && ch <= '9')
	{
		return (int)(ch - '0');
	}
	if (ch >= 'a' && ch <= 'f')
	{
		return (int)(ch - 'a' + 10);
	}
	if (ch >= 'A' && ch <= 'F')
	{
		return (int)(ch - 'A' + 10);
	}
	return -1;
}

static int ck_http_tls_authority_parse_port(
		const char *data, size_t length, uint16_t *port)
{
	unsigned int value = 0;
	size_t index;

	if (port == NULL)
	{
		return -1;
	}
	if (length == 0)
	{
		*port = (uint16_t)CK_HTTP_TLS_DEFAULT_PORT;
		return 0;
	}
	if (data == NULL)
	{
		return -1;
	}
	for (index = 0; index < length; index++)
	{
		unsigned char ch = (unsigned char)data[index];
		unsigned int digit;

		if (ch < '0' || ch > '9')
		{
			return -1;
		}
		digit = (unsigned int)(ch - '0');
		if (value > (65535U - digit) / 10U)
		{
			return -1;
		}
		value = value * 10U + digit;
	}
	*port = (uint16_t)value;
	return 0;
}

static int ck_http_tls_authority_normalize_dns(
		const char *data, size_t length,
		char output[CK_TLS_SERVER_DNS_NAME_MAX + 1U])
{
	size_t input_index;
	size_t output_length = 0;

	if (data == NULL || length == 0)
	{
		return -1;
	}
	for (input_index = 0; input_index < length; input_index++)
	{
		unsigned char ch = (unsigned char)data[input_index];

		if (ch == '%')
		{
			int high;
			int low;

			if (length - input_index < 3U)
			{
				return -1;
			}
			high = ck_http_tls_authority_hex_value(
					(unsigned char)data[input_index + 1U]);
			low = ck_http_tls_authority_hex_value(
					(unsigned char)data[input_index + 2U]);
			if (high < 0 || low < 0)
			{
				return -1;
			}
			ch = (unsigned char)((high << 4) | low);
			if (!ck_http_tls_authority_is_unreserved(ch))
			{
				return -1;
			}
			input_index += 2U;
		}
		if (ch > 0x7fU || output_length >= CK_TLS_SERVER_DNS_NAME_MAX)
		{
			return -1;
		}
		if (ch >= 'A' && ch <= 'Z')
		{
			ch = (unsigned char)(ch - 'A' + 'a');
		}
		output[output_length++] = (char)ch;
	}
	output[output_length] = '\0';
	return ck_tls_server_dns_name_is_valid(output) ? 0 : -1;
}

static int ck_http_tls_authority_is_sub_delim(unsigned char ch)
{
	return ch == '!' || ch == '$' || ch == '&' || ch == '\''
			|| ch == '(' || ch == ')' || ch == '*'
			|| ch == '+' || ch == ',' || ch == ';' || ch == '=';
}

static int ck_http_tls_authority_is_ipvfuture(
		const char *data, size_t length)
{
	size_t index = 1U;

	if (data == NULL || length < 4U
			|| (data[0] != 'v' && data[0] != 'V'))
	{
		return 0;
	}
	while (index < length
			&& ck_http_tls_authority_hex_value(
					(unsigned char)data[index]) >= 0)
	{
		index++;
	}
	if (index == 1U || index >= length || data[index] != '.')
	{
		return 0;
	}
	index++;
	if (index == length)
	{
		return 0;
	}
	for (; index < length; index++)
	{
		unsigned char ch = (unsigned char)data[index];

		if (!ck_http_tls_authority_is_unreserved(ch)
				&& !ck_http_tls_authority_is_sub_delim(ch)
				&& ch != ':')
		{
			return 0;
		}
	}
	return 1;
}

static int ck_http_tls_authority_parse(
		ck_http_span_t authority,
		ck_http_tls_authority_value_t *value)
{
	char host_text[CK_TLS_SERVER_DNS_NAME_MAX + 1U];
	const char *host_data;
	size_t host_length;
	size_t port_start;
	size_t index;
	int has_port = 0;
	int bracketed = 0;

	if (value == NULL || authority.data == NULL || authority.length == 0
			|| memchr(authority.data, '\0', authority.length) != NULL
			|| memchr(authority.data, '@', authority.length) != NULL)
	{
		return -1;
	}
	memset(value, 0, sizeof(*value));
	host_data = authority.data;
	host_length = authority.length;
	port_start = authority.length;
	if (authority.data[0] == '[')
	{
		size_t close = 1U;

		while (close < authority.length && authority.data[close] != ']')
		{
			close++;
		}
		if (close == authority.length || close == 1U)
		{
			return -1;
		}
		bracketed = 1;
		host_data = authority.data + 1U;
		host_length = close - 1U;
		if (close + 1U < authority.length)
		{
			if (authority.data[close + 1U] != ':')
			{
				return -1;
			}
			has_port = 1;
			port_start = close + 2U;
		}
		else
		{
			port_start = authority.length;
		}
	}
	else
	{
		size_t colon = authority.length;

		for (index = 0; index < authority.length; index++)
		{
			if (authority.data[index] == ':')
			{
				if (colon != authority.length)
				{
					return -1;
				}
				colon = index;
			}
		}
		if (colon != authority.length)
		{
			has_port = 1;
			port_start = colon + 1U;
			host_length = colon;
		}
	}
	if (host_length == 0)
	{
		return -1;
	}
	if (ck_http_tls_authority_parse_port(
			authority.data + port_start,
			has_port ? authority.length - port_start : 0U,
			&value->port) != 0)
	{
		return -1;
	}

	if (bracketed)
	{
		struct in6_addr address6;
		int parsed;

		if (host_length >= sizeof(host_text))
		{
			return -1;
		}
		memcpy(host_text, host_data, host_length);
		host_text[host_length] = '\0';
		parsed = InetPtonA(AF_INET6, host_text, &address6);
		if (parsed != 1)
		{
			/* RFC 3986 IPvFuture is valid syntax but unsupported here. */
			if (parsed == 0 && ck_http_tls_authority_is_ipvfuture(
					host_data, host_length))
			{
				return CK_HTTP_TLS_AUTHORITY_PARSE_UNSUPPORTED;
			}
			return -1;
		}
		memcpy(value->address, &address6, sizeof(address6));
		value->address_length = sizeof(address6);
		value->is_ip_address = 1;
		return 0;
	}
	if (host_length < sizeof(host_text))
	{
		struct in_addr address4;
		int parsed;

		memcpy(host_text, host_data, host_length);
		host_text[host_length] = '\0';
		parsed = InetPtonA(AF_INET, host_text, &address4);
		if (parsed == 1)
		{
			memcpy(value->address, &address4, sizeof(address4));
			value->address_length = sizeof(address4);
			value->is_ip_address = 1;
			return 0;
		}
		if (parsed < 0)
		{
			return -1;
		}
	}
	if (ck_http_tls_authority_normalize_dns(
			host_data, host_length, value->dns_name) != 0)
	{
		return -1;
	}
	return 0;
}

static int ck_http_tls_authority_target_is_https(
		const ck_http_request_t *request)
{
	static const char scheme[] = "https://";
	ck_http_span_t target;
	size_t index;

	if (request == NULL)
	{
		return 0;
	}
	target = request->target;
	if (target.data == NULL || target.length < sizeof(scheme) - 1U)
	{
		return 0;
	}
	for (index = 0; index < sizeof(scheme) - 1U; index++)
	{
		unsigned char ch = (unsigned char)target.data[index];
		unsigned char expected = (unsigned char)scheme[index];

		if (ch >= 'A' && ch <= 'Z')
		{
			ch = (unsigned char)(ch - 'A' + 'a');
		}
		if (ch != expected)
		{
			return 0;
		}
	}
	return 1;
}

static int ck_http_tls_authority_matches_host(
		const ck_http_tls_authority_value_t *authority,
		const ck_config_listener_t *listener,
		const ck_config_virtual_host_t *host, size_t host_index)
{
	size_t name_index;

	if (authority == NULL || listener == NULL || host == NULL)
	{
		return 0;
	}
	if (authority->is_ip_address)
	{
		return host->is_default == 1
				&& listener->default_virtual_host_index == host_index
				&& listener->address_length == authority->address_length
				&& memcmp(listener->address_bytes, authority->address,
						authority->address_length) == 0;
	}
	for (name_index = 0; name_index < host->server_name_count;
			name_index++)
	{
		if (strcmp(host->server_names[name_index],
				authority->dns_name) == 0)
		{
			return 1;
		}
	}
	return 0;
}

ck_http_tls_authority_result_t ck_http_tls_authority_validate(
		const ck_tls_context_set_t *context_set,
		ck_tls_session_t *session,
		const ck_http_request_t *request)
{
	ck_http_tls_authority_value_t authority;
	const ck_config_virtual_host_t *host;
	const ck_config_listener_t *listener;
	size_t selected_host_index;

	if (context_set == NULL || session == NULL || request == NULL
			|| session->context_set_owner != context_set
			|| !context_set->initialized
			|| context_set->servers == NULL
			|| context_set->listeners == NULL
			|| context_set->virtual_hosts == NULL
			|| context_set->server_count != context_set->virtual_host_count
			|| context_set->server_count > CK_CONFIG_MAX_VIRTUAL_HOSTS
			|| context_set->listener_count == 0
			|| context_set->listener_count > CK_CONFIG_MAX_LISTENERS)
	{
		return CK_HTTP_TLS_AUTHORITY_INVALID_SESSION;
	}
	if (ck_tls_session_get_virtual_host_index(session,
			&selected_host_index) != CK_TLS_OK
			|| selected_host_index >= context_set->server_count)
	{
		return CK_HTTP_TLS_AUTHORITY_INVALID_SESSION;
	}
	if (ck_http_tls_authority_span_equal(request->method, "CONNECT"))
	{
		return CK_HTTP_TLS_AUTHORITY_NOT_IMPLEMENTED;
	}
	if (request->authority_source == CK_HTTP_AUTHORITY_SOURCE_REQUEST_TARGET)
	{
		if (!ck_http_tls_authority_target_is_https(request))
		{
			return CK_HTTP_TLS_AUTHORITY_MISDIRECTED;
		}
	}
	else if (request->authority_source != CK_HTTP_AUTHORITY_SOURCE_HOST_HEADER)
	{
		return CK_HTTP_TLS_AUTHORITY_BAD_REQUEST;
	}
	{
		int parse_result = ck_http_tls_authority_parse(
				request->effective_authority, &authority);

		if (parse_result == CK_HTTP_TLS_AUTHORITY_PARSE_UNSUPPORTED)
		{
			return CK_HTTP_TLS_AUTHORITY_NOT_IMPLEMENTED;
		}
		if (parse_result != 0)
		{
			return CK_HTTP_TLS_AUTHORITY_BAD_REQUEST;
		}
	}
	host = &context_set->virtual_hosts[selected_host_index];
	if (host->listener_index >= context_set->listener_count)
	{
		return CK_HTTP_TLS_AUTHORITY_INVALID_SESSION;
	}
	listener = &context_set->listeners[host->listener_index];
	if ((host->is_default != 0 && host->is_default != 1)
			|| host->server_name_count > CK_CONFIG_MAX_SERVER_NAMES_PER_VHOST
			|| listener->default_virtual_host_index >=
					context_set->virtual_host_count
			|| (host->is_default == 1
					&& listener->default_virtual_host_index !=
							selected_host_index)
			|| (host->is_default == 0
					&& listener->default_virtual_host_index ==
							selected_host_index)
			|| (listener->address_length != 4U
				&& listener->address_length != 16U)
			|| listener->port == 0)
	{
		return CK_HTTP_TLS_AUTHORITY_INVALID_SESSION;
	}
	if (authority.port != listener->port
			|| !ck_http_tls_authority_matches_host(
					&authority, listener, host, selected_host_index))
	{
		return CK_HTTP_TLS_AUTHORITY_MISDIRECTED;
	}
	return CK_HTTP_TLS_AUTHORITY_MATCH;
}
