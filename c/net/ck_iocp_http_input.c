#include "ck_iocp_http_input.h"

#include <string.h>

static ck_net_http_input_event_t ck_net_http_input_fail(
	ck_net_http_input_t *reader, ck_net_http_input_event_t event)
{
	reader->terminal = 1;
	reader->terminal_event = event;
	return event;
}

int ck_net_http_input_init(ck_net_http_input_t *reader,
		const ck_net_connection_t *connection)
{
	if (reader == NULL || connection == NULL || !connection->initialized
			|| connection->generation <= 0)
	{
		return -ERROR_INVALID_PARAMETER;
	}
	memset(reader, 0, sizeof(*reader));
	reader->connection_generation = connection->generation;
	ck_http_input_init(&reader->input);
	return 0;
}

int ck_net_http_input_accept_receive(ck_net_http_input_t *reader,
	ck_net_io_result_t *result)
{
	size_t carry_length;
	DWORD transferred;

	if (reader == NULL || result == NULL || result->operation == NULL
			|| result->kind != CK_NET_OPERATION_RECEIVE)
	{
		return -ERROR_INVALID_PARAMETER;
	}
	if (reader->connection_generation <= 0
			|| result->connection_generation != reader->connection_generation)
	{
		return -ERROR_INVALID_DATA;
	}
	if (reader->terminal || reader->body_pending || reader->peer_eof
			|| reader->transport_failed || ck_http_input_complete(&reader->input))
	{
		return -ERROR_BUSY;
	}
	if (reader->buffer_offset > reader->buffer_length)
	{
		return -ERROR_INVALID_DATA;
	}

	carry_length = reader->buffer_length - reader->buffer_offset;
	if (carry_length > 1U || (carry_length == 1U
			&& reader->buffer[reader->buffer_offset] != '\r'))
	{
		return -ERROR_INVALID_DATA;
	}

	if (result->error != ERROR_SUCCESS)
	{
		if (result->bytes_transferred != 0)
		{
			return -ERROR_INVALID_DATA;
		}
		reader->transport_error = result->error;
		reader->transport_failed = 1;
		ck_net_io_result_release(result);
		return 0;
	}

	if (result->peer_eof)
	{
		if (result->bytes_transferred != 0)
		{
			return -ERROR_INVALID_DATA;
		}
		reader->buffer_length = carry_length;
		reader->buffer_offset = 0;
		if (carry_length != 0)
		{
			reader->buffer[0] = '\r';
		}
		reader->peer_eof = 1;
		ck_net_io_result_release(result);
		return 0;
	}

	transferred = result->bytes_transferred;
	if (transferred == 0 || result->buffer == NULL
			|| transferred > result->buffer_capacity
			|| carry_length + (size_t)transferred > sizeof(reader->buffer))
	{
		return -ERROR_INVALID_DATA;
	}

	if (carry_length != 0)
	{
		reader->buffer[0] = '\r';
	}
	memcpy(reader->buffer + carry_length, result->buffer, transferred);
	reader->buffer_offset = 0;
	reader->buffer_length = carry_length + (size_t)transferred;
	ck_net_io_result_release(result);
	return 0;
}

static ck_net_http_input_event_t ck_net_http_input_eof_event(
	ck_net_http_input_t *reader)
{
	const unsigned char *body_data = NULL;
	size_t body_length = 0;

	if (!reader->input.header_complete && reader->input.parser.length == 0)
	{
		return ck_net_http_input_fail(reader, CK_NET_HTTP_INPUT_EOF);
	}
	if (ck_http_input_eof(&reader->input, &body_data, &body_length)
			== CK_HTTP_INPUT_COMPLETE)
	{
		return CK_NET_HTTP_INPUT_REQUEST_COMPLETE;
	}
	return ck_net_http_input_fail(reader, CK_NET_HTTP_INPUT_EOF_INCOMPLETE);
}

ck_net_http_input_event_t ck_net_http_input_next(
	ck_net_http_input_t *reader,
	const ck_http_request_t **request,
	const unsigned char **body_data,
	size_t *body_length,
	DWORD *transport_error)
{
	ck_http_input_result_t input_result;
	size_t available;
	size_t consumed;

	if (request == NULL || body_data == NULL || body_length == NULL
			|| transport_error == NULL)
	{
		return CK_NET_HTTP_INPUT_INVALID;
	}
	*request = NULL;
	*body_data = NULL;
	*body_length = 0;
	*transport_error = ERROR_SUCCESS;
	if (reader == NULL)
	{
		return CK_NET_HTTP_INPUT_INVALID;
	}
	if (reader->terminal)
	{
		*transport_error = reader->transport_error;
		return reader->terminal_event;
	}
	if (reader->body_pending)
	{
		*request = ck_http_input_request(&reader->input);
		*body_data = reader->input.pending_body_data;
		*body_length = reader->input.pending_body_length;
		return CK_NET_HTTP_INPUT_BODY;
	}
	if (ck_http_input_complete(&reader->input))
	{
		*request = ck_http_input_request(&reader->input);
		return CK_NET_HTTP_INPUT_REQUEST_COMPLETE;
	}

	if (reader->buffer_offset > reader->buffer_length)
	{
		return ck_net_http_input_fail(reader, CK_NET_HTTP_INPUT_INVALID);
	}
	available = reader->buffer_length - reader->buffer_offset;
	if (available != 0)
	{
		consumed = 0;
		input_result = ck_http_input_feed(&reader->input,
				reader->buffer + reader->buffer_offset, available, &consumed,
				body_data, body_length);
		if (consumed > available)
		{
			return ck_net_http_input_fail(reader, CK_NET_HTTP_INPUT_INVALID);
		}
		if (input_result == CK_HTTP_INPUT_BODY)
		{
			if (*body_data == NULL || *body_length == 0)
			{
				return ck_net_http_input_fail(reader, CK_NET_HTTP_INPUT_INVALID);
			}
			reader->body_pending = 1;
			reader->body_prefix_consumed = consumed;
			*request = ck_http_input_request(&reader->input);
			return CK_NET_HTTP_INPUT_BODY;
		}
		reader->buffer_offset += consumed;
		switch (input_result)
		{
			case CK_HTTP_INPUT_COMPLETE:
				*request = ck_http_input_request(&reader->input);
				return CK_NET_HTTP_INPUT_REQUEST_COMPLETE;
			case CK_HTTP_INPUT_BAD_REQUEST:
				return ck_net_http_input_fail(reader, CK_NET_HTTP_INPUT_BAD_REQUEST);
			case CK_HTTP_INPUT_TOO_LARGE:
				return ck_net_http_input_fail(reader, CK_NET_HTTP_INPUT_TOO_LARGE);
			case CK_HTTP_INPUT_NOT_IMPLEMENTED:
				return ck_net_http_input_fail(reader, CK_NET_HTTP_INPUT_NOT_IMPLEMENTED);
			case CK_HTTP_INPUT_URI_TOO_LONG:
				return ck_net_http_input_fail(reader, CK_NET_HTTP_INPUT_URI_TOO_LONG);
			case CK_HTTP_INPUT_INCOMPLETE:
				break;
			default:
				return ck_net_http_input_fail(reader, CK_NET_HTTP_INPUT_INVALID);
		}
		available = reader->buffer_length - reader->buffer_offset;
		if (available > 1U || (available == 1U
				&& reader->buffer[reader->buffer_offset] != '\r'))
		{
			return ck_net_http_input_fail(reader, CK_NET_HTTP_INPUT_INVALID);
		}
	}

	if (reader->peer_eof)
	{
		return ck_net_http_input_eof_event(reader);
	}
	if (reader->transport_failed)
	{
		*transport_error = reader->transport_error;
		return ck_net_http_input_fail(reader, CK_NET_HTTP_INPUT_TRANSPORT_ERROR);
	}
	if (reader->buffer_offset == reader->buffer_length)
	{
		reader->buffer_offset = 0;
		reader->buffer_length = 0;
	}
	return CK_NET_HTTP_INPUT_NEED_RECEIVE;
}

int ck_net_http_input_ack_body(ck_net_http_input_t *reader)
{
	size_t body_consumed = 0;
	size_t expected_body_consumed;
	size_t available;
	size_t total_consumed;

	if (reader == NULL || !reader->body_pending
			|| reader->buffer_offset > reader->buffer_length)
	{
		return -ERROR_INVALID_PARAMETER;
	}
	available = reader->buffer_length - reader->buffer_offset;
	expected_body_consumed = reader->input.pending_input_consumed;
	if (reader->body_prefix_consumed > available
			|| expected_body_consumed > available - reader->body_prefix_consumed)
	{
		return -ERROR_INVALID_DATA;
	}
	if (ck_http_input_ack_body(&reader->input, &body_consumed) != 0
			|| body_consumed != expected_body_consumed)
	{
		return -ERROR_INVALID_DATA;
	}
	total_consumed = reader->body_prefix_consumed + body_consumed;
	reader->buffer_offset += total_consumed;
	reader->body_prefix_consumed = 0;
	reader->body_pending = 0;
	return 0;
}

int ck_net_http_input_next_request(ck_net_http_input_t *reader)
{
	if (reader == NULL || reader->terminal || reader->body_pending
			|| !ck_http_input_complete(&reader->input))
	{
		return -ERROR_INVALID_PARAMETER;
	}
	ck_http_input_next_request(&reader->input);
	return 0;
}
