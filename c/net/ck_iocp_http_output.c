#include "ck_iocp_http_output.h"

#include <string.h>

void ck_net_http_output_init(ck_net_http_output_t *output)
{
	if (output == NULL)
	{
		return;
	}
	memset(output, 0, sizeof(*output));
	InterlockedExchange(&output->state, CK_NET_HTTP_OUTPUT_IDLE);
}

int ck_net_http_output_prepare(ck_net_http_output_t *output,
	const ck_http_response_t *response)
{
	size_t header_length = 0;
	size_t body_length;

	if (output == NULL || response == NULL
			|| ck_http_response_state(response) != CK_HTTP_RESPONSE_FINISHED
			|| InterlockedCompareExchange(&output->state,
				CK_NET_HTTP_OUTPUT_PREPARING,
				CK_NET_HTTP_OUTPUT_IDLE) != CK_NET_HTTP_OUTPUT_IDLE)
	{
		return -ERROR_INVALID_PARAMETER;
	}
	if (ck_http_response_serialize_headers(response, output->buffer,
			CK_HTTP_RESPONSE_HEADER_BUFFER_BYTES, &header_length) != 0)
	{
		InterlockedExchange(&output->error, ERROR_INVALID_DATA);
		InterlockedExchange(&output->state, CK_NET_HTTP_OUTPUT_FAILED);
		return -ERROR_INVALID_DATA;
	}

	body_length = ck_http_response_body_length(response);
	if (header_length > sizeof(output->buffer)
			|| body_length > sizeof(output->buffer) - header_length
			|| header_length + body_length > CK_NET_MAX_SEND_SIZE)
	{
		InterlockedExchange(&output->error, ERROR_BUFFER_OVERFLOW);
		InterlockedExchange(&output->state, CK_NET_HTTP_OUTPUT_FAILED);
		return -ERROR_BUFFER_OVERFLOW;
	}
	if (body_length != 0)
	{
		memcpy(output->buffer + header_length,
				ck_http_response_body(response), body_length);
	}
	output->buffer_length = header_length + body_length;
	InterlockedExchange(&output->close_after_send,
			response->connection_close);
	InterlockedExchange(&output->state, CK_NET_HTTP_OUTPUT_PREPARED);
	return 0;
}

int ck_net_http_output_submit(ck_net_http_output_t *output,
	ck_net_connection_t *connection, const ck_request_t *request)
{
	int result;

	if (output == NULL || connection == NULL || !connection->initialized
			|| request == NULL || connection->generation <= 0
			|| output->buffer_length == 0
			|| InterlockedCompareExchange(&output->state,
				CK_NET_HTTP_OUTPUT_BINDING,
				CK_NET_HTTP_OUTPUT_PREPARED) != CK_NET_HTTP_OUTPUT_PREPARED)
	{
		return -ERROR_INVALID_PARAMETER;
	}
	if (ck_request_state(request) != CK_REQUEST_RUNNING
			|| request->connection_generation != (uint64_t)connection->generation
			|| request->descriptor.request_id == 0)
	{
		InterlockedExchange(&output->state, CK_NET_HTTP_OUTPUT_PREPARED);
		return -ERROR_INVALID_DATA;
	}
	output->connection_generation = connection->generation;
	output->request_identity.request_id = request->descriptor.request_id;
	output->request_identity.owner_token = request->descriptor.owner_token;
	output->request_identity.lifetime_token = request->descriptor.lifetime_token;
	InterlockedExchange(&output->state, CK_NET_HTTP_OUTPUT_SUBMITTED);
	result = ck_net_connection_post_send(connection, &output->request_identity,
			output->buffer, output->buffer_length);
	if (result < 0)
	{
		InterlockedExchange(&output->error, (LONG)(-result));
		InterlockedExchange(&output->state, CK_NET_HTTP_OUTPUT_FAILED);
	}
	return result;
}

int ck_net_http_output_accept_result(ck_net_http_output_t *output,
	ck_net_io_result_t *result)
{
	if (output == NULL || result == NULL || result->operation == NULL
			|| result->kind != CK_NET_OPERATION_SEND)
	{
		return -ERROR_INVALID_PARAMETER;
	}
	if (InterlockedCompareExchange(&output->state, 0, 0)
			!= CK_NET_HTTP_OUTPUT_SUBMITTED)
	{
		return -ERROR_INVALID_PARAMETER;
	}
	if (output->connection_generation <= 0
			|| result->connection_generation != output->connection_generation
			|| result->request_id != output->request_identity.request_id
			|| result->owner_token != output->request_identity.owner_token
			|| result->lifetime_token != output->request_identity.lifetime_token)
	{
		return -ERROR_INVALID_DATA;
	}
	if (InterlockedCompareExchange(&output->state,
			CK_NET_HTTP_OUTPUT_COMPLETING,
			CK_NET_HTTP_OUTPUT_SUBMITTED) != CK_NET_HTTP_OUTPUT_SUBMITTED)
	{
		return -ERROR_INVALID_PARAMETER;
	}

	InterlockedExchange(&output->partial_completions,
			(LONG)result->partial_completions);
	if (result->error != ERROR_SUCCESS)
	{
		InterlockedExchange(&output->error, (LONG)result->error);
		InterlockedExchange(&output->state, CK_NET_HTTP_OUTPUT_FAILED);
	}
	else if (result->bytes_transferred != output->buffer_length)
	{
		InterlockedExchange(&output->error, ERROR_INVALID_DATA);
		InterlockedExchange(&output->state, CK_NET_HTTP_OUTPUT_FAILED);
	}
	else
	{
		InterlockedExchange(&output->error, ERROR_SUCCESS);
		InterlockedExchange(&output->state, CK_NET_HTTP_OUTPUT_SENT);
	}
	ck_net_io_result_release(result);
	return 0;
}

ck_net_http_output_state_t ck_net_http_output_state(
	const ck_net_http_output_t *output)
{
	return output == NULL ? CK_NET_HTTP_OUTPUT_FAILED
			: (ck_net_http_output_state_t)InterlockedCompareExchange(
					(volatile LONG *)&output->state, 0, 0);
}

DWORD ck_net_http_output_error(const ck_net_http_output_t *output)
{
	return output == NULL ? ERROR_INVALID_PARAMETER
			: (DWORD)InterlockedCompareExchange(
					(volatile LONG *)&output->error, 0, 0);
}

DWORD ck_net_http_output_partial_completions(
	const ck_net_http_output_t *output)
{
	return output == NULL ? 0 : (DWORD)InterlockedCompareExchange(
				(volatile LONG *)&output->partial_completions, 0, 0);
}

int ck_net_http_output_close_after_send(const ck_net_http_output_t *output)
{
	return output == NULL ? 0 : (int)InterlockedCompareExchange(
				(volatile LONG *)&output->close_after_send, 0, 0);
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
