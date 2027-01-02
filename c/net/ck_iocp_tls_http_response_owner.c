#include "ck_iocp_tls_http_response_owner.h"

#include <limits.h>
#include <string.h>

static int ck_net_tls_http_response_identity_matches(
		const ck_net_iocp_tls_http_response_owner_t *owner,
		ck_net_iocp_tls_http_ingress_t *ingress)
{
	const ck_net_connection_lease_t *lease;

	if (owner == NULL || ingress == NULL || !owner->initialized
			|| !ingress->initialized || !ingress->managed
			|| !ingress->managed_started || ingress->closing
			|| ingress->protocol_failed || ingress->timeout_pending
			|| !ingress->request_exposed || !ingress->request_bound
			|| !ingress->response_pending || !ingress->input.message_complete
			|| ingress->body_borrowed
			|| ingress->input.pending_body_length != 0
			|| !ingress->authority_checked || !ingress->headers_reported
			|| ingress->request_sequence == 0
			|| !ingress->transport.initialized)
	{
		return -ERROR_INVALID_STATE;
	}

	lease = &ingress->transport.lease;
	if (ingress->registry == NULL || !lease->active
			|| lease->registry != ingress->registry
			|| lease->connection == NULL || lease->generation == 0
			|| lease->generation != ingress->handle.generation
			|| lease->slot_index != ingress->handle.slot_index
			|| !lease->connection->initialized
			|| lease->connection->generation <= 0
			|| (uint64_t)lease->connection->generation != lease->generation
			|| (owner->state != CK_NET_TLS_HTTP_RESPONSE_OWNER_IDLE
					&& (owner->connection_generation != lease->generation
						|| owner->ingress_request_sequence
								!= ingress->request_sequence)))
	{
		return -ERROR_INVALID_DATA;
	}
	return 0;
}

static int ck_net_tls_http_response_owner_transport_failure(
		ck_net_iocp_tls_http_response_owner_t *owner,
		ck_net_iocp_tls_http_ingress_t *ingress)
{
	DWORD error;

	if (ck_net_iocp_tls_transport_state(&ingress->transport)
			== CK_NET_TLS_TRANSPORT_FAILED)
	{
		/* The transport failure path clears both borrowed retry and fence state. */
		owner->write_buffer_borrowed = 0;
		owner->outbound_fence = 0;
		error = ck_net_iocp_tls_transport_last_error(&ingress->transport);
		owner->state = CK_NET_TLS_HTTP_RESPONSE_OWNER_FAILED;
		return -(int)(error == ERROR_SUCCESS ? ERROR_GEN_FAILURE : error);
	}
	owner->state = CK_NET_TLS_HTTP_RESPONSE_OWNER_FAILED;
	return -ERROR_INVALID_DATA;
}

int ck_net_iocp_tls_http_response_owner_init(
		ck_net_iocp_tls_http_response_owner_t *owner,
		ck_net_tls_http_memory_budget_t *budget)
{
	int result;

	if (owner == NULL || owner->initialized
			|| budget == NULL || !budget->initialized)
	{
		return -ERROR_INVALID_PARAMETER;
	}
	result = ck_net_tls_http_memory_budget_reserve(budget,
			CK_NET_TLS_HTTP_RESPONSE_OWNER_MEMORY_RESERVATION_BYTES);
	if (result != 0)
	{
		return result;
	}
	memset(owner, 0, sizeof(*owner));
	owner->memory_budget = budget;
	owner->memory_reservation_bytes =
			CK_NET_TLS_HTTP_RESPONSE_OWNER_MEMORY_RESERVATION_BYTES;
	owner->state = CK_NET_TLS_HTTP_RESPONSE_OWNER_IDLE;
	owner->initialized = 1;
	return 0;
}

int ck_net_iocp_tls_http_response_owner_prepare(
		ck_net_iocp_tls_http_response_owner_t *owner,
		ck_net_iocp_tls_http_ingress_t *ingress,
		const ck_request_t *request,
		ck_http_response_t *response)
{
	const ck_http_request_t *parsed_request;
	const unsigned char *body;
	size_t body_length;
	size_t header_length = 0;
	int is_head;
	int force_close;
	int result;

	if (owner == NULL || !owner->initialized || request == NULL
			|| response == NULL
			|| owner->state != CK_NET_TLS_HTTP_RESPONSE_OWNER_IDLE
			|| owner->memory_budget == NULL
			|| ck_request_state(request) != CK_REQUEST_RUNNING
			|| request->descriptor.request_id == 0
			|| request->descriptor.request_id > (uint64_t)INT64_MAX
			|| request->descriptor.owner_token == 0
			|| request->descriptor.owner_token > (uint64_t)INT64_MAX
			|| request->descriptor.lifetime_token == 0
			|| request->descriptor.lifetime_token > (uint64_t)INT64_MAX)
	{
		return -ERROR_INVALID_PARAMETER;
	}
	result = ck_net_tls_http_response_identity_matches(owner, ingress);
	if (result != 0)
	{
		return result;
	}
	if (ck_net_iocp_tls_transport_state(&ingress->transport)
			!= CK_NET_TLS_TRANSPORT_OPEN)
	{
		return -ERROR_INVALID_STATE;
	}

	parsed_request = &ingress->input.request;
	if (parsed_request->method.data == NULL || parsed_request->method.length == 0)
	{
		return -ERROR_INVALID_DATA;
	}
	if (request->connection_generation != ingress->transport.lease.generation
			|| request->ingress_request_sequence != ingress->request_sequence)
	{
		return -ERROR_INVALID_DATA;
	}
	is_head = parsed_request->method.length == 4U
			&& memcmp(parsed_request->method.data, "HEAD", 4U) == 0;
	if (is_head)
	{
		if (ck_http_response_state(response) != CK_HTTP_RESPONSE_COMMITTED
				|| response->head_response)
		{
			return -ERROR_INVALID_STATE;
		}
		if (ck_http_response_finish_head(response) != 0)
		{
			return -ERROR_INVALID_DATA;
		}
	}
	else if (ck_http_response_state(response) != CK_HTTP_RESPONSE_FINISHED
			|| response->head_response)
	{
		return -ERROR_INVALID_STATE;
	}

	force_close = parsed_request->connection_close_required != 0;
	result = ck_http_response_serialize_headers_with_close(response,
			force_close, owner->serialized,
			CK_HTTP_RESPONSE_HEADER_BUFFER_BYTES, &header_length);
	if (result != 0 || header_length > CK_NET_TLS_HTTP_RESPONSE_OWNER_BUFFER_BYTES)
	{
		return result == -2 ? -ERROR_INSUFFICIENT_BUFFER : -ERROR_INVALID_DATA;
	}
	body_length = ck_http_response_body_length(response);
	if (body_length > CK_HTTP_RESPONSE_BODY_BUFFER_BYTES
			|| body_length > CK_NET_TLS_HTTP_RESPONSE_OWNER_BUFFER_BYTES
					- header_length)
	{
		return -ERROR_INSUFFICIENT_BUFFER;
	}
	body = ck_http_response_body(response);
	if (body_length != 0 && body == NULL)
	{
		return -ERROR_INVALID_DATA;
	}
	if (body_length != 0)
	{
		memcpy(owner->serialized + header_length, body, body_length);
	}
	if (header_length == 0 || header_length > SIZE_MAX - body_length)
	{
		return -ERROR_INVALID_DATA;
	}

	owner->serialized_length = header_length + body_length;
	owner->request_id = request->descriptor.request_id;
	owner->owner_token = request->descriptor.owner_token;
	owner->lifetime_token = request->descriptor.lifetime_token;
	owner->connection_generation = request->connection_generation;
	owner->ingress_request_sequence = request->ingress_request_sequence;
	owner->close_after_response = force_close || response->connection_close;
	owner->outbound_fence = 0;
	owner->write_buffer_borrowed = 0;
	owner->state = CK_NET_TLS_HTTP_RESPONSE_OWNER_PREPARED;
	return 0;
}

static int ck_net_tls_http_response_owner_finish_fence(
		ck_net_iocp_tls_http_response_owner_t *owner,
		ck_net_iocp_tls_http_ingress_t *ingress)
{
	int is_drained = 0;
	int result;

	result = ck_net_iocp_tls_transport_outbound_fence_drained(
			&ingress->transport, owner->outbound_fence, &is_drained);
	if (result != 0)
	{
		return ck_net_tls_http_response_owner_transport_failure(owner, ingress);
	}
	if (!is_drained)
	{
		return CK_NET_TLS_HTTP_RESPONSE_PROGRESS_WAIT_FOR_EVENT;
	}
	result = ck_net_iocp_tls_transport_release_outbound_fence(
			&ingress->transport, owner->outbound_fence);
	if (result != 0)
	{
		return ck_net_tls_http_response_owner_transport_failure(owner, ingress);
	}
	owner->outbound_fence = 0;
	result = ck_net_tls_http_response_identity_matches(owner, ingress);
	if (result != 0)
	{
		owner->state = CK_NET_TLS_HTTP_RESPONSE_OWNER_FAILED;
		return result;
	}
	result = ck_net_iocp_tls_http_ingress_response_drained(
			ingress, owner->close_after_response ? 0 : 1);
	if (result == 0)
	{
		owner->serialized_length = 0;
		owner->state = CK_NET_TLS_HTTP_RESPONSE_OWNER_DRAINED_KEEP_ALIVE;
		return CK_NET_TLS_HTTP_RESPONSE_PROGRESS_KEEP_ALIVE;
	}
	if (result == 1)
	{
		owner->serialized_length = 0;
		owner->state = CK_NET_TLS_HTTP_RESPONSE_OWNER_CLOSE_REQUIRED;
		return CK_NET_TLS_HTTP_RESPONSE_PROGRESS_CLOSE_REQUIRED;
	}
	owner->serialized_length = 0;
	owner->state = CK_NET_TLS_HTTP_RESPONSE_OWNER_FAILED;
	return result;
}

int ck_net_iocp_tls_http_response_owner_progress(
		ck_net_iocp_tls_http_response_owner_t *owner,
		ck_net_iocp_tls_http_ingress_t *ingress)
{
	ck_tls_result_t write_result;
	int result;

	if (owner == NULL || !owner->initialized || ingress == NULL)
	{
		return -ERROR_INVALID_PARAMETER;
	}
	if (owner->state == CK_NET_TLS_HTTP_RESPONSE_OWNER_DRAINED_KEEP_ALIVE)
	{
		return CK_NET_TLS_HTTP_RESPONSE_PROGRESS_KEEP_ALIVE;
	}
	if (owner->state == CK_NET_TLS_HTTP_RESPONSE_OWNER_CLOSE_REQUIRED)
	{
		return CK_NET_TLS_HTTP_RESPONSE_PROGRESS_CLOSE_REQUIRED;
	}
	if (owner->state == CK_NET_TLS_HTTP_RESPONSE_OWNER_FAILED)
	{
		return -ERROR_INVALID_STATE;
	}
	result = ck_net_tls_http_response_identity_matches(owner, ingress);
	if (result != 0)
	{
		owner->state = CK_NET_TLS_HTTP_RESPONSE_OWNER_FAILED;
		return result;
	}

	if (owner->state == CK_NET_TLS_HTTP_RESPONSE_OWNER_PREPARED
			|| owner->state == CK_NET_TLS_HTTP_RESPONSE_OWNER_WRITE_RETRY)
	{
		write_result = ck_net_iocp_tls_transport_write_plaintext(
				&ingress->transport, owner->serialized,
				owner->serialized_length, &owner->outbound_fence);
		if (write_result == CK_TLS_WANT_READ
				|| write_result == CK_TLS_WANT_WRITE)
		{
			owner->write_buffer_borrowed = 1;
			owner->state = CK_NET_TLS_HTTP_RESPONSE_OWNER_WRITE_RETRY;
			return CK_NET_TLS_HTTP_RESPONSE_PROGRESS_WAIT_FOR_EVENT;
		}
		if (write_result == CK_TLS_BUSY)
		{
			return -ERROR_BUSY;
		}
		if (write_result != CK_TLS_OK || owner->outbound_fence == 0)
		{
			return ck_net_tls_http_response_owner_transport_failure(
					owner, ingress);
		}
		/* CK_TLS_OK ends the OpenSSL source-buffer borrow; the owner still
		 * retains its bytes until this exact ciphertext fence is released. */
		owner->write_buffer_borrowed = 0;
		owner->state = CK_NET_TLS_HTTP_RESPONSE_OWNER_FENCE_PENDING;
	}
	if (owner->state != CK_NET_TLS_HTTP_RESPONSE_OWNER_FENCE_PENDING
			|| owner->outbound_fence == 0)
	{
		owner->state = CK_NET_TLS_HTTP_RESPONSE_OWNER_FAILED;
		return -ERROR_INVALID_STATE;
	}
	return ck_net_tls_http_response_owner_finish_fence(owner, ingress);
}

HANDLE ck_net_iocp_tls_http_response_owner_write_event(
		const ck_net_iocp_tls_http_response_owner_t *owner,
		ck_net_iocp_tls_http_ingress_t *ingress)
{
	if (owner == NULL || !owner->initialized || ingress == NULL
			|| (owner->state != CK_NET_TLS_HTTP_RESPONSE_OWNER_WRITE_RETRY
				&& owner->state != CK_NET_TLS_HTTP_RESPONSE_OWNER_FENCE_PENDING)
			|| ck_net_tls_http_response_identity_matches(owner, ingress) != 0)
	{
		return NULL;
	}
	return ck_net_iocp_tls_transport_write_event(&ingress->transport);
}

int ck_net_iocp_tls_http_response_owner_reset(
		ck_net_iocp_tls_http_response_owner_t *owner)
{
	ck_net_tls_http_memory_budget_t *budget;
	uint64_t reservation;

	if (owner == NULL || !owner->initialized
			|| owner->state != CK_NET_TLS_HTTP_RESPONSE_OWNER_DRAINED_KEEP_ALIVE
			|| owner->write_buffer_borrowed || owner->outbound_fence != 0)
	{
		return -ERROR_INVALID_STATE;
	}
	budget = owner->memory_budget;
	reservation = owner->memory_reservation_bytes;
	memset(owner, 0, sizeof(*owner));
	owner->memory_budget = budget;
	owner->memory_reservation_bytes = reservation;
	owner->state = CK_NET_TLS_HTTP_RESPONSE_OWNER_IDLE;
	owner->initialized = 1;
	return 0;
}

int ck_net_iocp_tls_http_response_owner_destroy(
		ck_net_iocp_tls_http_response_owner_t *owner,
		ck_net_iocp_tls_http_ingress_t *ingress)
{
	ck_net_tls_http_memory_budget_t *budget;
	uint64_t reservation;
	int transport_failed;
	int result;

	if (owner == NULL || !owner->initialized || ingress == NULL
			|| !ingress->transport.initialized)
	{
		return -ERROR_INVALID_PARAMETER;
	}
	transport_failed = ck_net_iocp_tls_transport_state(&ingress->transport)
			== CK_NET_TLS_TRANSPORT_FAILED;
	if (!transport_failed && (owner->write_buffer_borrowed
			|| owner->outbound_fence != 0
			|| owner->state == CK_NET_TLS_HTTP_RESPONSE_OWNER_WRITE_RETRY
			|| owner->state == CK_NET_TLS_HTTP_RESPONSE_OWNER_FENCE_PENDING))
	{
		return -ERROR_BUSY;
	}
	if (!transport_failed
			&& owner->state != CK_NET_TLS_HTTP_RESPONSE_OWNER_IDLE
			&& owner->state != CK_NET_TLS_HTTP_RESPONSE_OWNER_PREPARED
			&& owner->state != CK_NET_TLS_HTTP_RESPONSE_OWNER_DRAINED_KEEP_ALIVE
			&& owner->state != CK_NET_TLS_HTTP_RESPONSE_OWNER_CLOSE_REQUIRED
			&& owner->state != CK_NET_TLS_HTTP_RESPONSE_OWNER_FAILED)
	{
		return -ERROR_BUSY;
	}
	budget = owner->memory_budget;
	reservation = owner->memory_reservation_bytes;
	if (budget == NULL || reservation == 0)
	{
		return -ERROR_INVALID_DATA;
	}
	result = ck_net_tls_http_memory_budget_release(budget, reservation);
	if (result != 0)
	{
		return result;
	}
	memset(owner, 0, sizeof(*owner));
	return 0;
}

ck_net_tls_http_response_owner_state_t
ck_net_iocp_tls_http_response_owner_state(
		const ck_net_iocp_tls_http_response_owner_t *owner)
{
	return owner == NULL || !owner->initialized
			? CK_NET_TLS_HTTP_RESPONSE_OWNER_FAILED : owner->state;
}
