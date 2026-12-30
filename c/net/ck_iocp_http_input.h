#ifndef CKARTA_NET_IOCP_HTTP_INPUT_H
#define CKARTA_NET_IOCP_HTTP_INPUT_H

#include "ck_iocp_connection.h"
#include "../http/ck_http_input.h"

#define CK_NET_HTTP_INPUT_BUFFER_SIZE (CK_NET_RECEIVE_BUFFER_SIZE + 1U)

typedef enum ck_net_http_input_event
{
	CK_NET_HTTP_INPUT_NEED_RECEIVE = 0,
	CK_NET_HTTP_INPUT_BODY = 1,
	CK_NET_HTTP_INPUT_REQUEST_COMPLETE = 2,
	CK_NET_HTTP_INPUT_EOF = 3,
	CK_NET_HTTP_INPUT_EOF_INCOMPLETE = 4,
	CK_NET_HTTP_INPUT_BAD_REQUEST = 5,
	CK_NET_HTTP_INPUT_TOO_LARGE = 6,
	CK_NET_HTTP_INPUT_NOT_IMPLEMENTED = 7,
	CK_NET_HTTP_INPUT_URI_TOO_LONG = 8,
	CK_NET_HTTP_INPUT_TRANSPORT_ERROR = 9,
	CK_NET_HTTP_INPUT_INVALID = 10
} ck_net_http_input_event_t;

typedef struct ck_net_http_input
{
	ck_http_input_t input;
	unsigned char buffer[CK_NET_HTTP_INPUT_BUFFER_SIZE];
	size_t buffer_length;
	size_t buffer_offset;
	size_t body_prefix_consumed;
	DWORD transport_error;
	LONG64 connection_generation;
	ck_net_http_input_event_t terminal_event;
	int body_pending;
	int peer_eof;
	int transport_failed;
	int terminal;
} ck_net_http_input_t;

/* Binds the HTTP parser adapter to one initialized connection generation. */
int ck_net_http_input_init(ck_net_http_input_t *reader,
		const ck_net_connection_t *connection);
/* Takes ownership of a retired RECEIVE result on success. A mismatched
 * generation is rejected without consuming the move-only result. */
int ck_net_http_input_accept_receive(ck_net_http_input_t *reader,
	ck_net_io_result_t *result);
/* BODY spans stay valid until ack_body; pipelined bytes stay buffered
	* until next_request. NEED_RECEIVE preserves a split chunked CR. */
ck_net_http_input_event_t ck_net_http_input_next(
	ck_net_http_input_t *reader,
	const ck_http_request_t **request,
	const unsigned char **body_data,
	size_t *body_length,
	DWORD *transport_error);
int ck_net_http_input_ack_body(ck_net_http_input_t *reader);
int ck_net_http_input_next_request(ck_net_http_input_t *reader);

#endif
