#ifndef CKARTA_NET_IOCP_HTTP_OUTPUT_H
#define CKARTA_NET_IOCP_HTTP_OUTPUT_H

#include "ck_iocp_connection.h"
#include "../output/ck_http_response.h"
#include "../jni/ck_request.h"

#define CK_NET_HTTP_OUTPUT_BUFFER_SIZE \
	(CK_HTTP_RESPONSE_HEADER_BUFFER_BYTES + CK_HTTP_RESPONSE_BODY_BUFFER_BYTES)

typedef enum ck_net_http_output_state
{
	CK_NET_HTTP_OUTPUT_IDLE = 0,
	CK_NET_HTTP_OUTPUT_PREPARING = 1,
	CK_NET_HTTP_OUTPUT_PREPARED = 2,
	CK_NET_HTTP_OUTPUT_BINDING = 3,
	CK_NET_HTTP_OUTPUT_SUBMITTED = 4,
	CK_NET_HTTP_OUTPUT_COMPLETING = 5,
	CK_NET_HTTP_OUTPUT_SENT = 6,
	CK_NET_HTTP_OUTPUT_FAILED = 7
} ck_net_http_output_state_t;

typedef struct ck_net_http_output
{
	unsigned char buffer[CK_NET_HTTP_OUTPUT_BUFFER_SIZE];
	size_t buffer_length;
	LONG64 connection_generation;
	ck_net_request_identity_t request_identity;
	volatile LONG error;
	volatile LONG partial_completions;
	volatile LONG state;
	volatile LONG close_after_send;
} ck_net_http_output_t;

void ck_net_http_output_init(ck_net_http_output_t *output);
int ck_net_http_output_prepare(ck_net_http_output_t *output,
		const ck_http_response_t *response);
/* Requires a RUNNING request bound to this connection generation. Copies its
 * request/owner/lifetime tuple and publishes SUBMITTED before posting so an
 * immediate completion can be consumed safely. The request pointer is not
 * retained. State transitions are Interlocked; only one consumer accepts. */
int ck_net_http_output_submit(ck_net_http_output_t *output,
		ck_net_connection_t *connection, const ck_request_t *request);
/* Consume only a SEND result matching both connection generation and the
 * request/owner/lifetime tuple captured at submission. A mismatch returns
 * -ERROR_INVALID_DATA without changing SUBMITTED or releasing the result. */
int ck_net_http_output_accept_result(ck_net_http_output_t *output,
		ck_net_io_result_t *result);
ck_net_http_output_state_t ck_net_http_output_state(
		const ck_net_http_output_t *output);
DWORD ck_net_http_output_error(const ck_net_http_output_t *output);
DWORD ck_net_http_output_partial_completions(
		const ck_net_http_output_t *output);
int ck_net_http_output_close_after_send(
		const ck_net_http_output_t *output);
const unsigned char *ck_net_http_output_bytes(
		const ck_net_http_output_t *output);
size_t ck_net_http_output_length(const ck_net_http_output_t *output);

#endif
