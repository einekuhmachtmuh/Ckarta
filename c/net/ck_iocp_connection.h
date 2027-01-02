#ifndef CKARTA_NET_IOCP_CONNECTION_H
#define CKARTA_NET_IOCP_CONNECTION_H

#include "ck_iocp_listener.h"

#include <mstcpip.h>
#include <stddef.h>
#include <stdint.h>

#define CK_NET_RECEIVE_BUFFER_SIZE 16384U
#define CK_NET_MAX_SEND_SIZE 1048576U

typedef int (*ck_net_connection_completion_fn)(
		void *context, const ck_net_iocp_completion_t *completion);

typedef struct ck_net_connection
{
	ck_net_runtime_t *runtime;
	CRITICAL_SECTION lock;
	SOCKET socket;
	volatile LONG outstanding_operations;
	volatile LONG active_results;
	volatile LONG active_completion_dispatches;
	ck_net_connection_completion_fn completion_handler;
	void *completion_handler_context;
	LONG64 generation;
	/* AcceptEx route identity, assigned before registry publication. */
	DWORD listener_index;
	int initialized;
	int closing;
	int receive_active;
	int send_active;
	int send_shutdown;
#if defined(CKARTA_TEST_BUILD)
	DWORD test_max_send_chunk_size;
#endif
} ck_net_connection_t;

typedef struct ck_net_io_operation ck_net_io_operation_t;

/* Value-only correlation copied into each request-associated SEND. */
typedef struct ck_net_request_identity
{
	uint64_t request_id;
	uint64_t owner_token;
	uint64_t lifetime_token;
} ck_net_request_identity_t;

typedef struct ck_net_io_result
{
	ck_net_io_operation_t *operation;
	LONG64 connection_generation;
	/* Zero for connection-scoped RECEIVE and unassociated SEND operations. */
	uint64_t request_id;
	uint64_t owner_token;
	uint64_t lifetime_token;
	ck_net_operation_kind_t kind;
	DWORD error;
	DWORD bytes_transferred;
	DWORD partial_completions;
	const char *buffer;
	DWORD buffer_capacity;
	int peer_eof;
	int cancelled_by_close;
} ck_net_io_result_t;

/*
 * accepted_socket must be a socket returned by ck_net_accept_retire() for
 * this runtime. That function has already associated it with the runtime IOCP.
 * On success, init transfers socket ownership to connection; on failure,
 * the caller retains the accepted socket. Each initialized connection gets
 * a process-wide generation identity copied into every retired I/O result.
 */
int ck_net_connection_init(ck_net_runtime_t *runtime,
		ck_net_connection_t *connection, SOCKET accepted_socket);

/* Submission result: PENDING means WSA_IO_PENDING and a later IOCP packet;
 * COMPLETED_IMMEDIATELY means the Winsock call returned zero and its IOCP
 * completion indication is already due. Both results leave one operation
 * outstanding for ck_net_connection_retire(). Negative values are synchronous
 * errors for which no completion packet will arrive. */
typedef enum ck_net_submission_result
{
	CK_NET_SUBMISSION_PENDING = 0,
	CK_NET_SUBMISSION_COMPLETED_IMMEDIATELY = 1
} ck_net_submission_result_t;

/* One receive and one serialized send chain are allowed per connection.
 * RECEIVE is connection-scoped because a byte stream can contain multiple
 * pipelined requests. A request-associated SEND copies its immutable request,
 * owner and lifetime identity; NULL is for connection-level transport sends. */
int ck_net_connection_post_receive(ck_net_connection_t *connection);
/* Submit one RECEIVE with a caller-bounded buffer length (1..16 KiB). */
int ck_net_connection_post_receive_limited(
		ck_net_connection_t *connection, DWORD receive_length);
int ck_net_connection_post_send(ck_net_connection_t *connection,
		const ck_net_request_identity_t *request_identity,
		const void *data, size_t length);
/*
 * Half-close only the TCP send direction after the current logical SEND has
 * retired. Future SEND submissions are rejected; RECEIVE remains available.
 * Returns -ERROR_BUSY while a SEND chain is active and -ERROR_INVALID_STATE
 * if the send direction was already shut down. If Winsock fails, SEND
 * admission remains closed and the caller must close the connection. This
 * transition does not prove peer acknowledgement of previously sent bytes.
 */
int ck_net_connection_shutdown_send(ck_net_connection_t *connection);

/*
 * Synchronously query the native TCP_INFO_v0 snapshot for this connection.
 * The output is caller-owned and is cleared on every failure. The existing
 * runtime submission gate and connection lock serialize the WSAIoctl call
 * with runtime shutdown and closesocket(); querying remains legal after
 * SD_SEND. The call creates no IOCP operation or completion record.
 */
int ck_net_connection_query_tcp_info(ck_net_connection_t *connection,
		TCP_INFO_v0 *tcp_info);

#if defined(CKARTA_TEST_BUILD)
/* Limit each real WSASend submission in tests; zero disables the limit. */
int ck_net_connection_test_set_max_send_chunk_size(
		ck_net_connection_t *connection, DWORD max_send_chunk_size);
#endif

/*
 * Install one native transport-level completion handler before the first
 * RECEIVE/SEND is posted. Registration requires an open, idle connection.
 * The handler is called outside the connection lock while an owner pin keeps
 * the connection and callback context alive until it returns.
 */
int ck_net_connection_set_completion_handler(
		ck_net_connection_t *connection,
		ck_net_connection_completion_fn handler, void *context);

/* Remove the exact handler/context pair after socket close and I/O drain.
 * Returns ERROR_BUSY while a completion callback, operation or result remains.
 */
int ck_net_connection_clear_completion_handler(
		ck_net_connection_t *connection,
		ck_net_connection_completion_fn handler, void *context);

/* Called by the shared router for RECEIVE/SEND. handled is set only after a
 * registered handler has been pinned; zero means use the consumer fallback.
 */
int ck_net_connection_dispatch_completion(
		const ck_net_iocp_completion_t *completion, int *handled);

/*
 * Route only RECEIVE/SEND completions here. Returns 0 when a partial WSASend
 * was continued, 1 when a final result is ready, and a negative API misuse
 * error otherwise. I/O failures are returned in result.error, not as a
 * negative function result. Results are move-only: do not copy the structure;
 * release exactly once, after consuming any receive buffer view. The raw
 * completion error is preserved. connection_generation is the immutable
 * process-wide identity snapshot of the operation's owning connection.
 * cancelled_by_close is set only after this owner successfully closed the
 * socket and the raw completion status is ERROR_OPERATION_ABORTED or
 * ERROR_CONNECTION_ABORTED.
 */
int ck_net_connection_retire(const ck_net_iocp_completion_t *completion,
		ck_net_io_result_t *result);
void ck_net_io_result_release(ck_net_io_result_t *result);

/* Close initiates cancellation; pending operations still require retirement.
 * Destroy requires close, zero operations/results, no registered handler or
 * active callback pin, and external API-call quiescence. A result holds a
 * connection reference until released. */
int ck_net_connection_close(ck_net_connection_t *connection);
int ck_net_connection_destroy(ck_net_connection_t *connection);

#endif
