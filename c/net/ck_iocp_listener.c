#include "ck_iocp_listener.h"

#include <stdlib.h>
#include <string.h>

static int ck_net_close_untracked_socket(SOCKET socket_value)
{
	if (socket_value == INVALID_SOCKET)
	{
		return 0;
	}
	if (closesocket(socket_value) == SOCKET_ERROR)
	{
		return -WSAGetLastError();
	}
	return 0;
}

int ck_net_runtime_init(ck_net_runtime_t *runtime)
{
	int result;

	if (runtime == NULL)
	{
		return -ERROR_INVALID_PARAMETER;
	}

	memset(runtime, 0, sizeof(*runtime));
	result = WSAStartup(MAKEWORD(2, 2), &runtime->winsock_data);
	if (result != 0)
	{
		return -result;
	}
	runtime->winsock_initialized = 1;
	if (LOBYTE(runtime->winsock_data.wVersion) != 2
			|| HIBYTE(runtime->winsock_data.wVersion) != 2)
	{
		(void)WSACleanup();
		runtime->winsock_initialized = 0;
		return -WSAVERNOTSUPPORTED;
	}

	runtime->completion_port = CreateIoCompletionPort(
			INVALID_HANDLE_VALUE, NULL, 0, 0);
	if (runtime->completion_port == NULL)
	{
		DWORD error = GetLastError();
		(void)WSACleanup();
		runtime->winsock_initialized = 0;
		return -(int)(error == ERROR_SUCCESS ? ERROR_GEN_FAILURE : error);
	}

	InitializeCriticalSection(&runtime->admission_lock);
	InitializeConditionVariable(&runtime->admission_condition);
	runtime->admission_initialized = 1;
	runtime->initialized = 1;
	return 0;
}

int ck_net_runtime_submission_enter(ck_net_runtime_t *runtime)
{
	if (runtime == NULL || !runtime->initialized
			|| !runtime->admission_initialized)
	{
		return -ERROR_INVALID_PARAMETER;
	}

	EnterCriticalSection(&runtime->admission_lock);
	if (InterlockedCompareExchange(&runtime->shutting_down, 0, 0) != 0)
	{
		LeaveCriticalSection(&runtime->admission_lock);
		return -WSAESHUTDOWN;
	}
	InterlockedIncrement(&runtime->active_submitters);
	LeaveCriticalSection(&runtime->admission_lock);
	return 0;
}

void ck_net_runtime_submission_leave(ck_net_runtime_t *runtime)
{
	if (runtime == NULL || !runtime->admission_initialized)
	{
		return;
	}

	EnterCriticalSection(&runtime->admission_lock);
	if (InterlockedDecrement(&runtime->active_submitters) == 0
			&& InterlockedCompareExchange(&runtime->shutting_down, 0, 0) != 0)
	{
		WakeAllConditionVariable(&runtime->admission_condition);
	}
	LeaveCriticalSection(&runtime->admission_lock);
}

int ck_net_runtime_begin_shutdown(ck_net_runtime_t *runtime)
{
	DWORD error;

	if (runtime == NULL || !runtime->initialized
			|| !runtime->admission_initialized)
	{
		return -ERROR_INVALID_PARAMETER;
	}

	EnterCriticalSection(&runtime->admission_lock);
	InterlockedExchange(&runtime->shutting_down, 1);
	while (InterlockedCompareExchange(&runtime->active_submitters, 0, 0) != 0)
	{
		if (!SleepConditionVariableCS(&runtime->admission_condition,
				&runtime->admission_lock, INFINITE))
		{
			error = GetLastError();
			LeaveCriticalSection(&runtime->admission_lock);
			return -(int)(error == ERROR_SUCCESS ? ERROR_GEN_FAILURE : error);
		}
	}
	LeaveCriticalSection(&runtime->admission_lock);
	return 0;
}

int ck_net_runtime_destroy(ck_net_runtime_t *runtime)
{
	DWORD error;

	if (runtime == NULL || !runtime->initialized)
	{
		return -ERROR_INVALID_PARAMETER;
	}
	if (InterlockedCompareExchange(&runtime->shutting_down, 0, 0) == 0
			|| InterlockedCompareExchange(&runtime->active_submitters, 0, 0) != 0
			|| InterlockedCompareExchange(&runtime->active_workers, 0, 0) != 0
			|| InterlockedCompareExchange(&runtime->outstanding_operations, 0, 0) != 0
			|| InterlockedCompareExchange(&runtime->open_sockets, 0, 0) != 0
			|| InterlockedCompareExchange(&runtime->active_listeners, 0, 0) != 0
			|| InterlockedCompareExchange(&runtime->active_connections, 0, 0) != 0)
	{
		return -ERROR_BUSY;
	}

	if (runtime->completion_port != NULL)
	{
		if (!CloseHandle(runtime->completion_port))
		{
			error = GetLastError();
			return -(int)(error == ERROR_SUCCESS ? ERROR_GEN_FAILURE : error);
		}
		runtime->completion_port = NULL;
	}

	if (runtime->winsock_initialized)
	{
		if (WSACleanup() == SOCKET_ERROR)
		{
			return -WSAGetLastError();
		}
		runtime->winsock_initialized = 0;
	}
	DeleteCriticalSection(&runtime->admission_lock);
	runtime->admission_initialized = 0;
	runtime->initialized = 0;
	return 0;
}

static int ck_net_listener_release_socket(ck_net_listener_t *listener)
{
	SOCKET socket_value = listener->socket;

	if (socket_value == INVALID_SOCKET)
	{
		return 0;
	}
	if (closesocket(socket_value) == SOCKET_ERROR)
	{
		return -WSAGetLastError();
	}
	listener->socket = INVALID_SOCKET;
	InterlockedDecrement(&listener->runtime->open_sockets);
	return 0;
}

static int ck_net_listener_address_is_valid(const SOCKADDR *address,
		int address_length)
{
	if (address == NULL
			|| address_length < (int)sizeof(address->sa_family))
	{
		return 0;
	}

	if (address->sa_family == AF_INET)
	{
		return address_length == (int)sizeof(SOCKADDR_IN);
	}
	if (address->sa_family == AF_INET6)
	{
		return address_length == (int)sizeof(SOCKADDR_IN6);
	}
	return 0;
}

static int ck_net_listener_open_admitted(ck_net_runtime_t *runtime,
	ck_net_listener_t *listener, const SOCKADDR *address,
	int address_length, int backlog)
{
	DWORD bytes_returned = 0;
	DWORD ipv6_only = 1;
	GUID accept_ex_guid = WSAID_ACCEPTEX;
	SOCKET socket_value;
	int result;

	if (runtime == NULL || !runtime->initialized || listener == NULL
			|| !ck_net_listener_address_is_valid(address, address_length)
			|| backlog <= 0)
	{
		return -ERROR_INVALID_PARAMETER;
	}

	memset(listener, 0, sizeof(*listener));
	listener->socket = INVALID_SOCKET;
	listener->runtime = runtime;
	listener->address_family = address->sa_family;
	InitializeCriticalSection(&listener->lock);
	listener->lock_initialized = 1;

	socket_value = WSASocketW(address->sa_family, SOCK_STREAM, IPPROTO_TCP,
			NULL, 0, WSA_FLAG_OVERLAPPED);
	if (socket_value == INVALID_SOCKET)
	{
		result = -WSAGetLastError();
		goto fail;
	}
	listener->socket = socket_value;
	InterlockedIncrement(&runtime->open_sockets);

	if (address->sa_family == AF_INET6
			&& setsockopt(socket_value, IPPROTO_IPV6, IPV6_V6ONLY,
					(const char *)&ipv6_only, (int)sizeof(ipv6_only))
				== SOCKET_ERROR)
	{
		result = -WSAGetLastError();
		goto fail;
	}

	if (CreateIoCompletionPort((HANDLE)socket_value,
			runtime->completion_port, (ULONG_PTR)runtime, 0) == NULL)
	{
		DWORD error = GetLastError();
		result = -(int)(error == ERROR_SUCCESS ? ERROR_GEN_FAILURE : error);
		goto fail;
	}

	if (WSAIoctl(socket_value, SIO_GET_EXTENSION_FUNCTION_POINTER,
			&accept_ex_guid, sizeof(accept_ex_guid),
			&listener->accept_ex, sizeof(listener->accept_ex),
			&bytes_returned, NULL, NULL) == SOCKET_ERROR)
	{
		result = -WSAGetLastError();
		goto fail;
	}

	if (bind(socket_value, address, address_length) == SOCKET_ERROR)
	{
		result = -WSAGetLastError();
		goto fail;
	}
	if (listen(socket_value, backlog) == SOCKET_ERROR)
	{
		result = -WSAGetLastError();
		goto fail;
	}

	listener->initialized = 1;
	InterlockedIncrement(&runtime->active_listeners);
	return 0;

fail:
	{
		int close_result = ck_net_listener_release_socket(listener);
		if (close_result != 0)
		{
			listener->initialized = 1;
			listener->closing = 1;
			InterlockedIncrement(&runtime->active_listeners);
			return close_result;
		}
	}
	DeleteCriticalSection(&listener->lock);
	memset(listener, 0, sizeof(*listener));
	return result;
}

int ck_net_listener_open_sockaddr(ck_net_runtime_t *runtime,
	ck_net_listener_t *listener, const SOCKADDR *address,
	int address_length, int backlog)
{
	int result = ck_net_runtime_submission_enter(runtime);

	if (result != 0)
	{
		return result;
	}
	result = ck_net_listener_open_admitted(runtime, listener, address,
			address_length, backlog);
	ck_net_runtime_submission_leave(runtime);
	return result;
}

int ck_net_listener_open(ck_net_runtime_t *runtime,
	ck_net_listener_t *listener, const SOCKADDR_IN *address, int backlog)
{
	return ck_net_listener_open_sockaddr(runtime, listener,
			(const SOCKADDR *)address, (int)sizeof(*address), backlog);
}

int ck_net_listener_get_local_sockaddr(ck_net_listener_t *listener,
	SOCKADDR_STORAGE *address, int *address_length)
{
	int result;

	if (listener == NULL || address == NULL || address_length == NULL
			|| !listener->initialized)
	{
		return -ERROR_INVALID_PARAMETER;
	}

	EnterCriticalSection(&listener->lock);
	if (listener->closing || listener->socket == INVALID_SOCKET)
	{
		LeaveCriticalSection(&listener->lock);
		return -WSAESHUTDOWN;
	}
	*address_length = (int)sizeof(*address);
	result = getsockname(listener->socket, (SOCKADDR *)address,
			address_length);
	if (result == SOCKET_ERROR)
	{
		result = -WSAGetLastError();
	}
	LeaveCriticalSection(&listener->lock);
	return result;
}

int ck_net_listener_get_local_address(ck_net_listener_t *listener,
	SOCKADDR_IN *address)
{
	SOCKADDR_STORAGE address_storage;
	int address_length;
	int result;

	if (address == NULL)
	{
		return -ERROR_INVALID_PARAMETER;
	}
	result = ck_net_listener_get_local_sockaddr(listener, &address_storage,
			&address_length);
	if (result != 0)
	{
		return result;
	}
	if (address_storage.ss_family != AF_INET
			|| address_length != (int)sizeof(SOCKADDR_IN))
	{
		return -WSAEAFNOSUPPORT;
	}
	memcpy(address, &address_storage, sizeof(*address));
	return 0;
}

static int ck_net_listener_post_accept_admitted(ck_net_listener_t *listener,
	SOCKET *unclosed_accept_socket)
{
	ck_net_accept_operation_t *operation;
	DWORD bytes_received = 0;
	BOOL accepted;
	int error;

	if (listener == NULL || !listener->initialized
			|| unclosed_accept_socket == NULL)
	{
		return -ERROR_INVALID_PARAMETER;
	}
	*unclosed_accept_socket = INVALID_SOCKET;

	EnterCriticalSection(&listener->lock);
	if (listener->closing || listener->socket == INVALID_SOCKET)
	{
		LeaveCriticalSection(&listener->lock);
		return -WSAESHUTDOWN;
	}

	operation = (ck_net_accept_operation_t *)calloc(1, sizeof(*operation));
	if (operation == NULL)
	{
		LeaveCriticalSection(&listener->lock);
		return -ERROR_NOT_ENOUGH_MEMORY;
	}

	operation->base.kind = CK_NET_OPERATION_ACCEPT;
	operation->accept_socket = WSASocketW(listener->address_family,
			SOCK_STREAM, IPPROTO_TCP,
			NULL, 0, WSA_FLAG_OVERLAPPED);
	if (operation->accept_socket == INVALID_SOCKET)
	{
		error = WSAGetLastError();
		free(operation);
		LeaveCriticalSection(&listener->lock);
		return -error;
	}
	operation->listener = listener;
	InterlockedIncrement(&listener->runtime->open_sockets);
	InterlockedIncrement(&listener->runtime->outstanding_operations);
	InterlockedIncrement(&listener->pending_accepts);

	accepted = listener->accept_ex(listener->socket,
			operation->accept_socket, operation->address_buffer, 0,
			(DWORD)(sizeof(SOCKADDR_STORAGE) + 16U),
			(DWORD)(sizeof(SOCKADDR_STORAGE) + 16U),
			&bytes_received, &operation->base.overlapped);
	if (!accepted)
	{
		error = WSAGetLastError();
		if (error != WSA_IO_PENDING)
		{
			if (ck_net_close_untracked_socket(operation->accept_socket) == 0)
			{
				InterlockedDecrement(&listener->runtime->open_sockets);
			}
			else
			{
				*unclosed_accept_socket = operation->accept_socket;
			}
			InterlockedDecrement(&listener->runtime->outstanding_operations);
			InterlockedDecrement(&listener->pending_accepts);
			free(operation);
			LeaveCriticalSection(&listener->lock);
			return -error;
		}
	}

	LeaveCriticalSection(&listener->lock);
	return 0;
}

int ck_net_listener_post_accept(ck_net_listener_t *listener,
	SOCKET *unclosed_accept_socket)
{
	int result;

	if (unclosed_accept_socket == NULL)
	{
		return -ERROR_INVALID_PARAMETER;
	}
	*unclosed_accept_socket = INVALID_SOCKET;
	if (listener == NULL || !listener->initialized)
	{
		return -ERROR_INVALID_PARAMETER;
	}
	result = ck_net_runtime_submission_enter(listener->runtime);
	if (result != 0)
	{
		return result;
	}
	result = ck_net_listener_post_accept_admitted(listener,
			unclosed_accept_socket);
	ck_net_runtime_submission_leave(listener->runtime);
	return result;
}

int ck_net_iocp_wait(ck_net_runtime_t *runtime, DWORD timeout_ms,
	ck_net_iocp_completion_t *completion)
{
	DWORD bytes = 0;
	ULONG_PTR completion_key = 0;
	LPOVERLAPPED overlapped = NULL;
	BOOL result;
	DWORD error;

	if (runtime == NULL || !runtime->initialized || completion == NULL)
	{
		return -ERROR_INVALID_PARAMETER;
	}

	result = GetQueuedCompletionStatus(runtime->completion_port, &bytes,
			&completion_key, &overlapped, timeout_ms);
	if (overlapped == NULL)
	{
		if (!result)
		{
			error = GetLastError();
			if (error == WAIT_TIMEOUT)
			{
				return 0;
			}
			return -(int)(error == ERROR_SUCCESS ? ERROR_GEN_FAILURE : error);
		}
		return -ERROR_INVALID_DATA;
	}

	completion->completion_key = completion_key;
	completion->overlapped = overlapped;
	completion->bytes_transferred = bytes;
	completion->error = result ? ERROR_SUCCESS : GetLastError();
	return 1;
}

int ck_net_iocp_completion_kind(const ck_net_iocp_completion_t *completion,
	ck_net_operation_kind_t *kind)
{
	ck_net_operation_header_t *header;

	if (completion == NULL || completion->overlapped == NULL || kind == NULL)
	{
		return -ERROR_INVALID_PARAMETER;
	}
	header = (ck_net_operation_header_t *)completion->overlapped;
	if (header->kind < CK_NET_OPERATION_ACCEPT
			|| header->kind > CK_NET_OPERATION_SEND)
	{
		return -ERROR_INVALID_DATA;
	}
	*kind = header->kind;
	return 0;
}

int ck_net_accept_retire(ck_net_accept_operation_t *operation,
	DWORD completion_error, SOCKET *accepted_socket)
{
	ck_net_listener_t *listener;
	SOCKET socket_value;
	int result = 0;
	int discard = 0;

	if (operation == NULL || operation->listener == NULL
			|| accepted_socket == NULL)
	{
		return -ERROR_INVALID_PARAMETER;
	}
	*accepted_socket = INVALID_SOCKET;
	listener = operation->listener;
	socket_value = operation->accept_socket;

	EnterCriticalSection(&listener->lock);
	if (completion_error == ERROR_SUCCESS && !listener->closing
			&& listener->socket != INVALID_SOCKET
			&& InterlockedCompareExchange(
					&listener->runtime->shutting_down, 0, 0) == 0)
	{
		if (setsockopt(socket_value, SOL_SOCKET, SO_UPDATE_ACCEPT_CONTEXT,
				(const char *)&listener->socket,
				(int)sizeof(listener->socket)) == SOCKET_ERROR)
		{
			result = -WSAGetLastError();
		}
		else if (CreateIoCompletionPort((HANDLE)socket_value,
				listener->runtime->completion_port,
				(ULONG_PTR)listener->runtime, 0) == NULL)
		{
			DWORD error = GetLastError();
			result = -(int)(error == ERROR_SUCCESS
					? ERROR_GEN_FAILURE : error);
		}
		else
		{
			*accepted_socket = socket_value;
			operation->accept_socket = INVALID_SOCKET;
		}
	}
	else if (completion_error == ERROR_SUCCESS)
	{
		discard = 1;
	}
	else
	{
		result = -(int)completion_error;
	}

	if (operation->accept_socket != INVALID_SOCKET)
	{
		if (closesocket(operation->accept_socket) == SOCKET_ERROR)
		{
			int close_error = WSAGetLastError();
			if (result == 0)
			{
				result = -close_error;
			}
			*accepted_socket = operation->accept_socket;
		}
		else
		{
			InterlockedDecrement(&listener->runtime->open_sockets);
		}
		operation->accept_socket = INVALID_SOCKET;
	}
	InterlockedDecrement(&listener->pending_accepts);
	InterlockedDecrement(&listener->runtime->outstanding_operations);
	LeaveCriticalSection(&listener->lock);

	free(operation);
	if (result != 0)
	{
		return result;
	}
	return discard ? 1 : 0;
}

int ck_net_listener_close(ck_net_listener_t *listener)
{
	int result;

	if (listener == NULL || !listener->initialized)
	{
		return -ERROR_INVALID_PARAMETER;
	}

	EnterCriticalSection(&listener->lock);
	listener->closing = 1;
	result = ck_net_listener_release_socket(listener);
	LeaveCriticalSection(&listener->lock);
	return result;
}

int ck_net_listener_destroy(ck_net_listener_t *listener)
{
	if (listener == NULL || !listener->initialized)
	{
		return -ERROR_INVALID_PARAMETER;
	}
	EnterCriticalSection(&listener->lock);
	if (listener->socket != INVALID_SOCKET
			|| InterlockedCompareExchange(&listener->pending_accepts, 0, 0) != 0)
	{
		LeaveCriticalSection(&listener->lock);
		return -ERROR_BUSY;
	}
	listener->initialized = 0;
	InterlockedDecrement(&listener->runtime->active_listeners);
	LeaveCriticalSection(&listener->lock);
	DeleteCriticalSection(&listener->lock);
	memset(listener, 0, sizeof(*listener));
	return 0;
}

int ck_net_socket_close(ck_net_runtime_t *runtime, SOCKET *socket_value)
{
	if (runtime == NULL || !runtime->initialized || socket_value == NULL
			|| *socket_value == INVALID_SOCKET)
	{
		return -ERROR_INVALID_PARAMETER;
	}
	if (closesocket(*socket_value) == SOCKET_ERROR)
	{
		return -WSAGetLastError();
	}
	*socket_value = INVALID_SOCKET;
	InterlockedDecrement(&runtime->open_sockets);
	return 0;
}
