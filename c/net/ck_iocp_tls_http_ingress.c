#include "ck_iocp_tls_http_ingress.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

static void ck_net_tls_http_compact(
		ck_net_iocp_tls_http_ingress_t *owner, size_t consumed)
{
	if (consumed == 0)
	{
		return;
	}
	if (consumed < owner->staging_size)
	{
		memmove(owner->staging, owner->staging + consumed,
				owner->staging_size - consumed);
	}
	owner->staging_size -= consumed;
}

static unsigned ck_net_tls_http_input_status(ck_http_input_result_t result)
{
	switch (result)
	{
	case CK_HTTP_INPUT_TOO_LARGE:
		return 431U;
	case CK_HTTP_INPUT_URI_TOO_LONG:
		return 414U;
	case CK_HTTP_INPUT_NOT_IMPLEMENTED:
		return 501U;
	case CK_HTTP_INPUT_BAD_REQUEST:
	case CK_HTTP_INPUT_EOF_INCOMPLETE:
	default:
		return 400U;
	}
}

static unsigned ck_net_tls_http_authority_status(
		ck_http_tls_authority_result_t result)
{
	switch (result)
	{
	case CK_HTTP_TLS_AUTHORITY_BAD_REQUEST:
		return 400U;
	case CK_HTTP_TLS_AUTHORITY_MISDIRECTED:
		return 421U;
	case CK_HTTP_TLS_AUTHORITY_NOT_IMPLEMENTED:
		return 501U;
	case CK_HTTP_TLS_AUTHORITY_INVALID_SESSION:
	default:
		return 0U;
	}
}

int ck_net_iocp_tls_http_ingress_init_from_consumer(
		ck_net_iocp_tls_http_ingress_t *owner,
		ck_tls_context_set_t *context_set,
		ck_net_iocp_connection_consumer_t *consumer)
{
	DWORD listener_index = 0;
	int result;

	if (owner == NULL || context_set == NULL || !context_set->initialized
			|| consumer == NULL || !consumer->initialized
			|| consumer->registry == NULL || !consumer->registry->initialized)
	{
		return -ERROR_INVALID_PARAMETER;
	}
	if (owner->initialized)
	{
		return -ERROR_INVALID_PARAMETER;
	}
	memset(owner, 0, sizeof(*owner));
	owner->staging = (unsigned char *)malloc(
			CK_NET_TLS_HTTP_STAGING_CAPACITY);
	if (owner->staging == NULL)
	{
		return -ERROR_NOT_ENOUGH_MEMORY;
	}
	owner->context_set = context_set;
	owner->registry = consumer->registry;
	ck_http_input_init(&owner->input);

	result = ck_net_iocp_connection_consumer_take_next_for_listener(
			consumer, &owner->handle, &owner->pending_lease,
			&listener_index);
	if (result != 1)
	{
		free(owner->staging);
		memset(owner, 0, sizeof(*owner));
		return result == 0 ? -ERROR_NOT_FOUND : result;
	}

	owner->listener_index = listener_index;
	owner->initialized = 1;
	if ((size_t)listener_index >= context_set->listener_count)
	{
		owner->last_transport_error = ERROR_INVALID_PARAMETER;
		return -ERROR_INVALID_PARAMETER;
	}

	result = ck_net_iocp_tls_transport_init_for_listener_with_lease(
			&owner->transport, context_set, (size_t)listener_index,
			&owner->pending_lease);
	if (result != 0)
	{
		owner->last_transport_error = (DWORD)(-result);
		return result;
	}
	return 0;
}

int ck_net_iocp_tls_http_ingress_start(
		ck_net_iocp_tls_http_ingress_t *owner)
{
	if (owner == NULL || !owner->initialized || owner->closing
			|| !owner->transport.initialized)
	{
		return -ERROR_INVALID_STATE;
	}
	return ck_net_iocp_tls_transport_start(&owner->transport);
}

int ck_net_iocp_tls_http_ingress_next_event(
		ck_net_iocp_tls_http_ingress_t *owner,
		ck_net_tls_http_ingress_event_t *event,
		const ck_http_request_t **request,
		const unsigned char **body_data,
		size_t *body_length,
		unsigned *http_status,
		DWORD *transport_error)
{
	if (event != NULL)
	{
		*event = CK_NET_TLS_HTTP_EVENT_NEED_INPUT;
	}
	if (request != NULL)
	{
		*request = NULL;
	}
	if (body_data != NULL)
	{
		*body_data = NULL;
	}
	if (body_length != NULL)
	{
		*body_length = 0;
	}
	if (http_status != NULL)
	{
		*http_status = 0;
	}
	if (transport_error != NULL)
	{
		*transport_error = ERROR_SUCCESS;
	}
	if (owner == NULL || !owner->initialized || owner->closing
			|| !owner->transport.initialized || event == NULL
			|| request == NULL || body_data == NULL || body_length == NULL
			|| http_status == NULL || transport_error == NULL)
	{
		return -ERROR_INVALID_PARAMETER;
	}
	if (owner->protocol_failed)
	{
		return -ERROR_INVALID_STATE;
	}
	if (owner->body_borrowed)
	{
		return -ERROR_BUSY;
	}

	for (;;)
	{
		if (owner->input.header_complete && !owner->authority_checked)
		{
			ck_http_tls_authority_result_t authority_result =
					ck_http_tls_authority_validate(owner->context_set,
						&owner->transport.session, &owner->input.request);
			if (authority_result != CK_HTTP_TLS_AUTHORITY_MATCH)
			{
				owner->protocol_failed = 1;
				*event = CK_NET_TLS_HTTP_EVENT_AUTHORITY_REJECTED;
				*http_status = ck_net_tls_http_authority_status(
						authority_result);
				return 0;
			}
			owner->authority_checked = 1;
		}

		if (owner->input.header_complete && !owner->headers_reported)
		{
			owner->headers_reported = 1;
			owner->request_exposed = 1;
			*request = &owner->input.request;
			*event = CK_NET_TLS_HTTP_EVENT_REQUEST_HEADERS;
			return 0;
		}

		if (owner->input.pending_body_length != 0)
		{
			uintptr_t base = (uintptr_t)owner->staging;
			uintptr_t body = (uintptr_t)owner->input.pending_body_data;
			size_t offset;
			if (owner->input.pending_body_data == NULL || body < base
					|| body - base > owner->staging_size)
			{
				owner->protocol_failed = 1;
				*event = CK_NET_TLS_HTTP_EVENT_PROTOCOL_ERROR;
				return 0;
			}
			offset = (size_t)(body - base);
			if (owner->input.pending_body_length
					> owner->staging_size - offset)
			{
				owner->protocol_failed = 1;
				*event = CK_NET_TLS_HTTP_EVENT_PROTOCOL_ERROR;
				return 0;
			}
			owner->body_borrowed = 1;
			*body_data = owner->input.pending_body_data;
			*body_length = owner->input.pending_body_length;
			if (owner->request_exposed)
			{
				*request = &owner->input.request;
			}
			*event = CK_NET_TLS_HTTP_EVENT_BODY;
			return 0;
		}

		if (owner->input.message_complete)
		{
			if (owner->request_exposed)
			{
				*request = &owner->input.request;
			}
			*event = CK_NET_TLS_HTTP_EVENT_MESSAGE_COMPLETE;
			return 0;
		}

		if (owner->staging_size != 0)
		{
			size_t consumed = 0;
			const unsigned char *parsed_body = NULL;
			size_t parsed_body_length = 0;
			ck_http_input_result_t input_result;

			input_result = ck_http_input_feed(&owner->input,
					owner->staging, owner->staging_size, &consumed,
					&parsed_body, &parsed_body_length);
			if (consumed > owner->staging_size)
			{
				owner->protocol_failed = 1;
				*event = CK_NET_TLS_HTTP_EVENT_PROTOCOL_ERROR;
				return 0;
			}
			if (input_result == CK_HTTP_INPUT_BODY)
			{
				uintptr_t base = (uintptr_t)owner->staging;
				uintptr_t body = (uintptr_t)parsed_body;
				size_t body_offset;
				owner->body_prefix_consumed = consumed;
				if (parsed_body == NULL || body < base
						|| body - base < consumed
						|| body - base > owner->staging_size
					|| parsed_body_length == 0)
				{
					owner->protocol_failed = 1;
					*event = CK_NET_TLS_HTTP_EVENT_PROTOCOL_ERROR;
					return 0;
				}
				body_offset = (size_t)(body - base);
				if (parsed_body_length > owner->staging_size - body_offset)
				{
					owner->protocol_failed = 1;
					*event = CK_NET_TLS_HTTP_EVENT_PROTOCOL_ERROR;
					return 0;
				}
				continue;
			}

			ck_net_tls_http_compact(owner, consumed);
			if (input_result == CK_HTTP_INPUT_BAD_REQUEST
					|| input_result == CK_HTTP_INPUT_TOO_LARGE
					|| input_result == CK_HTTP_INPUT_URI_TOO_LONG
					|| input_result == CK_HTTP_INPUT_NOT_IMPLEMENTED
					|| input_result == CK_HTTP_INPUT_EOF_INCOMPLETE)
			{
				owner->protocol_failed = 1;
				*event = CK_NET_TLS_HTTP_EVENT_PROTOCOL_ERROR;
				*http_status = ck_net_tls_http_input_status(input_result);
				return 0;
			}
			if (input_result == CK_HTTP_INPUT_INCOMPLETE
					&& consumed == 0 && owner->staging_size != 0)
			{
				/*
				 * A partial chunk-data CRLF may be retained by the decoder
				 * without consuming the lone CR. Keep it in staging and
				 * append more plaintext below instead of re-feeding/spinning.
				 */
			}
			else
			{
				continue;
			}
		}

		if (owner->staging_size == CK_NET_TLS_HTTP_STAGING_CAPACITY)
		{
			owner->protocol_failed = 1;
			*event = CK_NET_TLS_HTTP_EVENT_PROTOCOL_ERROR;
			*http_status = 431U;
			return 0;
		}

		{
			size_t bytes_read = 0;
			int result = ck_net_iocp_tls_transport_read_plaintext(
					&owner->transport,
					owner->staging + owner->staging_size,
					CK_NET_TLS_HTTP_STAGING_CAPACITY - owner->staging_size,
					&bytes_read);
			if (result < 0)
			{
				owner->last_transport_error = (DWORD)(-result);
				*transport_error = owner->last_transport_error;
				*event = CK_NET_TLS_HTTP_EVENT_TRANSPORT_ERROR;
				return 0;
			}
			if (bytes_read != 0)
			{
				owner->staging_size += bytes_read;
				continue;
			}
		}

		switch (ck_net_iocp_tls_transport_state(&owner->transport))
		{
		case CK_NET_TLS_TRANSPORT_PEER_CLOSED:
		{
			const unsigned char *eof_body_data = NULL;
			size_t eof_body_length = 0;
			ck_http_input_result_t eof_result = ck_http_input_eof(
					&owner->input, &eof_body_data, &eof_body_length);
			if (eof_result == CK_HTTP_INPUT_COMPLETE)
			{
				*event = CK_NET_TLS_HTTP_EVENT_MESSAGE_COMPLETE;
				if (owner->request_exposed)
				{
					*request = &owner->input.request;
				}
				return 0;
			}
			if (eof_result == CK_HTTP_INPUT_EOF_INCOMPLETE
					&& !owner->input.header_complete
					&& owner->input.parser.length == 0
					&& owner->staging_size == 0)
			{
				*event = CK_NET_TLS_HTTP_EVENT_PEER_EOF;
				return 0;
			}
			owner->protocol_failed = 1;
			*event = CK_NET_TLS_HTTP_EVENT_PROTOCOL_ERROR;
			*http_status = ck_net_tls_http_input_status(eof_result);
			return 0;
		}
		case CK_NET_TLS_TRANSPORT_FAILED:
			owner->last_transport_error = owner->transport.last_error;
			*transport_error = owner->last_transport_error;
			*event = CK_NET_TLS_HTTP_EVENT_TRANSPORT_ERROR;
			return 0;
		default:
			*event = CK_NET_TLS_HTTP_EVENT_NEED_INPUT;
			return 0;
		}
	}
}

int ck_net_iocp_tls_http_ingress_ack_body(
		ck_net_iocp_tls_http_ingress_t *owner)
{
	size_t body_consumed = 0;
	size_t total_consumed;
	int result;

	if (owner == NULL || !owner->initialized || !owner->body_borrowed)
	{
		return -ERROR_INVALID_STATE;
	}
	result = ck_http_input_ack_body(&owner->input, &body_consumed);
	if (result != 0)
	{
		return -ERROR_INVALID_DATA;
	}
	if (owner->body_prefix_consumed > owner->staging_size
			|| body_consumed > owner->staging_size
					- owner->body_prefix_consumed)
	{
		owner->protocol_failed = 1;
		return -ERROR_INVALID_DATA;
	}
	total_consumed = owner->body_prefix_consumed + body_consumed;
	ck_net_tls_http_compact(owner, total_consumed);
	owner->body_prefix_consumed = 0;
	owner->body_borrowed = 0;
	return 0;
}

int ck_net_iocp_tls_http_ingress_next_request(
		ck_net_iocp_tls_http_ingress_t *owner)
{
	if (owner == NULL || !owner->initialized || owner->closing
			|| !owner->input.message_complete || owner->body_borrowed
			|| !owner->request_exposed)
	{
		return -ERROR_INVALID_STATE;
	}
	ck_http_input_next_request(&owner->input);
	owner->request_exposed = 0;
	owner->authority_checked = 0;
	owner->headers_reported = 0;
	owner->body_prefix_consumed = 0;
	return 0;
}

int ck_net_iocp_tls_http_ingress_release_request_for_shutdown(
		ck_net_iocp_tls_http_ingress_t *owner)
{
	if (owner == NULL || !owner->initialized || !owner->closing
			|| owner->body_borrowed || !owner->request_exposed)
	{
		return -ERROR_INVALID_STATE;
	}
	owner->request_exposed = 0;
	return 0;
}

HANDLE ck_net_iocp_tls_http_ingress_event(
		ck_net_iocp_tls_http_ingress_t *owner)
{
	return owner == NULL || !owner->initialized
			|| !owner->transport.initialized
			? NULL : ck_net_iocp_tls_transport_event(&owner->transport);
}

int ck_net_iocp_tls_http_ingress_shutdown(
		ck_net_iocp_tls_http_ingress_t *owner)
{
	ck_net_tls_transport_state_t state;
	int result;

	if (owner == NULL || !owner->initialized || owner->registry == NULL)
	{
		return -ERROR_INVALID_PARAMETER;
	}
	owner->closing = 1;
	if (owner->body_borrowed || owner->request_exposed)
	{
		return -ERROR_BUSY;
	}

	if (owner->transport.initialized)
	{
		state = ck_net_iocp_tls_transport_state(&owner->transport);
		if (state != CK_NET_TLS_TRANSPORT_PEER_CLOSED)
		{
			result = ck_net_iocp_tls_transport_abort(&owner->transport,
					ERROR_OPERATION_ABORTED,
					"TLS HTTP ingress owner shutdown");
			if (result != 0)
			{
				return result;
			}
		}
		result = ck_net_iocp_tls_transport_destroy(&owner->transport);
		if (result != 0)
		{
			return result;
		}
	}
	else if (owner->pending_lease.active)
	{
		ck_net_connection_t *connection = owner->pending_lease.connection;
		if (connection == NULL)
		{
			return -ERROR_INVALID_DATA;
		}
		result = ck_net_connection_close(connection);
		if (result != 0)
		{
			return result;
		}
		result = ck_net_connection_registry_release(&owner->pending_lease);
		if (result != 0)
		{
			return result;
		}
	}

	if (!owner->registry_retired)
	{
		result = ck_net_connection_registry_retire(owner->registry,
				&owner->handle, &owner->retired_connection);
		if (result != 0)
		{
			return result;
		}
		owner->registry_retired = 1;
	}
	if (owner->retired_connection != NULL)
	{
		result = ck_net_connection_destroy(owner->retired_connection);
		if (result != 0)
		{
			return result;
		}
		free(owner->retired_connection);
		owner->retired_connection = NULL;
	}
	free(owner->staging);
	memset(owner, 0, sizeof(*owner));
	return 0;
}
