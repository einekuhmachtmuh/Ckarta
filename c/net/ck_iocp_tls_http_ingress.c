#include "ck_iocp_tls_http_ingress.h"
#include "../jni/ck_request.h"

#include <stdint.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>


static uint64_t ck_net_tls_http_deadline_add(uint64_t now, uint64_t duration)
{
	return duration > UINT64_MAX - now ? UINT64_MAX : now + duration;
}

int ck_net_tls_http_memory_budget_reserve(
		ck_net_tls_http_memory_budget_t *budget, uint64_t bytes)
{
	LONG64 current;

	if (budget == NULL || !budget->initialized || bytes == 0)
	{
		return -ERROR_INVALID_PARAMETER;
	}
	current = InterlockedCompareExchange64(&budget->reserved_bytes, 0, 0);
	for (;;)
	{
		uint64_t used;
		LONG64 observed;

		if (current < 0)
		{
			return -ERROR_INVALID_DATA;
		}
		used = (uint64_t)current;
		if (used > budget->maximum_bytes
				|| bytes > budget->maximum_bytes - used)
		{
			return -ERROR_NOT_ENOUGH_MEMORY;
		}
		observed = InterlockedCompareExchange64(&budget->reserved_bytes,
				(LONG64)(used + bytes), current);
		if (observed == current)
		{
			return 0;
		}
		current = observed;
	}
}

int ck_net_tls_http_memory_budget_release(
		ck_net_tls_http_memory_budget_t *budget, uint64_t bytes)
{
	LONG64 current;

	if (budget == NULL || !budget->initialized || bytes == 0)
	{
		return -ERROR_INVALID_PARAMETER;
	}
	current = InterlockedCompareExchange64(&budget->reserved_bytes, 0, 0);
	for (;;)
	{
		LONG64 observed;

		if (current < 0 || (uint64_t)current < bytes)
		{
			return -ERROR_INVALID_DATA;
		}
		observed = InterlockedCompareExchange64(&budget->reserved_bytes,
				current - (LONG64)bytes, current);
		if (observed == current)
		{
			return 0;
		}
		current = observed;
	}
}

int ck_net_tls_http_memory_budget_init(
		ck_net_tls_http_memory_budget_t *budget, uint64_t maximum_bytes)
{
	if (budget == NULL || budget->initialized
			|| maximum_bytes > (uint64_t)INT64_MAX)
	{
		return -ERROR_INVALID_PARAMETER;
	}
	InterlockedExchange64(&budget->reserved_bytes, 0);
	budget->maximum_bytes = maximum_bytes;
	budget->initialized = 1;
	return 0;
}

int ck_net_tls_http_memory_budget_destroy(
		ck_net_tls_http_memory_budget_t *budget)
{
	if (budget == NULL || !budget->initialized)
	{
		return -ERROR_INVALID_PARAMETER;
	}
	if (InterlockedCompareExchange64(&budget->reserved_bytes, 0, 0) != 0)
	{
		return -ERROR_BUSY;
	}
	memset(budget, 0, sizeof(*budget));
	return 0;
}

int ck_net_tls_http_drain_policy_validate(
		const ck_net_tls_http_drain_policy_t *policy)
{
	if (policy == NULL || policy->total_timeout_ms == 0
			|| policy->total_timeout_ms > (uint64_t)INT64_MAX
			|| policy->idle_timeout_ms == 0
			|| policy->idle_timeout_ms > policy->total_timeout_ms
			|| policy->idle_timeout_ms > (uint64_t)INT64_MAX
			|| policy->maximum_discard_bytes == 0
			|| policy->maximum_discard_bytes > (uint64_t)INT64_MAX)
	{
		return -ERROR_INVALID_PARAMETER;
	}
	return 0;
}

int ck_net_tls_http_drain_budget_init(
		ck_net_tls_http_drain_budget_t *budget,
		uint64_t maximum_active_drains)
{
	if (budget == NULL || budget->initialized
			|| maximum_active_drains == 0
			|| maximum_active_drains > (uint64_t)LONG_MAX)
	{
		return -ERROR_INVALID_PARAMETER;
	}
	InterlockedExchange(&budget->active_drains, 0);
	budget->maximum_active_drains = (LONG)maximum_active_drains;
	budget->initialized = 1;
	return 0;
}

int ck_net_tls_http_drain_budget_destroy(
		ck_net_tls_http_drain_budget_t *budget)
{
	if (budget == NULL || !budget->initialized)
	{
		return -ERROR_INVALID_PARAMETER;
	}
	if (InterlockedCompareExchange(&budget->active_drains, 0, 0) != 0)
	{
		return -ERROR_BUSY;
	}
	memset(budget, 0, sizeof(*budget));
	return 0;
}

int ck_net_tls_http_drain_budget_reserve(
		ck_net_tls_http_drain_budget_t *budget)
{
	LONG current;

	if (budget == NULL || !budget->initialized)
	{
		return -ERROR_INVALID_PARAMETER;
	}
	current = InterlockedCompareExchange(&budget->active_drains, 0, 0);
	for (;;)
	{
		LONG observed;

		if (current < 0)
		{
			return -ERROR_INVALID_DATA;
		}
		if (current >= budget->maximum_active_drains)
		{
			return -ERROR_NOT_ENOUGH_MEMORY;
		}
		observed = InterlockedCompareExchange(&budget->active_drains,
				current + 1, current);
		if (observed == current)
		{
			return 0;
		}
		current = observed;
	}
}

int ck_net_tls_http_drain_budget_release(
		ck_net_tls_http_drain_budget_t *budget)
{
	LONG current;

	if (budget == NULL || !budget->initialized)
	{
		return -ERROR_INVALID_PARAMETER;
	}
	current = InterlockedCompareExchange(&budget->active_drains, 0, 0);
	for (;;)
	{
		LONG observed;

		if (current <= 0)
		{
			return -ERROR_INVALID_DATA;
		}
		observed = InterlockedCompareExchange(&budget->active_drains,
				current - 1, current);
		if (observed == current)
		{
			return 0;
		}
		current = observed;
	}
}

uint64_t ck_net_tls_http_memory_budget_reserved(
		const ck_net_tls_http_memory_budget_t *budget)
{
	LONG64 value;

	if (budget == NULL || !budget->initialized)
	{
		return 0;
	}
	value = InterlockedCompareExchange64(
			(volatile LONG64 *)&budget->reserved_bytes, 0, 0);
	return value < 0 ? UINT64_MAX : (uint64_t)value;
}

int ck_net_iocp_tls_http_ingress_init_managed_from_consumer(
		ck_net_iocp_tls_http_ingress_t *owner,
		ck_tls_context_set_t *context_set,
		ck_net_iocp_connection_consumer_t *consumer,
		const ck_net_tls_http_ingress_policy_t *policy,
		ck_net_tls_http_memory_budget_t *budget)
{
	int result;

	if (owner == NULL || context_set == NULL || !context_set->initialized
			|| consumer == NULL || !consumer->initialized
			|| consumer->registry == NULL || !consumer->registry->initialized
			|| policy == NULL || budget == NULL || !budget->initialized
			|| policy->handshake_timeout_ms == 0
			|| policy->header_timeout_ms == 0
			|| policy->body_total_timeout_ms == 0
			|| policy->body_idle_timeout_ms == 0
			|| policy->keep_alive_timeout_ms == 0
			|| (policy->body_total_counts_backpressure != 0
					&& policy->body_total_counts_backpressure != 1)
			|| owner->initialized)
	{
		return -ERROR_INVALID_PARAMETER;
	}

	result = ck_net_tls_http_memory_budget_reserve(budget,
			CK_NET_TLS_HTTP_OWNER_MEMORY_RESERVATION_BYTES);
	if (result != 0)
	{
		return result;
	}

	/* Reserve both allocations before the base initializer makes them visible. */
	result = ck_net_iocp_tls_http_ingress_init_from_consumer(
			owner, context_set, consumer);
	if (!owner->initialized)
	{
		int release_result = ck_net_tls_http_memory_budget_release(budget,
				CK_NET_TLS_HTTP_OWNER_MEMORY_RESERVATION_BYTES);
		return result != 0 ? result : release_result;
	}

	owner->managed = 1;
	owner->policy = *policy;
	owner->memory_budget = budget;
	owner->memory_reservation_bytes =
			CK_NET_TLS_HTTP_OWNER_MEMORY_RESERVATION_BYTES;
	owner->memory_reserved = 1;
	return result;
}

static void ck_net_tls_http_clear_deadlines(
		ck_net_iocp_tls_http_ingress_t *owner)
{
	owner->handshake_deadline_ms = 0;
	owner->header_deadline_ms = 0;
	owner->body_total_deadline_ms = 0;
	owner->body_idle_deadline_ms = 0;
	owner->keep_alive_deadline_ms = 0;
	owner->body_total_paused = 0;
}

static void ck_net_tls_http_observe_handshake(
		ck_net_iocp_tls_http_ingress_t *owner, uint64_t now)
{
	if (owner->handshake_deadline_ms != 0
			&& ck_net_iocp_tls_transport_state(&owner->transport)
					== CK_NET_TLS_TRANSPORT_OPEN)
	{
		owner->handshake_deadline_ms = 0;
		owner->header_deadline_ms = ck_net_tls_http_deadline_add(
				now, owner->policy.header_timeout_ms);
	}
}

static uint64_t ck_net_tls_http_nearest_deadline(
		const ck_net_iocp_tls_http_ingress_t *owner,
		ck_net_tls_http_deadline_phase_t *phase)
{
	uint64_t nearest = 0;
	ck_net_tls_http_deadline_phase_t nearest_phase =
			CK_NET_TLS_HTTP_DEADLINE_NONE;

#define CK_NET_TLS_CONSIDER_DEADLINE(value, kind) \
	do { \
		if ((value) != 0 && (nearest == 0 || (value) < nearest)) \
		{ \
			nearest = (value); \
			nearest_phase = (kind); \
		} \
	} while (0)

	CK_NET_TLS_CONSIDER_DEADLINE(owner->handshake_deadline_ms,
		CK_NET_TLS_HTTP_DEADLINE_HANDSHAKE);
	CK_NET_TLS_CONSIDER_DEADLINE(owner->header_deadline_ms,
		CK_NET_TLS_HTTP_DEADLINE_HEADERS);
	if (!owner->body_total_paused)
	{
		CK_NET_TLS_CONSIDER_DEADLINE(owner->body_total_deadline_ms,
				CK_NET_TLS_HTTP_DEADLINE_BODY_TOTAL);
	}
	CK_NET_TLS_CONSIDER_DEADLINE(owner->body_idle_deadline_ms,
		CK_NET_TLS_HTTP_DEADLINE_BODY_IDLE);
	CK_NET_TLS_CONSIDER_DEADLINE(owner->keep_alive_deadline_ms,
		CK_NET_TLS_HTTP_DEADLINE_KEEP_ALIVE);
#undef CK_NET_TLS_CONSIDER_DEADLINE

	if (phase != NULL)
	{
		*phase = nearest_phase;
	}
	return nearest;
}

static int ck_net_tls_http_ingress_ack_body_internal(
		ck_net_iocp_tls_http_ingress_t *owner);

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
	int result;

	if (owner == NULL || !owner->initialized || owner->closing
			|| !owner->transport.initialized
			|| (owner->managed && owner->managed_started))
	{
		return -ERROR_INVALID_STATE;
	}
	if (owner->managed)
	{
		result = ck_net_iocp_tls_transport_enable_handshake_event(
				&owner->transport);
		if (result != 0)
		{
			return result;
		}
	}
	result = ck_net_iocp_tls_transport_start(&owner->transport);
	if (result == 0 && owner->managed)
	{
		owner->managed_started = 1;
		owner->handshake_deadline_ms = ck_net_tls_http_deadline_add(
				GetTickCount64(), owner->policy.handshake_timeout_ms);
	}
	return result;
}

static int ck_net_tls_http_ingress_next_event_internal(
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
			if (owner->request_sequence == UINT64_MAX)
			{
				owner->protocol_failed = 1;
				owner->closing = 1;
				return -ERROR_ARITHMETIC_OVERFLOW;
			}
			owner->request_sequence += 1U;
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


static int ck_net_tls_http_emit_timeout(
		ck_net_iocp_tls_http_ingress_t *owner,
		ck_net_tls_http_deadline_phase_t phase,
		ck_net_tls_http_ingress_event_t *event,
		unsigned *http_status, DWORD *transport_error,
		ck_net_tls_http_deadline_phase_t *timeout_phase)
{
	if (owner->body_borrowed)
	{
		int ack_result = ck_net_tls_http_ingress_ack_body_internal(owner);
		if (ack_result != 0) return ack_result;
	}
	owner->timeout_pending = 0;
	owner->pending_timeout_phase = phase;
	owner->closing = 1;
	owner->protocol_failed = 1;
	ck_net_tls_http_clear_deadlines(owner);
	(void)ck_net_iocp_tls_transport_abort(&owner->transport,
			ERROR_TIMEOUT, "TLS/HTTP phase deadline expired");
	*event = CK_NET_TLS_HTTP_EVENT_TIMEOUT;
	*http_status = phase == CK_NET_TLS_HTTP_DEADLINE_HEADERS
			|| phase == CK_NET_TLS_HTTP_DEADLINE_BODY_TOTAL
			|| phase == CK_NET_TLS_HTTP_DEADLINE_BODY_IDLE ? 408U : 0U;
	*transport_error = ERROR_TIMEOUT;
	*timeout_phase = phase;
	return 0;
}

static int ck_net_tls_http_emit_wait_error(
		ck_net_iocp_tls_http_ingress_t *owner, DWORD error,
		ck_net_tls_http_ingress_event_t *event,
		DWORD *transport_error,
		ck_net_tls_http_deadline_phase_t *timeout_phase)
{
	if (error == ERROR_SUCCESS) error = ERROR_GEN_FAILURE;
	owner->last_wait_error = error;
	owner->closing = 1;
	owner->protocol_failed = 1;
	ck_net_tls_http_clear_deadlines(owner);
	(void)ck_net_iocp_tls_transport_abort(&owner->transport, error,
			"TLS/HTTP plaintext event wait failed");
	*event = CK_NET_TLS_HTTP_EVENT_WAIT_ERROR;
	*transport_error = error;
	*timeout_phase = CK_NET_TLS_HTTP_DEADLINE_NONE;
	return 0;
}

int ck_net_iocp_tls_http_ingress_next_event_wait(
		ck_net_iocp_tls_http_ingress_t *owner,
		ck_net_tls_http_ingress_event_t *event,
		const ck_http_request_t **request,
		const unsigned char **body_data,
		size_t *body_length,
		unsigned *http_status,
		DWORD *transport_error,
		ck_net_tls_http_deadline_phase_t *timeout_phase)
{
	if (event != NULL) *event = CK_NET_TLS_HTTP_EVENT_NEED_INPUT;
	if (request != NULL) *request = NULL;
	if (body_data != NULL) *body_data = NULL;
	if (body_length != NULL) *body_length = 0;
	if (http_status != NULL) *http_status = 0;
	if (transport_error != NULL) *transport_error = ERROR_SUCCESS;
	if (timeout_phase != NULL) *timeout_phase = CK_NET_TLS_HTTP_DEADLINE_NONE;
	if (owner == NULL || !owner->initialized || !owner->managed
			|| !owner->managed_started || owner->closing
			|| event == NULL || request == NULL || body_data == NULL
			|| body_length == NULL || http_status == NULL
			|| transport_error == NULL || timeout_phase == NULL)
	{
		return -ERROR_INVALID_STATE;
	}
	if (owner->body_borrowed) return -ERROR_BUSY;
	if (owner->response_pending) return -ERROR_BUSY;

	for (;;)
	{
		uint64_t now = GetTickCount64();
		uint64_t deadline;
		ck_net_tls_http_deadline_phase_t phase;
		int result;

		ck_net_tls_http_observe_handshake(owner, now);
		if (owner->timeout_pending)
		{
			return ck_net_tls_http_emit_timeout(owner,
					owner->pending_timeout_phase, event, http_status,
					transport_error, timeout_phase);
		}

		/* Drain already-signalled keep-alive input before expiring idle. */
		if (owner->keep_alive_deadline_ms != 0)
		{
			DWORD ready = WaitForSingleObject(
					ck_net_iocp_tls_http_ingress_event(owner), 0);
			if (ready == WAIT_FAILED)
			{
				DWORD error = GetLastError();
				return ck_net_tls_http_emit_wait_error(owner, error, event,
						transport_error, timeout_phase);
			}
			if (ready == WAIT_OBJECT_0)
			{
				owner->keep_alive_deadline_ms = 0;
				owner->header_deadline_ms = ck_net_tls_http_deadline_add(
						now, owner->policy.header_timeout_ms);
			}
		}

		deadline = ck_net_tls_http_nearest_deadline(owner, &phase);
		if (deadline != 0 && now >= deadline)
		{
			return ck_net_tls_http_emit_timeout(owner, phase, event,
					http_status, transport_error, timeout_phase);
		}
		result = ck_net_tls_http_ingress_next_event_internal(owner, event,
				request, body_data, body_length, http_status, transport_error);
		if (result != 0) return result;

		now = GetTickCount64();
		ck_net_tls_http_observe_handshake(owner, now);
		switch (*event)
		{
		case CK_NET_TLS_HTTP_EVENT_REQUEST_HEADERS:
			owner->keep_alive_deadline_ms = 0;
			owner->header_deadline_ms = 0;
			if (owner->input.request.body_mode != CK_HTTP_BODY_NONE
					&& !owner->input.message_complete)
			{
				owner->body_total_deadline_ms = ck_net_tls_http_deadline_add(
						now, owner->policy.body_total_timeout_ms);
				owner->body_idle_deadline_ms = 0;
			}
			if (owner->input.request.body_mode == CK_HTTP_BODY_CONTENT_LENGTH
					&& owner->input.request.content_length
							> owner->policy.maximum_request_body_bytes)
			{
				owner->request_exposed = 0;
				owner->protocol_failed = 1;
				owner->closing = 1;
				ck_net_tls_http_clear_deadlines(owner);
				*request = NULL;
				*event = CK_NET_TLS_HTTP_EVENT_PROTOCOL_ERROR;
				*http_status = 413U;
			}
			return 0;

		case CK_NET_TLS_HTTP_EVENT_BODY:
			if (owner->input.request.body_mode == CK_HTTP_BODY_CHUNKED
					&& owner->input.chunked.total_decoded
							> owner->policy.maximum_request_body_bytes)
			{
				int ack_result =
						ck_net_tls_http_ingress_ack_body_internal(owner);
				if (ack_result != 0) return ack_result;
				owner->protocol_failed = 1;
				owner->closing = 1;
				ck_net_tls_http_clear_deadlines(owner);
				*request = owner->request_exposed
						? &owner->input.request : NULL;
				*body_data = NULL;
				*body_length = 0;
				*event = CK_NET_TLS_HTTP_EVENT_PROTOCOL_ERROR;
				*http_status = 413U;
				return 0;
			}
			owner->body_idle_deadline_ms = 0;
			owner->body_borrow_started_ms = now;
			if (!owner->policy.body_total_counts_backpressure)
			{
				owner->body_total_paused = 1;
			}
			return 0;

		case CK_NET_TLS_HTTP_EVENT_MESSAGE_COMPLETE:
			owner->body_total_deadline_ms = 0;
			owner->body_idle_deadline_ms = 0;
			owner->keep_alive_deadline_ms = 0;
			owner->response_pending = 1;
			return 0;

		case CK_NET_TLS_HTTP_EVENT_NEED_INPUT:
			if (owner->keep_alive_deadline_ms != 0
					&& (owner->staging_size != 0
						|| owner->input.parser.length != 0))
			{
				owner->keep_alive_deadline_ms = 0;
				owner->header_deadline_ms = ck_net_tls_http_deadline_add(
						now, owner->policy.header_timeout_ms);
			}
			if (owner->body_total_deadline_ms != 0
					&& owner->body_idle_deadline_ms == 0
					&& !owner->body_borrowed)
			{
				owner->body_idle_deadline_ms = ck_net_tls_http_deadline_add(
						now, owner->policy.body_idle_timeout_ms);
			}
			break;

		default:
			ck_net_tls_http_clear_deadlines(owner);
			return 0;
		}

		now = GetTickCount64();
		deadline = ck_net_tls_http_nearest_deadline(owner, &phase);
		if (deadline == 0) return -ERROR_INVALID_STATE;
		if (now >= deadline)
		{
			return ck_net_tls_http_emit_timeout(owner, phase, event,
					http_status, transport_error, timeout_phase);
		}
		{
			uint64_t remaining = deadline - now;
			DWORD wait_ms = remaining >= (uint64_t)(INFINITE - 1U)
					? INFINITE - 1U : (DWORD)remaining;
			HANDLE event_handle =
					ck_net_iocp_tls_http_ingress_event(owner);
#ifdef CKARTA_TEST_BUILD
			if (owner->test_before_wait != NULL)
			{
				void (*test_hook)(void *, HANDLE) = owner->test_before_wait;
				void *test_context = owner->test_before_wait_context;
				owner->test_before_wait = NULL;
				owner->test_before_wait_context = NULL;
				test_hook(test_context, event_handle);
			}
#endif
			DWORD wait_result = WaitForSingleObject(event_handle, wait_ms);
			if (wait_result == WAIT_OBJECT_0 || wait_result == WAIT_TIMEOUT)
			{
				continue;
			}
			if (wait_result == WAIT_FAILED)
			{
				DWORD error = GetLastError();
				return ck_net_tls_http_emit_wait_error(owner, error, event,
						transport_error, timeout_phase);
			}
			return ck_net_tls_http_emit_wait_error(owner, ERROR_GEN_FAILURE,
					event, transport_error, timeout_phase);
		}
	}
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
	if (owner != NULL && owner->managed)
	{
		return -ERROR_INVALID_STATE;
	}
	return ck_net_tls_http_ingress_next_event_internal(owner, event,
			request, body_data, body_length, http_status, transport_error);
}

static int ck_net_tls_http_ingress_ack_body_internal(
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


int ck_net_iocp_tls_http_ingress_ack_body(
		ck_net_iocp_tls_http_ingress_t *owner)
{
	uint64_t now;
	uint64_t paused;
	int result;

	if (owner == NULL || !owner->initialized)
	{
		return -ERROR_INVALID_PARAMETER;
	}
	now = GetTickCount64();
	result = ck_net_tls_http_ingress_ack_body_internal(owner);
	if (result != 0 || !owner->managed)
	{
		return result;
	}
	if (owner->body_total_paused)
	{
		paused = now >= owner->body_borrow_started_ms
				? now - owner->body_borrow_started_ms : 0;
		owner->body_total_deadline_ms = ck_net_tls_http_deadline_add(
				owner->body_total_deadline_ms, paused);
		owner->body_total_paused = 0;
	}
	if (owner->policy.body_total_counts_backpressure
			&& owner->body_total_deadline_ms != 0
			&& now >= owner->body_total_deadline_ms)
	{
		owner->timeout_pending = 1;
		owner->pending_timeout_phase =
				CK_NET_TLS_HTTP_DEADLINE_BODY_TOTAL;
	}
	if (owner->input.message_complete && !owner->timeout_pending)
	{
		owner->body_total_deadline_ms = 0;
		owner->body_idle_deadline_ms = 0;
	}
	else if (!owner->input.message_complete
			&& owner->body_total_deadline_ms != 0)
	{
		owner->body_idle_deadline_ms = ck_net_tls_http_deadline_add(
				now, owner->policy.body_idle_timeout_ms);
	}
	owner->body_borrow_started_ms = 0;
	return 0;
}

int ck_net_iocp_tls_http_ingress_bind_request(
		ck_net_iocp_tls_http_ingress_t *owner,
		struct ck_request *request,
		const unsigned char *body,
		size_t body_length,
		uint64_t request_id,
		uint64_t owner_token,
		uint64_t lifetime_token)
{
	ck_request_t *bound_request = (ck_request_t *)request;
	const ck_net_connection_lease_t *lease;
	uintptr_t body_begin;
	uintptr_t body_end;
	uintptr_t staging_begin;
	uintptr_t staging_end;
	int result;

	if (owner == NULL || request == NULL
			|| (body == NULL && body_length != 0)
			|| body_length > (size_t)INT32_MAX
			|| request_id == 0 || request_id > (uint64_t)INT64_MAX
			|| owner_token == 0 || owner_token > (uint64_t)INT64_MAX
			|| lifetime_token == 0 || lifetime_token > (uint64_t)INT64_MAX)
	{
		return -ERROR_INVALID_PARAMETER;
	}

	if (!owner->initialized || !owner->managed || !owner->managed_started
			|| owner->closing || owner->protocol_failed || owner->timeout_pending
			|| owner->request_bound || !owner->request_exposed
			|| !owner->authority_checked || !owner->headers_reported
			|| !owner->input.header_complete || !owner->input.message_complete
			|| !owner->response_pending || owner->body_borrowed
			|| owner->input.pending_body_length != 0
			|| owner->request_sequence == 0 || !owner->transport.initialized)
	{
		return -ERROR_INVALID_STATE;
	}

	if (ck_net_iocp_tls_transport_state(&owner->transport)
			!= CK_NET_TLS_TRANSPORT_OPEN)
	{
		return -ERROR_INVALID_STATE;
	}

	lease = &owner->transport.lease;
	if (owner->registry == NULL || !lease->active
			|| lease->registry != owner->registry || lease->connection == NULL
			|| lease->generation == 0
			|| lease->generation != owner->handle.generation
			|| lease->slot_index != owner->handle.slot_index
			|| !lease->connection->initialized
			|| lease->connection->generation <= 0
			|| (uint64_t)lease->connection->generation != lease->generation)
	{
		return -ERROR_INVALID_DATA;
	}

	/*
	 * An ingress BODY span points into this reusable staging allocation.
	 * Refuse any retained descriptor body that aliases it, even after ack.
	 */
	if (body_length != 0)
	{
		if (owner->staging == NULL || owner->staging_size == 0)
		{
			return -ERROR_INVALID_DATA;
		}
		body_begin = (uintptr_t)body;
		staging_begin = (uintptr_t)owner->staging;
		if ((uintptr_t)body_length > UINTPTR_MAX - body_begin
				|| (uintptr_t)owner->staging_size
						> UINTPTR_MAX - staging_begin)
		{
			return -ERROR_INVALID_PARAMETER;
		}
		body_end = body_begin + (uintptr_t)body_length;
		staging_end = staging_begin + (uintptr_t)owner->staging_size;
		if (body_begin < staging_end && staging_begin < body_end)
		{
			return -ERROR_INVALID_PARAMETER;
		}
	}

	result = ck_request_init_http_for_connection(bound_request,
			&owner->input.request, body, body_length, request_id, owner_token,
			lifetime_token, lease->generation);
	if (result != 0)
	{
		return -ERROR_INVALID_DATA;
	}
	bound_request->ingress_request_sequence = owner->request_sequence;
	owner->request_bound = 1;
	return 0;
}


int ck_net_iocp_tls_http_ingress_next_request(
		ck_net_iocp_tls_http_ingress_t *owner)
{
	if (owner == NULL || !owner->initialized || owner->managed
			|| owner->closing || !owner->input.message_complete
			|| owner->body_borrowed || !owner->request_exposed)
	{
		return -ERROR_INVALID_STATE;
	}
	ck_http_input_next_request(&owner->input);
	owner->request_exposed = 0;
	owner->request_bound = 0;
	owner->authority_checked = 0;
	owner->headers_reported = 0;
	owner->body_prefix_consumed = 0;
	return 0;
}


int ck_net_iocp_tls_http_ingress_response_drained(
		ck_net_iocp_tls_http_ingress_t *owner, int allow_keep_alive)
{
	uint64_t now;

	if (owner == NULL || !owner->initialized || !owner->managed
			|| owner->closing || (allow_keep_alive != 0 && allow_keep_alive != 1)
			|| !owner->response_pending || !owner->input.message_complete
			|| owner->body_borrowed || !owner->request_exposed)
	{
		return -ERROR_INVALID_STATE;
	}
	owner->response_pending = 0;
	if (!allow_keep_alive || owner->input.request.connection_close_required
			|| ck_net_iocp_tls_transport_state(&owner->transport)
					!= CK_NET_TLS_TRANSPORT_OPEN)
	{
		owner->request_exposed = 0;
		owner->request_bound = 0;
		owner->closing = 1;
		ck_net_tls_http_clear_deadlines(owner);
		return 1;
	}

	/* Request storage is reset only after the caller confirms full response drain. */
	ck_http_input_next_request(&owner->input);
	owner->request_exposed = 0;
	owner->request_bound = 0;
	owner->authority_checked = 0;
	owner->headers_reported = 0;
	owner->body_prefix_consumed = 0;
	owner->timeout_pending = 0;
	owner->body_borrow_started_ms = 0;
	owner->body_total_deadline_ms = 0;
	owner->body_idle_deadline_ms = 0;
	now = GetTickCount64();
	if (owner->staging_size != 0)
	{
		owner->header_deadline_ms = ck_net_tls_http_deadline_add(
				now, owner->policy.header_timeout_ms);
		owner->keep_alive_deadline_ms = 0;
	}
	else
	{
		owner->header_deadline_ms = 0;
		owner->keep_alive_deadline_ms = ck_net_tls_http_deadline_add(
				now, owner->policy.keep_alive_timeout_ms);
	}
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
		if (state != CK_NET_TLS_TRANSPORT_PEER_CLOSED
				&& state != CK_NET_TLS_TRANSPORT_LOCAL_CLOSING)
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
	owner->staging = NULL;
	if (owner->memory_reserved)
	{
		result = ck_net_tls_http_memory_budget_release(owner->memory_budget,
				owner->memory_reservation_bytes);
		if (result != 0)
		{
			return result;
		}
		owner->memory_reserved = 0;
	}
	memset(owner, 0, sizeof(*owner));
	return 0;
}
