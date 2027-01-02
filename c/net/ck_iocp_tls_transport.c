#include "ck_iocp_tls_transport.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CK_NET_TLS_PUMP_LIMIT 64U
#define CK_NET_TLS_CIPHERTEXT_CHUNK 16384U
#define CK_NET_TLS_PLAINTEXT_CHUNK 4096U

static void ck_net_tls_transport_signal_locked(
		ck_net_iocp_tls_transport_t *transport)
{
	if (transport->plaintext_size != 0
			|| transport->transport_eof_pending
			|| transport->state == CK_NET_TLS_TRANSPORT_PEER_CLOSED
			|| transport->state == CK_NET_TLS_TRANSPORT_LOCAL_CLOSING
			|| transport->state == CK_NET_TLS_TRANSPORT_FAILED
		|| (transport->handshake_event_enabled
				&& transport->handshake_complete_pending))
	{
		(void)SetEvent(transport->plaintext_event);
	}
	else
	{
		(void)ResetEvent(transport->plaintext_event);
	}
}

static void ck_net_tls_transport_signal_write_locked(
		ck_net_iocp_tls_transport_t *transport)
{
	if (transport->write_event != NULL
			&& (transport->state == CK_NET_TLS_TRANSPORT_FAILED
				|| (transport->outbound_fence_pending
					&& transport->ciphertext_completed_bytes
						>= transport->outbound_fence)))
	{
		(void)SetEvent(transport->write_event);
	}
}

static void ck_net_tls_transport_fail_locked(
		ck_net_iocp_tls_transport_t *transport, DWORD error,
		const char *detail)
{
	char previous_error[sizeof(transport->error)];
	int close_result;

	if (error == ERROR_SUCCESS)
	{
		error = ERROR_GEN_FAILURE;
	}
	if (transport->state != CK_NET_TLS_TRANSPORT_FAILED)
	{
		transport->state = CK_NET_TLS_TRANSPORT_FAILED;
		transport->last_error = error;
		(void)snprintf(transport->error, sizeof(transport->error),
				"%s (Win32 error %lu)", detail == NULL
				? "TLS transport failed" : detail, (unsigned long)error);
	}
	transport->application_write_retry_pending = 0;
	transport->application_write_buffer = NULL;
	transport->application_write_size = 0;
	transport->outbound_fence_pending = 0;
	transport->outbound_fence = 0;
	if (!transport->socket_close_started)
	{
		close_result = ck_net_connection_close(transport->lease.connection);
		if (close_result == 0)
		{
			transport->socket_close_started = 1;
		}
		else
		{
			(void)memcpy(previous_error, transport->error,
					sizeof(previous_error));
			previous_error[sizeof(previous_error) - 1U] = '\0';
			(void)snprintf(transport->error, sizeof(transport->error),
					"%.150s; connection close failed (Win32 error %lu)",
					previous_error, (unsigned long)(-close_result));
		}
	}
	ck_net_tls_transport_signal_locked(transport);
	ck_net_tls_transport_signal_write_locked(transport);
}

static void ck_net_tls_transport_append_plaintext_locked(
		ck_net_iocp_tls_transport_t *transport,
		const unsigned char *data, size_t size)
{
	size_t tail = (transport->plaintext_head + transport->plaintext_size)
			% CK_NET_TLS_PLAINTEXT_CAPACITY;
	size_t first = CK_NET_TLS_PLAINTEXT_CAPACITY - tail;

	if (first > size)
	{
		first = size;
	}
	memcpy(transport->plaintext + tail, data, first);
	if (size > first)
	{
		memcpy(transport->plaintext, data + first, size - first);
	}
	transport->plaintext_size += size;
	ck_net_tls_transport_signal_locked(transport);
}

static void ck_net_tls_transport_pump_locked(
		ck_net_iocp_tls_transport_t *transport)
{
	unsigned int iteration;

	for (iteration = 0; iteration < CK_NET_TLS_PUMP_LIMIT; iteration++)
	{
		int progressed = 0;
		ck_tls_result_t tls_result;

		if (transport->state == CK_NET_TLS_TRANSPORT_FAILED)
		{
			break;
		}

		if (transport->ciphertext_offset < transport->ciphertext_size)
		{
			size_t accepted = 0;
			size_t remaining = transport->ciphertext_size
					- transport->ciphertext_offset;
			tls_result = ck_tls_session_feed_ciphertext(&transport->session,
					transport->ciphertext + transport->ciphertext_offset,
					remaining, &accepted);
			transport->ciphertext_offset += accepted;
			if (accepted != 0)
			{
				progressed = 1;
			}
			if (tls_result != CK_TLS_OK && tls_result != CK_TLS_AGAIN)
			{
				ck_net_tls_transport_fail_locked(transport,
						ERROR_INVALID_DATA,
						ck_tls_session_error(&transport->session));
				break;
			}
			if (transport->ciphertext_offset
					== transport->ciphertext_size)
			{
				transport->ciphertext_offset = 0;
				transport->ciphertext_size = 0;
			}
		}


		if (transport->state == CK_NET_TLS_TRANSPORT_HANDSHAKING)
		{
			tls_result = ck_tls_session_handshake(&transport->session);
			if (tls_result == CK_TLS_COMPLETE)
			{
				transport->state = CK_NET_TLS_TRANSPORT_OPEN;
				transport->handshake_complete_pending = 1;
				transport->want_read = 0;
				progressed = 1;
			}
			else if (tls_result == CK_TLS_WANT_READ)
			{
				transport->want_read = 1;
			}
			else if (tls_result == CK_TLS_WANT_WRITE)
			{
				transport->want_read = 0;
			}
			else
			{
				ck_net_tls_transport_fail_locked(transport,
						ERROR_INVALID_DATA,
						ck_tls_session_error(&transport->session));
			}
		}

		/*
		 * EOF during the TLS handshake cannot be deferred to the HTTP
		 * consumer. If the final handshake flight completed above, state
		 * is OPEN and EOF stays pending until plaintext has been consumed.
		 */
		if (transport->state == CK_NET_TLS_TRANSPORT_HANDSHAKING
				&& transport->transport_eof_pending
				&& transport->ciphertext_size == 0
				&& !transport->transport_eof_signalled)
		{
			tls_result = ck_tls_session_notify_transport_eof(
					&transport->session);
			if (tls_result != CK_TLS_OK)
			{
				ck_net_tls_transport_fail_locked(transport,
						ERROR_INVALID_DATA,
						ck_tls_session_error(&transport->session));
				break;
			}
			transport->transport_eof_signalled = 1;
			progressed = 1;
		}

		if (transport->state == CK_NET_TLS_TRANSPORT_LOCAL_CLOSING
				&& !transport->local_shutdown_complete)
		{
			tls_result = ck_tls_session_shutdown_local(&transport->session);
			if (tls_result == CK_TLS_OK)
			{
				transport->local_shutdown_complete = 1;
				transport->want_read = 0;
				progressed = 1;
			}
			else if (tls_result == CK_TLS_WANT_READ)
			{
				transport->want_read = 1;
			}
			else if (tls_result == CK_TLS_WANT_WRITE)
			{
				transport->want_read = 0;
			}
			else
			{
				ck_net_tls_transport_fail_locked(transport,
						ERROR_INVALID_DATA,
						ck_tls_session_error(&transport->session));
				break;
			}
		}

		if (transport->state == CK_NET_TLS_TRANSPORT_OPEN)
		{
			while (!transport->application_write_retry_pending
					&& transport->plaintext_size
						< CK_NET_TLS_PLAINTEXT_CAPACITY)
			{
				unsigned char plaintext[CK_NET_TLS_PLAINTEXT_CHUNK];
				size_t capacity = CK_NET_TLS_PLAINTEXT_CAPACITY
						- transport->plaintext_size;
				size_t received = 0;

				if (capacity > sizeof(plaintext))
				{
					capacity = sizeof(plaintext);
				}
				tls_result = ck_tls_session_read_plaintext(
						&transport->session, plaintext, capacity,
						&received);
				if (tls_result == CK_TLS_OK)
				{
					if (received == 0)
					{
						break;
					}
					ck_net_tls_transport_append_plaintext_locked(
							transport, plaintext, received);
					progressed = 1;
					continue;
				}
				if (tls_result == CK_TLS_PEER_CLOSED)
				{
					transport->state = CK_NET_TLS_TRANSPORT_PEER_CLOSED;
					transport->close_after_send = 1;
					transport->want_read = 0;
					progressed = 1;
					break;
				}
				if (tls_result == CK_TLS_WANT_READ)
				{
					transport->want_read = 1;
					break;
				}
				if (tls_result == CK_TLS_WANT_WRITE)
				{
					transport->want_read = 0;
					break;
				}
				if (tls_result == CK_TLS_AGAIN)
				{
					break;
				}
				ck_net_tls_transport_fail_locked(transport,
						ERROR_INVALID_DATA,
						ck_tls_session_error(&transport->session));
				break;
			}
		}

		if (transport->state == CK_NET_TLS_TRANSPORT_PEER_CLOSED
				&& !transport->shutdown_complete)
		{
			tls_result = ck_tls_session_shutdown(&transport->session);
			if (tls_result == CK_TLS_COMPLETE)
			{
				transport->shutdown_complete = 1;
				transport->want_read = 0;
				progressed = 1;
			}
			else if (tls_result == CK_TLS_WANT_READ)
			{
				transport->want_read = 1;
			}
			else if (tls_result == CK_TLS_WANT_WRITE)
			{
				transport->want_read = 0;
			}
			else
			{
				ck_net_tls_transport_fail_locked(transport,
						ERROR_INVALID_DATA,
						ck_tls_session_error(&transport->session));
				break;
			}
		}

		if (ck_tls_session_pending_ciphertext(&transport->session) != 0
				&& !transport->send_pending)
		{
			unsigned char encrypted[CK_NET_TLS_CIPHERTEXT_CHUNK];
			size_t produced = 0;

			tls_result = ck_tls_session_pull_ciphertext(
					&transport->session, encrypted,
					sizeof(encrypted), &produced);
			if (tls_result != CK_TLS_OK || produced == 0)
			{
				ck_net_tls_transport_fail_locked(transport,
						ERROR_INVALID_DATA,
						ck_tls_session_error(&transport->session));
				break;
			}
			if (transport->ciphertext_submitted_bytes
					> UINT64_MAX - (uint64_t)produced)
			{
				ck_net_tls_transport_fail_locked(transport,
						ERROR_ARITHMETIC_OVERFLOW,
						"encrypted send byte counter overflow");
				break;
			}
			transport->send_pending = 1;
			transport->send_pending_size = (DWORD)produced;
			{
				int submit_result = ck_net_connection_post_send(
						transport->lease.connection, NULL,
						encrypted, produced);
				if (submit_result < 0)
				{
					transport->send_pending = 0;
					transport->send_pending_size = 0;
					ck_net_tls_transport_fail_locked(transport,
							(DWORD)(-submit_result),
							"WSASend submission failed");
					break;
				}
			}
			transport->ciphertext_submitted_bytes += (uint64_t)produced;
			progressed = 1;
		}

		if (transport->state != CK_NET_TLS_TRANSPORT_FAILED
				&& transport->want_read
				&& transport->ciphertext_size == 0
				&& !transport->receive_pending
				&& !transport->transport_eof_pending
				&& transport->plaintext_size
						< CK_NET_TLS_PLAINTEXT_CAPACITY)
		{
			int submit_result;
			transport->receive_pending = 1;
			submit_result = ck_net_connection_post_receive(
					transport->lease.connection);
			if (submit_result < 0)
			{
				transport->receive_pending = 0;
				ck_net_tls_transport_fail_locked(transport,
						(DWORD)(-submit_result),
						"WSARecv submission failed");
				break;
			}
			progressed = 1;
		}

		if (transport->close_after_send
				&& ((transport->state == CK_NET_TLS_TRANSPORT_PEER_CLOSED
						&& transport->shutdown_complete)
					|| (transport->state == CK_NET_TLS_TRANSPORT_LOCAL_CLOSING
						&& transport->local_shutdown_complete))
				&& !transport->send_pending
				&& ck_tls_session_pending_ciphertext(&transport->session) == 0
				&& !transport->socket_close_started)
		{
			int close_result = ck_net_connection_close(
					transport->lease.connection);
			if (close_result != 0)
			{
				ck_net_tls_transport_fail_locked(transport,
						(DWORD)(-close_result),
						"closesocket after TLS shutdown failed");
				break;
			}
			transport->socket_close_started = 1;
			progressed = 1;
		}

		ck_net_tls_transport_signal_locked(transport);
		ck_net_tls_transport_signal_write_locked(transport);
		if (!progressed)
		{
			break;
		}
	}
}

typedef int (*ck_net_iocp_tls_session_init_pt)(
		ck_tls_session_t *session, void *context);

typedef struct ck_net_iocp_tls_listener_session_context
{
	ck_tls_context_set_t *context_set;
	size_t listener_index;
} ck_net_iocp_tls_listener_session_context_t;

static int ck_net_iocp_tls_session_init_legacy(
		ck_tls_session_t *session, void *context)
{
	return ck_tls_session_init(session, (ck_tls_server_t *)context);
}

static int ck_net_iocp_tls_session_init_for_listener(
		ck_tls_session_t *session, void *context)
{
	ck_net_iocp_tls_listener_session_context_t *listener_context =
			(ck_net_iocp_tls_listener_session_context_t *)context;
	return ck_tls_session_init_for_listener(listener_context->context_set,
			listener_context->listener_index, session);
}

static int ck_net_iocp_tls_transport_init_with_session(
		ck_net_iocp_tls_transport_t *transport,
		ck_net_connection_lease_t *lease,
		ck_net_iocp_tls_session_init_pt session_init,
		void *session_context)
{
	ck_net_connection_t *connection;
	ck_net_connection_registry_t *registry;
	DWORD error;
	int result;
	int tls_result;

	if (transport == NULL || session_init == NULL
			|| lease == NULL || !lease->active || lease->registry == NULL
			|| lease->connection == NULL || transport->initialized)
	{
		return -ERROR_INVALID_PARAMETER;
	}
	registry = lease->registry;
	connection = lease->connection;
	if (!registry->initialized || registry->runtime == NULL
			|| lease->slot_index >= registry->capacity
			|| connection->runtime != registry->runtime
			|| !connection->initialized)
	{
		return -ERROR_INVALID_DATA;
	}

	memset(transport, 0, sizeof(*transport));
	if (!InitializeCriticalSectionEx(&transport->lock, 0, 0))
	{
		error = GetLastError();
		return -(int)(error == ERROR_SUCCESS ? ERROR_GEN_FAILURE : error);
	}
	transport->plaintext = (unsigned char *)malloc(
			CK_NET_TLS_PLAINTEXT_CAPACITY);
	if (transport->plaintext == NULL)
	{
		DeleteCriticalSection(&transport->lock);
		memset(transport, 0, sizeof(*transport));
		return -ERROR_NOT_ENOUGH_MEMORY;
	}
	transport->plaintext_event = CreateEventW(NULL, TRUE, FALSE, NULL);
	if (transport->plaintext_event == NULL)
	{
		error = GetLastError();
		free(transport->plaintext);
		DeleteCriticalSection(&transport->lock);
		memset(transport, 0, sizeof(*transport));
		return -(int)(error == ERROR_SUCCESS ? ERROR_GEN_FAILURE : error);
	}
	transport->write_event = CreateEventW(NULL, TRUE, FALSE, NULL);
	if (transport->write_event == NULL)
	{
		error = GetLastError();
		CloseHandle(transport->plaintext_event);
		free(transport->plaintext);
		DeleteCriticalSection(&transport->lock);
		memset(transport, 0, sizeof(*transport));
		return -(int)(error == ERROR_SUCCESS ? ERROR_GEN_FAILURE : error);
	}
	tls_result = session_init(&transport->session, session_context);
	if (tls_result != CK_TLS_OK)
	{
		CloseHandle(transport->write_event);
		CloseHandle(transport->plaintext_event);
		free(transport->plaintext);
		DeleteCriticalSection(&transport->lock);
		memset(transport, 0, sizeof(*transport));
		return tls_result == CK_TLS_BUSY ? -ERROR_BUSY : -ERROR_INVALID_DATA;
	}
	result = ck_net_connection_set_completion_handler(connection,
			ck_net_iocp_tls_transport_completion, transport);
	if (result != 0)
	{
		(void)ck_tls_session_destroy(&transport->session);
		CloseHandle(transport->write_event);
		CloseHandle(transport->plaintext_event);
		free(transport->plaintext);
		DeleteCriticalSection(&transport->lock);
		memset(transport, 0, sizeof(*transport));
		return result;
	}
	transport->lease = *lease;
	memset(lease, 0, sizeof(*lease));
	transport->state = CK_NET_TLS_TRANSPORT_READY;
	transport->initialized = 1;
	return 0;
}

int ck_net_iocp_tls_transport_init_with_lease(
		ck_net_iocp_tls_transport_t *transport,
		ck_tls_server_t *server,
		ck_net_connection_lease_t *lease)
{
	if (server == NULL || !server->initialized)
	{
		return -ERROR_INVALID_PARAMETER;
	}
	return ck_net_iocp_tls_transport_init_with_session(transport, lease,
			ck_net_iocp_tls_session_init_legacy, server);
}

int ck_net_iocp_tls_transport_init_for_listener_with_lease(
		ck_net_iocp_tls_transport_t *transport,
		ck_tls_context_set_t *context_set, size_t listener_index,
		ck_net_connection_lease_t *lease)
{
	ck_net_iocp_tls_listener_session_context_t listener_context;

	if (context_set == NULL || !context_set->initialized
			|| listener_index >= context_set->listener_count)
	{
		return -ERROR_INVALID_PARAMETER;
	}
	listener_context.context_set = context_set;
	listener_context.listener_index = listener_index;
	return ck_net_iocp_tls_transport_init_with_session(transport, lease,
			ck_net_iocp_tls_session_init_for_listener, &listener_context);
}

int ck_net_iocp_tls_transport_init(
		ck_net_iocp_tls_transport_t *transport,
		ck_tls_server_t *server,
		ck_net_connection_registry_t *registry,
		const ck_net_connection_handle_t *handle)
{
	ck_net_connection_lease_t lease;
	int result;

	if (transport == NULL || server == NULL || !server->initialized
			|| registry == NULL || !registry->initialized || handle == NULL
			|| transport->initialized)
	{
		return -ERROR_INVALID_PARAMETER;
	}
	memset(&lease, 0, sizeof(lease));
	result = ck_net_connection_registry_acquire(registry, handle, &lease);
	if (result != 0)
	{
		return result;
	}
	result = ck_net_iocp_tls_transport_init_with_lease(
			transport, server, &lease);
	if (lease.active)
	{
		int release_result = ck_net_connection_registry_release(&lease);
		if (result == 0 && release_result != 0)
		{
			return release_result;
		}
	}
	return result;
}

int ck_net_iocp_tls_transport_init_for_listener(
		ck_net_iocp_tls_transport_t *transport,
		ck_tls_context_set_t *context_set, size_t listener_index,
		ck_net_connection_registry_t *registry,
		const ck_net_connection_handle_t *handle)
{
	ck_net_connection_lease_t lease;
	int result;

	if (transport == NULL || context_set == NULL || registry == NULL
			|| !registry->initialized || handle == NULL
			|| transport->initialized)
	{
		return -ERROR_INVALID_PARAMETER;
	}
	memset(&lease, 0, sizeof(lease));
	result = ck_net_connection_registry_acquire(registry, handle, &lease);
	if (result != 0)
	{
		return result;
	}
	result = ck_net_iocp_tls_transport_init_for_listener_with_lease(
			transport, context_set, listener_index, &lease);
	if (lease.active)
	{
		int release_result = ck_net_connection_registry_release(&lease);
		if (result == 0 && release_result != 0)
		{
			return release_result;
		}
	}
	return result;
}


int ck_net_iocp_tls_transport_enable_handshake_event(
		ck_net_iocp_tls_transport_t *transport)
{
	if (transport == NULL || !transport->initialized)
	{
		return -ERROR_INVALID_PARAMETER;
	}
	EnterCriticalSection(&transport->lock);
	if (transport->state != CK_NET_TLS_TRANSPORT_READY)
	{
		LeaveCriticalSection(&transport->lock);
		return -ERROR_INVALID_STATE;
	}
	transport->handshake_event_enabled = 1;
	ck_net_tls_transport_signal_locked(transport);
	LeaveCriticalSection(&transport->lock);
	return 0;
}

int ck_net_iocp_tls_transport_start(
		ck_net_iocp_tls_transport_t *transport)
{
	if (transport == NULL || !transport->initialized)
	{
		return -ERROR_INVALID_PARAMETER;
	}
	EnterCriticalSection(&transport->lock);
	if (transport->state != CK_NET_TLS_TRANSPORT_READY)
	{
		LeaveCriticalSection(&transport->lock);
		return -ERROR_INVALID_STATE;
	}
	transport->state = CK_NET_TLS_TRANSPORT_HANDSHAKING;
	transport->want_read = 1;
	ck_net_tls_transport_pump_locked(transport);
	{
		int result = transport->state == CK_NET_TLS_TRANSPORT_FAILED
				? -(int)transport->last_error : 0;
		LeaveCriticalSection(&transport->lock);
		return result;
	}
}

int ck_net_iocp_tls_transport_completion(
		void *context, const ck_net_iocp_completion_t *completion)
{
	ck_net_iocp_tls_transport_t *transport =
			(ck_net_iocp_tls_transport_t *)context;
	ck_net_io_result_t io_result;
	ck_net_operation_kind_t kind;
	int retire_result;
	int callback_result = 0;
	int write_progress = 0;

	if (transport == NULL || !transport->initialized
			|| completion == NULL || completion->overlapped == NULL)
	{
		return -ERROR_INVALID_PARAMETER;
	}
	InterlockedIncrement(&transport->active_callbacks);
	if (ck_net_iocp_completion_kind(completion, &kind) != 0
			|| (kind != CK_NET_OPERATION_RECEIVE
					&& kind != CK_NET_OPERATION_SEND))
	{
		callback_result = -ERROR_INVALID_DATA;
		goto callback_exit;
	}
	retire_result = ck_net_connection_retire(completion, &io_result);
	if (retire_result < 0)
	{
		callback_result = retire_result;
		goto callback_exit;
	}
	if (retire_result == 0)
	{
		goto callback_exit;
	}

	EnterCriticalSection(&transport->lock);
	if (io_result.connection_generation
			!= transport->lease.connection->generation
			|| io_result.kind != kind)
	{
		ck_net_tls_transport_fail_locked(transport, ERROR_INVALID_DATA,
				"IOCP completion connection identity mismatch");
		callback_result = -ERROR_INVALID_DATA;
	}
	else if (kind == CK_NET_OPERATION_SEND)
	{
		transport->send_pending = 0;
		if (io_result.error != ERROR_SUCCESS)
		{
			transport->send_pending_size = 0;
			if (!(io_result.cancelled_by_close
					&& (transport->state == CK_NET_TLS_TRANSPORT_FAILED
						|| (transport->state
								== CK_NET_TLS_TRANSPORT_LOCAL_CLOSING
							&& transport->socket_close_started))))
			{
				ck_net_tls_transport_fail_locked(transport, io_result.error,
						"encrypted socket send failed");
				callback_result = -(int)io_result.error;
			}
		}
		else if (io_result.bytes_transferred != transport->send_pending_size
				|| transport->ciphertext_completed_bytes
					> transport->ciphertext_submitted_bytes
				|| (uint64_t)io_result.bytes_transferred
					> transport->ciphertext_submitted_bytes
						- transport->ciphertext_completed_bytes
				|| transport->ciphertext_completed_bytes
					> UINT64_MAX - (uint64_t)io_result.bytes_transferred)
		{
			transport->send_pending_size = 0;
			ck_net_tls_transport_fail_locked(transport, ERROR_INVALID_DATA,
					"encrypted SEND completion byte count mismatch");
			callback_result = -ERROR_INVALID_DATA;
		}
		else
		{
			transport->ciphertext_completed_bytes +=
					(uint64_t)io_result.bytes_transferred;
			transport->send_pending_size = 0;
			write_progress = 1;
#if defined(CKARTA_TEST_BUILD)
			transport->test_partial_send_completions +=
					io_result.partial_completions;
#endif
		}
	}
	else
	{
		transport->receive_pending = 0;
		if (io_result.error != ERROR_SUCCESS)
		{
			if (!(io_result.cancelled_by_close
					&& (transport->state == CK_NET_TLS_TRANSPORT_FAILED
						|| (transport->state
								== CK_NET_TLS_TRANSPORT_LOCAL_CLOSING
							&& transport->socket_close_started))))
			{
				ck_net_tls_transport_fail_locked(transport, io_result.error,
						"encrypted socket receive failed");
				callback_result = -(int)io_result.error;
			}
		}
		else if (transport->state == CK_NET_TLS_TRANSPORT_LOCAL_CLOSING
				&& (transport->local_shutdown_complete
						|| transport->socket_close_started))
		{
			/* A local close is terminal: discard successful RECEIVE data once
			 * the local alert is staged, while still retiring the operation. */
		}
		else if (io_result.peer_eof)
		{
			transport->transport_eof_pending = 1;
			transport->want_read = 0;
			write_progress = 1;
		}
		else if (io_result.bytes_transferred != 0)
		{
			if (transport->ciphertext_size != 0
					|| io_result.buffer == NULL
					|| io_result.bytes_transferred
							> io_result.buffer_capacity
					|| io_result.bytes_transferred
							> sizeof(transport->ciphertext))
			{
				ck_net_tls_transport_fail_locked(transport,
						ERROR_INVALID_DATA,
						"invalid encrypted receive buffer range");
				callback_result = -ERROR_INVALID_DATA;
			}
			else
			{
				memcpy(transport->ciphertext, io_result.buffer,
						io_result.bytes_transferred);
				transport->ciphertext_offset = 0;
				transport->ciphertext_size =
						io_result.bytes_transferred;
				transport->want_read = 0;
				write_progress = 1;
			}
		}
	}
	ck_net_io_result_release(&io_result);
	if (transport->state != CK_NET_TLS_TRANSPORT_FAILED)
	{
		ck_net_tls_transport_pump_locked(transport);
	}
	if (write_progress && transport->application_write_retry_pending)
	{
		(void)SetEvent(transport->write_event);
	}
	ck_net_tls_transport_signal_write_locked(transport);
	LeaveCriticalSection(&transport->lock);

callback_exit:
	InterlockedDecrement(&transport->active_callbacks);
	return callback_result;
}

int ck_net_iocp_tls_transport_read_plaintext(
		ck_net_iocp_tls_transport_t *transport,
		void *buffer, size_t capacity, size_t *bytes_read)
{
	size_t first;
	int result = 0;

	if (bytes_read != NULL)
	{
		*bytes_read = 0;
	}
	if (transport == NULL || !transport->initialized || bytes_read == NULL
			|| (buffer == NULL && capacity != 0))
	{
		return -ERROR_INVALID_PARAMETER;
	}
	if (capacity == 0)
	{
		return 0;
	}
	EnterCriticalSection(&transport->lock);
	/* A read attempt acknowledges the one-shot handshake transition event. */
	transport->handshake_complete_pending = 0;

	/*
	 * TCP EOF is not a TLS close_notify. In OPEN state, first drain any
	 * plaintext already available from OpenSSL. Only an empty read by the
	 * HTTP consumer forwards EOF into the TLS BIO.
	 */
	if (transport->plaintext_size == 0
			&& transport->state == CK_NET_TLS_TRANSPORT_OPEN
			&& transport->transport_eof_pending
			&& !transport->transport_eof_signalled)
	{
		ck_tls_result_t tls_result;

		ck_net_tls_transport_pump_locked(transport);
		if (transport->plaintext_size == 0
				&& transport->state == CK_NET_TLS_TRANSPORT_OPEN)
		{
			tls_result = ck_tls_session_notify_transport_eof(
					&transport->session);
			if (tls_result != CK_TLS_OK)
			{
				ck_net_tls_transport_fail_locked(transport,
						ERROR_INVALID_DATA,
						ck_tls_session_error(&transport->session));
			}
			else
			{
				transport->transport_eof_signalled = 1;
				ck_net_tls_transport_pump_locked(transport);
				if (transport->state == CK_NET_TLS_TRANSPORT_OPEN
						&& transport->plaintext_size == 0)
				{
					ck_net_tls_transport_fail_locked(transport,
							ERROR_INVALID_DATA,
							"TLS peer TCP EOF without close_notify");
				}
			}
		}
	}

	if (transport->plaintext_size != 0)
	{
		size_t amount = capacity < transport->plaintext_size
				? capacity : transport->plaintext_size;
		first = CK_NET_TLS_PLAINTEXT_CAPACITY - transport->plaintext_head;
		if (first > amount)
		{
			first = amount;
		}
		memcpy(buffer, transport->plaintext + transport->plaintext_head,
				first);
		if (amount > first)
		{
			memcpy((unsigned char *)buffer + first, transport->plaintext,
					amount - first);
		}
		transport->plaintext_head = (transport->plaintext_head + amount)
				% CK_NET_TLS_PLAINTEXT_CAPACITY;
		transport->plaintext_size -= amount;
		*bytes_read = amount;
		ck_net_tls_transport_pump_locked(transport);
	}
	else if (transport->state == CK_NET_TLS_TRANSPORT_FAILED)
	{
		result = -(int)(transport->last_error == ERROR_SUCCESS
				? ERROR_GEN_FAILURE : transport->last_error);
	}
	ck_net_tls_transport_signal_locked(transport);
	LeaveCriticalSection(&transport->lock);
	return result;
}


ck_tls_result_t ck_net_iocp_tls_transport_write_plaintext(
		ck_net_iocp_tls_transport_t *transport,
		const void *buffer, size_t size, uint64_t *outbound_fence)
{
	size_t bytes_written = 0;
	size_t pending_ciphertext;
	uint64_t fence;
	ck_tls_result_t tls_result;

	if (outbound_fence != NULL)
	{
		*outbound_fence = 0;
	}
	if (transport == NULL || !transport->initialized
			|| buffer == NULL || size == 0
			|| size > CK_TLS_MAX_WRITE_SIZE || outbound_fence == NULL)
	{
		return CK_TLS_INVALID;
	}

	EnterCriticalSection(&transport->lock);
	if (transport->state == CK_NET_TLS_TRANSPORT_FAILED)
	{
		LeaveCriticalSection(&transport->lock);
		return CK_TLS_ERROR;
	}
	if (transport->state != CK_NET_TLS_TRANSPORT_OPEN)
	{
		LeaveCriticalSection(&transport->lock);
		return CK_TLS_INVALID;
	}
	if (transport->outbound_fence_pending)
	{
		LeaveCriticalSection(&transport->lock);
		return CK_TLS_BUSY;
	}
	if (transport->application_write_retry_pending
			&& (transport->application_write_buffer != buffer
				|| transport->application_write_size != size))
	{
		LeaveCriticalSection(&transport->lock);
		return CK_TLS_BUSY;
	}

	(void)ResetEvent(transport->write_event);
	tls_result = ck_tls_session_write_plaintext(&transport->session,
			buffer, size, &bytes_written);
	if (tls_result == CK_TLS_WANT_READ || tls_result == CK_TLS_WANT_WRITE)
	{
		transport->application_write_retry_pending = 1;
		transport->application_write_buffer = buffer;
		transport->application_write_size = size;
		transport->want_read = tls_result == CK_TLS_WANT_READ;
		ck_net_tls_transport_pump_locked(transport);
		if (transport->state == CK_NET_TLS_TRANSPORT_FAILED)
		{
			tls_result = CK_TLS_ERROR;
		}
	}
	else if (tls_result == CK_TLS_OK)
	{
		if (bytes_written != size)
		{
			ck_net_tls_transport_fail_locked(transport, ERROR_INVALID_DATA,
					"OpenSSL accepted a partial application write unexpectedly");
			tls_result = CK_TLS_ERROR;
		}
		else
		{
			transport->application_write_retry_pending = 0;
			transport->application_write_buffer = NULL;
			transport->application_write_size = 0;
			transport->want_read = 0;
			pending_ciphertext =
					ck_tls_session_pending_ciphertext(&transport->session);
			if ((uint64_t)pending_ciphertext
						> UINT64_MAX - transport->ciphertext_submitted_bytes
					|| transport->ciphertext_completed_bytes
						> transport->ciphertext_submitted_bytes)
			{
				ck_net_tls_transport_fail_locked(transport,
						ERROR_ARITHMETIC_OVERFLOW,
						"outbound TLS fence counter overflow");
				tls_result = CK_TLS_ERROR;
			}
			else
			{
				fence = transport->ciphertext_submitted_bytes
						+ (uint64_t)pending_ciphertext;
				if (fence == 0
						|| fence < transport->ciphertext_completed_bytes)
				{
					ck_net_tls_transport_fail_locked(transport,
							ERROR_INVALID_DATA,
							"outbound TLS fence is outside submitted byte range");
					tls_result = CK_TLS_ERROR;
				}
				else
				{
					transport->outbound_fence = fence;
					transport->outbound_fence_pending = 1;
					*outbound_fence = fence;
					if (transport->ciphertext_completed_bytes >= fence)
					{
						(void)SetEvent(transport->write_event);
					}
					else
					{
						(void)ResetEvent(transport->write_event);
					}
					ck_net_tls_transport_pump_locked(transport);
					if (transport->state == CK_NET_TLS_TRANSPORT_FAILED)
					{
						*outbound_fence = 0;
						tls_result = CK_TLS_ERROR;
					}
				}
			}
		}
	}
	else if (tls_result != CK_TLS_BUSY)
	{
		ck_net_tls_transport_fail_locked(transport, ERROR_INVALID_DATA,
				ck_tls_session_error(&transport->session));
		tls_result = CK_TLS_ERROR;
	}

	LeaveCriticalSection(&transport->lock);
	return tls_result;
}

HANDLE ck_net_iocp_tls_transport_write_event(
		ck_net_iocp_tls_transport_t *transport)
{
	return transport == NULL || !transport->initialized
			? NULL : transport->write_event;
}

int ck_net_iocp_tls_transport_outbound_fence_drained(
		ck_net_iocp_tls_transport_t *transport,
		uint64_t outbound_fence, int *is_drained)
{
	int result = 0;

	if (is_drained != NULL)
	{
		*is_drained = 0;
	}
	if (transport == NULL || !transport->initialized
			|| outbound_fence == 0 || is_drained == NULL)
	{
		return -ERROR_INVALID_PARAMETER;
	}
	EnterCriticalSection(&transport->lock);
	if (transport->state == CK_NET_TLS_TRANSPORT_FAILED)
	{
		result = -(int)(transport->last_error == ERROR_SUCCESS
				? ERROR_GEN_FAILURE : transport->last_error);
	}
	else if (!transport->outbound_fence_pending
			|| transport->outbound_fence != outbound_fence)
	{
		result = -ERROR_INVALID_DATA;
	}
	else
	{
		*is_drained = transport->ciphertext_completed_bytes
				>= outbound_fence;
	}
	LeaveCriticalSection(&transport->lock);
	return result;
}

int ck_net_iocp_tls_transport_release_outbound_fence(
		ck_net_iocp_tls_transport_t *transport, uint64_t outbound_fence)
{
	int result = 0;

	if (transport == NULL || !transport->initialized
			|| outbound_fence == 0)
	{
		return -ERROR_INVALID_PARAMETER;
	}
	EnterCriticalSection(&transport->lock);
	if (transport->state == CK_NET_TLS_TRANSPORT_FAILED)
	{
		result = -(int)(transport->last_error == ERROR_SUCCESS
				? ERROR_GEN_FAILURE : transport->last_error);
	}
	else if (!transport->outbound_fence_pending
			|| transport->outbound_fence != outbound_fence)
	{
		result = -ERROR_INVALID_DATA;
	}
	else if (transport->ciphertext_completed_bytes < outbound_fence)
	{
		result = -ERROR_BUSY;
	}
	else
	{
		transport->outbound_fence_pending = 0;
		transport->outbound_fence = 0;
		(void)ResetEvent(transport->write_event);
	}
	LeaveCriticalSection(&transport->lock);
	return result;
}

HANDLE ck_net_iocp_tls_transport_event(
		ck_net_iocp_tls_transport_t *transport)
{
	return transport == NULL || !transport->initialized
			? NULL : transport->plaintext_event;
}

ck_net_tls_transport_state_t ck_net_iocp_tls_transport_state(
		ck_net_iocp_tls_transport_t *transport)
{
	ck_net_tls_transport_state_t state;
	if (transport == NULL || !transport->initialized)
	{
		return CK_NET_TLS_TRANSPORT_FAILED;
	}
	EnterCriticalSection(&transport->lock);
	state = transport->state;
	LeaveCriticalSection(&transport->lock);
	return state;
}

int ck_net_iocp_tls_transport_get_error(
		ck_net_iocp_tls_transport_t *transport,
		char *buffer, size_t capacity)
{
	if (transport == NULL || !transport->initialized
			|| buffer == NULL || capacity == 0)
	{
		return -ERROR_INVALID_PARAMETER;
	}
	EnterCriticalSection(&transport->lock);
	(void)snprintf(buffer, capacity, "%s", transport->error);
	LeaveCriticalSection(&transport->lock);
	return 0;
}

DWORD ck_net_iocp_tls_transport_last_error(
		ck_net_iocp_tls_transport_t *transport)
{
	DWORD error;

	if (transport == NULL || !transport->initialized)
	{
		return ERROR_INVALID_PARAMETER;
	}
	EnterCriticalSection(&transport->lock);
	error = transport->last_error;
	LeaveCriticalSection(&transport->lock);
	return error;
}

int ck_net_iocp_tls_transport_graceful_close(
		ck_net_iocp_tls_transport_t *transport)
{
	int result = 0;

	if (transport == NULL || !transport->initialized)
	{
		return -ERROR_INVALID_PARAMETER;
	}
	EnterCriticalSection(&transport->lock);
	if (transport->state != CK_NET_TLS_TRANSPORT_OPEN)
	{
		result = transport->state == CK_NET_TLS_TRANSPORT_LOCAL_CLOSING
				? -ERROR_BUSY : -ERROR_INVALID_STATE;
	}
	else if (transport->application_write_retry_pending
			|| transport->outbound_fence_pending || transport->send_pending
			|| transport->ciphertext_submitted_bytes
					!= transport->ciphertext_completed_bytes
			|| transport->transport_eof_pending
			|| ck_tls_session_pending_ciphertext(&transport->session) != 0)
	{
		result = -ERROR_BUSY;
	}
	else
	{
		transport->state = CK_NET_TLS_TRANSPORT_LOCAL_CLOSING;
		transport->close_after_send = 1;
		transport->want_read = 0;
		transport->plaintext_head = 0;
		transport->plaintext_size = 0;
		transport->ciphertext_offset = 0;
		transport->ciphertext_size = 0;
		ck_net_tls_transport_pump_locked(transport);
		if (transport->state == CK_NET_TLS_TRANSPORT_FAILED)
		{
			result = -(int)(transport->last_error == ERROR_SUCCESS
					? ERROR_GEN_FAILURE : transport->last_error);
		}
	}
	ck_net_tls_transport_signal_locked(transport);
	LeaveCriticalSection(&transport->lock);
	return result;
}

int ck_net_iocp_tls_transport_abort(
		ck_net_iocp_tls_transport_t *transport, DWORD error,
		const char *detail)
{
	int result;

	if (transport == NULL || !transport->initialized)
	{
		return -ERROR_INVALID_PARAMETER;
	}
	EnterCriticalSection(&transport->lock);
	ck_net_tls_transport_fail_locked(transport, error, detail);
	result = transport->socket_close_started ? 0 : -ERROR_BUSY;
	LeaveCriticalSection(&transport->lock);
	return result;
}

int ck_net_iocp_tls_transport_destroy(
		ck_net_iocp_tls_transport_t *transport)
{
	ck_net_connection_t *connection;
	int socket_open;
	int result;

	if (transport == NULL || !transport->initialized)
	{
		return -ERROR_INVALID_PARAMETER;
	}
	connection = transport->lease.connection;
	EnterCriticalSection(&transport->lock);
	if ((transport->state != CK_NET_TLS_TRANSPORT_PEER_CLOSED
			&& transport->state != CK_NET_TLS_TRANSPORT_FAILED
			&& !(transport->state == CK_NET_TLS_TRANSPORT_LOCAL_CLOSING
					&& transport->local_shutdown_complete
					&& transport->socket_close_started))
			|| transport->receive_pending || transport->send_pending
			|| transport->application_write_retry_pending
			|| transport->outbound_fence_pending
			|| InterlockedCompareExchange(&transport->active_callbacks,
					0, 0) != 0
			|| InterlockedCompareExchange(
					&connection->outstanding_operations, 0, 0) != 0
			|| InterlockedCompareExchange(&connection->active_results,
					0, 0) != 0)
	{
		LeaveCriticalSection(&transport->lock);
		return -ERROR_BUSY;
	}
	EnterCriticalSection(&connection->lock);
	socket_open = connection->socket != INVALID_SOCKET;
	LeaveCriticalSection(&connection->lock);
	if (socket_open)
	{
		LeaveCriticalSection(&transport->lock);
		return -ERROR_BUSY;
	}
	result = ck_net_connection_clear_completion_handler(connection,
			ck_net_iocp_tls_transport_completion, transport);
	if (result != 0)
	{
		LeaveCriticalSection(&transport->lock);
		return result;
	}
	result = ck_tls_session_destroy(&transport->session);
	if (result != CK_TLS_OK)
	{
		LeaveCriticalSection(&transport->lock);
		return -ERROR_BUSY;
	}
	result = ck_net_connection_registry_release(&transport->lease);
	if (result != 0)
	{
		LeaveCriticalSection(&transport->lock);
		return result;
	}
	LeaveCriticalSection(&transport->lock);
	(void)CloseHandle(transport->write_event);
	(void)CloseHandle(transport->plaintext_event);
	free(transport->plaintext);
	DeleteCriticalSection(&transport->lock);
	memset(transport, 0, sizeof(*transport));
	return 0;
}
