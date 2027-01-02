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

## Request-bound TLS HTTP response owner

The request-bound response-owner component is implemented around the existing TLS transport and transport-independent response transaction. It does not route TLS-owned connections through the plaintext `ck_net_http_output_t`, add another IOCP owner or start production listeners. It owns one fixed serialized buffer reserved against the managed ingress memory budget and stores only request/owner/lifetime identity values, connection generation and per-ingress request sequence; it retains no request/parser/ingress/transport pointer.

### Required owner and identity contract

One caller-serialized response owner is used per managed TLS/HTTP ingress connection. `ck_net_iocp_tls_http_response_owner_init()` reserves `CK_NET_TLS_HTTP_RESPONSE_OWNER_BUFFER_BYTES` from the same process-local ingress memory budget. `prepare()` accepts only a RUNNING `ck_request_t` and the current managed response-pending ingress, validates the nonzero application identity tuple plus active lease, connection generation and per-ingress sequence, then copies finalized output into the owner's fixed buffer. The owner retains only value snapshots, never a `ck_request_t *` or parser pointer. All calls remain externally serialized with ingress/request lifecycle; no socket, second completion handler, receive/send chain, worker or independent lock is introduced.

#### Exact ingress request provenance — implemented bridge

The managed ingress owner assigns a nonzero, monotonically increasing `request_sequence` exactly once when an authority-validated request is first exposed. The counter is not reset when `response_drained()` advances to the next pipelined request. If it is already `UINT64_MAX`, ingress fails closed with `ERROR_ARITHMETIC_OVERFLOW` before exposing the next request; it never wraps or reuses a sequence.

`ck_net_iocp_tls_http_ingress_bind_request()` is the stateless bridge from that parser owner to a caller-owned `ck_request_t`. It accepts no parsed-request pointer or sequence from its caller. It succeeds only for a managed, started owner whose authority-validated request is exposed, complete and response-pending; no BODY borrow or pending BODY span may remain, the TLS transport must be OPEN, and the active lease/handle/connection generation and slot must agree. It initializes from `owner->input.request`, captures connection generation and ingress sequence in C-only `ck_request_t` fields, copies bounded method/target/protocol/close metadata, and leaves the request `CK_REQUEST_PENDING` for ordinary dispatch. The owner retains neither request nor parser pointer; duplicate binding is rejected until a permitted `response_drained()` transition.

A nonempty descriptor body must be application-owned stable storage whose lifetime covers every request/Java borrow. The bridge rejects any body range aliasing ingress staging; acknowledging a BODY span does not extend its lifetime. It validates nonzero, representable request/owner/lifetime tokens but does not create an application request registry or prove caller token issuance.

`ck_request_t.connection_generation` and `ck_request_t.ingress_request_sequence` are process-local routing/provenance fields, not fields of `ck_request_descriptor_t`, descriptor v2, the Java metadata wire view or JNI `dispatchAsync()` arguments. The existing JNI ABI remains unchanged.

The managed TLS loopback binds a POST BODY span to stable caller-owned storage, rejects an early bind, outstanding BODY borrow, pending BODY span, zero request/owner/lifetime tokens, staging-buffer alias and mismatched owner-handle generation, rejects duplicate binding, and verifies PENDING state and sequence stability across BODY acknowledgement. The next pipelined request reuses the same parser pointer and connection generation but receives sequence 2 while the first `ck_request_t` retains sequence 1. Scenario 19 verifies fail-closed exhaustion without request exposure. Scenario 20 verifies component-level request-bound HEAD/GET TLS wire responses, identity binding, immutable serialization and fence-gated parser advancement. Its lifecycle assertion checks `response_pending` after MESSAGE_COMPLETE, then calls the bind API and checks `request_bound` only after that call succeeds. Production request registration/worker dispatch and Servlet response facade remain unintegrated.

### Serialization and HTTP semantics

- For non-HEAD methods, accept only a FINISHED transport-independent `ck_http_response_t`. For HEAD, accept the COMMITTED representation transaction only after validating the current parsed method and RUNNING request identity; call `ck_http_response_finish_head()` inside `prepare()` before serialization. In both paths, copy finalized headers/body into bounded owner storage before TLS output, so later source mutation cannot alter bytes in flight.
- Converge close intent before serialization: request `connection_close_required` OR response `connection_close` forces a serialized `Connection: close` and prohibits pipeline reuse.

- Preserve the response transaction's existing 204/205/304 constraints. In particular, 204 has no Content-Length in the current serializer; 304 may carry an explicitly selected representation length but no body. Do not broaden status or arbitrary-header support in this slice.
- The current response serializer emits only core-generated status/framing fields. Keep it that way; any later application header API needs its own RFC 9110 field-name/value validation and CR/LF injection tests.

### Write, fence and pipeline transition

`ck_net_iocp_tls_http_response_owner_progress()` implements `PREPARED → WRITE_RETRY → FENCE_PENDING → DRAINED_KEEP_ALIVE | CLOSE_REQUIRED | FAILED`. On WANT_READ/WANT_WRITE it preserves the exact same immutable source address, size and bytes and returns `WAIT_FOR_EVENT`; the caller waits on `ck_net_iocp_tls_http_response_owner_write_event()` without holding locks, then retries. On `CK_TLS_OK`, OpenSSL no longer borrows the source, but the owner retains the bytes until the exact outbound fence is locally drained and explicitly released. Only after that does it invoke managed ingress `response_drained()` exactly once. `KEEP_ALIVE` allows reset for the next request; `CLOSE_REQUIRED` makes ingress terminal and forbids parser reuse but deliberately does not initiate TLS/TCP close. A failed write, fence query or terminal transport error never advances the parser; destroy is BUSY while a retry/source borrow or fence remains unresolved. The terminal ingress transition also clears `request_bound` when it retires the current request.

### Server-initiated TLS local close — transport prerequisite implemented

The TLS engine and existing IOCP transport now expose a separate server-initiated local-close path: `ck_tls_session_shutdown_local()` and `ck_net_iocp_tls_transport_graceful_close()`. It does not change the peer-initiated, two-direction `ck_tls_session_shutdown()` path.

The caller may start local close only when the TLS transport is OPEN and no application write retry, unreleased outbound fence, pending logical SEND, uncompleted submitted ciphertext, transport EOF or pending TLS ciphertext remains. The transport changes to `CK_NET_TLS_TRANSPORT_LOCAL_CLOSING`, generates the local TLS `close_notify`, and drains the resulting ciphertext through the existing single IOCP SEND owner. It fully closes the SOCKET only after the TLS output BIO is empty and the corresponding logical SEND has completed. An already-pending RECEIVE is not freed or forgotten: the completion is retired, close cancellation is treated as expected after socket-close initiation, and late successful input is discarded because the connection is terminal. Transport destroy remains BUSY until all operation/result/callback accounting is zero. Managed ingress shutdown recognizes LOCAL_CLOSING and lets this close path retire instead of replacing it with abort.

OpenSSL's `SSL_shutdown()` result 0 means the local close_notify has been sent but the peer alert has not been received; result 1 means both directions have exchanged alerts. Negative results require `SSL_get_error()` handling. `SSL_SENT_SHUTDOWN` is only an attempt flag and is not used as evidence that the alert was successfully generated. The new engine method treats results 0/1 as successful local shutdown and preserves negative WANT results for transport progress/retry. The loopback regression receives the server close_notify at a TLS client and verifies local socket and in-flight RECEIVE teardown; it also verifies that an outstanding outbound fence makes graceful close return `-ERROR_BUSY`.

Scope limitation: this is TLS fast-close followed by full local `closesocket` after local SEND completion. It does not prove peer receipt/ACK and does not implement RFC 9112's staged TCP half-close/read-drain procedure. RFC 9112 §9.6 warns that a full close while inbound bytes remain unread can cause a TCP reset that obscures the final response. The response owner therefore returns `CLOSE_REQUIRED` and does not invoke this API. Decide and test staged TCP close when pipelined peer bytes may remain; never describe local Winsock completion as remote delivery.

### RFC 9112 staged TCP close/read-drain — research and implementation gate (2027-01-02)

The existing `CK_NET_TLS_TRANSPORT_LOCAL_CLOSING` path is not the final HTTP close policy. It emits TLS `close_notify`, waits for local TLS ciphertext/SEND completion, then calls full `closesocket()`. It does not establish that the peer TCP stack acknowledged the final response. Keep the response owner's `CLOSE_REQUIRED` terminal and do not connect it to this fast-close API until the following staged procedure is implemented and tested.

#### Normative requirements and Windows behavior

- RFC 9112 §9.6: after a request or response carries `Connection: close`, the server MUST initiate closure after the final response and MUST NOT process further requests. To reduce the reset risk, the documented TCP pattern is write-side half-close, continued receive-side reading until the peer closes or the server has reasonable evidence that the peer acknowledged the last response, then full close.
- RFC 9112 §9.8 and RFC 8446 §6.1: TLS closure is a separate layer. The server must attempt a TLS closure alert; RFC 9112 permits an incomplete TLS close after the HTTP message boundary is known, without waiting for the peer's alert. A local TLS alert is not a TCP ACK.
- Microsoft Winsock `shutdown(SD_SEND)` disables subsequent sends but leaves receives enabled; for TCP, FIN is sent after queued data is sent and acknowledged. `shutdown(SD_RECEIVE)` is prohibited for this path: if receive-queue data exists or arrives later, Windows documents that the connection is reset. `shutdown(SD_BOTH)` therefore cannot implement the staged procedure.
- Microsoft `SIO_TCP_INFO` / `TCP_INFO_v0.BytesInFlight` exposes the current number of sent bytes that have not been acknowledged. This is a candidate for the RFC's ACK-evidence branch after all response/close-notify writes have completed and no further sends are permitted. A zero value is useful evidence that the final response payload has been acknowledged; a positive value must not be treated as delivered. This needs exact Windows loopback verification, including how the counter behaves around TLS records, retransmission and FIN.
- `SIO_TCP_INFO` is documented for Windows 10 version 1703 and Windows Server 2016 or later. The platform decision is now explicit: both native build scripts use `-D_WIN32_WINNT=0x0A00` and `-DNTDDI_VERSION=0x0A000003` (`NTDDI_WIN10_RS2`), and the product runtime minimum is Windows 10 version 1703 (desktop) / Windows Server 2016. The public connection owner exposes `ck_net_connection_query_tcp_info()` and returns a complete caller-owned `TCP_INFO_v0`; it serializes the synchronous `WSAIoctl` against `closesocket()` using the runtime submission gate and connection lock. Windows 8/8.1 is no longer in the support baseline.

#### Proposed single-owner state sequence

`RESPONSE_FENCE_DRAINED → TLS_CLOSE_NOTIFY_PENDING → TLS_CLOSE_NOTIFY_SENT → TCP_SEND_HALF_CLOSED → TCP_READ_DRAIN → ACK_CONFIRMED | PEER_EOF_WAIT_ACK → SOCKET_CLOSED → IOCP_RETIRED`

1. The response owner first releases the exact outbound fence and calls ingress `response_drained()` exactly once. Ingress becomes terminal; no buffered or future peer bytes may be parsed as another HTTP request.
2. The existing TLS transport generates server `close_notify` and sends its ciphertext through the existing serialized IOCP SEND chain. Do not call `shutdown(SD_SEND)` while a TLS WANT retry, outbound fence, partial logical SEND, pending SEND, or unsent TLS ciphertext remains.
3. Add a connection-owner operation that atomically marks send-side shutdown under the connection lock and calls `shutdown(SD_SEND)` only when `send_active == 0`. It must reject every later `post_send`; the existing one RECEIVE chain remains permitted. The transport must not call Winsock shutdown directly without this connection-level serialization.
4. Continue the existing single RECEIVE completion path. Received bytes are drain-only: count them with checked arithmetic, discard them, and never feed them to the HTTP parser or expose a later request. Whether this post-alert drain consumes raw encrypted bytes or a TLS-decoded discard sink must be settled against OpenSSL's local-shutdown/session-free contract before implementation. RFC 9112 §9.8 permits an incomplete TLS close after the HTTP boundary is known; it does not permit HTTP parser reuse.
5. Query `TCP_INFO_v0.BytesInFlight` through `ck_net_connection_query_tcp_info()` after send-side half-close. A complete successful snapshot with `BytesInFlight == 0` is a candidate ACK_CONFIRMED condition; a positive value is not. Exact loopback tests must establish whether the value remains reliable across TLS close_notify records, retransmission, FIN and peer EOF before the transport consumes it. If peer EOF arrives first, continue to establish ACK status: RFC 9112 §9.3.2 explicitly warns that a client half-close does not imply that the client no longer wants the response.
6. On full close, let the existing IOCP cancellation/completion path retire any pending RECEIVE. Do not release the connection lease, operation buffers, completion context or transport owner until outstanding operations, results, callbacks and external waiters are all retired.

#### Bounded resource policy — unresolved, do not invent defaults

The close-drain policy needs independently specified values and ownership for: total drain deadline, per-read idle deadline, maximum discarded bytes, maximum simultaneous draining connections, and the fallback when the ACK cannot be confirmed before the deadline. A byte cap may stop reposting RECEIVE while the transport continues ACK polling; it must not be confused with proof of response delivery. If the deadline expires with `BytesInFlight > 0`, record delivery as UNCONFIRMED; do not report a graceful/acknowledged close. Whether to retain the socket until TCP reports terminal failure or abort at a configured upper bound is a product/resource policy decision.

Do not copy upstream defaults. NGINX 1.30.4 uses `lingering_time` (absolute maximum) and `lingering_timeout` (per-read wait), reads/discards into a fixed buffer, and starts TLS shutdown before write-side shutdown. Its handler is event-driven and has no explicit total-byte cap in the reviewed path. Tomcat 11.0.25's `maxSwallowSize` is a bounded request-body swallow policy, not a substitute for TCP close/read-drain; `Http11Processor.endRequest()` disables swallowing when the connection is already being closed so a rejected huge upload does not hold the thread.

#### Required connection-layer contract

The current `ck_net_connection_t` has one serialized SEND chain and one RECEIVE chain. `send_active` remains set across partial WSASend continuations and is cleared only when the logical SEND retires. The connection owner now implements `send_shutdown` and `ck_net_connection_shutdown_send()`: it shares the runtime submission gate and connection lock with `post_send`, requires no active logical SEND, sets the gate before `shutdown(SD_SEND)`, rejects later SEND submissions, and preserves RECEIVE admission. If Winsock reports a shutdown error, SEND admission remains closed and the caller must close the connection. This local half-close does not establish peer ACK or remote delivery. The loopback forces partial WSASend chunks, verifies BUSY until the final logical SEND retires, then verifies peer EOF after the exact response bytes and a subsequent inbound RECEIVE after the local send half-close. The Windows 10 1703 / Server 2016 baseline is now selected and implemented in both build profiles (`_WIN32_WINNT=0x0A00`, `NTDDI_VERSION=0x0A000003`). The connection owner provides `ck_net_connection_query_tcp_info()`, which serializes synchronous `WSAIoctl(SIO_TCP_INFO)` with socket close using the existing runtime submission gate and connection lock. No separate IOCP operation, callback, worker or lock is introduced. The transport lock → connection lock order must remain consistent with current SEND submission/completion paths. No second socket, RECEIVE/ SEND chain, IOCP handler, worker or independent lock is allowed.

The transport then needs an explicit drain state and a caller-driven progress/deadline contract. The current `plaintext_event` is also the ingress event; its LOCAL_CLOSING signaling semantics cannot simply be reused without proving manual-reset event behavior. Prefer a caller-driven monotonic deadline/poll contract or a clearly owned close-progress signal; do not add a worker or wait while holding the transport/connection locks.

#### Regression matrix before connecting CLOSE_REQUIRED

- Final response plus pipelined request bytes already queued: response bytes remain exact; later request is never parsed/exposed.
- Partial WSASend: SD_SEND is rejected until the whole logical SEND chain and TLS close_notify bytes retire.
- After SD_SEND: post_send is rejected and post_receive remains allowed (verified by the connection-handler loopback); transport-level RECEIVE discard/no-parser-advance remains pending.
- TCP_INFO BytesInFlight positive: socket remains open and close result is not ACK_CONFIRMED; zero: close becomes eligible.
- Client half-closes its send side before reading the response: peer EOF alone does not close while BytesInFlight remains positive.
- Byte cap reached: stop rearming receive, retain the connection only for ACK/deadline progress, then retire safely.
- Deadline expiry with outstanding bytes: explicit UNCONFIRMED outcome; no success marker or false peer-delivery claim.
- Connection-level TCP-info query: the loopback verifies a successful query on a live accepted TCP connection and rejection with cleared output after owner close (`CKARTA_IOCP_CONNECTION_TCP_INFO_OK`).
- SIO_TCP_INFO short/error result: preserve raw WSA error and record delivery as UNCONFIRMED; never inspect the zeroed failure output as a successful snapshot. Compile-time availability is now covered by the explicit Windows 10 1703 target in both compiler profiles.
- Receive reset/error, duplicate completion, cancellation racing close, owner destroy while receive/result/callback remains active, and exact-once lease/socket/resource retirement.
- TLS close_notify WANT_READ/WANT_WRITE, output-fence ordering, and no TLS engine/session use after its selected drain mode has been finalized.

#### Implementation order

1. Completed: choose the Windows 10 version 1703 / Windows Server 2016 minimum and define both build profiles with `_WIN32_WINNT=0x0A00` and `NTDDI_VERSION=0x0A000003`.
2. Still blocked on explicit product policy: close-drain deadline, idle timeout, byte cap, concurrent-drain budget and unconfirmed-delivery fallback; identify the configuration owner and valid ranges before wiring production behavior.
3. Implemented the connection-layer send-shutdown gate and synchronous `TCP_INFO_v0` query. Source/test HEAD `0b92fd5804be6361242c265f35c0dfd911634fe7` passed exact-head workflow #1587 / ID `53300573818` in both UCRT64 and CLANG64; the loopback log contains `CKARTA_IOCP_CONNECTION_TCP_INFO_OK`. Proceed to transport integration only after the remaining resource-policy decisions are specified.
4. Add/test transport drain state, receive discard, ACK polling, timeout and IOCP retirement.
5. Only then connect response-owner `CLOSE_REQUIRED` to staged close and add the pipelined-wire integration regressions.

This remains a research/design gate for the transport integration, not permission to hard-code arbitrary timeout or byte values. Production listener admission remains disabled.

### Rejected-request policy

For this implementation phase, managed 408 and 413 outcomes use **close-without-response**. A timeout already aborts the TLS transport before returning its event. A 413 is a terminal protocol event; the caller must run owner shutdown and close the connection. Do not attempt a second HTTP response after timeout/transport failure or after parser rejection. Wire tests must prove no later pipelined request is exposed and no synthetic 408/413 response is emitted.

### Acceptance

Managed TLS scenario 20 sends two pipelined requests (HEAD then GET) and verifies the exact client-decrypted response bytes in order. It checks stale generation/sequence and zero-token rejection, HEAD representation `Content-Length` with no wire body, immutable response snapshot after source mutation, request `Connection: close` serialization, response-owner memory reservation remaining held through `CLOSE_REQUIRED` and being returned only by successful owner destroy, plus the terminal close-required state. Whenever owner progress waits on WANT/fence completion, the test calls ingress `next_event_wait()` and requires `-ERROR_BUSY` with cleared outputs, proving the next request is hidden until the matching fence is released and `response_drained()` runs. Existing transaction tests cover explicit/derived/unknown HEAD lengths. Dedicated response-owner wire/failure cases for 204/205/304, WANT/fence cancellation and terminal SEND errors remain open. Nginx 1.30.4 and Tomcat 11.0.25 output/finalization references remain pinned in `REFERENCE_SOURCES.md`.

## Current limits

The TLS transport primitive and component-level request-bound response owner are implemented. The owner validates RUNNING request identity/generation/sequence, serializes HEAD and ordinary responses into a fixed budgeted buffer, drives WANT retries and exact outbound fences, then advances ingress once. Scenario 20 verifies a two-request/two-response TLS pipeline and parser gating while owner progress waits. Production request registration/worker dispatch, Servlet response facade, process startup/rollback, full 204/205/304 wire coverage, cancellation/terminal-error regressions and production listener wiring remain pending. A close response returns `CLOSE_REQUIRED`; the owner deliberately does not call graceful TLS local close because staged TCP read-drain policy remains unresolved. Arbitrary application response headers remain unsupported.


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
