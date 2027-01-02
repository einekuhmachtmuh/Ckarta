#include "../../c/output/ck_http_response.h"

#include <assert.h>
#include <string.h>

static void test_response_lifecycle(void)
{
	static const unsigned char body[] = "hello";
	ck_http_response_t response;

	ck_http_response_init(&response);
	assert(ck_http_response_state(&response) == CK_HTTP_RESPONSE_NEW);
	assert(ck_http_response_set_status(&response, 201U) == 0);
	assert(ck_http_response_set_content_length(&response, 5U) == 0);
	assert(ck_http_response_set_connection_close(&response, 1) == 0);
	assert(ck_http_response_write_body(&response, body, sizeof(body) - 1U) == 0);
	assert(ck_http_response_state(&response) == CK_HTTP_RESPONSE_COMMITTED);
	assert(ck_http_response_body_length(&response) == 5U);
	assert(memcmp(ck_http_response_body(&response), body, 5U) == 0);
	assert(ck_http_response_set_status(&response, 202U) == -1);
	assert(ck_http_response_reset(&response) == -1);
	assert(ck_http_response_finish(&response) == 0);
	assert(ck_http_response_state(&response) == CK_HTTP_RESPONSE_FINISHED);
	assert(ck_http_response_finish(&response) == -1);
}

static void test_reset_before_commit(void)
{
	ck_http_response_t response;
	unsigned char output[CK_HTTP_RESPONSE_HEADER_BUFFER_BYTES];
	size_t output_length = 0;

	ck_http_response_init(&response);
	assert(ck_http_response_set_status(&response, 404U) == 0);
	assert(ck_http_response_set_content_length(&response, 0U) == 0);
	assert(ck_http_response_reset(&response) == 0);
	assert(ck_http_response_state(&response) == CK_HTTP_RESPONSE_NEW);
	assert(ck_http_response_set_status(&response, 204U) == 0);
	assert(ck_http_response_set_content_length(&response, 0U) == -1);
	assert(ck_http_response_commit(&response) == 0);
	assert(ck_http_response_finish(&response) == 0);
	assert(ck_http_response_serialize_headers(&response,
			output, sizeof(output), &output_length) == 0);
	assert(strstr((const char *)output, "Content-Length:") == NULL);
}

static void test_content_length_mismatch(void)
{
	static const unsigned char body[] = "hi";
	ck_http_response_t response;

	ck_http_response_init(&response);
	assert(ck_http_response_set_content_length(&response, 3U) == 0);
	assert(ck_http_response_write_body(&response, body, 2U) == 0);
	assert(ck_http_response_finish(&response) == -2);
	assert(ck_http_response_state(&response) == CK_HTTP_RESPONSE_FAILED);
	assert(ck_http_response_write_body(&response, body, 1U) == -1);
}

static void test_body_buffer_bound(void)
{
	static unsigned char body[CK_HTTP_RESPONSE_BODY_BUFFER_BYTES];
	static const unsigned char extra = 'x';
	ck_http_response_t response;

	memset(body, 'z', sizeof(body));
	ck_http_response_init(&response);
	assert(ck_http_response_write_body(&response, body, sizeof(body)) == 0);
	assert(ck_http_response_body_length(&response) == sizeof(body));
	assert(ck_http_response_write_body(&response, &extra, 1U) == -2);
	assert(ck_http_response_state(&response) == CK_HTTP_RESPONSE_FAILED);
}

static void test_invalid_status(void)
{
	ck_http_response_t response;

	ck_http_response_init(&response);
	assert(ck_http_response_set_status(&response, 100U) == -1);
	assert(ck_http_response_set_status(&response, 600U) == -1);
	assert(ck_http_response_commit(&response) == 0);
	assert(ck_http_response_state(&response) == CK_HTTP_RESPONSE_COMMITTED);
}

static void test_status_specific_content_semantics(void)
{
	static const unsigned char body[] = "x";
	ck_http_response_t response;
	unsigned char output[CK_HTTP_RESPONSE_HEADER_BUFFER_BYTES];
	size_t output_length = 0;

	ck_http_response_init(&response);
	assert(ck_http_response_set_status(&response, 204U) == 0);
	assert(ck_http_response_write_body(&response, body, sizeof(body) - 1U) == -2);
	assert(ck_http_response_state(&response) == CK_HTTP_RESPONSE_FAILED);

	ck_http_response_init(&response);
	assert(ck_http_response_set_content_length(&response, 0U) == 0);
	assert(ck_http_response_set_status(&response, 204U) == -1);
	assert(ck_http_response_state(&response) == CK_HTTP_RESPONSE_NEW);

	ck_http_response_init(&response);
	assert(ck_http_response_set_status(&response, 205U) == 0);
	assert(ck_http_response_write_body(&response, body, sizeof(body) - 1U) == -2);
	assert(ck_http_response_state(&response) == CK_HTTP_RESPONSE_FAILED);

	ck_http_response_init(&response);
	assert(ck_http_response_set_status(&response, 205U) == 0);
	assert(ck_http_response_commit(&response) == 0);
	assert(ck_http_response_finish(&response) == 0);
	assert(ck_http_response_serialize_headers(&response,
			output, sizeof(output), &output_length) == 0);
	assert(strstr((const char *)output, "Content-Length: 0\r\n") != NULL);

	ck_http_response_init(&response);
	assert(ck_http_response_set_status(&response, 304U) == 0);
	assert(ck_http_response_write_body(&response, body, sizeof(body) - 1U) == -2);
	assert(ck_http_response_state(&response) == CK_HTTP_RESPONSE_FAILED);

	ck_http_response_init(&response);
	assert(ck_http_response_set_status(&response, 304U) == 0);
	assert(ck_http_response_commit(&response) == 0);
	assert(ck_http_response_finish(&response) == 0);
	assert(ck_http_response_serialize_headers(&response,
			output, sizeof(output), &output_length) == 0);
	assert(strstr((const char *)output, "Content-Length:") == NULL);

	ck_http_response_init(&response);
	assert(ck_http_response_set_status(&response, 304U) == 0);
	assert(ck_http_response_set_content_length(&response, 123U) == 0);
	assert(ck_http_response_commit(&response) == 0);
	assert(ck_http_response_finish(&response) == 0);
	assert(ck_http_response_serialize_headers(&response,
			output, sizeof(output), &output_length) == 0);
	assert(strstr((const char *)output, "Content-Length: 123\r\n") != NULL);
}

static void test_header_serialization(void)
{
	static const unsigned char body[] = "hello";
	static const char expected[] =
		"HTTP/1.1 201 \r\n"
		"Content-Length: 5\r\n"
		"Connection: close\r\n"
		"\r\n";
	ck_http_response_t response;
	unsigned char output[CK_HTTP_RESPONSE_HEADER_BUFFER_BYTES];
	size_t output_length = 0;

	ck_http_response_init(&response);
	assert(ck_http_response_set_status(&response, 201U) == 0);
	assert(ck_http_response_set_content_length(&response, sizeof(body) - 1U) == 0);
	assert(ck_http_response_set_connection_close(&response, 1) == 0);
	assert(ck_http_response_write_body(&response, body, sizeof(body) - 1U) == 0);
	assert(ck_http_response_finish(&response) == 0);
	assert(ck_http_response_serialize_headers(&response,
			output, sizeof(output), &output_length) == 0);
	assert(output_length == sizeof(expected) - 1U);
	assert(memcmp(output, expected, output_length) == 0);
}

static void test_head_representation_length(void)
{
	static const unsigned char representation[] = "representation";
	ck_http_response_t response;
	unsigned char output[CK_HTTP_RESPONSE_HEADER_BUFFER_BYTES];
	size_t output_length = 0;

	/* An application may know the selected representation length without
	 * staging the representation body for a HEAD response. */
	ck_http_response_init(&response);
	assert(ck_http_response_set_content_length(&response, 123U) == 0);
	assert(ck_http_response_commit(&response) == 0);
	assert(ck_http_response_finish_head(&response) == 0);
	assert(ck_http_response_state(&response) == CK_HTTP_RESPONSE_FINISHED);
	assert(ck_http_response_body_length(&response) == 0U);
	assert(response.content_length == 123U);
	assert(ck_http_response_serialize_headers(&response,
			output, sizeof(output), &output_length) == 0);
	assert(strstr((const char *)output, "Content-Length: 123\r\n") != NULL);

	/* If representation bytes were staged to determine their size, finalization
	 * derives the length and exposes zero body length; the fixed staging array
	 * remains private transaction storage and is not cleared. */
	ck_http_response_init(&response);
	assert(ck_http_response_write_body(&response, representation,
			sizeof(representation) - 1U) == 0);
	assert(ck_http_response_finish_head(&response) == 0);
	assert(response.content_length == sizeof(representation) - 1U);
	assert(response.head_response == 1);
	assert(ck_http_response_body_length(&response) == 0U);

	ck_http_response_init(&response);
	assert(ck_http_response_set_content_length(&response, 4U) == 0);
	assert(ck_http_response_write_body(&response, representation, 3U) == 0);
	assert(ck_http_response_finish_head(&response) == -2);
	assert(ck_http_response_state(&response) == CK_HTTP_RESPONSE_FAILED);
	/* Unknown representation length is not equivalent to known length zero. */
	ck_http_response_init(&response);
	assert(ck_http_response_commit(&response) == 0);
	assert(ck_http_response_finish_head(&response) == 0);
	assert(ck_http_response_body_length(&response) == 0U);
	assert(ck_http_response_serialize_headers(&response,
			output, sizeof(output), &output_length) == 0);
	assert(strstr((const char *)output, "Content-Length:") == NULL);

	/* An explicit zero represents a known-empty selected representation. */
	ck_http_response_init(&response);
	assert(ck_http_response_set_content_length(&response, 0U) == 0);
	assert(ck_http_response_commit(&response) == 0);
	assert(ck_http_response_finish_head(&response) == 0);
	assert(ck_http_response_serialize_headers(&response,
			output, sizeof(output), &output_length) == 0);
	assert(strstr((const char *)output, "Content-Length: 0\r\n") != NULL);
}

static void test_head_status_specific_lengths(void)
{
	ck_http_response_t response;
	unsigned char output[CK_HTTP_RESPONSE_HEADER_BUFFER_BYTES];
	size_t output_length = 0;

	ck_http_response_init(&response);
	assert(ck_http_response_set_status(&response, 204U) == 0);
	assert(ck_http_response_commit(&response) == 0);
	assert(ck_http_response_finish_head(&response) == 0);
	assert(ck_http_response_serialize_headers(&response,
			output, sizeof(output), &output_length) == 0);
	assert(strstr((const char *)output, "Content-Length:") == NULL);

	ck_http_response_init(&response);
	assert(ck_http_response_set_status(&response, 205U) == 0);
	assert(ck_http_response_commit(&response) == 0);
	assert(ck_http_response_finish_head(&response) == 0);
	assert(ck_http_response_serialize_headers(&response,
			output, sizeof(output), &output_length) == 0);
	assert(strstr((const char *)output, "Content-Length: 0\r\n") != NULL);

	ck_http_response_init(&response);
	assert(ck_http_response_set_status(&response, 205U) == 0);
	assert(ck_http_response_set_content_length(&response, 1U) == 0);
	assert(ck_http_response_commit(&response) == 0);
	assert(ck_http_response_finish_head(&response) == -2);
	assert(ck_http_response_state(&response) == CK_HTTP_RESPONSE_FAILED);

	ck_http_response_init(&response);
	assert(ck_http_response_set_status(&response, 304U) == 0);
	assert(ck_http_response_set_content_length(&response, 123U) == 0);
	assert(ck_http_response_commit(&response) == 0);
	assert(ck_http_response_finish_head(&response) == 0);
	assert(ck_http_response_serialize_headers(&response,
			output, sizeof(output), &output_length) == 0);
	assert(strstr((const char *)output, "Content-Length: 123\r\n") != NULL);

	ck_http_response_init(&response);
	assert(ck_http_response_set_status(&response, 304U) == 0);
	assert(ck_http_response_commit(&response) == 0);
	assert(ck_http_response_finish_head(&response) == 0);
	assert(ck_http_response_serialize_headers(&response,
			output, sizeof(output), &output_length) == 0);
	assert(strstr((const char *)output, "Content-Length:") == NULL);
}

static void test_force_connection_close_override(void)
{
	ck_http_response_t response;
	unsigned char output[CK_HTTP_RESPONSE_HEADER_BUFFER_BYTES];
	size_t output_length = 0;

	ck_http_response_init(&response);
	assert(ck_http_response_commit(&response) == 0);
	assert(ck_http_response_finish(&response) == 0);
	assert(response.connection_close == 0);
	assert(ck_http_response_serialize_headers(&response,
			output, sizeof(output), &output_length) == 0);
	assert(strstr((const char *)output, "Content-Length: 0\r\n") != NULL);
	assert(ck_http_response_serialize_headers_with_close(&response, 1,
			output, sizeof(output), &output_length) == 0);
	assert(strstr((const char *)output, "Connection: close\r\n") != NULL);
	assert(response.connection_close == 0);
	assert(ck_http_response_serialize_headers_with_close(&response, 2,
			output, sizeof(output), &output_length) == -1);
	assert(ck_http_response_serialize_headers(&response,
			output, sizeof(output), &output_length) == 0);
	assert(strstr((const char *)output, "Connection: close") == NULL);
}

int main(void)
{
	test_response_lifecycle();
	test_reset_before_commit();
	test_content_length_mismatch();
	test_body_buffer_bound();
	test_invalid_status();
	test_status_specific_content_semantics();
	test_header_serialization();
	test_head_representation_length();
	test_head_status_specific_lengths();
	test_force_connection_close_override();
	return 0;
}
