# Ckarta HTTP Response State Contract — UCRT64

## Purpose and current implementation

`c/output/ck_http_response.[ch]` defines a transport-independent response transaction: status, Content-Length, connection-close intent, bounded body staging, lifecycle state and final header serialization.

It does not own SOCKET, OVERLAPPED, TLS, a network writer or a Java Servlet Writer/ServletOutputStream. The previous synchronous POSIX output writer has been removed; it is not wrapped as a Win32 API.

## State and invariants

```
NEW → COMMITTED → FINISHED
             ↘ FAILED
```

- Status and framing metadata are mutable only before commit.
- First body write may implicitly commit.
- If Content-Length is set, finish validates the staged body length, except that a 304 Content-Length describes the selected representation that a corresponding 200 response would have carried, not bytes in the 304 response.
- Status 204 forbids response content and Content-Length; Status 205 forbids content and uses `Content-Length: 0` to explicitly delimit the empty response; Status 304 forbids response content and emits no Content-Length by default. A caller may set Content-Length on 304 only when it knows the exact representation length that would have been sent in a corresponding 200 response. This transaction has no request method or selected-representation metadata and therefore cannot verify that caller-supplied 304 value.
- A non-empty body write for 204, 205 or 304 transitions the transaction to FAILED. Buffer overflow or framing mismatch also transitions to FAILED.
- HEAD-specific body suppression and the corresponding GET representation length are not handled here because the response transaction does not receive the request method; they remain an HTTP-to-response integration requirement.
- FINISHED means the response transaction is internally complete; it does not mean network bytes have been sent.

## Status-specific response semantics

`c/output/ck_http_response.c` enforces bodyless status semantics before the response is serialized. A rejected body write is terminal (`FAILED`), preventing later serialization of an internally inconsistent response. For 204, the serializer omits Content-Length entirely. For 205, the empty response is delimited with Content-Length zero. For 304, no response body is staged and no Content-Length is generated automatically; an explicit value is retained only as caller-supplied metadata for the hypothetical 200 representation. The caller is responsible for supplying that value only when it is accurate. HEAD is not inferable by this component and is deferred to the request-aware response layer.

## Standalone output transport adapter

`c/net/ck_iocp_http_output.[ch]` is the standalone plaintext Winsock response-to-IOCP bridge. It accepts only a FINISHED response, serializes headers plus staged body into bounded adapter storage, and calls `ck_net_connection_post_send()`. The connection owner copies bytes into its operation-owned send buffer and performs completion-driven partial-send continuation. The adapter consumes/releases the final SEND result once, preserves raw completion error and partial-completion count, and transitions through Interlocked/CAS states. It records `Connection: close` intent but leaves actual closesocket to its caller after successful SENT.

This adapter is **not** a TLS writer. A TLS-owned connection has already registered `ck_net_iocp_tls_transport_completion()` as its sole RECEIVE/SEND completion handler. Calling `ck_net_connection_post_send()` with serialized HTTP bytes would put plaintext directly on the socket and bypass TLS; installing a second handler would violate connection ownership. The existing adapter remains valid for its plain-transport component test only.

## Planned TLS response integration boundary

The next implementation slice must introduce a TLS-aware response writer without changing the current plaintext adapter's contract:

1. **Request-aware finalization.** A response coordinator must receive the request method and connection policy before serialization. It owns HEAD body suppression and the corresponding selected-representation length, status/framing validation, and the final decision whether the connection may be reused. The transport-independent response transaction remains responsible only for its current status, Content-Length and bounded-body invariants.
2. **One TLS write owner.** The TLS response writer submits plaintext through the existing TLS session owned by `ck_net_iocp_tls_transport_t`; only that transport may pull ciphertext and call `ck_net_connection_post_send()`. There must be at most one outstanding application plaintext write per TLS session. The serialized buffer must remain immutable and alive for every retry required by `ck_tls_session_write_plaintext()` after WANT_READ/WANT_WRITE. No second socket reader, sender or completion handler may be installed.
3. **Separate acceptance from wire drain.** Successful `SSL_write_ex` acceptance is not response completion: generated ciphertext may remain in the TLS BIO or in an outstanding WSASend. The transport/writer contract needs a monotonic outbound fence (or an equivalent proven accounting mechanism) that identifies all ciphertext produced through this response and reports drained only after those bytes have completed on the socket. Checking only `pending_ciphertext == 0` is insufficient while a ciphertext send is still pending. The exact representation of the fence, overflow handling and failure state must be specified with the implementation.
4. **Pipeline release.** Call `ck_net_iocp_tls_http_ingress_response_drained()` only after the response's outbound fence is complete and the response outcome permits reuse. Only then may the owner advance to the preserved pipeline tail. A transport error or failed response must not release the next request.
5. **Close and error policy.** `Connection: close`, request-side close intent, terminal TLS state and caller-denied reuse must converge on one close decision. Graceful server close must not close the socket until the final response ciphertext and TLS `close_notify` have drained; abortive transport failure remains terminal. The current 408/413 events are not wire responses. Before implementation, choose explicitly whether each still-open TLS connection receives a serialized error response with close-after-drain or is closed without a response; do not leave both outcomes implicit.
6. **Failure and lifetime.** A response buffer, request identity and connection-generation snapshot remain pinned until the final send completion or terminal cancellation is retired. Partial WSASend continuation, synchronous post failure, TLS WANT_READ/WANT_WRITE, client close, process shutdown and response-owner unregister must all preserve exactly-once retirement and the raw native error.

Required component acceptance: a TLS loopback sends two pipelined requests, receives two complete serialized responses in request order, and proves the second request is not exposed before the first response's outbound fence drains. Add deterministic send-continuation/backpressure, TLS write retry, connection-close, cancellation and response-error cases. The test must inspect decrypted client-side wire bytes, not infer success from parser events or an adapter state alone.

## Current limits

No TLS response-writer API or outbound drain fence exists yet. The TLS engine has a stable-buffer retry contract for application writes, but the IOCP TLS transport currently pumps handshake, receive and generated ciphertext only; it has no public plaintext-write path. The standalone plaintext egress loopback's test-only 4 KiB WSASend limit verifies logical continuation on a plain socket, not TLS response output, TLS backpressure or wire-order integration. Production status mapping, 408/413 policy, request-aware HEAD/304 metadata, response headers, Servlet response facade and main/Servlet integration remain pending.


## Response-header security requirements

The current response transaction exposes no arbitrary application-controlled header setter. The inspected serializer emits only core-generated status/framing fields; this review therefore does not establish a present response-splitting vulnerability.

Any future response-header, status-reason or redirect-header API is a security boundary:

- Only the core HTTP serializer may emit status-line and field-line delimiters. Applications must not append raw header blocks or concatenate unvalidated strings into the serialized header region.
- Validate field names against the HTTP token grammar and values against the HTTP field-value grammar (RFC 9110 §§5.1 and 5.5). Reject CR, LF, NUL and prohibited control octets after application transformations/decoding; do not emit obsolete folded field lines.
- Validate the complete response header set before committing or submitting its first byte. Invalid metadata transitions the response to FAILED; it must not emit a partial header followed by a second response.
- Add wire-level tests for literal and percent-decoded CR/LF, embedded NUL/control octets, invalid field names/values and attempted injected status/header lines. Assert that no injected line reaches the wire.
- Keep core-generated status and framing fields authoritative; application metadata must not conflict with the response transaction's framing.

RFC 9112 §11.1 discusses response splitting/CRLF injection and recommends restricting CR/LF emission in the header section to the core protocol implementation. RFC 9110 §§5.1 and 5.5 define field-name and field-value syntax. Verified references are listed in docs/REFERENCE_SOURCES.md:
https://www.rfc-editor.org/rfc/rfc9112.html
https://www.rfc-editor.org/rfc/rfc9110.html
