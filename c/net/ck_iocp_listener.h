#ifndef CKARTA_NET_IOCP_LISTENER_H
#define CKARTA_NET_IOCP_LISTENER_H

#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <mswsock.h>
#include <stdint.h>

typedef struct ck_net_runtime
{
	WSADATA winsock_data;
	HANDLE completion_port;
	volatile LONG outstanding_operations;
	volatile LONG open_sockets;
	volatile LONG active_listeners;
	volatile LONG active_connections;
	volatile LONG active_submitters;
	volatile LONG active_workers;
	volatile LONG shutting_down;
	CRITICAL_SECTION admission_lock;
	CONDITION_VARIABLE admission_condition;
	int admission_initialized;
	int initialized;
	int winsock_initialized;
} ck_net_runtime_t;

typedef enum ck_net_operation_kind
{
	CK_NET_OPERATION_ACCEPT = 1,
	CK_NET_OPERATION_RECEIVE = 2,
	CK_NET_OPERATION_SEND = 3
} ck_net_operation_kind_t;

typedef struct ck_net_operation_header
{
	OVERLAPPED overlapped;
	ck_net_operation_kind_t kind;
} ck_net_operation_header_t;

typedef struct ck_net_listener
{
	ck_net_runtime_t *runtime;
	CRITICAL_SECTION lock;
	SOCKET socket;
	LPFN_ACCEPTEX accept_ex;
	int address_family;
	volatile LONG pending_accepts;
	int initialized;
	int closing;
	int lock_initialized;
} ck_net_listener_t;

typedef struct ck_net_accept_operation
{
	ck_net_operation_header_t base;
	ck_net_listener_t *listener;
	SOCKET accept_socket;
	char address_buffer[2U * (sizeof(SOCKADDR_STORAGE) + 16U)];
} ck_net_accept_operation_t;

typedef struct ck_net_iocp_completion
{
	ULONG_PTR completion_key;
	LPOVERLAPPED overlapped;
	DWORD bytes_transferred;
	DWORD error;
} ck_net_iocp_completion_t;

/*
 * Return zero on success and a negative native error code on failure.
 * Winsock calls return WSAGetLastError() values; Win32 calls return
 * GetLastError() values. The caller must preserve that error domain.
 */
/* Runtime admission is closed by begin_shutdown. The call waits for all
 * submissions already inside the gate; later listener/connection creation
 * and AcceptEx/WSARecv/WSASend submissions are rejected. Close/retire/release
 * APIs remain available so admitted work can drain. Destroy requires the gate
 * closed, zero submitters/workers/operations/sockets, and destroyed objects. */
int ck_net_runtime_init(ck_net_runtime_t *runtime);
int ck_net_runtime_begin_shutdown(ck_net_runtime_t *runtime);
int ck_net_runtime_submission_enter(ck_net_runtime_t *runtime);
void ck_net_runtime_submission_leave(ck_net_runtime_t *runtime);
int ck_net_runtime_destroy(ck_net_runtime_t *runtime);

/* If cleanup of a failed open cannot close its SOCKET, listener remains
 * initialized/closing and must be closed and destroyed by the caller.
 * The legacy API is IPv4-only. The sockaddr API accepts exactly one
 * SOCKADDR_IN or SOCKADDR_IN6; AF_INET6 listeners are IPv6-only. */
int ck_net_listener_open_sockaddr(ck_net_runtime_t *runtime,
		ck_net_listener_t *listener, const SOCKADDR *address,
		int address_length, int backlog);
int ck_net_listener_get_local_sockaddr(ck_net_listener_t *listener,
		SOCKADDR_STORAGE *address, int *address_length);
int ck_net_listener_open(ck_net_runtime_t *runtime,
		ck_net_listener_t *listener, const SOCKADDR_IN *address,
		int backlog);
int ck_net_listener_get_local_address(ck_net_listener_t *listener,
		SOCKADDR_IN *address);
/* unclosed_accept_socket must be non-NULL; on synchronous submission failure,
 * it receives an accept SOCKET only if the cleanup closesocket itself fails.
 * The caller must then retry cleanup with ck_net_socket_close(). */
int ck_net_listener_post_accept(ck_net_listener_t *listener,
		SOCKET *unclosed_accept_socket);
int ck_net_listener_close(ck_net_listener_t *listener);
/* Destroy only after close, zero pending accepts, and external API-call
 * quiescence; close itself is serialized with post/retire by the listener lock. */
int ck_net_listener_destroy(ck_net_listener_t *listener);

/*
 * Generic IOCP dequeue for the network port. Returns 1 for one completion,
 * 0 for timeout, or a negative Win32 wait error. Failed I/O is still a
 * completion (return 1) and its Win32 status is stored in completion.error.
 */
int ck_net_iocp_wait(ck_net_runtime_t *runtime, DWORD timeout_ms,
		ck_net_iocp_completion_t *completion);
int ck_net_iocp_completion_kind(const ck_net_iocp_completion_t *completion,
		ck_net_operation_kind_t *kind);

/*
 * Retire exactly one dequeued accept operation. Returns zero and transfers
 * the accepted SOCKET on success; returns 1 when a successful accept raced
 * listener shutdown and was intentionally discarded; returns a negative
 * native error otherwise. The operation record is freed on every valid call.
 * Accepted sockets are associated with the same IOCP using the runtime as a
 * stable completion key before ownership is transferred to the caller.
 */
int ck_net_accept_retire(ck_net_accept_operation_t *operation,
		DWORD completion_error, SOCKET *accepted_socket);

/* Close an accepted socket and update runtime ownership. The caller must
 * serialize this against all other calls on that SOCKET and retire any
 * non-AcceptEx I/O first; prefer ck_net_connection_close() once initialized. */
int ck_net_socket_close(ck_net_runtime_t *runtime, SOCKET *socket_value);

#endif
