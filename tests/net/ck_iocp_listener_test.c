#include "../../c/net/ck_iocp_connection.h"
#include "../../c/net/ck_iocp_http_input.h"
#include "../../c/net/ck_iocp_http_output.h"

#include <assert.h>
#include <limits.h>
#include <process.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CK_NET_TEST_PEER_COUNT 2U
#define CK_NET_TEST_SEND_SIZE (256U * 1024U)

static void close_client(SOCKET *socket_value)
{
	if (*socket_value != INVALID_SOCKET)
	{
		assert(closesocket(*socket_value) == 0);
		*socket_value = INVALID_SOCKET;
	}
}

static void wait_for_accept(ck_net_runtime_t *runtime,
	ck_net_listener_t *listener, SOCKET *accepted_socket)
{
	ck_net_iocp_completion_t completion;
	ck_net_operation_kind_t kind;
	ck_net_accept_operation_t *operation;

	assert(ck_net_iocp_wait(runtime, 5000, &completion) == 1);
	assert(completion.completion_key == (ULONG_PTR)runtime);
	assert(ck_net_iocp_completion_kind(&completion, &kind) == 0);
	assert(kind == CK_NET_OPERATION_ACCEPT);
	assert(completion.error == ERROR_SUCCESS);
	assert(completion.bytes_transferred == 0);
	operation = (ck_net_accept_operation_t *)completion.overlapped;
	assert(operation->listener == listener);
	assert(ck_net_accept_retire(operation, completion.error,
			accepted_socket) == 0);
	assert(*accepted_socket != INVALID_SOCKET);
}

typedef enum ck_net_test_race_action
{
	CK_NET_TEST_RACE_POST_RECEIVE = 1,
	CK_NET_TEST_RACE_POST_SEND = 2,
	CK_NET_TEST_RACE_CLOSE = 3
} ck_net_test_race_action_t;

typedef struct ck_net_test_race_worker
{
	HANDLE start_event;
	ck_net_connection_t *connection;
	ck_net_test_race_action_t action;
	char send_byte;
	DWORD wait_result;
	int result;
} ck_net_test_race_worker_t;

static unsigned __stdcall run_connection_race_worker(void *argument)
{
	ck_net_test_race_worker_t *worker =
			(ck_net_test_race_worker_t *)argument;

	worker->wait_result = WaitForSingleObject(worker->start_event, 5000);
	if (worker->wait_result != WAIT_OBJECT_0)
	{
		return 1;
	}

	switch (worker->action)
	{
		case CK_NET_TEST_RACE_POST_RECEIVE:
			worker->result = ck_net_connection_post_receive(
					worker->connection);
			break;
		case CK_NET_TEST_RACE_POST_SEND:
			worker->result = ck_net_connection_post_send(
					worker->connection, NULL, &worker->send_byte, 1);
			break;
		case CK_NET_TEST_RACE_CLOSE:
			worker->result = ck_net_connection_close(worker->connection);
			break;
		default:
			worker->result = -ERROR_INVALID_PARAMETER;
			return 1;
	}
	return 0;
}

static void test_connection_close_submit_race(ck_net_runtime_t *runtime,
	ck_net_listener_t *listener, const SOCKADDR_IN *local_address)
{
	static const ck_net_test_race_action_t actions[4] =
	{
		CK_NET_TEST_RACE_POST_RECEIVE,
		CK_NET_TEST_RACE_POST_SEND,
		CK_NET_TEST_RACE_CLOSE,
		CK_NET_TEST_RACE_CLOSE
	};
	unsigned int iteration;

	for (iteration = 0; iteration < 16U; iteration++)
	{
		ck_net_connection_t connection;
		ck_net_test_race_worker_t workers[4];
		HANDLE thread_handles[4];
		HANDLE start_event;
		SOCKET client_socket = INVALID_SOCKET;
		SOCKET accepted_socket = INVALID_SOCKET;
		SOCKET unclosed_accept_socket = INVALID_SOCKET;
		ck_net_iocp_completion_t completion;
		ck_net_io_result_t io_result;
		ck_net_operation_kind_t kind;
		unsigned int i;
		int receive_accepted;
		int send_accepted;
		int receive_retired = 0;
		int send_retired = 0;
		int completion_count = 0;

		memset(&connection, 0, sizeof(connection));
		memset(workers, 0, sizeof(workers));
		memset(thread_handles, 0, sizeof(thread_handles));

		assert(ck_net_listener_post_accept(listener,
				&unclosed_accept_socket) == 0);
		assert(unclosed_accept_socket == INVALID_SOCKET);
		client_socket = WSASocketW(AF_INET, SOCK_STREAM, IPPROTO_TCP,
				NULL, 0, WSA_FLAG_OVERLAPPED);
		assert(client_socket != INVALID_SOCKET);
		assert(connect(client_socket, (const SOCKADDR *)local_address,
				(int)sizeof(*local_address)) == 0);
		wait_for_accept(runtime, listener, &accepted_socket);
		assert(ck_net_connection_init(runtime, &connection,
				accepted_socket) == 0);
		accepted_socket = INVALID_SOCKET;

		start_event = CreateEventW(NULL, TRUE, FALSE, NULL);
		assert(start_event != NULL);
		for (i = 0; i < 4U; i++)
		{
			uintptr_t thread_handle;

			workers[i].start_event = start_event;
			workers[i].connection = &connection;
			workers[i].action = actions[i];
			workers[i].send_byte = 'R';
			workers[i].wait_result = WAIT_FAILED;
			workers[i].result = -ERROR_GEN_FAILURE;
			thread_handle = _beginthreadex(NULL, 0,
					run_connection_race_worker, &workers[i], 0, NULL);
			assert(thread_handle != 0);
			thread_handles[i] = (HANDLE)thread_handle;
		}

		assert(SetEvent(start_event));
		assert(WaitForMultipleObjects(4, thread_handles, TRUE, 5000)
				== WAIT_OBJECT_0);
		for (i = 0; i < 4U; i++)
		{
			assert(workers[i].wait_result == WAIT_OBJECT_0);
			assert(CloseHandle(thread_handles[i]));
		}
		assert(CloseHandle(start_event));

		assert(workers[2].result == 0);
		assert(workers[3].result == 0);
		receive_accepted = workers[0].result >= 0;
		send_accepted = workers[1].result >= 0;
		assert(receive_accepted
				|| workers[0].result == -WSAESHUTDOWN);
		assert(send_accepted
				|| workers[1].result == -WSAESHUTDOWN);
		assert(ck_net_connection_post_receive(&connection)
				== -WSAESHUTDOWN);
		assert(ck_net_connection_post_send(&connection, NULL,
				&workers[1].send_byte, 1) == -WSAESHUTDOWN);
		assert(connection.closing);
		assert(connection.socket == INVALID_SOCKET);

		completion_count = receive_accepted + send_accepted;
		for (i = 0; i < (unsigned int)completion_count; i++)
		{
			assert(ck_net_iocp_wait(runtime, 5000, &completion) == 1);
			assert(completion.completion_key == (ULONG_PTR)runtime);
			assert(ck_net_iocp_completion_kind(&completion, &kind) == 0);
			assert(kind == CK_NET_OPERATION_RECEIVE
					|| kind == CK_NET_OPERATION_SEND);
			assert(ck_net_connection_retire(&completion, &io_result) == 1);
			assert(io_result.kind == kind);
			if (kind == CK_NET_OPERATION_RECEIVE)
			{
				assert(receive_accepted);
				assert(!receive_retired);
				assert(io_result.cancelled_by_close);
				assert(io_result.error == ERROR_OPERATION_ABORTED
						|| io_result.error == ERROR_CONNECTION_ABORTED);
				receive_retired = 1;
			}
			else
			{
				assert(send_accepted);
				assert(!send_retired);
				if (io_result.cancelled_by_close)
				{
					assert(io_result.error == ERROR_OPERATION_ABORTED
							|| io_result.error == ERROR_CONNECTION_ABORTED);
				}
				else
				{
					assert(io_result.error == ERROR_SUCCESS);
					assert(io_result.bytes_transferred == 1);
				}
				send_retired = 1;
			}
			ck_net_io_result_release(&io_result);
		}

		assert(receive_retired == receive_accepted);
		assert(send_retired == send_accepted);
		assert(ck_net_iocp_wait(runtime, 0, &completion) == 0);
		assert(InterlockedCompareExchange(
				&connection.outstanding_operations, 0, 0) == 0);
		assert(InterlockedCompareExchange(&connection.active_results,
				0, 0) == 0);
		assert(InterlockedCompareExchange(
				&runtime->outstanding_operations, 0, 0) == 0);
		assert(ck_net_connection_close(&connection) == 0);
		assert(ck_net_connection_destroy(&connection) == 0);
		close_client(&client_socket);
	}
}


static void test_completed_io_close_retirement_ordering(
	ck_net_runtime_t *runtime, ck_net_listener_t *listener,
	const SOCKADDR_IN *local_address)
{
	unsigned int iteration;

	for (iteration = 0; iteration < 16U; iteration++)
	{
		ck_net_connection_t connection;
		SOCKET client_socket = INVALID_SOCKET;
		SOCKET accepted_socket = INVALID_SOCKET;
		SOCKET unclosed_accept_socket = INVALID_SOCKET;
		ck_net_iocp_completion_t receive_completion;
		ck_net_iocp_completion_t send_completion;
		ck_net_io_result_t io_result;
		ck_net_operation_kind_t kind;
		char client_byte = 'C';
		char server_byte = 'S';
		unsigned int i;
		int receive_dequeued = 0;
		int send_dequeued = 0;

		memset(&connection, 0, sizeof(connection));
		memset(&receive_completion, 0, sizeof(receive_completion));
		memset(&send_completion, 0, sizeof(send_completion));

		assert(ck_net_listener_post_accept(listener,
				&unclosed_accept_socket) == 0);
		assert(unclosed_accept_socket == INVALID_SOCKET);
		client_socket = WSASocketW(AF_INET, SOCK_STREAM, IPPROTO_TCP,
				NULL, 0, WSA_FLAG_OVERLAPPED);
		assert(client_socket != INVALID_SOCKET);
		assert(connect(client_socket, (const SOCKADDR *)local_address,
				(int)sizeof(*local_address)) == 0);
		wait_for_accept(runtime, listener, &accepted_socket);
		assert(ck_net_connection_init(runtime, &connection,
				accepted_socket) == 0);
		accepted_socket = INVALID_SOCKET;

		/* Both operations must complete successfully before the close. */
		assert(ck_net_connection_post_receive(&connection)
				== CK_NET_SUBMISSION_PENDING);
		assert(ck_net_connection_post_send(&connection, NULL,
				&server_byte, 1U) >= CK_NET_SUBMISSION_PENDING);
		assert(send(client_socket, &client_byte, 1, 0) == 1);

		/*
		 * Dequeue both completion packets but deliberately do not retire
		 * their OVERLAPPED records yet. The subsequent closesocket must not
		 * rewrite already-successful completion results as cancellation.
		 */
		for (i = 0; i < 2U; i++)
		{
			ck_net_iocp_completion_t completion;

			assert(ck_net_iocp_wait(runtime, 5000, &completion) == 1);
			assert(completion.completion_key == (ULONG_PTR)runtime);
			assert(ck_net_iocp_completion_kind(&completion, &kind) == 0);
			if (kind == CK_NET_OPERATION_RECEIVE)
			{
				assert(!receive_dequeued);
				receive_completion = completion;
				receive_dequeued = 1;
			}
			else
			{
				assert(kind == CK_NET_OPERATION_SEND);
				assert(!send_dequeued);
				send_completion = completion;
				send_dequeued = 1;
			}
		}
		assert(receive_dequeued && send_dequeued);

		assert(ck_net_connection_close(&connection) == 0);
		assert(connection.socket == INVALID_SOCKET);
		assert(ck_net_connection_destroy(&connection) == -ERROR_BUSY);

		assert(ck_net_connection_retire(&receive_completion, &io_result) == 1);
		assert(io_result.kind == CK_NET_OPERATION_RECEIVE);
		assert(io_result.error == ERROR_SUCCESS);
		assert(!io_result.cancelled_by_close);
		assert(!io_result.peer_eof);
		assert(io_result.bytes_transferred == 1U);
		assert(io_result.buffer != NULL);
		assert(io_result.buffer[0] == client_byte);
		assert(ck_net_connection_destroy(&connection) == -ERROR_BUSY);
		ck_net_io_result_release(&io_result);

		assert(ck_net_connection_destroy(&connection) == -ERROR_BUSY);
		assert(ck_net_connection_retire(&send_completion, &io_result) == 1);
		assert(io_result.kind == CK_NET_OPERATION_SEND);
		assert(io_result.error == ERROR_SUCCESS);
		assert(!io_result.cancelled_by_close);
		assert(io_result.bytes_transferred == 1U);
		assert(ck_net_connection_destroy(&connection) == -ERROR_BUSY);
		ck_net_io_result_release(&io_result);

		assert(InterlockedCompareExchange(
				&connection.outstanding_operations, 0, 0) == 0);
		assert(InterlockedCompareExchange(
				&connection.active_results, 0, 0) == 0);
		assert(InterlockedCompareExchange(
				&runtime->outstanding_operations, 0, 0) == 0);
		assert(ck_net_connection_destroy(&connection) == 0);
		close_client(&client_socket);
	}
}

static void retire_http_receive(ck_net_runtime_t *runtime,
	ck_net_connection_t *connection, SOCKET client_socket,
	const char *bytes, size_t length, ck_net_io_result_t *io_result)
{
	ck_net_iocp_completion_t completion;
	ck_net_operation_kind_t kind;

	assert(length != 0 && length <= (size_t)INT_MAX);
	assert(io_result != NULL);
	assert(ck_net_connection_post_receive(connection)
			>= CK_NET_SUBMISSION_PENDING);
	assert(send(client_socket, bytes, (int)length, 0) == (int)length);
	assert(ck_net_iocp_wait(runtime, 5000, &completion) == 1);
	assert(completion.completion_key == (ULONG_PTR)runtime);
	assert(ck_net_iocp_completion_kind(&completion, &kind) == 0);
	assert(kind == CK_NET_OPERATION_RECEIVE);
	assert(ck_net_connection_retire(&completion, io_result) == 1);
	assert(io_result->error == ERROR_SUCCESS);
	assert(io_result->bytes_transferred != 0);
}

static void send_http_receive(ck_net_runtime_t *runtime,
	ck_net_connection_t *connection, SOCKET client_socket,
	ck_net_http_input_t *reader, const char *bytes, size_t length)
{
	ck_net_io_result_t io_result;

	retire_http_receive(runtime, connection, client_socket,
			bytes, length, &io_result);
	assert(ck_net_http_input_accept_receive(reader, &io_result) == 0);
	assert(io_result.operation == NULL);
	assert(InterlockedCompareExchange(&connection->active_results, 0, 0) == 0);
}

static void test_http_input_bridge(ck_net_runtime_t *runtime,
	ck_net_listener_t *listener, const SOCKADDR_IN *local_address)
{
	static const char first_fragment[] =
			"POST /upload HTTP/1.1\r\nHost: example.test\r\n"
			"Content-Length: 5\r\n\r\nhe";
	static const char second_fragment[] =
			"lloGET /next HTTP/1.1\r\nHost: example.test\r\n\r\n";
	static const char fragmented_header_a[] =
			"GET /fragment HTTP/1.1\r\nHost:";
	static const char fragmented_header_b[] = "example.test\r\n\r\n";
	static const char chunked_fragment[] =
			"POST /chunked HTTP/1.1\r\nHost: example.test\r\n"
			"Transfer-Encoding: chunked\r\n\r\n1\r\na\r";
	static const char chunked_remainder[] = "\n0\r\n\r\n";
	static const char incomplete_header[] =
			"GET /unfinished HTTP/1.1\r\nHost: example.test\r\n";
	ck_net_connection_t connection;
	ck_net_connection_t other_connection;
	ck_net_http_input_t reader;
	ck_net_http_input_t other_reader;
	ck_net_http_input_event_t event;
	const ck_http_request_t *request;
	const unsigned char *body;
	size_t body_length;
	DWORD transport_error;
	SOCKET client_socket;
	SOCKET other_client_socket;
	SOCKET accepted_socket = INVALID_SOCKET;
	SOCKET other_accepted_socket = INVALID_SOCKET;
	SOCKET unclosed_accept_socket = INVALID_SOCKET;

	memset(&connection, 0, sizeof(connection));
	memset(&other_connection, 0, sizeof(other_connection));
	assert(ck_net_listener_post_accept(listener, &unclosed_accept_socket) == 0);
	assert(unclosed_accept_socket == INVALID_SOCKET);
	client_socket = WSASocketW(AF_INET, SOCK_STREAM, IPPROTO_TCP,
			NULL, 0, WSA_FLAG_OVERLAPPED);
	assert(client_socket != INVALID_SOCKET);
	assert(connect(client_socket, (const SOCKADDR *)local_address,
			(int)sizeof(*local_address)) == 0);
	wait_for_accept(runtime, &listener[0], &accepted_socket);
	assert(ck_net_connection_init(runtime, &connection, accepted_socket) == 0);
	accepted_socket = INVALID_SOCKET;
	assert(ck_net_http_input_init(&reader, &connection) == 0);

	/* Create a second live connection with a distinct process-wide identity. */
	assert(ck_net_listener_post_accept(listener, &unclosed_accept_socket) == 0);
	assert(unclosed_accept_socket == INVALID_SOCKET);
	other_client_socket = WSASocketW(AF_INET, SOCK_STREAM, IPPROTO_TCP,
			NULL, 0, WSA_FLAG_OVERLAPPED);
	assert(other_client_socket != INVALID_SOCKET);
	assert(connect(other_client_socket, (const SOCKADDR *)local_address,
			(int)sizeof(*local_address)) == 0);
	wait_for_accept(runtime, listener, &other_accepted_socket);
	assert(ck_net_connection_init(runtime, &other_connection,
			other_accepted_socket) == 0);
	other_accepted_socket = INVALID_SOCKET;
	assert(ck_net_http_input_init(&other_reader, &other_connection) == 0);
	assert(connection.generation != other_connection.generation);

	/*
	 * A receive result from connection A must not enter connection B's parser.
	 * The mismatch must leave result ownership untouched for the correct reader.
	 */
	{
		ck_net_io_result_t io_result;
		retire_http_receive(runtime, &connection, client_socket,
				first_fragment, sizeof(first_fragment) - 1U, &io_result);
		assert(io_result.connection_generation == connection.generation);
		assert(io_result.connection_generation != other_reader.connection_generation);
		assert(ck_net_http_input_accept_receive(&other_reader, &io_result)
				== -ERROR_INVALID_DATA);
		assert(io_result.operation != NULL);
		assert(ck_net_http_input_accept_receive(&reader, &io_result) == 0);
		assert(io_result.operation == NULL);
		assert(InterlockedCompareExchange(&connection.active_results, 0, 0) == 0);
	}
	printf("CKARTA_HTTP_INPUT_CONNECTION_IDENTITY_OK\n");
	assert(ck_net_connection_close(&other_connection) == 0);
	assert(ck_net_connection_destroy(&other_connection) == 0);
	close_client(&other_client_socket);

	/* Body data must stay valid until the consumer acknowledges it. */
	event = ck_net_http_input_next(&reader, &request, &body, &body_length,
			&transport_error);
	assert(event == CK_NET_HTTP_INPUT_BODY);
	assert(request != NULL && request->target.length == 7U);
	assert(memcmp(request->target.data, "/upload", 7U) == 0);
	assert(body_length == 2U && memcmp(body, "he", 2U) == 0);
	assert(ck_net_http_input_ack_body(&reader) == 0);
	assert(ck_net_http_input_ack_body(&reader) == -ERROR_INVALID_PARAMETER);
	event = ck_net_http_input_next(&reader, &request, &body, &body_length,
			&transport_error);
	assert(event == CK_NET_HTTP_INPUT_NEED_RECEIVE);

	/* The remainder of the body and the next request share one receive. */
	send_http_receive(runtime, &connection, client_socket, &reader,
			second_fragment, sizeof(second_fragment) - 1U);
	event = ck_net_http_input_next(&reader, &request, &body, &body_length,
			&transport_error);
	assert(event == CK_NET_HTTP_INPUT_BODY);
	assert(body_length == 3U && memcmp(body, "llo", 3U) == 0);
	assert(ck_net_http_input_ack_body(&reader) == 0);
	event = ck_net_http_input_next(&reader, &request, &body, &body_length,
			&transport_error);
	assert(event == CK_NET_HTTP_INPUT_REQUEST_COMPLETE);
	assert(request != NULL && request->target.length == 7U);
	assert(memcmp(request->target.data, "/upload", 7U) == 0);
	assert(ck_net_http_input_next_request(&reader) == 0);
	event = ck_net_http_input_next(&reader, &request, &body, &body_length,
			&transport_error);
	assert(event == CK_NET_HTTP_INPUT_REQUEST_COMPLETE);
	assert(request != NULL && request->target.length == 5U);
	assert(memcmp(request->target.data, "/next", 5U) == 0);
	assert(ck_net_http_input_next_request(&reader) == 0);
	event = ck_net_http_input_next(&reader, &request, &body, &body_length,
			&transport_error);
	assert(event == CK_NET_HTTP_INPUT_NEED_RECEIVE);

	/* An incomplete header survives release of the prior receive result. */
	send_http_receive(runtime, &connection, client_socket, &reader,
			fragmented_header_a, sizeof(fragmented_header_a) - 1U);
	event = ck_net_http_input_next(&reader, &request, &body, &body_length,
			&transport_error);
	assert(event == CK_NET_HTTP_INPUT_NEED_RECEIVE);
	send_http_receive(runtime, &connection, client_socket, &reader,
			fragmented_header_b, sizeof(fragmented_header_b) - 1U);
	event = ck_net_http_input_next(&reader, &request, &body, &body_length,
			&transport_error);
	assert(event == CK_NET_HTTP_INPUT_REQUEST_COMPLETE);
	assert(request != NULL && request->target.length == 9U);
	assert(memcmp(request->target.data, "/fragment", 9U) == 0);
	assert(ck_net_http_input_next_request(&reader) == 0);
	event = ck_net_http_input_next(&reader, &request, &body, &body_length,
			&transport_error);
	assert(event == CK_NET_HTTP_INPUT_NEED_RECEIVE);

	/* Carry a chunked framing CR across two independent WSARecv results. */
	send_http_receive(runtime, &connection, client_socket, &reader,
			chunked_fragment, sizeof(chunked_fragment) - 1U);
	event = ck_net_http_input_next(&reader, &request, &body, &body_length,
			&transport_error);
	assert(event == CK_NET_HTTP_INPUT_BODY);
	assert(body_length == 1U && body[0] == 'a');
	assert(ck_net_http_input_ack_body(&reader) == 0);
	event = ck_net_http_input_next(&reader, &request, &body, &body_length,
			&transport_error);
	assert(event == CK_NET_HTTP_INPUT_NEED_RECEIVE);
	send_http_receive(runtime, &connection, client_socket, &reader,
			chunked_remainder, sizeof(chunked_remainder) - 1U);
	event = ck_net_http_input_next(&reader, &request, &body, &body_length,
			&transport_error);
	assert(event == CK_NET_HTTP_INPUT_REQUEST_COMPLETE);
	assert(request != NULL && request->target.length == 8U);
	assert(memcmp(request->target.data, "/chunked", 8U) == 0);
	assert(ck_net_http_input_next_request(&reader) == 0);
	event = ck_net_http_input_next(&reader, &request, &body, &body_length,
			&transport_error);
	assert(event == CK_NET_HTTP_INPUT_NEED_RECEIVE);

	/* EOF within an unfinished request is not a clean message boundary. */
	send_http_receive(runtime, &connection, client_socket, &reader,
			incomplete_header, sizeof(incomplete_header) - 1U);
	event = ck_net_http_input_next(&reader, &request, &body, &body_length,
			&transport_error);
	assert(event == CK_NET_HTTP_INPUT_NEED_RECEIVE);
	assert(shutdown(client_socket, SD_SEND) == 0);
	assert(ck_net_connection_post_receive(&connection)
			>= CK_NET_SUBMISSION_PENDING);
	{
		ck_net_iocp_completion_t completion;
		ck_net_io_result_t io_result;
		ck_net_operation_kind_t kind;
		assert(ck_net_iocp_wait(runtime, 5000, &completion) == 1);
		assert(ck_net_iocp_completion_kind(&completion, &kind) == 0);
		assert(kind == CK_NET_OPERATION_RECEIVE);
		assert(ck_net_connection_retire(&completion, &io_result) == 1);
		assert(io_result.error == ERROR_SUCCESS && io_result.peer_eof);
		assert(ck_net_http_input_accept_receive(&reader, &io_result) == 0);
		assert(io_result.operation == NULL);
	}
	event = ck_net_http_input_next(&reader, &request, &body, &body_length,
			&transport_error);
	assert(event == CK_NET_HTTP_INPUT_EOF_INCOMPLETE);
	assert(ck_net_connection_close(&connection) == 0);
	assert(ck_net_connection_destroy(&connection) == 0);
	close_client(&client_socket);
}

static void test_http_output_bridge(ck_net_runtime_t *runtime,
	ck_net_listener_t *listener, const SOCKADDR_IN *local_address)
{
	enum
	{
		CK_NET_TEST_HTTP_BODY_SIZE = 60000U,
		CK_NET_TEST_HTTP_SEND_CHUNK_SIZE = 4096U
	};
	static const unsigned char request_wire[] =
			"GET /output HTTP/1.1\r\nHost: x\r\n\r\n";
	static const unsigned char expected_header[] =
			"HTTP/1.1 201 \r\n"
			"Content-Length: 60000\r\n"
			"Connection: close\r\n"
			"\r\n";
	unsigned char body[CK_NET_TEST_HTTP_BODY_SIZE];
	unsigned char received[sizeof(expected_header) - 1U + sizeof(body)];
	ck_http_response_t response;
	ck_http_parser_t request_parser;
	ck_http_request_t parsed_request;
	ck_request_t request;
	ck_request_t pending_request;
	ck_request_t wrong_connection_request;
	ck_net_http_output_t output;
	ck_net_connection_t connection;
	ck_net_iocp_completion_t completion;
	ck_net_operation_kind_t kind;
	ck_net_io_result_t io_result;
	SOCKET client_socket;
	SOCKET accepted_socket = INVALID_SOCKET;
	SOCKET unclosed_accept_socket = INVALID_SOCKET;
	size_t expected_length = sizeof(expected_header) - 1U + sizeof(body);
	size_t expected_min_partial_completions =
			(expected_length - 1U) / CK_NET_TEST_HTTP_SEND_CHUNK_SIZE;
	size_t total_received = 0;
	size_t request_consumed = 0;
	size_t index;
	u_long nonblocking = 1;
	int received_count;
	int submission;
	int retired;
	int result;
	int send_completed = 0;
	unsigned int attempts = 0;
	int output_identity_checked = 0;
	LONG64 result_generation;
	uint64_t result_request_id;
	uint64_t result_owner_token;
	uint64_t result_lifetime_token;

	memset(&connection, 0, sizeof(connection));
	for (index = 0; index < sizeof(body); index++)
	{
		body[index] = (unsigned char)(index * 29U + 17U);
	}

	assert(ck_net_listener_post_accept(listener, &unclosed_accept_socket) == 0);
	assert(unclosed_accept_socket == INVALID_SOCKET);
	client_socket = WSASocketW(AF_INET, SOCK_STREAM, IPPROTO_TCP,
			NULL, 0, WSA_FLAG_OVERLAPPED);
	assert(client_socket != INVALID_SOCKET);
	assert(connect(client_socket, (const SOCKADDR *)local_address,
			(int)sizeof(*local_address)) == 0);
	wait_for_accept(runtime, listener, &accepted_socket);
	assert(ck_net_connection_init(runtime, &connection, accepted_socket) == 0);
	accepted_socket = INVALID_SOCKET;
	assert(ioctlsocket(client_socket, FIONBIO, &nonblocking) == 0);

	ck_http_parser_init(&request_parser);
	assert(ck_http_parser_feed(&request_parser, request_wire,
			sizeof(request_wire) - 1U, &request_consumed, &parsed_request)
			== CK_HTTP_PARSE_COMPLETE);
	assert(request_consumed == sizeof(request_wire) - 1U);
	assert(ck_request_init_http_for_connection(&request, &parsed_request,
			NULL, 0, UINT64_C(0xC4A90), UINT64_C(0xC4A91),
			UINT64_C(0xC4A92), (uint64_t)connection.generation) == 0);
	assert(request.connection_generation == (uint64_t)connection.generation);
	assert(ck_request_begin(&request) == 0);
	assert(ck_request_init_http_for_connection(&pending_request,
			&parsed_request, NULL, 0, UINT64_C(0xC4A96),
			UINT64_C(0xC4A97), UINT64_C(0xC4A98),
			(uint64_t)connection.generation) == 0);
	assert(ck_request_init_http_for_connection(&wrong_connection_request,
			&parsed_request, NULL, 0, UINT64_C(0xC4A93),
			UINT64_C(0xC4A94), UINT64_C(0xC4A95),
			(uint64_t)(connection.generation == 1
				? 2 : connection.generation - 1)) == 0);
	assert(ck_request_begin(&wrong_connection_request) == 0);

	ck_http_response_init(&response);
	assert(ck_http_response_set_status(&response, 201U) == 0);
	assert(ck_http_response_set_content_length(&response, sizeof(body)) == 0);
	assert(ck_http_response_set_connection_close(&response, 1) == 0);
	assert(ck_http_response_write_body(&response, body, sizeof(body)) == 0);
	assert(ck_http_response_finish(&response) == 0);

	ck_net_http_output_init(&output);
	assert(ck_net_http_output_prepare(&output, &response) == 0);
	assert(ck_net_http_output_state(&output) == CK_NET_HTTP_OUTPUT_PREPARED);
	assert(ck_net_http_output_length(&output) == expected_length);
	assert(memcmp(ck_net_http_output_bytes(&output), expected_header,
			sizeof(expected_header) - 1U) == 0);
	assert(memcmp(ck_net_http_output_bytes(&output)
			+ sizeof(expected_header) - 1U, body, sizeof(body)) == 0);
	assert(ck_net_http_output_close_after_send(&output));
	assert(ck_net_http_output_submit(&output, &connection,
			&pending_request) == -ERROR_INVALID_DATA);
	assert(ck_net_http_output_state(&output) == CK_NET_HTTP_OUTPUT_PREPARED);
	assert(ck_net_http_output_submit(&output, &connection,
			&wrong_connection_request) == -ERROR_INVALID_DATA);
	assert(ck_net_http_output_state(&output) == CK_NET_HTTP_OUTPUT_PREPARED);
	assert(ck_net_connection_test_set_max_send_chunk_size(&connection,
			(DWORD)CK_NET_TEST_HTTP_SEND_CHUNK_SIZE) == 0);
	submission = ck_net_http_output_submit(&output, &connection, &request);
	assert(submission == CK_NET_SUBMISSION_PENDING
			|| submission == CK_NET_SUBMISSION_COMPLETED_IMMEDIATELY);
	assert(ck_net_http_output_state(&output) == CK_NET_HTTP_OUTPUT_SUBMITTED);
	assert(output.request_identity.request_id == request.descriptor.request_id);
	assert(output.request_identity.owner_token == request.descriptor.owner_token);
	assert(output.request_identity.lifetime_token == request.descriptor.lifetime_token);
	assert(ck_net_http_output_submit(&output, &connection, &request)
			== -ERROR_INVALID_PARAMETER);

	/*
	 * The test-only per-connection cap limits each real WSASend WSABUF to
	 * 4 KiB. This deterministically exercises logical SEND continuation across
	 * multiple real IOCP completions without relying on TCP buffer behavior.
	 */
	assert(ck_net_iocp_wait(runtime, 5000U, &completion) == 1);
	assert(completion.completion_key == (ULONG_PTR)runtime);
	assert(ck_net_iocp_completion_kind(&completion, &kind) == 0);
	assert(kind == CK_NET_OPERATION_SEND);
	assert(completion.bytes_transferred > 0U);
	assert(completion.bytes_transferred <= (DWORD)CK_NET_TEST_HTTP_SEND_CHUNK_SIZE);
	assert(completion.bytes_transferred < expected_length);
	retired = ck_net_connection_retire(&completion, &io_result);
	assert(retired == 0);
	assert(connection.send_active);
	assert(InterlockedCompareExchange(&connection.outstanding_operations,
			0, 0) == 1);

	while ((!send_completed || total_received < expected_length)
			&& attempts++ < 5000U)
	{
		if (total_received < expected_length)
		{
			received_count = recv(client_socket,
					(char *)received + total_received,
					(int)(expected_length - total_received), 0);
			if (received_count > 0)
			{
				total_received += (size_t)received_count;
			}
			else
			{
				assert(received_count == SOCKET_ERROR);
				assert(WSAGetLastError() == WSAEWOULDBLOCK);
			}
		}

		result = ck_net_iocp_wait(runtime, 10U, &completion);
		assert(result >= 0);
		if (result == 1)
		{
			assert(completion.completion_key == (ULONG_PTR)runtime);
			assert(ck_net_iocp_completion_kind(&completion, &kind) == 0);
			assert(kind == CK_NET_OPERATION_SEND);
			retired = ck_net_connection_retire(&completion, &io_result);
			assert(retired == 0 || retired == 1);
			if (retired == 1)
			{
				assert(io_result.kind == CK_NET_OPERATION_SEND);
				assert(io_result.error == ERROR_SUCCESS);
				assert(io_result.bytes_transferred == expected_length);
				assert(io_result.partial_completions > 0U);
				if (!output_identity_checked)
				{
					result_generation = io_result.connection_generation;
					result_request_id = io_result.request_id;
					result_owner_token = io_result.owner_token;
					result_lifetime_token = io_result.lifetime_token;
					assert(result_generation == output.connection_generation);
					assert(result_request_id == output.request_identity.request_id);
					assert(result_owner_token == output.request_identity.owner_token);
					assert(result_lifetime_token
							== output.request_identity.lifetime_token);
					io_result.connection_generation = result_generation == 1
							? 2 : result_generation - 1;
					assert(ck_net_http_output_accept_result(&output, &io_result)
							== -ERROR_INVALID_DATA);
					assert(ck_net_http_output_state(&output)
							== CK_NET_HTTP_OUTPUT_SUBMITTED);
					assert(io_result.operation != NULL);
					io_result.connection_generation = result_generation;

					io_result.request_id ^= UINT64_C(1);
					assert(ck_net_http_output_accept_result(&output, &io_result)
							== -ERROR_INVALID_DATA);
					assert(ck_net_http_output_state(&output)
							== CK_NET_HTTP_OUTPUT_SUBMITTED);
					io_result.request_id = result_request_id;

					io_result.owner_token ^= UINT64_C(1);
					assert(ck_net_http_output_accept_result(&output, &io_result)
							== -ERROR_INVALID_DATA);
					assert(ck_net_http_output_state(&output)
							== CK_NET_HTTP_OUTPUT_SUBMITTED);
					io_result.owner_token = result_owner_token;

					io_result.lifetime_token ^= UINT64_C(1);
					assert(ck_net_http_output_accept_result(&output, &io_result)
							== -ERROR_INVALID_DATA);
					assert(ck_net_http_output_state(&output)
							== CK_NET_HTTP_OUTPUT_SUBMITTED);
					io_result.lifetime_token = result_lifetime_token;
					assert(io_result.operation != NULL);
					output_identity_checked = 1;
					printf("CKARTA_HTTP_OUTPUT_CONNECTION_IDENTITY_OK\n");
					printf("CKARTA_HTTP_OUTPUT_REQUEST_IDENTITY_OK\n");
				}
				assert(ck_net_http_output_accept_result(&output, &io_result) == 0);
				assert(io_result.operation == NULL);
				send_completed = 1;
			}
		}
	}

	assert(send_completed);
	assert(output_identity_checked);
	assert(ck_net_connection_test_set_max_send_chunk_size(&connection, 0U) == 0);
	assert(total_received == expected_length);
	assert(memcmp(received, ck_net_http_output_bytes(&output),
			expected_length) == 0);
	assert(ck_net_http_output_state(&output) == CK_NET_HTTP_OUTPUT_SENT);
	assert(ck_net_http_output_error(&output) == ERROR_SUCCESS);
	assert((size_t)ck_net_http_output_partial_completions(&output)
			>= expected_min_partial_completions);
	assert(ck_net_http_output_close_after_send(&output));
	printf("CKARTA_HTTP_OUTPUT_SEND_CONTINUATION_OK\n");
	assert(ck_net_connection_close(&connection) == 0);
	assert(ck_net_connection_destroy(&connection) == 0);
	close_client(&client_socket);
}

int main(void)
{
	ck_net_runtime_t runtime;
	ck_net_listener_t listener;
	ck_net_connection_t connection;
	ck_net_connection_t peer_connections[CK_NET_TEST_PEER_COUNT];
	ck_net_iocp_completion_t completion;
	ck_net_io_result_t io_result;
	ck_net_operation_kind_t kind;
	SOCKADDR_IN bind_address;
	SOCKADDR_IN local_address;
	SOCKADDR_IN peer_address;
	SOCKADDR_IN accepted_local_address;
	SOCKET client_socket = INVALID_SOCKET;
	SOCKET cancel_client = INVALID_SOCKET;
	SOCKET reset_client = INVALID_SOCKET;
	SOCKET peer_clients[CK_NET_TEST_PEER_COUNT] = {
		INVALID_SOCKET, INVALID_SOCKET
	};
	SOCKET unclosed_accept_socket = INVALID_SOCKET;
	SOCKET accepted_socket = INVALID_SOCKET;
	int peer_length = (int)sizeof(peer_address);
	char sent_byte = 'K';
	char *send_payload;
	char *receive_payload;
	DWORD total_received = 0;
	int send_completed = 0;
	int small_receive_completed = 0;
	int small_send_completed = 0;
	int small_client_received = 0;
	int cancel_receive_retired = 0;
	int cancel_send_retired = 0;
	int stale_generation_rejected = 0;
	LONG64 saved_generation;
	LINGER reset_linger;
	u_long nonblocking = 1;
	char received_byte = 0;
	int receive_count;
	int result;
	unsigned int i;

	memset(&runtime, 0, sizeof(runtime));
	memset(&listener, 0, sizeof(listener));
	memset(&connection, 0, sizeof(connection));
	memset(peer_connections, 0, sizeof(peer_connections));
	memset(&bind_address, 0, sizeof(bind_address));
	bind_address.sin_family = AF_INET;
	bind_address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
	bind_address.sin_port = 0;

	assert(ck_net_runtime_init(&runtime) == 0);
	assert(ck_net_listener_open(&runtime, &listener,
			&bind_address, SOMAXCONN) == 0);
	assert(ck_net_listener_get_local_address(&listener, &local_address) == 0);
	assert(ntohs(local_address.sin_port) != 0);

	assert(ck_net_listener_post_accept(&listener, &unclosed_accept_socket) == 0);
	assert(unclosed_accept_socket == INVALID_SOCKET);
	client_socket = WSASocketW(AF_INET, SOCK_STREAM, IPPROTO_TCP,
			NULL, 0, WSA_FLAG_OVERLAPPED);
	assert(client_socket != INVALID_SOCKET);
	assert(connect(client_socket, (const SOCKADDR *)&local_address,
			(int)sizeof(local_address)) == 0);
	wait_for_accept(&runtime, &listener, &accepted_socket);
	assert(getpeername(accepted_socket, (SOCKADDR *)&peer_address,
			&peer_length) == 0);
	assert(peer_address.sin_family == AF_INET);
	assert(getsockname(accepted_socket,
			(SOCKADDR *)&accepted_local_address, &peer_length) == 0);
	assert(accepted_local_address.sin_port == local_address.sin_port);

	assert(ck_net_connection_init(&runtime, &connection, accepted_socket) == 0);
	accepted_socket = INVALID_SOCKET;

	assert(ck_net_connection_post_receive(&connection)
			== CK_NET_SUBMISSION_PENDING);
	assert(ck_net_connection_post_send(&connection, NULL, &sent_byte, 1)
			>= CK_NET_SUBMISSION_PENDING);
	assert(send(client_socket, &sent_byte, 1, 0) == 1);
	assert(ioctlsocket(client_socket, FIONBIO, &nonblocking) == 0);

	/* A receive and a send may be outstanding on this connection together. */
	for (i = 0; i < 5000U
			&& (!small_receive_completed || !small_send_completed
			|| !small_client_received); i++)
	{
		if (!small_client_received)
		{
			receive_count = recv(client_socket, &received_byte, 1, 0);
			if (receive_count == 1)
			{
				assert(received_byte == sent_byte);
				small_client_received = 1;
			}
			else if (receive_count == SOCKET_ERROR)
			{
				assert(WSAGetLastError() == WSAEWOULDBLOCK);
			}
		}
		result = ck_net_iocp_wait(&runtime, 10, &completion);
		assert(result >= 0);
		if (result == 1)
		{
			assert(ck_net_iocp_completion_kind(&completion, &kind) == 0);
			if (kind == CK_NET_OPERATION_RECEIVE)
			{
				assert(!stale_generation_rejected);
				/*
				 * Simulate a completion arriving after this connection token
				 * has advanced. The owner must reject its payload as stale but
				 * still retire the operation and release its storage exactly
				 * once. Restore the live token before the next operation.
				 */
				EnterCriticalSection(&connection.lock);
				saved_generation = connection.generation;
				connection.generation = saved_generation + 1;
				LeaveCriticalSection(&connection.lock);
				assert(ck_net_connection_retire(&completion, &io_result) == 1);
				EnterCriticalSection(&connection.lock);
				connection.generation = saved_generation;
				LeaveCriticalSection(&connection.lock);
				assert(io_result.error == ERROR_INVALID_DATA);
				assert(!io_result.cancelled_by_close);
				assert(!io_result.peer_eof);
				assert(io_result.kind == CK_NET_OPERATION_RECEIVE);
				assert(io_result.bytes_transferred == 1);
				assert(io_result.buffer != NULL);
				assert(connection.receive_active == 0);
				stale_generation_rejected = 1;
				small_receive_completed = 1;
			}
			else
			{
				assert(kind == CK_NET_OPERATION_SEND);
				assert(ck_net_connection_retire(&completion, &io_result) == 1);
				assert(io_result.error == ERROR_SUCCESS);
				assert(!io_result.cancelled_by_close);
				assert(io_result.kind == CK_NET_OPERATION_SEND);
				assert(io_result.bytes_transferred == 1);
				small_send_completed = 1;
			}
			ck_net_io_result_release(&io_result);
		}
	}
	assert(small_receive_completed);
	assert(small_send_completed);
	assert(stale_generation_rejected);
	assert(small_client_received);

	send_payload = (char *)malloc(CK_NET_TEST_SEND_SIZE);
	receive_payload = (char *)malloc(CK_NET_TEST_SEND_SIZE);
	assert(send_payload != NULL && receive_payload != NULL);
	for (i = 0; i < CK_NET_TEST_SEND_SIZE; i++)
	{
		send_payload[i] = (char)(i * 31U + 7U);
	}
	assert(ioctlsocket(client_socket, FIONBIO, &nonblocking) == 0);
	assert(ck_net_connection_post_send(&connection, NULL, send_payload,
			CK_NET_TEST_SEND_SIZE) >= CK_NET_SUBMISSION_PENDING);
	assert(ck_net_connection_post_send(&connection, NULL, &sent_byte, 1)
			== -ERROR_BUSY);

	for (i = 0; i < 5000U
			&& (!send_completed || total_received < CK_NET_TEST_SEND_SIZE); i++)
	{
		if (total_received < CK_NET_TEST_SEND_SIZE)
		{
			receive_count = recv(client_socket,
					receive_payload + total_received,
					(int)(CK_NET_TEST_SEND_SIZE - total_received), 0);
			if (receive_count > 0)
			{
				total_received += (DWORD)receive_count;
			}
			else if (receive_count == SOCKET_ERROR)
			{
				assert(WSAGetLastError() == WSAEWOULDBLOCK);
			}
		}
		result = ck_net_iocp_wait(&runtime, 10, &completion);
		assert(result >= 0);
		if (result == 1)
		{
			assert(ck_net_iocp_completion_kind(&completion, &kind) == 0);
			assert(kind == CK_NET_OPERATION_SEND);
			result = ck_net_connection_retire(&completion, &io_result);
			assert(result == 0 || result == 1);
			if (result == 1)
			{
				assert(io_result.kind == CK_NET_OPERATION_SEND);
				assert(io_result.error == ERROR_SUCCESS);
				assert(io_result.bytes_transferred == CK_NET_TEST_SEND_SIZE);
				send_completed = 1;
				ck_net_io_result_release(&io_result);
			}
		}
	}
	assert(send_completed);
	assert(total_received == CK_NET_TEST_SEND_SIZE);
	assert(memcmp(send_payload, receive_payload, CK_NET_TEST_SEND_SIZE) == 0);
	free(receive_payload);
	free(send_payload);

	/*
	 * Reuse the same connection owner's receive slot after a prior
	 * completion has been retired, then post once more to observe EOF.
	 */
	assert(ck_net_connection_post_receive(&connection)
			>= CK_NET_SUBMISSION_PENDING);
	assert(send(client_socket, &sent_byte, 1, 0) == 1);
	assert(ck_net_iocp_wait(&runtime, 5000, &completion) == 1);
	assert(ck_net_iocp_completion_kind(&completion, &kind) == 0);
	assert(kind == CK_NET_OPERATION_RECEIVE);
	assert(ck_net_connection_retire(&completion, &io_result) == 1);
	assert(io_result.error == ERROR_SUCCESS);
	assert(!io_result.cancelled_by_close);
	assert(io_result.bytes_transferred == 1);
	assert(io_result.buffer != NULL);
	assert(io_result.buffer[0] == sent_byte);
	assert(!io_result.peer_eof);
	assert(connection.receive_active == 0);
	ck_net_io_result_release(&io_result);

	assert(ck_net_connection_post_receive(&connection)
			>= CK_NET_SUBMISSION_PENDING);
	assert(shutdown(client_socket, SD_SEND) == 0);
	assert(ck_net_iocp_wait(&runtime, 5000, &completion) == 1);
	assert(ck_net_iocp_completion_kind(&completion, &kind) == 0);
	assert(kind == CK_NET_OPERATION_RECEIVE);
	assert(ck_net_connection_retire(&completion, &io_result) == 1);
	assert(io_result.error == ERROR_SUCCESS);
	assert(!io_result.cancelled_by_close);
	assert(io_result.bytes_transferred == 0);
	assert(io_result.peer_eof);
	ck_net_io_result_release(&io_result);

	assert(ck_net_connection_close(&connection) == 0);
	assert(ck_net_connection_destroy(&connection) == 0);
	close_client(&client_socket);

	/*
	 * A peer abortive close is a transport failure, not a local close
	 * cancellation and not a successful zero-byte EOF.
	 */
	assert(ck_net_listener_post_accept(&listener, &unclosed_accept_socket) == 0);
	reset_client = WSASocketW(AF_INET, SOCK_STREAM, IPPROTO_TCP,
			NULL, 0, WSA_FLAG_OVERLAPPED);
	assert(reset_client != INVALID_SOCKET);
	assert(connect(reset_client, (const SOCKADDR *)&local_address,
			(int)sizeof(local_address)) == 0);
	wait_for_accept(&runtime, &listener, &accepted_socket);
	assert(ck_net_connection_init(&runtime, &connection, accepted_socket) == 0);
	accepted_socket = INVALID_SOCKET;
	assert(ck_net_connection_post_receive(&connection)
			== CK_NET_SUBMISSION_PENDING);
	reset_linger.l_onoff = 1;
	reset_linger.l_linger = 0;
	assert(setsockopt(reset_client, SOL_SOCKET, SO_LINGER,
			(const char *)&reset_linger, (int)sizeof(reset_linger)) == 0);
	assert(closesocket(reset_client) == 0);
	reset_client = INVALID_SOCKET;
	assert(ck_net_iocp_wait(&runtime, 5000, &completion) == 1);
	assert(ck_net_iocp_completion_kind(&completion, &kind) == 0);
	assert(kind == CK_NET_OPERATION_RECEIVE);
	assert(ck_net_connection_retire(&completion, &io_result) == 1);
	if (io_result.error != WSAECONNRESET
			&& io_result.error != ERROR_NETNAME_DELETED)
	{
		fprintf(stderr,
				"CK_NET_PEER_RESET_STATUS error=%lu expected_wsa=%d expected_win32=%lu bytes=%lu cancelled=%d eof=%d\n",
				(unsigned long)io_result.error, WSAECONNRESET,
				(unsigned long)ERROR_NETNAME_DELETED,
				(unsigned long)io_result.bytes_transferred,
				io_result.cancelled_by_close, io_result.peer_eof);
	}
	assert(io_result.error == WSAECONNRESET
			|| io_result.error == ERROR_NETNAME_DELETED);
	assert(!io_result.cancelled_by_close);
	assert(!io_result.peer_eof);
	assert(io_result.bytes_transferred == 0);
	ck_net_io_result_release(&io_result);
	assert(ck_net_connection_close(&connection) == 0);
	assert(ck_net_connection_destroy(&connection) == 0);

	/*
	 * Two independent connections have pending receives before both peers
	 * abort. Each completion must retire against its own connection owner.
	 */
	for (i = 0; i < CK_NET_TEST_PEER_COUNT; i++)
	{
		assert(ck_net_listener_post_accept(&listener,
				&unclosed_accept_socket) == 0);
		assert(unclosed_accept_socket == INVALID_SOCKET);
		peer_clients[i] = WSASocketW(AF_INET, SOCK_STREAM, IPPROTO_TCP,
				NULL, 0, WSA_FLAG_OVERLAPPED);
		assert(peer_clients[i] != INVALID_SOCKET);
		assert(connect(peer_clients[i], (const SOCKADDR *)&local_address,
				(int)sizeof(local_address)) == 0);
		wait_for_accept(&runtime, &listener, &accepted_socket);
		assert(ck_net_connection_init(&runtime, &peer_connections[i],
				accepted_socket) == 0);
		accepted_socket = INVALID_SOCKET;
		assert(ck_net_connection_post_receive(&peer_connections[i])
				== CK_NET_SUBMISSION_PENDING);
	}
	assert(InterlockedCompareExchange(&runtime.active_connections, 0, 0)
			== (LONG)CK_NET_TEST_PEER_COUNT);
	reset_linger.l_onoff = 1;
	reset_linger.l_linger = 0;
	for (i = 0; i < CK_NET_TEST_PEER_COUNT; i++)
	{
		assert(setsockopt(peer_clients[i], SOL_SOCKET, SO_LINGER,
				(const char *)&reset_linger, (int)sizeof(reset_linger)) == 0);
		assert(closesocket(peer_clients[i]) == 0);
		peer_clients[i] = INVALID_SOCKET;
	}
	for (i = 0; i < CK_NET_TEST_PEER_COUNT; i++)
	{
		assert(ck_net_iocp_wait(&runtime, 5000, &completion) == 1);
		assert(ck_net_iocp_completion_kind(&completion, &kind) == 0);
		assert(kind == CK_NET_OPERATION_RECEIVE);
		assert(ck_net_connection_retire(&completion, &io_result) == 1);
		assert(io_result.error == WSAECONNRESET
				|| io_result.error == ERROR_NETNAME_DELETED);
		assert(!io_result.cancelled_by_close);
		assert(!io_result.peer_eof);
		assert(io_result.bytes_transferred == 0);
		assert(io_result.kind == CK_NET_OPERATION_RECEIVE);
		ck_net_io_result_release(&io_result);
	}
	assert(InterlockedCompareExchange(&runtime.outstanding_operations, 0, 0)
			== 0);
	for (i = 0; i < CK_NET_TEST_PEER_COUNT; i++)
	{
		assert(ck_net_connection_close(&peer_connections[i]) == 0);
		assert(ck_net_connection_destroy(&peer_connections[i]) == 0);
	}
	assert(InterlockedCompareExchange(&runtime.active_connections, 0, 0)
			== 0);

	/* Race both submit directions against duplicate concurrent closes. */
	test_connection_close_submit_race(&runtime, &listener, &local_address);
	test_completed_io_close_retirement_ordering(
			&runtime, &listener, &local_address);
	test_http_input_bridge(&runtime, &listener, &local_address);
	test_http_output_bridge(&runtime, &listener, &local_address);

	assert(ck_net_listener_post_accept(&listener, &unclosed_accept_socket) == 0);
	cancel_client = WSASocketW(AF_INET, SOCK_STREAM, IPPROTO_TCP,
			NULL, 0, WSA_FLAG_OVERLAPPED);
	assert(cancel_client != INVALID_SOCKET);
	assert(connect(cancel_client, (const SOCKADDR *)&local_address,
			(int)sizeof(local_address)) == 0);
	wait_for_accept(&runtime, &listener, &accepted_socket);
	assert(ck_net_connection_init(&runtime, &connection, accepted_socket) == 0);
	accepted_socket = INVALID_SOCKET;
	result = ck_net_connection_post_receive(&connection);
	if (result != CK_NET_SUBMISSION_PENDING)
	{
		fprintf(stderr,
				"CK_NET_CANCEL_TEST_EXPECTED_PENDING_RECEIVE actual=%d\n",
				result);
	}
	assert(result == CK_NET_SUBMISSION_PENDING);
	assert(ck_net_connection_post_send(&connection, NULL, &sent_byte, 1)
			>= CK_NET_SUBMISSION_PENDING);
	assert(ck_net_connection_close(&connection) == 0);
	assert(ck_net_connection_destroy(&connection) == -ERROR_BUSY);

	/*
	 * Both an outstanding receive and send must retire exactly once after
	 * closesocket. The send may have won the close race; receive must cancel
	 * because the peer has not sent any bytes.
	 */
	for (i = 0; i < 2U; i++)
	{
		assert(ck_net_iocp_wait(&runtime, 5000, &completion) == 1);
		assert(ck_net_iocp_completion_kind(&completion, &kind) == 0);
		assert(ck_net_connection_retire(&completion, &io_result) == 1);
		if (kind == CK_NET_OPERATION_RECEIVE)
		{
			assert(!cancel_receive_retired);
			assert(io_result.kind == CK_NET_OPERATION_RECEIVE);
			if (!io_result.cancelled_by_close
					|| (io_result.error != ERROR_OPERATION_ABORTED
					&& io_result.error != ERROR_CONNECTION_ABORTED))
			{
				fprintf(stderr,
						"CK_NET_CANCEL_RECEIVE_STATUS error=%lu bytes=%lu peer_eof=%d\n",
						(unsigned long)io_result.error,
						(unsigned long)io_result.bytes_transferred,
						io_result.peer_eof);
			}
			assert(io_result.cancelled_by_close);
			assert(io_result.error == ERROR_OPERATION_ABORTED
					|| io_result.error == ERROR_CONNECTION_ABORTED);
			cancel_receive_retired = 1;
		}
		else
		{
			assert(kind == CK_NET_OPERATION_SEND);
			assert(!cancel_send_retired);
			assert(io_result.kind == CK_NET_OPERATION_SEND);
			if (io_result.cancelled_by_close)
			{
				assert(io_result.error == ERROR_OPERATION_ABORTED
						|| io_result.error == ERROR_CONNECTION_ABORTED);
			}
			else
			{
				assert(io_result.error == ERROR_SUCCESS);
				assert(io_result.bytes_transferred == 1);
			}
			cancel_send_retired = 1;
		}
		assert(ck_net_connection_destroy(&connection) == -ERROR_BUSY);
		ck_net_io_result_release(&io_result);
	}
	assert(cancel_receive_retired);
	assert(cancel_send_retired);
	assert(ck_net_connection_destroy(&connection) == 0);
	close_client(&cancel_client);

	assert(ck_net_listener_post_accept(&listener, &unclosed_accept_socket) == 0);
	assert(unclosed_accept_socket == INVALID_SOCKET);
	assert(ck_net_runtime_begin_shutdown(&runtime) == 0);
	assert(ck_net_listener_post_accept(&listener, &unclosed_accept_socket)
			== -WSAESHUTDOWN);
	assert(unclosed_accept_socket == INVALID_SOCKET);
	assert(ck_net_listener_close(&listener) == 0);
	assert(ck_net_iocp_wait(&runtime, 5000, &completion) == 1);
	assert(completion.completion_key == (ULONG_PTR)&runtime);
	assert(ck_net_iocp_completion_kind(&completion, &kind) == 0);
	assert(kind == CK_NET_OPERATION_ACCEPT);
	{
		ck_net_accept_operation_t *operation =
				(ck_net_accept_operation_t *)completion.overlapped;
		assert(operation->listener == &listener);
		assert(ck_net_accept_retire(operation, completion.error,
				&accepted_socket) != 0);
	}
	assert(accepted_socket == INVALID_SOCKET);
	assert(ck_net_runtime_destroy(&runtime) == -ERROR_BUSY);
	assert(ck_net_listener_destroy(&listener) == 0);
	assert(ck_net_runtime_destroy(&runtime) == 0);
	return 0;
}
