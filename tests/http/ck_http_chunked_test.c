#include "../../c/http/ck_http_chunked.h"

#include <assert.h>
#include <string.h>

static void feed_all_at_small_splits(const char *input, size_t length,
	ck_http_chunked_decoder_t *decoder)
{
	size_t offset = 0;
	unsigned char received[64] = {0};
	size_t received_length = 0;

	while (offset < length)
	{
		size_t feed_length = length - offset;
		size_t consumed;
		const unsigned char *body;
		size_t body_length;
		ck_http_chunked_result_t result;

		if (feed_length > 4)
		{
			feed_length = 4;
		}
		result = ck_http_chunked_feed(decoder, input + offset, feed_length,
			&consumed, &body, &body_length);
		assert(consumed <= feed_length);
		if (body_length != 0)
		{
			assert(body != NULL);
			assert(received_length + body_length <= sizeof(received));
			memcpy(received + received_length, body, body_length);
			received_length += body_length;
		}
		assert(result != CK_HTTP_CHUNKED_BAD_REQUEST);
		assert(result != CK_HTTP_CHUNKED_TOO_LARGE);
		if (consumed == 0)
		{
			assert(feed_length < length - offset);
			feed_length = length - offset;
			result = ck_http_chunked_feed(decoder, input + offset, feed_length,
				&consumed, &body, &body_length);
			assert(consumed > 0);
			assert(result != CK_HTTP_CHUNKED_BAD_REQUEST);
			assert(result != CK_HTTP_CHUNKED_TOO_LARGE);
			if (body_length != 0)
			{
				assert(body != NULL);
				assert(received_length + body_length <= sizeof(received));
				memcpy(received + received_length, body, body_length);
				received_length += body_length;
			}
		}
		offset += consumed;
	}

	if (ck_http_chunked_state(decoder) != CK_HTTP_CHUNKED_DONE)
	{
		size_t consumed;
		const unsigned char *body;
		size_t body_length;
		ck_http_chunked_result_t result = ck_http_chunked_feed(
				decoder, NULL, 0, &consumed, &body, &body_length);
		assert(consumed == 0);
		assert(body == NULL);
		assert(body_length == 0);
		assert(result == CK_HTTP_CHUNKED_INCOMPLETE);
	}

	assert(ck_http_chunked_state(decoder) == CK_HTTP_CHUNKED_DONE);
	assert(received_length == strlen("Wikipedia"));
	assert(memcmp(received, "Wikipedia", received_length) == 0);
	assert(ck_http_chunked_total_decoded(decoder) == received_length);
}

static void test_incremental_chunked_body(void)
{
	const char input[] =
		"4\r\nWiki\r\n"
		"5;foo=bar\r\npedia\r\n"
		"0\r\n"
		"X-Trailer: yes\r\n"
		"\r\n";
	ck_http_chunked_decoder_t decoder;

	ck_http_chunked_init(&decoder);
	feed_all_at_small_splits(input, strlen(input), &decoder);
}

static void test_chunk_size_overflow(void)
{
	const char input[] = "FFFFFFFFFFFFFFFFF\r\n";
	ck_http_chunked_decoder_t decoder;
	size_t consumed;
	const unsigned char *body;
	size_t body_length;

	ck_http_chunked_init(&decoder);
	assert(ck_http_chunked_feed(&decoder, input, strlen(input), &consumed,
		&body, &body_length) == CK_HTTP_CHUNKED_BAD_REQUEST);
}

static void test_missing_data_crlf_rejected(void)
{
	const char input[] = "1\n";
	ck_http_chunked_decoder_t decoder;
	size_t consumed;
	const unsigned char *body;
	size_t body_length;

	ck_http_chunked_init(&decoder);
	assert(ck_http_chunked_feed(&decoder, input, strlen(input), &consumed,
		&body, &body_length) == CK_HTTP_CHUNKED_BAD_REQUEST);
}

static void test_truncated_chunk_data(void)
{
	const char input[] = "5\r\nabc";
	ck_http_chunked_decoder_t decoder;
	size_t consumed;
	const unsigned char *body;
	size_t body_length;

	ck_http_chunked_init(&decoder);
	assert(ck_http_chunked_feed(&decoder, input, strlen(input), &consumed,
		&body, &body_length) == CK_HTTP_CHUNKED_DATA);
	assert(body_length == 3);
	assert(ck_http_chunked_state(&decoder) == CK_HTTP_CHUNKED_DATA_STATE);
}


static ck_http_chunked_result_t feed_one(const void *data,size_t length,
	ck_http_chunked_decoder_t *decoder,size_t *consumed)
{
	const unsigned char *body;size_t body_length;
	return ck_http_chunked_feed(decoder,data,length,consumed,&body,&body_length);
}
static void expect_chunked_bad(const char *input)
{
	ck_http_chunked_decoder_t decoder;size_t consumed=0;
	ck_http_chunked_init(&decoder);
	assert(feed_one(input,strlen(input),&decoder,&consumed)==CK_HTTP_CHUNKED_BAD_REQUEST);
}
static void test_chunk_extensions_are_grammatical(void)
{
	expect_chunked_bad("1;=x\r\na\r\n0\r\n\r\n");
	expect_chunked_bad("1;foo=\r\na\r\n0\r\n\r\n");
	expect_chunked_bad("1;foo=\"unterminated\r\na\r\n0\r\n\r\n");
	expect_chunked_bad("1;foo=bar,baz\r\na\r\n0\r\n\r\n");
	expect_chunked_bad("+1\r\na\r\n0\r\n\r\n");
	expect_chunked_bad(" 1\r\na\r\n0\r\n\r\n");
	{
		const char valid[]="1;foo=\"a,b\\\"c\";flag\r\na\r\n0\r\n\r\n";
		ck_http_chunked_decoder_t decoder;size_t consumed=0;
		const unsigned char *body;size_t body_length;
		ck_http_chunked_init(&decoder);
		assert(ck_http_chunked_feed(&decoder,valid,sizeof(valid)-1,&consumed,
				&body,&body_length)==CK_HTTP_CHUNKED_DATA);
		assert(body_length==1&&body[0]=='a');
	}
}
static void test_chunk_data_crlf_and_last_chunk_crlf(void)
{
	ck_http_chunked_decoder_t decoder;size_t consumed=0;
	const unsigned char *body;size_t body_length;
	ck_http_chunked_init(&decoder);
	assert(ck_http_chunked_feed(&decoder,"1\r\naX",5,&consumed,
			&body,&body_length)==CK_HTTP_CHUNKED_DATA);
	assert(body_length==1&&body[0]=='a');
	assert(ck_http_chunked_feed(&decoder,"X",1,&consumed,&body,&body_length)
			==CK_HTTP_CHUNKED_BAD_REQUEST);

	ck_http_chunked_init(&decoder);
	assert(ck_http_chunked_feed(&decoder,"0\r\n",3,&consumed,&body,&body_length)
			==CK_HTTP_CHUNKED_INCOMPLETE);
	assert(ck_http_chunked_state(&decoder)==CK_HTTP_CHUNKED_TRAILERS);
	assert(ck_http_chunked_feed(&decoder,"\r",1,&consumed,&body,&body_length)
			==CK_HTTP_CHUNKED_INCOMPLETE);
	assert(ck_http_chunked_feed(&decoder,"\r\n",2,&consumed,&body,&body_length)
			==CK_HTTP_CHUNKED_COMPLETE);
}
static void test_trailer_controls_and_colon_whitespace(void)
{
	expect_chunked_bad("0\r\nBad Name: x\r\n\r\n");
	expect_chunked_bad("0\r\nX: a\x01""b\r\n\r\n");
	{
		const unsigned char invalid[]="0\r\nX: a\0b\r\n\r\n";
		ck_http_chunked_decoder_t decoder;size_t consumed=0;
		ck_http_chunked_init(&decoder);
		assert(feed_one(invalid,sizeof(invalid)-1,&decoder,&consumed)
				==CK_HTTP_CHUNKED_BAD_REQUEST);
	}
}

static void build_trailer_limit_input(unsigned char *input,
		size_t second_line_length, size_t *input_length)
{
	size_t position = 0;
	size_t first_line_length = CK_HTTP_CHUNKED_MAX_LINE - 1U;

	memcpy(input + position, "0\r\n", 3U);
	position += 3U;
	input[position] = 'X';
	input[position + 1U] = ':';
	input[position + 2U] = ' ';
	memset(input + position + 3U, 'a', first_line_length - 3U);
	position += first_line_length;
	memcpy(input + position, "\r\n", 2U);
	position += 2U;
	input[position] = 'Y';
	input[position + 1U] = ':';
	input[position + 2U] = ' ';
	memset(input + position + 3U, 'b', second_line_length - 3U);
	position += second_line_length;
	memcpy(input + position, "\r\n\r\n", 4U);
	position += 4U;
	*input_length = position;
}

static void test_trailer_byte_limit_is_exact(void)
{
	unsigned char input[CK_HTTP_CHUNKED_MAX_TRAILER_BYTES + 4U];
	ck_http_chunked_decoder_t decoder;
	size_t input_length = 0;
	size_t consumed = 0;

	build_trailer_limit_input(input, CK_HTTP_CHUNKED_MAX_TRAILER_BYTES
			- (CK_HTTP_CHUNKED_MAX_LINE - 1U) - 6U, &input_length);
	assert(input_length == CK_HTTP_CHUNKED_MAX_TRAILER_BYTES + 3U);
	ck_http_chunked_init(&decoder);
	assert(feed_one(input, input_length, &decoder, &consumed)
			== CK_HTTP_CHUNKED_COMPLETE);
	assert(consumed == input_length);
	assert(ck_http_chunked_state(&decoder) == CK_HTTP_CHUNKED_DONE);

	build_trailer_limit_input(input, CK_HTTP_CHUNKED_MAX_TRAILER_BYTES
			- (CK_HTTP_CHUNKED_MAX_LINE - 1U) - 5U, &input_length);
	assert(input_length == CK_HTTP_CHUNKED_MAX_TRAILER_BYTES + 4U);
	ck_http_chunked_init(&decoder);
	assert(feed_one(input, input_length, &decoder, &consumed)
			== CK_HTTP_CHUNKED_TOO_LARGE);
	assert(ck_http_chunked_state(&decoder) == CK_HTTP_CHUNKED_FAILED);
}

static void test_decoder_failure_is_terminal(void)
{
	ck_http_chunked_decoder_t decoder;
	size_t consumed = 0;
	const unsigned char *body = NULL;
	size_t body_length = 0;
	static const char invalid[] = "x\r\n";
	static const char valid[] = "1\r\na\r\n0\r\n\r\n";

	ck_http_chunked_init(&decoder);
	assert(ck_http_chunked_feed(&decoder, invalid, sizeof(invalid) - 1,
			&consumed, &body, &body_length) == CK_HTTP_CHUNKED_BAD_REQUEST);
	assert(ck_http_chunked_state(&decoder) == CK_HTTP_CHUNKED_FAILED);
	assert(body == NULL && body_length == 0);

	consumed = 99;
	assert(ck_http_chunked_feed(&decoder, valid, sizeof(valid) - 1,
			&consumed, &body, &body_length) == CK_HTTP_CHUNKED_BAD_REQUEST);
	assert(consumed == 0);
	assert(body == NULL && body_length == 0);
	assert(ck_http_chunked_state(&decoder) == CK_HTTP_CHUNKED_FAILED);
}


int main(void)
{
	test_incremental_chunked_body();
	test_chunk_size_overflow();
	test_missing_data_crlf_rejected();
	test_truncated_chunk_data();
	test_chunk_extensions_are_grammatical();
	test_chunk_data_crlf_and_last_chunk_crlf();
	test_trailer_controls_and_colon_whitespace();
	test_trailer_byte_limit_is_exact();
	test_decoder_failure_is_terminal();
			return 0;
}
