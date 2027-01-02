#include "ck_iocp_connection.h"

#include <stdlib.h>
#include <string.h>

static volatile LONG64 ck_net_next_connection_generation;

struct ck_net_io_operation
{
	ck_net_operation_header_t base;
	ck_net_connection_t *connection;
	LONG64 generation;
	WSABUF buffer_descriptor;
	char *buffer;
	DWORD buffer_length;
	DWORD buffer_offset;
	DWORD total_transferred;
	DWORD partial_completions;
	ck_net_request_identity_t request_identity;
};

static void ck_net_io_operation_free(ck_net_io_operation_t *operation)
{
	if (operation != NULL)
	{
		free(operation->buffer);
		free(operation);
	}
}

static int ck_net_io_submit_receive_locked(ck_net_io_operation_t *operation)
{
	DWORD receive_flags = 0;

	operation->buffer_descriptor.buf = operation->buffer;
	operation->buffer_descriptor.len = operation->buffer_length;
	if (WSARecv(operation->connection->socket,
			&operation->buffer_descriptor, 1, NULL,
			&receive_flags, &operation->base.overlapped, NULL) == 0)
	{
		return CK_NET_SUBMISSION_COMPLETED_IMMEDIATELY;
	}

	{
		int error = WSAGetLastError();
		if (error == WSA_IO_PENDING)
		{
			return CK_NET_SUBMISSION_PENDING;
		}
		return -error;
	}
}

static int ck_net_io_submit_send_locked(ck_net_io_operation_t *operation)
{
	DWORD remaining = operation->buffer_length - operation->buffer_offset;
	DWORD submission_length = remaining;
#if defined(CKARTA_TEST_BUILD)
	DWORD max_send_chunk_size =
			operation->connection->test_max_send_chunk_size;

	if (max_send_chunk_size != 0U && submission_length > max_send_chunk_size)
	{
		submission_length = max_send_chunk_size;
	}
#endif

	operation->buffer_descriptor.buf =
			operation->buffer + operation->buffer_offset;
	operation->buffer_descriptor.len = submission_length;
	if (WSASend(operation->connection->socket,
			&operation->buffer_descriptor, 1, NULL, 0,
			&operation->base.overlapped, NULL) == 0)
	{
		return CK_NET_SUBMISSION_COMPLETED_IMMEDIATELY;
	}

	{
		int error = WSAGetLastError();
		if (error == WSA_IO_PENDING)
		{
			return CK_NET_SUBMISSION_PENDING;
		}
		return -error;
	}
}

static int ck_net_connection_init_admitted(ck_net_runtime_t *runtime,
	ck_net_connection_t *connection, SOCKET accepted_socket)
{
	LONG64 generation;

	if (runtime == NULL || !runtime->initialized || connection == NULL
			|| accepted_socket == INVALID_SOCKET)
	{
		return -ERROR_INVALID_PARAMETER;
	}

	generation = InterlockedIncrement64(&ck_net_next_connection_generation);
	if (generation <= 0)
	{
		return -ERROR_ARITHMETIC_OVERFLOW;
	}

	memset(connection, 0, sizeof(*connection));
	connection->runtime = runtime;
	connection->socket = accepted_socket;
	InitializeCriticalSection(&connection->lock);
	connection->generation = generation;
	connection->initialized = 1;
	InterlockedIncrement(&runtime->active_connections);
	return 0;
}

int ck_net_connection_init(ck_net_runtime_t *runtime,
	ck_net_connection_t *connection, SOCKET accepted_socket)
{
	int result = ck_net_runtime_submission_enter(runtime);

	if (result != 0)
	{
		return result;
	}
	result = ck_net_connection_init_admitted(runtime, connection, accepted_socket);
	ck_net_runtime_submission_leave(runtime);
	return result;
}

int ck_net_connection_set_completion_handler(
	ck_net_connection_t *connection,
	ck_net_connection_completion_fn handler, void *context)
{
	int result = 0;

	if (connection == NULL || !connection->initialized
			|| handler == NULL || context == NULL)
	{
		return -ERROR_INVALID_PARAMETER;
	}

	EnterCriticalSection(&connection->lock);
	if (connection->closing || connection->socket == INVALID_SOCKET)
	{
		result = -ERROR_BUSY;
	}
	else if (connection->completion_handler != NULL)
	{
		result = -ERROR_ALREADY_EXISTS;
	}
	else if (InterlockedCompareExchange(
				&connection->outstanding_operations, 0, 0) != 0
				|| InterlockedCompareExchange(
						&connection->active_results, 0, 0) != 0
				|| InterlockedCompareExchange(
						&connection->active_completion_dispatches, 0, 0) != 0)
	{
		result = -ERROR_BUSY;
	}
	else
	{
		connection->completion_handler = handler;
		connection->completion_handler_context = context;
	}
	LeaveCriticalSection(&connection->lock);
	return result;
}

int ck_net_connection_clear_completion_handler(
	ck_net_connection_t *connection,
	ck_net_connection_completion_fn handler, void *context)
{
	int result = 0;

	if (connection == NULL || !connection->initialized
			|| handler == NULL || context == NULL)
	{
		return -ERROR_INVALID_PARAMETER;
	}

	EnterCriticalSection(&connection->lock);
	if (connection->completion_handler != handler
			|| connection->completion_handler_context != context)
	{
		result = -ERROR_INVALID_DATA;
	}
	else if (connection->socket != INVALID_SOCKET || !connection->closing
				|| InterlockedCompareExchange(
						&connection->active_completion_dispatches, 0, 0) != 0
					|| InterlockedCompareExchange(
							&connection->outstanding_operations, 0, 0) != 0
					|| InterlockedCompareExchange(
							&connection->active_results, 0, 0) != 0)
	{
		result = -ERROR_BUSY;
	}
	else
	{
		connection->completion_handler = NULL;
		connection->completion_handler_context = NULL;
	}
	LeaveCriticalSection(&connection->lock);
	return result;
}

int ck_net_connection_dispatch_completion(
	const ck_net_iocp_completion_t *completion, int *handled)
{
	ck_net_operation_header_t *header;
	ck_net_io_operation_t *operation;
	ck_net_connection_t *connection;
	ck_net_connection_completion_fn handler;
	void *handler_context;

	if (handled != NULL)
	{
		*handled = 0;
	}
	if (completion == NULL || completion->overlapped == NULL
			|| handled == NULL)
	{
		return -ERROR_INVALID_PARAMETER;
	}

	header = (ck_net_operation_header_t *)completion->overlapped;
	if (header->kind != CK_NET_OPERATION_RECEIVE
			&& header->kind != CK_NET_OPERATION_SEND)
	{
		return -ERROR_INVALID_DATA;
	}
	operation = (ck_net_io_operation_t *)header;
	connection = operation->connection;
	if (connection == NULL)
	{
		return -ERROR_INVALID_DATA;
	}

	EnterCriticalSection(&connection->lock);
	if (!connection->initialized || connection->runtime == NULL
			|| completion->completion_key != (ULONG_PTR)connection->runtime
			|| operation->generation != connection->generation
			|| operation->base.kind != header->kind)
	{
		LeaveCriticalSection(&connection->lock);
		return -ERROR_INVALID_DATA;
	}
	handler = connection->completion_handler;
	if (handler == NULL)
	{
		LeaveCriticalSection(&connection->lock);
		return 0;
	}
	handler_context = connection->completion_handler_context;
	if (handler_context == NULL)
	{
		LeaveCriticalSection(&connection->lock);
		return -ERROR_INVALID_DATA;
	}
	InterlockedIncrement(&connection->active_completion_dispatches);
	*handled = 1;
	LeaveCriticalSection(&connection->lock);

	/* Keep owner/context pinned through callback return, after result release. */
	{
		int result = handler(handler_context, completion);
		InterlockedDecrement(&connection->active_completion_dispatches);
		return result;
	}
}


#if defined(CKARTA_TEST_BUILD)
int ck_net_connection_test_set_max_send_chunk_size(
	ck_net_connection_t *connection, DWORD max_send_chunk_size)
{
	if (connection == NULL || !connection->initialized
			|| max_send_chunk_size > CK_NET_MAX_SEND_SIZE)
	{
		return -ERROR_INVALID_PARAMETER;
	}

	EnterCriticalSection(&connection->lock);
	if (connection->closing || connection->socket == INVALID_SOCKET
			|| connection->send_active)
	{
		LeaveCriticalSection(&connection->lock);
		return -ERROR_BUSY;
	}
	connection->test_max_send_chunk_size = max_send_chunk_size;
	LeaveCriticalSection(&connection->lock);
	return 0;
}
#endif

static int ck_net_connection_post_receive_admitted(
	ck_net_connection_t *connection, DWORD receive_length)
{
	ck_net_io_operation_t *operation;
	int result;

	if (connection == NULL || !connection->initialized || receive_length == 0U
			|| receive_length > CK_NET_RECEIVE_BUFFER_SIZE)
	{
		return -ERROR_INVALID_PARAMETER;
	}

	operation = (ck_net_io_operation_t *)calloc(1, sizeof(*operation));
	if (operation == NULL)
	{
		return -ERROR_NOT_ENOUGH_MEMORY;
	}
	operation->buffer = (char *)malloc((size_t)receive_length);
	if (operation->buffer == NULL)
	{
		free(operation);
		return -ERROR_NOT_ENOUGH_MEMORY;
	}
	operation->buffer_length = receive_length;
	operation->base.kind = CK_NET_OPERATION_RECEIVE;
	operation->connection = connection;
	operation->generation = connection->generation;

	EnterCriticalSection(&connection->lock);
	if (connection->closing || connection->socket == INVALID_SOCKET)
	{
		LeaveCriticalSection(&connection->lock);
		ck_net_io_operation_free(operation);
		return -WSAESHUTDOWN;
	}
	if (connection->receive_active)
	{
		LeaveCriticalSection(&connection->lock);
		ck_net_io_operation_free(operation);
		return -ERROR_BUSY;
	}

	connection->receive_active = 1;
	InterlockedIncrement(&connection->outstanding_operations);
	InterlockedIncrement(&connection->runtime->outstanding_operations);
	result = ck_net_io_submit_receive_locked(operation);
	if (result < 0)
	{
		connection->receive_active = 0;
		InterlockedDecrement(&connection->outstanding_operations);
		InterlockedDecrement(&connection->runtime->outstanding_operations);
	}
	LeaveCriticalSection(&connection->lock);

	if (result < 0)
	{
		ck_net_io_operation_free(operation);
	}
	return result;
}

int ck_net_connection_post_receive_limited(
	ck_net_connection_t *connection, DWORD receive_length)
{
	int result;

	if (connection == NULL || !connection->initialized
			|| receive_length == 0U
			|| receive_length > CK_NET_RECEIVE_BUFFER_SIZE)
	{
		return -ERROR_INVALID_PARAMETER;
	}
	result = ck_net_runtime_submission_enter(connection->runtime);
	if (result != 0)
	{
		return result;
	}
	result = ck_net_connection_post_receive_admitted(
			connection, receive_length);
	ck_net_runtime_submission_leave(connection->runtime);
	return result;
}

int ck_net_connection_post_receive(ck_net_connection_t *connection)
{
	return ck_net_connection_post_receive_limited(
			connection, CK_NET_RECEIVE_BUFFER_SIZE);
}

static int ck_net_connection_post_send_admitted(ck_net_connection_t *connection,
	const ck_net_request_identity_t *request_identity,
	const void *data, size_t length)
{
	ck_net_io_operation_t *operation;
	int result;

	if (connection == NULL || !connection->initialized || data == NULL
			|| length == 0 || length > CK_NET_MAX_SEND_SIZE
			|| (request_identity != NULL
				&& (request_identity->request_id == 0
					|| request_identity->request_id > (uint64_t)INT64_MAX
					|| request_identity->owner_token > (uint64_t)INT64_MAX
					|| request_identity->lifetime_token > (uint64_t)INT64_MAX)))
	{
		return -ERROR_INVALID_PARAMETER;
	}

	operation = (ck_net_io_operation_t *)calloc(1, sizeof(*operation));
	if (operation == NULL)
	{
		return -ERROR_NOT_ENOUGH_MEMORY;
	}
	operation->buffer = (char *)malloc(length);
	if (operation->buffer == NULL)
	{
		free(operation);
		return -ERROR_NOT_ENOUGH_MEMORY;
	}
	memcpy(operation->buffer, data, length);
	operation->buffer_length = (DWORD)length;
	operation->base.kind = CK_NET_OPERATION_SEND;
	operation->connection = connection;
	operation->generation = connection->generation;
	if (request_identity != NULL)
	{
		operation->request_identity = *request_identity;
	}

	EnterCriticalSection(&connection->lock);
	if (connection->closing || connection->socket == INVALID_SOCKET)
	{
		LeaveCriticalSection(&connection->lock);
		ck_net_io_operation_free(operation);
		return -WSAESHUTDOWN;
	}
	if (connection->send_shutdown)
	{
		LeaveCriticalSection(&connection->lock);
		ck_net_io_operation_free(operation);
		return -WSAESHUTDOWN;
	}
	if (connection->send_active)
	{
		LeaveCriticalSection(&connection->lock);
		ck_net_io_operation_free(operation);
		return -ERROR_BUSY;
	}

	connection->send_active = 1;
	InterlockedIncrement(&connection->outstanding_operations);
	InterlockedIncrement(&connection->runtime->outstanding_operations);
	result = ck_net_io_submit_send_locked(operation);
	if (result < 0)
	{
		connection->send_active = 0;
		InterlockedDecrement(&connection->outstanding_operations);
		InterlockedDecrement(&connection->runtime->outstanding_operations);
	}
	LeaveCriticalSection(&connection->lock);

	if (result < 0)
	{
		ck_net_io_operation_free(operation);
	}
	return result;
}

int ck_net_connection_post_send(ck_net_connection_t *connection,
	const ck_net_request_identity_t *request_identity,
	const void *data, size_t length)
{
	int result;

	if (connection == NULL || !connection->initialized)
	{
		return -ERROR_INVALID_PARAMETER;
	}
	result = ck_net_runtime_submission_enter(connection->runtime);
	if (result != 0)
	{
		return result;
	}
	result = ck_net_connection_post_send_admitted(connection, request_identity,
			data, length);
	ck_net_runtime_submission_leave(connection->runtime);
	return result;
}

int ck_net_connection_shutdown_send(ck_net_connection_t *connection)
{
	int result;
	int error;

	if (connection == NULL || !connection->initialized)
	{
		return -ERROR_INVALID_PARAMETER;
	}
	result = ck_net_runtime_submission_enter(connection->runtime);
	if (result != 0)
	{
		return result;
	}

	EnterCriticalSection(&connection->lock);
	if (connection->closing || connection->socket == INVALID_SOCKET)
	{
		result = -WSAESHUTDOWN;
	}
	else if (connection->send_shutdown)
	{
		result = -ERROR_INVALID_STATE;
	}
	else if (connection->send_active)
	{
		result = -ERROR_BUSY;
	}
	else
	{
		/* Keep SEND admission closed if Winsock reports a failure. */
		connection->send_shutdown = 1;
		if (shutdown(connection->socket, SD_SEND) == SOCKET_ERROR)
		{
			error = WSAGetLastError();
			result = -(error == 0 ? WSAESHUTDOWN : error);
		}
		else
		{
			result = 0;
		}
	}
	LeaveCriticalSection(&connection->lock);
	ck_net_runtime_submission_leave(connection->runtime);
	return result;
}

int ck_net_connection_query_tcp_info(ck_net_connection_t *connection,
		TCP_INFO_v0 *tcp_info)
{
	DWORD version = 0U;
	DWORD bytes_returned = 0U;
	int result;
	int error;

	if (tcp_info == NULL)
	{
		return -ERROR_INVALID_PARAMETER;
	}
	memset(tcp_info, 0, sizeof(*tcp_info));
	if (connection == NULL || !connection->initialized)
	{
		return -ERROR_INVALID_PARAMETER;
	}

	result = ck_net_runtime_submission_enter(connection->runtime);
	if (result != 0)
	{
		return result;
	}

	EnterCriticalSection(&connection->lock);
	if (connection->closing || connection->socket == INVALID_SOCKET)
	{
		result = -WSAESHUTDOWN;
	}
	else if (WSAIoctl(connection->socket, SIO_TCP_INFO,
			&version, (DWORD)sizeof(version),
			tcp_info, (DWORD)sizeof(*tcp_info), &bytes_returned,
			NULL, NULL) == SOCKET_ERROR)
	{
		error = WSAGetLastError();
		memset(tcp_info, 0, sizeof(*tcp_info));
		result = -(error == 0 ? WSAEFAULT : error);
	}
	else if (bytes_returned < (DWORD)sizeof(*tcp_info))
	{
		memset(tcp_info, 0, sizeof(*tcp_info));
		result = -ERROR_INVALID_DATA;
	}
	else
	{
		result = 0;
	}
	LeaveCriticalSection(&connection->lock);
	ck_net_runtime_submission_leave(connection->runtime);
	return result;
}

static void ck_net_io_finish_locked(ck_net_io_operation_t *operation,
	DWORD error, DWORD bytes_transferred, ck_net_io_result_t *result)
{
	ck_net_connection_t *connection = operation->connection;

	if (operation->base.kind == CK_NET_OPERATION_RECEIVE)
	{
		connection->receive_active = 0;
	}
	else
	{
		connection->send_active = 0;
	}

	InterlockedDecrement(&connection->outstanding_operations);
	InterlockedDecrement(&connection->runtime->outstanding_operations);
	InterlockedIncrement(&connection->active_results);

	result->operation = operation;
	result->connection_generation = operation->generation;
	result->request_id = operation->request_identity.request_id;
	result->owner_token = operation->request_identity.owner_token;
	result->lifetime_token = operation->request_identity.lifetime_token;
	result->kind = operation->base.kind;
	result->error = error;
	result->bytes_transferred =
			operation->base.kind == CK_NET_OPERATION_SEND
			? operation->total_transferred : bytes_transferred;
	result->partial_completions = operation->partial_completions;
	result->buffer = operation->base.kind == CK_NET_OPERATION_RECEIVE
			? operation->buffer : NULL;
	result->buffer_capacity = operation->base.kind == CK_NET_OPERATION_RECEIVE
			? operation->buffer_length : 0;
	result->peer_eof = operation->base.kind == CK_NET_OPERATION_RECEIVE
			&& error == ERROR_SUCCESS && bytes_transferred == 0;
	result->cancelled_by_close = connection->socket == INVALID_SOCKET
			&& (error == ERROR_OPERATION_ABORTED
			|| error == ERROR_CONNECTION_ABORTED);
}

int ck_net_connection_retire(const ck_net_iocp_completion_t *completion,
	ck_net_io_result_t *result)
{
	ck_net_operation_header_t *header;
	ck_net_io_operation_t *operation;
	ck_net_connection_t *connection;
	DWORD completion_error;
	DWORD bytes_transferred;
	int submit_result;

	if (completion == NULL || completion->overlapped == NULL || result == NULL)
	{
		return -ERROR_INVALID_PARAMETER;
	}
	memset(result, 0, sizeof(*result));
	header = (ck_net_operation_header_t *)completion->overlapped;
	if (header->kind != CK_NET_OPERATION_RECEIVE
			&& header->kind != CK_NET_OPERATION_SEND)
	{
		return -ERROR_INVALID_DATA;
	}
	operation = (ck_net_io_operation_t *)header;
	connection = operation->connection;
	if (connection == NULL || !connection->initialized)
	{
		return -ERROR_INVALID_DATA;
	}

	completion_error = completion->error;
	bytes_transferred = completion->bytes_transferred;
	EnterCriticalSection(&connection->lock);

	if (completion->completion_key != (ULONG_PTR)connection->runtime
			|| operation->generation != connection->generation)
	{
		completion_error = ERROR_INVALID_DATA;
	}

	if (header->kind == CK_NET_OPERATION_SEND
			&& completion_error == ERROR_SUCCESS)
	{
		DWORD submitted_length = operation->buffer_descriptor.len;

		if (bytes_transferred > submitted_length)
		{
			completion_error = ERROR_INVALID_DATA;
		}
		else if (bytes_transferred == 0 && submitted_length != 0)
		{
			completion_error = WSAECONNRESET;
		}
		else
		{
			operation->buffer_offset += bytes_transferred;
			operation->total_transferred += bytes_transferred;
			if (operation->buffer_offset < operation->buffer_length)
			{
				if (connection->closing)
				{
					completion_error = ERROR_OPERATION_ABORTED;
				}
				else
				{
					operation->partial_completions++;
					memset(&operation->base.overlapped, 0,
							sizeof(operation->base.overlapped));
					submit_result = ck_net_io_submit_send_locked(operation);
					if (submit_result >= 0)
					{
						LeaveCriticalSection(&connection->lock);
						return 0;
					}
					completion_error = (DWORD)(-submit_result);
				}
			}
		}
	}

	if (header->kind == CK_NET_OPERATION_RECEIVE
			&& completion_error == ERROR_SUCCESS
			&& bytes_transferred > operation->buffer_length)
	{
		completion_error = ERROR_INVALID_DATA;
	}
	ck_net_io_finish_locked(operation, completion_error,
			bytes_transferred, result);
	LeaveCriticalSection(&connection->lock);
	return 1;
}

void ck_net_io_result_release(ck_net_io_result_t *result)
{
	ck_net_io_operation_t *operation;
	ck_net_connection_t *connection;

	if (result == NULL || result->operation == NULL)
	{
		return;
	}
	operation = result->operation;
	connection = operation->connection;
	ck_net_io_operation_free(operation);
	InterlockedDecrement(&connection->active_results);
	memset(result, 0, sizeof(*result));
}

int ck_net_connection_close(ck_net_connection_t *connection)
{
	int result = 0;

	if (connection == NULL || !connection->initialized)
	{
		return -ERROR_INVALID_PARAMETER;
	}

	EnterCriticalSection(&connection->lock);
	connection->closing = 1;
	if (connection->socket != INVALID_SOCKET)
	{
		if (closesocket(connection->socket) == SOCKET_ERROR)
		{
			result = -WSAGetLastError();
		}
		else
		{
			connection->socket = INVALID_SOCKET;
			InterlockedDecrement(&connection->runtime->open_sockets);
		}
	}
	LeaveCriticalSection(&connection->lock);
	return result;
}

int ck_net_connection_destroy(ck_net_connection_t *connection)
{
	if (connection == NULL || !connection->initialized)
	{
		return -ERROR_INVALID_PARAMETER;
	}

	EnterCriticalSection(&connection->lock);
	if (connection->socket != INVALID_SOCKET
			|| InterlockedCompareExchange(&connection->outstanding_operations,
				0, 0) != 0
			|| InterlockedCompareExchange(&connection->active_results, 0, 0) != 0
			|| InterlockedCompareExchange(
					&connection->active_completion_dispatches, 0, 0) != 0
			|| connection->completion_handler != NULL
			|| connection->completion_handler_context != NULL)
	{
		LeaveCriticalSection(&connection->lock);
		return -ERROR_BUSY;
	}
	connection->initialized = 0;
	InterlockedDecrement(&connection->runtime->active_connections);
	LeaveCriticalSection(&connection->lock);
	DeleteCriticalSection(&connection->lock);
	memset(connection, 0, sizeof(*connection));
	return 0;
}
