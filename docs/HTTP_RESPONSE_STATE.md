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
- `ck_http_response_finish_head()` is an explicit request-aware finalization entry point for a caller that has already identified HEAD. It validates bodyless-status rules and preserves the selected representation length: an explicit Content-Length may be supplied without staging body bytes, or it is derived from a non-empty staged representation body. It marks the transaction as HEAD and sets its exposed body length to zero, so output adapters using `ck_http_response_body_length()` cannot append the staged representation. When the length is unknown, it omits Content-Length; a known-empty representation must be stated explicitly with Content-Length zero.
- FINISHED means the response transaction is internally complete; it does not mean network bytes have been sent.

## Status-specific response semantics

`c/output/ck_http_response.c` enforces bodyless status semantics before the response is serialized. A rejected body write is terminal (`FAILED`), preventing later serialization of an internally inconsistent response. For 204, the serializer omits Content-Length entirely. For 205, the empty response is delimited with Content-Length zero. For 304, no response body is staged and no Content-Length is generated automatically; an explicit value is retained only as caller-supplied metadata for the hypothetical 200 representation. The caller is responsible for supplying that value only when it is accurate. For HEAD, `ck_http_response_finish_head()` preserves an explicitly supplied representation length even when no body bytes were staged, or derives it from a non-empty staged representation. It marks the response as HEAD and sets the exposed body length to zero, so adapters using the body-length accessor send no response content. If no representation length is known, Content-Length is omitted rather than fabricated as zero; callers use an explicit zero only for a known-empty representation. The ordinary `ck_http_response_finish()` path retains its existing body-length equality check.

## Request-aware HEAD finalization and close-intent override

The response transaction now exposes two narrow primitives for a future request-aware adapter:

- `ck_http_response_finish_head()` is called only after the caller has established that the request method is HEAD. For ordinary body-capable statuses, an explicit Content-Length may describe the selected representation even when no body was staged; if non-empty representation bytes were staged, a set length must match them. If no explicit length was supplied, a non-empty staged representation supplies the length. No length is invented for an unstaged/empty representation: Content-Length is omitted unless the caller explicitly sets zero for a known-empty representation. The finalizer marks the response as HEAD and sets its exposed body length to zero, suppressing staged bytes for output adapters that use the body-length accessor. Status 204 still omits Content-Length; 205 remains bodyless with Content-Length zero; 304 remains bodyless and only carries an explicitly supplied hypothetical-200 representation length. Invalid status/framing state transitions to FAILED.
- `ck_http_response_serialize_headers_with_close()` accepts a strict 0/1 caller-side override. The emitted Connection field is the logical OR of the response transaction's own close intent and that override. The response object is not mutated, so an adapter can combine request-side `Connection: close` with response-side policy before serialization. The existing `ck_http_response_serialize_headers()` is a compatibility wrapper with no additional override.

Neither primitive parses or stores the request method or proves request-to-`ck_request_t` identity; the caller must select the HEAD finalizer only after validating the current request. The finalizer sets the exposed body length to zero but does not clear the fixed staging array. The adapter must still bind the exact request before calling the finalizer and use the body-length accessor when assembling TLS output. No arbitrary application-controlled header API is added.

## Standalone output transport adapter

`c/net/ck_iocp_http_output.[ch]` is the standalone plaintext Winsock response-to-IOCP bridge. It accepts only a FINISHED response, serializes headers plus staged body into bounded adapter storage, and calls `ck_net_connection_post_send()`. The connection owner copies bytes into its operation-owned send buffer and performs completion-driven partial-send continuation. The adapter consumes/releases the final SEND result once, preserves raw completion error and partial-completion count, and transitions through Interlocked/CAS states. It records `Connection: close` intent but leaves actual closesocket to its caller after successful SENT.

This adapter is **not** a TLS writer. A TLS-owned connection has already registered `ck_net_iocp_tls_transport_completion()` as its sole RECEIVE/SEND completion handler. Calling `ck_net_connection_post_send()` with serialized HTTP bytes would put plaintext directly on the socket and bypass TLS; installing a second handler would violate connection ownership. The existing adapter remains valid for its plain-transport component test only.

## TLS transport write and outbound fence contract

`c/net/ck_iocp_tls_transport.[ch]` now exposes a single application plaintext-write operation for an established (`OPEN`) TLS session. It remains inside the existing transport and does not add another SOCKET, WSARecv, WSASend or completion-handler owner.

- `ck_net_iocp_tls_transport_write_plaintext()` permits one application write and one unreleased outbound fence at a time. A call is valid only after the TLS handshake has completed. A second write while the previous fence is outstanding returns `CK_TLS_BUSY`.
- When OpenSSL returns `CK_TLS_WANT_READ` or `CK_TLS_WANT_WRITE`, the caller must retain the exact same source pointer, size and unchanged bytes, then wait on the separate borrowed manual-reset `ck_net_iocp_tls_transport_write_event()` and retry with that same tuple. The transport stores only a borrowed pointer/size for retry identity; it does not free or mutate the application buffer. It suppresses an intervening `SSL_read_ex()` while the write retry is pending, so the same TLS session operation is resumed without an unrelated SSL operation interleaving.
- The current TLS context does not enable `SSL_MODE_ENABLE_PARTIAL_WRITE`. Under that configuration, successful `SSL_write_ex()` accepts the complete requested application block; the transport checks `bytes_written == size`. `CK_TLS_OK` means TLS accepted the plaintext, not that the corresponding ciphertext has completed local socket I/O. The plaintext source may be released after `CK_TLS_OK`; ciphertext is copied into the connection owner's SEND operation.
- The transport counts ciphertext cumulatively. `ciphertext_submitted_bytes` advances only after the connection owner accepts a logical SEND submission. On a successful final SEND completion, `ciphertext_completed_bytes` advances only after the retired result matches the complete logical send length; the connection owner handles any partial WSASend continuation before exposing that final result. Counter overflow, byte-count mismatch, synchronous post failure or terminal I/O error fails the transport closed.
- After OpenSSL accepts a write, the active fence is captured as the cumulative submitted ciphertext plus bytes still pending in the TLS BIO. Because the transport lock serializes the TLS session, BIO pull and SEND submission, this boundary includes both already-submitted in-flight ciphertext and the not-yet-submitted suffix. `ck_net_iocp_tls_transport_outbound_fence_drained()` reports drained only when final local Winsock/IOCP SEND completion has advanced the completed counter through that exact fence. This is a local completion boundary; Microsoft documents that successful WSASend completion does not prove peer receipt or peer-application processing.
- The caller must acknowledge a drained fence with `ck_net_iocp_tls_transport_release_outbound_fence()` before submitting another application write. Releasing early returns `-ERROR_BUSY`; an unknown/stale fence returns `-ERROR_INVALID_DATA`. The write event also signals progress needed for WANT retries and terminal failure; it is independent of the plaintext/handshake event. A terminal failure clears the borrowed retry/fence state and wakes a writer waiter with the transport in FAILED state.

The TLS transport loopback now exercises two sequential HTTP response byte blocks and verifies the exact decrypted client-side bytes after each fence drains. The TLS 1.2 case also writes a 128 KiB block through the bounded BIO path while the test constrains each real WSASend submission to 1 KiB; it requires a WANT retry, observes partial-send continuations and checks the later fence is strictly greater. Negative assertions cover a concurrent write while a fence is active, an unknown fence token and early fence release. These are transport-level regressions; they do not yet bind either response to a request identity or exercise managed ingress `response_drained()`.

## Remaining TLS response integration

The TLS transport write/fence primitive is implemented and exact-head UCRT64/CLANG64 verified. The next slice is a request-bound response adapter; do not route TLS-owned connections through the plaintext `ck_net_http_output_t`.

### Required owner and identity contract

Use one caller-serialized response owner per managed TLS/HTTP ingress connection. It must not create a socket, a second completion handler, a second receive/send chain, a worker thread or a separate synchronization domain. The response owner retains a bounded serialized byte buffer and a value snapshot of the request identity tuple (`request_id`, `owner_token`, `lifetime_token`), transport connection generation and per-ingress request sequence. Bind only a RUNNING `ck_request_t`; validate all nonzero identity fields and exact generation/sequence equality against the current managed ingress owner before preparing output. Retain copied identity values only, not the `ck_request_t *` or parser pointer.

#### Exact ingress request provenance — implemented bridge

The managed ingress owner assigns a nonzero, monotonically increasing `request_sequence` exactly once when an authority-validated request is first exposed. The counter is not reset when `response_drained()` advances to the next pipelined request. If it is already `UINT64_MAX`, ingress fails closed with `ERROR_ARITHMETIC_OVERFLOW` before exposing the next request; it never wraps or reuses a sequence.

`ck_net_iocp_tls_http_ingress_bind_request()` is the stateless bridge from that parser owner to a caller-owned `ck_request_t`. It accepts no parsed-request pointer or sequence from its caller. It succeeds only for a managed, started owner whose authority-validated request is exposed, complete and response-pending; no BODY borrow or pending BODY span may remain, the TLS transport must be OPEN, and the active lease/handle/connection generation and slot must agree. It initializes from `owner->input.request`, captures connection generation and ingress sequence in C-only `ck_request_t` fields, copies bounded method/target/protocol/close metadata, and leaves the request `CK_REQUEST_PENDING` for ordinary dispatch. The owner retains neither request nor parser pointer; duplicate binding is rejected until a permitted `response_drained()` transition.

A nonempty descriptor body must be application-owned stable storage whose lifetime covers every request/Java borrow. The bridge rejects any body range aliasing ingress staging; acknowledging a BODY span does not extend its lifetime. It validates nonzero, representable request/owner/lifetime tokens but does not create an application request registry or prove caller token issuance.

`ck_request_t.connection_generation` and `ck_request_t.ingress_request_sequence` are process-local routing/provenance fields, not fields of `ck_request_descriptor_t`, descriptor v2, the Java metadata wire view or JNI `dispatchAsync()` arguments. The existing JNI ABI remains unchanged.

The managed TLS loopback binds a POST BODY span to stable caller-owned storage, rejects an early bind, outstanding BODY borrow, pending BODY span, zero request/owner/lifetime tokens, staging-buffer alias and mismatched owner-handle generation, rejects duplicate binding, and verifies PENDING state and sequence stability across BODY acknowledgement. The next pipelined request reuses the same parser pointer and connection generation but receives sequence 2 while the first `ck_request_t` retains sequence 1. A separate sequence-exhaustion scenario sends a valid CRLF-terminated request, waits until the TLS transport has decrypted the complete request into its plaintext ring, then advances the parser with the owner counter set to UINT64_MAX; it verifies ERROR_ARITHMETIC_OVERFLOW before request exposure. This avoids testing a parser-incomplete literal or depending on a race between SSL_write() and the server-side completion worker. These checks prove parser-to-request binding only; production request registration, Servlet dispatch, response serialization and two-response wire ordering remain open.

### Serialization and HTTP semantics

- Accept only a FINISHED transport-independent `ck_http_response_t`. Copy its finalized status/body/framing into response-owner storage before starting TLS output; no later mutation of the source response may affect bytes in flight.
- Converge close intent before serialization: request `connection_close_required` OR response `connection_close` forces a serialized `Connection: close` and prohibits pipeline reuse.
- For HEAD, invoke `ck_http_response_finish_head()` only after the current request method is validated, then serialize with `ck_http_response_serialize_headers_with_close()` using the request/response close-intent OR. Finalization exposes body length zero through `ck_http_response_body_length()`, so output adapters using that accessor do not append staged representation bytes. The fixed staging array is not cleared.
- Preserve the response transaction's existing 204/205/304 constraints. In particular, 204 has no Content-Length in the current serializer; 304 may carry an explicitly selected representation length but no body. Do not broaden status or arbitrary-header support in this slice.
- The current response serializer emits only core-generated status/framing fields. Keep it that way; any later application header API needs its own RFC 9110 field-name/value validation and CR/LF injection tests.

### Write, fence and pipeline transition

The adapter drives `ck_net_iocp_tls_transport_write_plaintext()`. On WANT_READ/WANT_WRITE it keeps the exact immutable serialized buffer and waits on the separate write-progress event without holding locks. On CK_TLS_OK it records the returned fence and retains its response-owner storage until that exact fence reports locally drained. It then releases the exact fence and calls `ck_net_iocp_tls_http_ingress_response_drained()` exactly once with the computed reuse decision. No next request may be exposed before this transition. A failed write, fence query or terminal transport error must not advance the parser; abort/cancellation must first clear the transport's borrowed retry state and quiesce callbacks before the response buffer is reclaimed.

### Server-initiated TLS local close — transport prerequisite implemented

The TLS engine and existing IOCP transport now expose a separate server-initiated local-close path: `ck_tls_session_shutdown_local()` and `ck_net_iocp_tls_transport_graceful_close()`. It does not change the peer-initiated, two-direction `ck_tls_session_shutdown()` path.

The caller may start local close only when the TLS transport is OPEN and no application write retry, unreleased outbound fence, pending logical SEND, uncompleted submitted ciphertext, transport EOF or pending TLS ciphertext remains. The transport changes to `CK_NET_TLS_TRANSPORT_LOCAL_CLOSING`, generates the local TLS `close_notify`, and drains the resulting ciphertext through the existing single IOCP SEND owner. It fully closes the SOCKET only after the TLS output BIO is empty and the corresponding logical SEND has completed. An already-pending RECEIVE is not freed or forgotten: the completion is retired, close cancellation is treated as expected after socket-close initiation, and late successful input is discarded because the connection is terminal. Transport destroy remains BUSY until all operation/result/callback accounting is zero. Managed ingress shutdown recognizes LOCAL_CLOSING and lets this close path retire instead of replacing it with abort.

OpenSSL's `SSL_shutdown()` result 0 means the local close_notify has been sent but the peer alert has not been received; result 1 means both directions have exchanged alerts. Negative results require `SSL_get_error()` handling. `SSL_SENT_SHUTDOWN` is only an attempt flag and is not used as evidence that the alert was successfully generated. The new engine method treats results 0/1 as successful local shutdown and preserves negative WANT results for transport progress/retry. The loopback regression receives the server close_notify at a TLS client and verifies local socket and in-flight RECEIVE teardown; it also verifies that an outstanding outbound fence makes graceful close return `-ERROR_BUSY`.

Scope limitation: this is TLS fast-close followed by full local `closesocket` after local SEND completion. It does not prove peer receipt/ACK and does not implement RFC 9112's staged TCP half-close/read-drain procedure. RFC 9112 §9.6 warns that a full close while inbound bytes remain unread can cause a TCP reset that obscures the final response. The caller must establish that no further peer application data may be processed and must not reuse the connection; the later HTTP response adapter must separately resolve/test staged TCP close when client-pipelined bytes may already be in flight. It must not describe local Winsock completion as remote delivery. The transport API is a prerequisite only, not a production HTTP response writer.

### Rejected-request policy

For this implementation phase, managed 408 and 413 outcomes use **close-without-response**. A timeout already aborts the TLS transport before returning its event. A 413 is a terminal protocol event; the caller must run owner shutdown and close the connection. Do not attempt a second HTTP response after timeout/transport failure or after parser rejection. Wire tests must prove no later pipelined request is exposed and no synthetic 408/413 response is emitted.

### Acceptance

Use a TLS loopback with two pipelined requests and two request-identity-associated serialized responses. Verify exact client-decrypted bytes in request order and prove request two remains hidden until response one's matching fence drains and ingress `response_drained()` succeeds. Cover TLS-wire HEAD behavior with explicit, derived and unknown representation lengths (transaction finalization and body-length suppression have unit tests), 204/205/304 wire behavior, request/response close-intent convergence, graceful close_notify drain, WANT retry cancellation, fence-wait cancellation, terminal SEND error, stale/wrong identity and 408/413 close-without-response. Existing pinned Nginx 1.30.4 TLS output/retry and request-finalization paths and Tomcat 11.0.25 output/finalization/next-request paths are already reviewed in `docs/REFERENCE_SOURCES.md`; reuse those findings rather than duplicating analysis.

## Current limits

The TLS transport now has a public serialized plaintext-write API, a separate write-progress event and a single-active monotonic outbound ciphertext fence. Its loopback checks TLS application writes, a large BIO-backpressured write, local logical SEND completion after forced partial WSASend continuation and exact client-decrypted bytes. This is not yet a TLS-aware HTTP response adapter: request identity/generation binding, response-owner buffer lifecycle, managed ingress `response_drained()`, pipelined request/response correlation, 408/413 close-without-response handling, TLS-wire verification of HEAD behavior and request/response correlation, response-header extension, Servlet response facade and production main/Servlet integration remain pending. The HEAD finalizer and caller-side close override are transaction primitives only; they do not submit TLS bytes or advance managed ingress.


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
