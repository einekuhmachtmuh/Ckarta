#include "../../c/http/ck_http_parser.h"

#include <assert.h>
#include <string.h>
#include <stdint.h>

static ck_http_parse_result_t parse_split(const char *request,
	ck_http_parser_t *parser, ck_http_request_t *parsed, size_t *consumed)
{
	ck_http_parse_result_t result;
	size_t first = 0;
	size_t second = 0;
	size_t split = strlen(request) / 2;

	result = ck_http_parser_feed(parser, request, split, &first, parsed);
	assert(result == CK_HTTP_PARSE_INCOMPLETE);
	assert(first == split);

	result = ck_http_parser_feed(parser, request + split,
		strlen(request) - split, &second, parsed);
	if (result == CK_HTTP_PARSE_COMPLETE || result == CK_HTTP_PARSE_BAD_REQUEST)
	{
		assert(second <= strlen(request) - split);
		*consumed = split + second;
	}
	else
	{
		*consumed = first + second;
	}
	return result;
}

static void test_valid_content_length(void)
{
	const char request[] =
		"POST /submit HTTP/1.1\r\n"
		"Host: localhost\r\n"
		"Content-Length: 5\r\n"
		"X-Test: value\r\n\r\n"
		"helloREST";
	ck_http_parser_t parser;
	ck_http_request_t parsed;
	size_t consumed;

	ck_http_parser_init(&parser);
	assert(parse_split(request, &parser, &parsed, &consumed) == CK_HTTP_PARSE_COMPLETE);
	assert(consumed == (size_t)(strstr(request, "helloREST") - request));
	assert(parsed.method.length == 4 && memcmp(parsed.method.data, "POST", 4) == 0);
	assert(parsed.target.length == 7 && memcmp(parsed.target.data, "/submit", 7) == 0);
	assert(parsed.header_count == 3);
	assert(parsed.body_mode == CK_HTTP_BODY_CONTENT_LENGTH);
	assert(parsed.content_length == 5);
	assert(parsed.connection_close_required == 0);
}

static void test_duplicate_equal_content_length(void)
{
	const char request[] =
		"POST / HTTP/1.1\r\n"
		"Host: localhost\r\n"
		"Content-Length: 5\r\n"
		"Content-Length: 5\r\n\r\n";
	ck_http_parser_t parser;
	ck_http_request_t parsed;
	size_t consumed;

	ck_http_parser_init(&parser);
	assert(parse_split(request, &parser, &parsed, &consumed) == CK_HTTP_PARSE_COMPLETE);
	assert(consumed == strlen(request));
	assert(parsed.content_length == 5);
}

static void test_conflicting_content_length(void)
{
	const char request[] =
		"POST / HTTP/1.1\r\n"
		"Host: localhost\r\n"
		"Content-Length: 5, 6\r\n\r\n";
	ck_http_parser_t parser;
	ck_http_request_t parsed;
	size_t consumed;

	ck_http_parser_init(&parser);
	assert(parse_split(request, &parser, &parsed, &consumed) == CK_HTTP_PARSE_BAD_REQUEST);
}

static void test_content_length_and_transfer_encoding_rejected(void)
{
	const char request[] =
		"POST / HTTP/1.1\r\n"
		"Host: localhost\r\n"
		"Content-Length: 5\r\n"
		"Transfer-Encoding: chunked\r\n\r\n";
	ck_http_parser_t parser;
	ck_http_request_t parsed;
	size_t consumed;

	ck_http_parser_init(&parser);
	assert(parse_split(request, &parser, &parsed, &consumed) == CK_HTTP_PARSE_BAD_REQUEST);
}

static void test_non_chunked_final_transfer_encoding_is_rejected(void)
{
	const char request[] =
		"POST / HTTP/1.1\r\n"
		"Host: localhost\r\n"
		"Transfer-Encoding: gzip\r\n\r\n";
	ck_http_parser_t parser;
	ck_http_request_t parsed;
	size_t consumed;
	ck_http_parse_result_t result;

	ck_http_parser_init(&parser);
	result = parse_split(request, &parser, &parsed, &consumed);
	assert(result == CK_HTTP_PARSE_BAD_REQUEST);
}

static void test_bad_request_line(void)
{
	const char request[] = "GE(T / HTTP/1.1\r\nHost: localhost\r\n\r\n";
	ck_http_parser_t parser;
	ck_http_request_t parsed;
	size_t consumed;

	ck_http_parser_init(&parser);
	assert(parse_split(request, &parser, &parsed, &consumed) == CK_HTTP_PARSE_BAD_REQUEST);
}

static void test_header_too_large(void)
{
	char request[CK_HTTP_MAX_HEADER_BYTES + 1];
	ck_http_parser_t parser;
	ck_http_request_t parsed;
	size_t consumed;

	memset(request, 'A', CK_HTTP_MAX_HEADER_BYTES);
	request[CK_HTTP_MAX_HEADER_BYTES] = '\0';
	ck_http_parser_init(&parser);
	assert(ck_http_parser_feed(&parser, request, CK_HTTP_MAX_HEADER_BYTES,
		&consumed, &parsed) == CK_HTTP_PARSE_INCOMPLETE);
	assert(consumed == CK_HTTP_MAX_HEADER_BYTES);
	assert(ck_http_parser_feed(&parser, "X", 1, &consumed, &parsed)
			== CK_HTTP_PARSE_HEADER_TOO_LARGE);
}


static void test_connection_persistence(void)
{
	static const char close_request[] =
			"GET / HTTP/1.1\r\n"
			"Host: x\r\n"
			"Connection: close\r\n"
			"\r\n";
	static const char keep_request[] =
			"GET / HTTP/1.1\r\n"
			"Host: x\r\n"
			"Connection: keep-alive\r\n"
			"\r\n";
	static const char chunked_close_request[] =
			"POST / HTTP/1.1\r\n"
			"Host: x\r\n"
			"Connection: close\r\n"
			"Transfer-Encoding: chunked\r\n"
			"\r\n";
	ck_http_parser_t parser;
	ck_http_request_t request;
	size_t consumed;
	ck_http_parse_result_t result;

	ck_http_parser_init(&parser);
	result = ck_http_parser_feed(&parser, close_request,
			strlen(close_request), &consumed, &request);
	assert(result == CK_HTTP_PARSE_COMPLETE);
	assert(request.connection_close_required == 1);

	ck_http_parser_init(&parser);
	result = ck_http_parser_feed(&parser, keep_request,
			strlen(keep_request), &consumed, &request);
	assert(result == CK_HTTP_PARSE_COMPLETE);
	assert(request.connection_close_required == 0);

	ck_http_parser_init(&parser);
	result = ck_http_parser_feed(&parser, chunked_close_request,
			strlen(chunked_close_request), &consumed, &request);
	assert(result == CK_HTTP_PARSE_COMPLETE);
	assert(request.body_mode == CK_HTTP_BODY_CHUNKED);
	assert(request.connection_close_required == 1);
}


static ck_http_parse_result_t parse_one(const void *data,size_t length,
	ck_http_parser_t *parser,ck_http_request_t *parsed,size_t *consumed)
{
	ck_http_parser_init(parser);
	return ck_http_parser_feed(parser,data,length,consumed,parsed);
}
static void expect_bad(const char *request)
{
	ck_http_parser_t parser;ck_http_request_t parsed;size_t consumed=0;
	assert(parse_one(request,strlen(request),&parser,&parsed,&consumed)
			==CK_HTTP_PARSE_BAD_REQUEST);
}
static void test_invalid_field_controls_and_lines(void)
{
	static const unsigned char nul_request[] =
		"GET / HTTP/1.1\r\nHost: x\r\nX: a\0b\r\n\r\n";
	static const unsigned char lf_request[] =
		"GET / HTTP/1.1\r\nHost: x\nX: b\r\n\r\n";
	static const unsigned char cr_request[] =
		"GET / HTTP/1.1\r\nHost: x\rX: b\r\n\r\n";
	static const unsigned char del_request[] =
		"GET / HTTP/1.1\r\nHost: x\r\nX: a\x7f""b\r\n\r\n";
	static const unsigned char ctl_request[] =
		"GET / HTTP/1.1\r\nHost: x\r\nX: a\x01""b\r\n\r\n";
	ck_http_parser_t parser;ck_http_request_t parsed;size_t consumed;
	assert(parse_one(nul_request,sizeof(nul_request)-1,&parser,&parsed,&consumed)==CK_HTTP_PARSE_BAD_REQUEST);
	assert(parse_one(lf_request,sizeof(lf_request)-1,&parser,&parsed,&consumed)==CK_HTTP_PARSE_BAD_REQUEST);
	assert(parse_one(cr_request,sizeof(cr_request)-1,&parser,&parsed,&consumed)==CK_HTTP_PARSE_BAD_REQUEST);
	assert(parse_one(del_request,sizeof(del_request)-1,&parser,&parsed,&consumed)==CK_HTTP_PARSE_BAD_REQUEST);
	assert(parse_one(ctl_request,sizeof(ctl_request)-1,&parser,&parsed,&consumed)==CK_HTTP_PARSE_BAD_REQUEST);
}
static void test_header_name_whitespace_and_obs_fold(void)
{
	expect_bad("GET / HTTP/1.1\r\nHost: x\r\nHost : y\r\n\r\n");
	expect_bad("GET / HTTP/1.1\r\nHost: x\r\n X-Fold: y\r\n\r\n");
}
static void test_host_requirement_and_validation(void)
{
	expect_bad("GET / HTTP/1.1\r\n\r\n");
	expect_bad("GET / HTTP/1.1\r\nHost: x\r\nHost: y\r\n\r\n");
	expect_bad("GET / HTTP/1.1\r\nHost: [not-ipv6]\r\n\r\n");
	expect_bad("GET / HTTP/1.1\r\nHost: example.test:abc\r\n\r\n");
	{
		const char valid[]="GET / HTTP/1.1\r\nHost: [2001:db8::1]:443\r\n\r\n";
		ck_http_parser_t parser;ck_http_request_t parsed;size_t consumed;
		assert(parse_one(valid,sizeof(valid)-1,&parser,&parsed,&consumed)==CK_HTTP_PARSE_COMPLETE);
	}
}
static void test_request_line_separator_and_target_validation(void)
{
	expect_bad("GET  / HTTP/1.1\r\nHost: x\r\n\r\n");
	expect_bad("GET\t/ HTTP/1.1\r\nHost: x\r\n\r\n");
	expect_bad("GET /bad\\path HTTP/1.1\r\nHost: x\r\n\r\n");
	expect_bad("GET /bad%2 HTTP/1.1\r\nHost: x\r\n\r\n");
	expect_bad("GET /bad#fragment HTTP/1.1\r\nHost: x\r\n\r\n");
	{
		char request[CK_HTTP_MAX_TARGET_BYTES+128];
		ck_http_parser_t parser;ck_http_request_t parsed;size_t consumed;
		const char prefix[]="GET /";
		const char suffix[]=" HTTP/1.1\r\nHost: x\r\n\r\n";
		size_t target_length=CK_HTTP_MAX_TARGET_BYTES+1;
		size_t extra_length=target_length-1;
		size_t request_length=4+target_length+sizeof(suffix)-1;
		memcpy(request,prefix,sizeof(prefix)-1);
		memset(request+sizeof(prefix)-1,'a',extra_length);
		memcpy(request+4+target_length,suffix,sizeof(suffix)-1);
		assert(parse_one(request,request_length,&parser,&parsed,&consumed)==CK_HTTP_PARSE_URI_TOO_LONG);
	}
}
static void test_content_length_empty_trailing_and_overflow(void)
{
	expect_bad("POST / HTTP/1.1\r\nHost: x\r\nContent-Length:\r\n\r\n");
	expect_bad("POST / HTTP/1.1\r\nHost: x\r\nContent-Length:   \r\n\r\n");
	expect_bad("POST / HTTP/1.1\r\nHost: x\r\nContent-Length: 5,\r\n\r\n");
	expect_bad("POST / HTTP/1.1\r\nHost: x\r\nContent-Length: ,5\r\n\r\n");
	expect_bad("POST / HTTP/1.1\r\nHost: x\r\nContent-Length: 5,,5\r\n\r\n");
	expect_bad("POST / HTTP/1.1\r\nHost: x\r\nContent-Length: 18446744073709551616\r\n\r\n");
	{
		const char maximum[] =
				"POST / HTTP/1.1\r\nHost: x\r\n"
				"Content-Length: 18446744073709551615\r\n\r\n";
		ck_http_parser_t parser;
		ck_http_request_t parsed;
		size_t consumed;
		assert(parse_one(maximum, sizeof(maximum) - 1U, &parser, &parsed,
				&consumed) == CK_HTTP_PARSE_COMPLETE);
		assert(parsed.body_mode == CK_HTTP_BODY_CONTENT_LENGTH);
		assert(parsed.content_length == UINT64_MAX);
	}
	expect_bad("POST / HTTP/1.1\r\nHost: x\r\nContent-Length: +5\r\n\r\n");
	{
		const char same[]="POST / HTTP/1.1\r\nHost: x\r\nContent-Length: 5, 5\r\n\r\n";
		ck_http_parser_t parser;ck_http_request_t parsed;size_t consumed;
		assert(parse_one(same,sizeof(same)-1,&parser,&parsed,&consumed)==CK_HTTP_PARSE_COMPLETE);
		assert(parsed.content_length==5);
	}
}
static void test_transfer_encoding_list_validation(void)
{
	expect_bad("POST / HTTP/1.1\r\nHost: x\r\nTransfer-Encoding: chunked,\r\n\r\n");
	expect_bad("POST / HTTP/1.1\r\nHost: x\r\nTransfer-Encoding: chunked, chunked\r\n\r\n");
	expect_bad("POST / HTTP/1.1\r\nHost: x\r\nTransfer-Encoding: chunked, gzip\r\n\r\n");
	expect_bad("POST / HTTP/1.1\r\nHost: x\r\nTransfer-Encoding: gzip\r\n\r\n");
	{
		const char unsupported[]="POST / HTTP/1.1\r\nHost: x\r\nTransfer-Encoding: gzip, chunked\r\n\r\n";
		ck_http_parser_t parser;ck_http_request_t parsed;size_t consumed;
		assert(parse_one(unsupported,sizeof(unsupported)-1,&parser,&parsed,&consumed)==CK_HTTP_PARSE_NOT_IMPLEMENTED);
	}
}
static void test_http_0_9_is_unsupported(void)
{
	/* HTTP/0.9 request lines have no version token and never enter dispatch. */
	expect_bad("GET /legacy\r\n\r\n");
	expect_bad("HEAD /legacy\r\n\r\n");
}

static void test_request_target_form_rules(void)
{
	ck_http_parser_t parser;
	ck_http_request_t parsed;
	size_t consumed = 0;
	static const char options_asterisk[] =
		"OPTIONS * HTTP/1.1\r\nHost: x\r\n\r\n";
	static const char absolute_form[] =
		"GET http://example.test/a?q=1 HTTP/1.1\r\nHost: example.test\r\n\r\n";
	static const char connect_authority[] =
		"CONNECT example.test:443 HTTP/1.1\r\nHost: example.test\r\n\r\n";
	static const unsigned char obs_text_target[] =
		"GET /x" "\x80" " HTTP/1.1\r\nHost: x\r\n\r\n";

	expect_bad("GET relative HTTP/1.1\r\nHost: x\r\n\r\n");
	expect_bad("GET * HTTP/1.1\r\nHost: x\r\n\r\n");
	expect_bad("CONNECT / HTTP/1.1\r\nHost: x\r\n\r\n");
	expect_bad("CONNECT example.test: HTTP/1.1\r\nHost: x\r\n\r\n");
	expect_bad("CONNECT example.test:65536 HTTP/1.1\r\nHost: x\r\n\r\n");
	expect_bad("GET /bad[segment] HTTP/1.1\r\nHost: x\r\n\r\n");
	assert(parse_one(options_asterisk, sizeof(options_asterisk) - 1,
			&parser, &parsed, &consumed) == CK_HTTP_PARSE_COMPLETE);
	assert(parse_one(absolute_form, sizeof(absolute_form) - 1,
			&parser, &parsed, &consumed) == CK_HTTP_PARSE_COMPLETE);
	assert(parse_one(connect_authority, sizeof(connect_authority) - 1,
			&parser, &parsed, &consumed) == CK_HTTP_PARSE_COMPLETE);
	assert(parse_one(obs_text_target, sizeof(obs_text_target) - 1,
			&parser, &parsed, &consumed) == CK_HTTP_PARSE_BAD_REQUEST);
}


static void test_effective_authority_selection(void)
{
	ck_http_parser_t parser;
	ck_http_request_t parsed;
	size_t consumed = 0;
	static const char origin_form[] =
		"GET /resource HTTP/1.1\r\nHost: origin.example:8080\r\n\r\n";
	static const char options_asterisk[] =
		"OPTIONS * HTTP/1.1\r\nHost: options.example\r\n\r\n";
	static const char absolute_mismatched_host[] =
		"GET http://target.example:8443/path HTTP/1.1\r\nHost: proxy.example\r\n\r\n";
	static const char absolute_ipv6[] =
		"GET https://[2001:db8::1]:9443/path HTTP/1.1\r\nHost: ignored.example\r\n\r\n";
	static const char connect_authority[] =
		"CONNECT tunnel.example:443 HTTP/1.1\r\nHost: unrelated.example\r\n\r\n";
	static const char absolute_without_authority[] =
		"GET mailto:user@example.test HTTP/1.1\r\nHost: unrelated.example\r\n\r\n";
	static const char non_http_userinfo[] =
		"GET ftp://user:pass@example.test/file HTTP/1.1\r\nHost: example.test\r\n\r\n";

	assert(parse_one(origin_form, sizeof(origin_form) - 1U,
			&parser, &parsed, &consumed) == CK_HTTP_PARSE_COMPLETE);
	assert(parsed.authority_source == CK_HTTP_AUTHORITY_SOURCE_HOST_HEADER);
	assert(parsed.effective_authority.length == sizeof("origin.example:8080") - 1U);
	assert(memcmp(parsed.effective_authority.data, "origin.example:8080",
			parsed.effective_authority.length) == 0);

	assert(parse_one(options_asterisk, sizeof(options_asterisk) - 1U,
			&parser, &parsed, &consumed) == CK_HTTP_PARSE_COMPLETE);
	assert(parsed.authority_source == CK_HTTP_AUTHORITY_SOURCE_HOST_HEADER);
	assert(parsed.effective_authority.length == sizeof("options.example") - 1U);
	assert(memcmp(parsed.effective_authority.data, "options.example",
			parsed.effective_authority.length) == 0);

	assert(parse_one(absolute_mismatched_host, sizeof(absolute_mismatched_host) - 1U,
			&parser, &parsed, &consumed) == CK_HTTP_PARSE_COMPLETE);
	assert(parsed.authority_source == CK_HTTP_AUTHORITY_SOURCE_REQUEST_TARGET);
	assert(parsed.effective_authority.length == sizeof("target.example:8443") - 1U);
	assert(memcmp(parsed.effective_authority.data, "target.example:8443",
			parsed.effective_authority.length) == 0);

	assert(parse_one(absolute_ipv6, sizeof(absolute_ipv6) - 1U,
			&parser, &parsed, &consumed) == CK_HTTP_PARSE_COMPLETE);
	assert(parsed.authority_source == CK_HTTP_AUTHORITY_SOURCE_REQUEST_TARGET);
	assert(parsed.effective_authority.length == sizeof("[2001:db8::1]:9443") - 1U);
	assert(memcmp(parsed.effective_authority.data, "[2001:db8::1]:9443",
			parsed.effective_authority.length) == 0);

	assert(parse_one(connect_authority, sizeof(connect_authority) - 1U,
			&parser, &parsed, &consumed) == CK_HTTP_PARSE_COMPLETE);
	assert(parsed.authority_source == CK_HTTP_AUTHORITY_SOURCE_REQUEST_TARGET);
	assert(parsed.effective_authority.length == sizeof("tunnel.example:443") - 1U);
	assert(memcmp(parsed.effective_authority.data, "tunnel.example:443",
			parsed.effective_authority.length) == 0);

	assert(parse_one(absolute_without_authority, sizeof(absolute_without_authority) - 1U,
			&parser, &parsed, &consumed) == CK_HTTP_PARSE_COMPLETE);
	assert(parsed.authority_source == CK_HTTP_AUTHORITY_SOURCE_REQUEST_TARGET);
	assert(parsed.effective_authority.data == NULL);
	assert(parsed.effective_authority.length == 0U);

	assert(parse_one(non_http_userinfo, sizeof(non_http_userinfo) - 1U,
			&parser, &parsed, &consumed) == CK_HTTP_PARSE_COMPLETE);
	assert(parsed.authority_source == CK_HTTP_AUTHORITY_SOURCE_REQUEST_TARGET);
	assert(parsed.effective_authority.length == sizeof("user:pass@example.test") - 1U);
	assert(memcmp(parsed.effective_authority.data, "user:pass@example.test",
			parsed.effective_authority.length) == 0);
}

static void test_invalid_http_absolute_authority(void)
{
	expect_bad("GET http:/path HTTP/1.1\r\nHost: \r\n\r\n");
	expect_bad("GET http:///path HTTP/1.1\r\nHost: \r\n\r\n");
	expect_bad("GET https://user@example.test/path HTTP/1.1\r\nHost: example.test\r\n\r\n");
	expect_bad("GET https://[not-ipv6]/path HTTP/1.1\r\nHost: example.test\r\n\r\n");
	expect_bad("GET http://target.example/path HTTP/1.1\r\nHost: bad host\r\n\r\n");
}

int main(void)
{
	test_valid_content_length();
	test_duplicate_equal_content_length();
	test_conflicting_content_length();
	test_content_length_and_transfer_encoding_rejected();
	test_non_chunked_final_transfer_encoding_is_rejected();
	test_bad_request_line();
	test_header_too_large();
	test_connection_persistence();
	test_invalid_field_controls_and_lines();
	test_header_name_whitespace_and_obs_fold();
	test_host_requirement_and_validation();
	test_request_line_separator_and_target_validation();
	test_content_length_empty_trailing_and_overflow();
	test_transfer_encoding_list_validation();
	test_http_0_9_is_unsupported();
	test_request_target_form_rules();
	test_effective_authority_selection();
	test_invalid_http_absolute_authority();
	return 0;
}
