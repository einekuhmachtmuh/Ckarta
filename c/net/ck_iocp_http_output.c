#include "ck_iocp_http_output.h"

#include <string.h>

void ck_net_http_output_init(ck_net_http_output_t *output)
{
	if (output == NULL)
	{
		return;
	}
	memset(output, 0, sizeof(*output));
	output->state = CK_NET_HTTP_OUTPUT_IDLE;
}

int ck_net_http_output_prepare(ck_net_http_output_t *output,
	const ck_http_response_t *response)
{
	size_t header_length = 0;
	size_t body_length;

	if (output == NULL || response == NULL
			|| output->state != CK_NET_HTTP_OUTPUT_IDLE
			|| ck_http_response_state(response) != CK_HTTP_RESPONSE_FINISHED)
	{
		return -ERROR_INVALID_PARAMETER;
	}
	if (ck_http_response_serialize_headers(response, output->buffer,
			CK_HTTP_RESPONSE_HEADER_BUFFER_BYTES, &header_length) != 0)
	{
		output->error = ERROR_INVALID_DATA;
		output->state = CK_NET_HTTP_OUTPUT_FAILED;
		return -ERROR_INVALID_DATA;
	}

	body_length = ck_http_response_body_length(response);
	if (header_length > sizeof(output->buffer)
			|| body_length > sizeof(output->buffer) - header_length
			|| header_length + body_length > CK_NET_MAX_SEND_SIZE)
	{
		output->error = ERROR_BUFFER_OVERFLOW;
		output->state = CK_NET_HTTP_OUTPUT_FAILED;
		return -ERROR_BUFFER_OVERFLOW;
	}
	if (body_length != 0)
	{
		memcpy(output->buffer + header_length,
				ck_http_response_body(response), body_length);
	}
	output->buffer_length = header_length + body_length;
	output->close_after_send = response->connection_close;
	output->state = CK_NET_HTTP_OUTPUT_PREPARED;
	return 0;
}

int ck_net_http_output_submit(ck_net_http_output_t *output,
	ck_net_connection_t *connection)
{
	int result;

	if (output == NULL || connection == NULL
			|| output->state != CK_NET_HTTP_OUTPUT_PREPARED
			|| output->buffer_length == 0)
	{
		return -ERROR_INVALID_PARAMETER;
	}
	result = ck_net_connection_post_send(connection, output->buffer,
			output->buffer_length);
	if (result < 0)
	{
		output->error = (DWORD)(-result);
		output->state = CK_NET_HTTP_OUTPUT_FAILED;
		return result;
	}
	output->state = CK_NET_HTTP_OUTPUT_SUBMITTED;
	return result;
}

int ck_net_http_output_accept_result(ck_net_http_output_t *output,
	ck_net_io_result_t *result)
{
	if (output == NULL || result == NULL
			|| output->state != CK_NET_HTTP_OUTPUT_SUBMITTED
			|| result->operation == NULL
			|| result->kind != CK_NET_OPERATION_SEND)
	{
		return -ERROR_INVALID_PARAMETER;
	}

	output->partial_completions = result->partial_completions;
	if (result->error != ERROR_SUCCESS)
	{
		output->error = result->error;
		output->state = CK_NET_HTTP_OUTPUT_FAILED;
	}
	else if (result->bytes_transferred != output->buffer_length)
	{
		output->error = ERROR_INVALID_DATA;
		output->state = CK_NET_HTTP_OUTPUT_FAILED;
	}
	else
	{
		output->error = ERROR_SUCCESS;
		output->state = CK_NET_HTTP_OUTPUT_SENT;
	}
	ck_net_io_result_release(result);
	return 0;
}

ck_net_http_output_state_t ck_net_http_output_state(
	const ck_net_http_output_t *output)
{
	return output == NULL ? CK_NET_HTTP_OUTPUT_FAILED : output->state;
}

DWORD ck_net_http_output_error(const ck_net_http_output_t *output)
{
	return output == NULL ? ERROR_INVALID_PARAMETER : output->error;
}

DWORD ck_net_http_output_partial_completions(
	const ck_net_http_output_t *output)
{
	return output == NULL ? 0 : output->partial_completions;
}

int ck_net_http_output_close_after_send(const ck_net_http_output_t *output)
{
	return output == NULL ? 0 : output->close_after_send;
}

const unsigned char *ck_net_http_output_bytes(
	const ck_net_http_output_t *output)
{
	return output == NULL ? NULL : output->buffer;
}

size_t ck_net_http_output_length(const ck_net_http_output_t *output)
{
	return output == NULL ? 0 : output->buffer_length;
}
