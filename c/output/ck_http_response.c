#include "ck_http_response.h"

#include <stdio.h>
#include <string.h>

static int ck_http_response_valid_status(uint16_t status)
{
	return status >= 200U && status <= 599U;
}

static int ck_http_response_status_forbids_body(uint16_t status)
{
	return status == 204U || status == 205U || status == 304U;
}

static void ck_http_response_fail(ck_http_response_t *response)
{
	response->state = CK_HTTP_RESPONSE_FAILED;
}

void ck_http_response_init(ck_http_response_t *response)
{
	if (response == NULL)
	{
		return;
	}

	memset(response, 0, sizeof(*response));
	response->state = CK_HTTP_RESPONSE_NEW;
	response->status = 500U;
}

ck_http_response_state_t ck_http_response_state(
	const ck_http_response_t *response)
{
	if (response == NULL)
	{
		return CK_HTTP_RESPONSE_FAILED;
	}
	return response->state;
}

int ck_http_response_set_status(ck_http_response_t *response,
	uint16_t status)
{
	if (response == NULL || !ck_http_response_valid_status(status)
			|| response->state != CK_HTTP_RESPONSE_NEW
			|| (status == 204U && response->content_length_set))
	{
		return -1;
	}

	response->status = status;
	return 0;
}

int ck_http_response_set_content_length(ck_http_response_t *response,
	uint64_t content_length)
{
	if (response == NULL || response->state != CK_HTTP_RESPONSE_NEW
			|| response->status == 204U || content_length > SIZE_MAX)
	{
		return -1;
	}

	response->content_length = content_length;
	response->content_length_set = 1;
	return 0;
}

int ck_http_response_set_connection_close(ck_http_response_t *response,
	int enabled)
{
	if (response == NULL || response->state != CK_HTTP_RESPONSE_NEW
			|| (enabled != 0 && enabled != 1))
	{
		return -1;
	}

	response->connection_close = enabled;
	return 0;
}

int ck_http_response_reset(ck_http_response_t *response)
{
	if (response == NULL || response->state != CK_HTTP_RESPONSE_NEW)
	{
		return -1;
	}

	response->status = 500U;
	response->content_length = 0;
	response->content_length_set = 0;
	response->connection_close = 0;
	response->head_response = 0;
	response->body_length = 0;
	return 0;
}

int ck_http_response_write_body(ck_http_response_t *response,
	const unsigned char *data,
	size_t length)
{
	if (response == NULL || (data == NULL && length != 0)
			|| (response->state != CK_HTTP_RESPONSE_NEW
				&& response->state != CK_HTTP_RESPONSE_COMMITTED))
	{
		return -1;
	}
	if (length != 0 && ck_http_response_status_forbids_body(response->status))
	{
		ck_http_response_fail(response);
		return -2;
	}

	if (response->state == CK_HTTP_RESPONSE_NEW
			&& ck_http_response_commit(response) != 0)
	{
		return -1;
	}

	if (length > sizeof(response->body) - response->body_length)
	{
		ck_http_response_fail(response);
		return -2;
	}

	if (length != 0)
	{
		memcpy(response->body + response->body_length, data, length);
		response->body_length += length;
	}
	return 0;
}

int ck_http_response_commit(ck_http_response_t *response)
{
	if (response == NULL || response->state != CK_HTTP_RESPONSE_NEW
			|| !ck_http_response_valid_status(response->status)
			|| (response->status == 204U && response->content_length_set))
	{
		return -1;
	}

	response->state = CK_HTTP_RESPONSE_COMMITTED;
	return 0;
}

int ck_http_response_finish(ck_http_response_t *response)
{
	if (response == NULL || response->state != CK_HTTP_RESPONSE_COMMITTED)
	{
		return -1;
	}

	if ((ck_http_response_status_forbids_body(response->status)
			&& response->body_length != 0U)
			|| (response->status == 204U && response->content_length_set)
			|| (response->status != 304U && response->content_length_set
				&& response->body_length != response->content_length))
	{
		ck_http_response_fail(response);
		return -2;
	}

	response->state = CK_HTTP_RESPONSE_FINISHED;
	return 0;
}

int ck_http_response_finish_head(ck_http_response_t *response)
{
	if (response == NULL || response->state != CK_HTTP_RESPONSE_COMMITTED)
	{
		return -1;
	}

	if (!ck_http_response_valid_status(response->status)
			|| (ck_http_response_status_forbids_body(response->status)
					&& response->body_length != 0U)
			|| (response->status == 204U && response->content_length_set)
			|| (response->status == 205U && response->content_length_set
					&& response->content_length != 0U)
			|| response->body_length > sizeof(response->body)
			|| response->head_response != 0
			|| (response->content_length_set
					&& response->content_length > SIZE_MAX)
			|| (response->status != 204U && response->status != 205U
					&& response->status != 304U
					&& response->content_length_set
					&& response->body_length != 0U
					&& response->body_length != response->content_length))
	{
		ck_http_response_fail(response);
		return -2;
	}

	if (response->status == 205U && !response->content_length_set)
	{
		response->content_length = 0;
		response->content_length_set = 1;
	}
	else if (response->status != 204U && response->status != 304U
			&& !response->content_length_set && response->body_length != 0U)
	{
		response->content_length = (uint64_t)response->body_length;
		response->content_length_set = 1;
	}

	/* HEAD sends representation metadata, never the staged representation. */
	response->head_response = 1;
	response->body_length = 0;
	response->state = CK_HTTP_RESPONSE_FINISHED;
	return 0;
}

int ck_http_response_serialize_headers_with_close(
	const ck_http_response_t *response,
	int force_connection_close,
	unsigned char *output,
	size_t capacity,
	size_t *output_length)
{
	int length;
	int connection_close;
	uint64_t content_length;

	if (response == NULL || output == NULL || output_length == NULL
			|| capacity == 0 || response->state != CK_HTTP_RESPONSE_FINISHED
			|| (force_connection_close != 0 && force_connection_close != 1)
			|| (response->head_response != 0 && response->head_response != 1))
	{
		return -1;
	}

	if ((ck_http_response_status_forbids_body(response->status)
			&& response->body_length != 0U)
			|| (response->status == 204U && response->content_length_set))
	{
		return -1;
	}
	connection_close = response->connection_close || force_connection_close;
	if (response->status == 204U
			|| (response->status == 304U && !response->content_length_set)
			|| (response->head_response && !response->content_length_set))
	{
		length = snprintf((char *)output, capacity,
				"HTTP/1.1 %03u \r\n%s\r\n",
				(unsigned int)response->status,
				connection_close ? "Connection: close\r\n" : "");
	}
	else
	{
		content_length = response->content_length_set
				? response->content_length : (uint64_t)response->body_length;
		if (content_length > SIZE_MAX)
		{
			return -1;
		}
		length = snprintf((char *)output, capacity,
				"HTTP/1.1 %03u \r\nContent-Length: %llu\r\n%s\r\n",
				(unsigned int)response->status,
				(unsigned long long)content_length,
				connection_close ? "Connection: close\r\n" : "");
	}
	if (length < 0 || (size_t)length >= capacity)
	{
		return -2;
	}

	*output_length = (size_t)length;
	return 0;
}

int ck_http_response_serialize_headers(
	const ck_http_response_t *response,
	unsigned char *output,
	size_t capacity,
	size_t *output_length)
{
	return ck_http_response_serialize_headers_with_close(response, 0,
			output, capacity, output_length);
}

const unsigned char *ck_http_response_body(
	const ck_http_response_t *response)
{
	return response == NULL ? NULL : response->body;
}

size_t ck_http_response_body_length(
	const ck_http_response_t *response)
{
	return response == NULL ? 0 : response->body_length;
}
