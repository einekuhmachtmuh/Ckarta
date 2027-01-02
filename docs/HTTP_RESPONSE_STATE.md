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

The current `CK_NET_TLS_TRANSPORT_LOCAL_CLOSING` path is a TLS fast-close: it generates `close_notify`, waits for local ciphertext/SEND completion, then fully closes the SOCKET. It does not implement RFC 9112 §9.6 staged TCP close. Keep response-owner `CLOSE_REQUIRED` terminal and disconnected from that path until the state and resource policy below are implemented and tested.

#### Normative and Windows contract

- RFC 9112 §9.6 requires the server to initiate connection closure after the final response and not process subsequent requests. Its staged TCP pattern is write-side half-close, then continue reading until the peer closes or the server has reasonable evidence that the peer TCP stack acknowledged the packet(s) carrying the final response, then fully close. The section also warns that a client TCP half-close does not delimit an HTTP request and does not mean the client no longer wants the response. An EOF observed before the final response is complete must therefore not suppress an otherwise valid response; after response completion, a recorded peer EOF is a valid peer-close condition.
- RFC 9112 §9.8 and RFC 8446 §6.1 are a separate TLS layer. The server MUST attempt a closure-alert exchange; RFC 9112 permits an incomplete TLS close after the HTTP message boundary is known, without waiting for the peer alert. A locally generated/sent `close_notify` and local Winsock SEND completion are not TCP acknowledgement evidence.
- Microsoft Winsock `shutdown(SD_SEND)` disables later sends while preserving receive. Windows documents that TCP sends FIN after all data has been sent and acknowledged. Its documented graceful-disconnect sequence is `shutdown(SD_SEND)`, continue `WSARecv` until a successful zero-byte receive, then `closesocket`. `shutdown(SD_RECEIVE)` is forbidden here: if receive-queue data exists or new data arrives, Windows documents that TCP resets the connection. Do not use `SD_BOTH`.
- Microsoft `TCP_INFO_v0.BytesInFlight` is the current number of sent bytes that have not been acknowledged. After all response and TLS-alert SENDs have retired, and after `SD_SEND` permanently closes SEND admission, a successful snapshot with `BytesInFlight == 0` is a candidate early-stop condition for the RFC ACK branch. It is TCP-layer evidence only; it does not prove remote HTTP parsing or application consumption. A positive count, failed query, or incomplete structure is not ACK confirmation. This predicate still needs Windows loopback verification around TLS records, retransmission, FIN and peer EOF. The `TCPSTATE` field is available for diagnostics; no state value is adopted as an ACK predicate in this slice.
- `SIO_TCP_INFO` / `TCP_INFO_v0` requires Windows 10 version 1703 / Windows Server 2016 or later. Both native build profiles already define `_WIN32_WINNT=0x0A00` and `NTDDI_VERSION=0x0A000003` (`NTDDI_WIN10_RS2`). `ck_net_connection_query_tcp_info()` returns a caller-owned structure under the existing runtime submission gate and connection lock; it is permitted after `SD_SEND` and serializes with socket close.

#### Pre-response TCP EOF handling — implemented transport contract

RFC 9112 §9.3.2 warns that a client TCP half-close does not delimit an HTTP request and does not mean the client no longer wants the response. TCP receive-side EOF and TLS close_notify are different events. A FIN received before response completion must not, by itself, suppress the response to an otherwise complete and accepted HTTP message.

The TLS transport now preserves that distinction:

- ck_net_iocp_tls_transport_completion() records a successful zero-byte RECEIVE as transport_eof_pending; it does not translate TCP FIN into TLS close_notify.
- In CK_NET_TLS_TRANSPORT_HANDSHAKING, ck_net_tls_transport_pump_locked() still forwards EOF to the TLS BIO so an incomplete handshake fails rather than waiting indefinitely. If the final handshake flight completes and the state becomes OPEN, that pending EOF is deferred.
- In OPEN, the plaintext event remains signalled while EOF is pending, and the pump continues to drain TLS plaintext into the existing bounded ring. ck_net_iocp_tls_transport_read_plaintext() forwards EOF into the TLS BIO only when the ring is empty and the HTTP consumer asks for more input. A TLS read without a peer close_notify then fails closed; the implementation does not synthesize a TLS alert or ignore truncation.
- A complete HTTP message returns MESSAGE_COMPLETE before the consumer requests another read. The response owner can therefore write the final response while the transport remains OPEN. After request-side close intent is committed through response_drained(false), the ingress closing gate prevents parsing any already-buffered subsequent request.

The TLS/IOCP loopback now covers the relevant orderings:

- Managed scenario 21 sends a complete request with Connection: close, a second pipelined request, and then TCP SD_SEND shutdown. It waits until the full plaintext and TCP EOF are observed, verifies the first request reaches MESSAGE_COMPLETE while transport EOF remains pending and unsignalled to the TLS BIO, sends and reads the exact final TLS/HTTP response, and confirms the second request is never exposed after close intent.
- Managed scenario 22 sends incomplete headers and then TCP SD_SEND shutdown. It verifies TRANSPORT_ERROR, ERROR_INVALID_DATA, HTTP status zero, no exposed/bound request, and terminal transport failure. It does not synthesize a 408/413 response.
- The TLS-engine unexpected_transport_eof_rejected() regression remains in place to verify that a TLS read after EOF notification without peer close_notify is still rejected.

The transport event, receive completion, callback, lease and reclamation lifetimes remain owned by CONNECTION_OWNERSHIP.md. This change does not implement the separate post-response raw TCP drain or connect response-owner CLOSE_REQUIRED to the existing fast-close.

#### Proposed single-owner transition

`RESPONSE_FENCE_DRAINED → TLS_CLOSE_NOTIFY_PENDING → TLS_CLOSE_NOTIFY_SENT → TCP_SEND_HALF_CLOSED → TCP_READ_DRAIN → {PEER_EOF | ACK_CONFIRMED | DRAIN_LIMIT | DEADLINE | IO_ERROR} → SOCKET_CLOSED → IOCP_RETIRED`

1. The response owner finishes the exact outbound fence and calls ingress `response_drained()` once. Ingress becomes terminal: no buffered or future peer bytes may be parsed or exposed as another HTTP request.
2. The existing TLS transport generates its local `close_notify`, handles any TLS WANT progress, and sends the alert through the existing serialized IOCP SEND chain. Do not half-close TCP while a TLS write retry, outbound fence, partial logical SEND, pending SEND, or unsent TLS ciphertext remains.
3. Once the alert ciphertext has completed the existing logical SEND path, call `ck_net_connection_shutdown_send()`. The connection owner, not the TLS transport directly, serializes `shutdown(SD_SEND)` with SEND submission under its existing lock. Future SENDs remain rejected; the existing RECEIVE chain remains available.
4. Switch the transport's receive-completion handling to a raw TCP discard phase. Retire each result through the existing connection owner, count each positive byte range once with checked arithmetic, and discard it without feeding the TLS engine, HTTP parser, request owner or Java/application dispatch. The local TLS session must not be used again after this boundary. Reuse the same single RECEIVE chain, completion handler, connection lease and operation-buffer ownership; do not add a second WSARecv chain, SOCKET, worker or independent completion handler.
5. Close when either the peer TCP EOF has been observed (successful zero-byte RECEIVE), or the optional ACK predicate is established by a successful `TCP_INFO_v0` snapshot with `BytesInFlight == 0` after all sends are closed and retired. EOF observed before response completion is only recorded; it must not truncate the response. If the ACK query fails or remains positive, continue the peer-EOF path until a bounded stop condition. Polling, if used, must be timer-driven and bounded; no spin loop or blocking wait may hold transport/connection locks.
6. On peer EOF, ACK confirmation, deadline, byte limit or terminal I/O error, initiate full socket close exactly once. A pending RECEIVE may be cancelled by that close; retain its OVERLAPPED storage, buffer, transport context, callback pin and registry lease until its completion/result has retired. Destroy only after the current zero-operation/result/callback/waiter predicates hold.

#### Resource bounds and ownership still unresolved

The staged state requires one immutable, validated policy with explicit values/ranges and a canonical configuration owner for:

- an absolute total drain deadline, started once and never extended by incoming traffic;
- an idle deadline, refreshed only by a successfully retired positive-byte RECEIVE;
- a maximum number of raw bytes discarded after entering drain mode;
- a process-wide simultaneous-drain admission budget;
- an optional bounded ACK-poll interval and the owner of its timer/callback.

Use a monotonic clock such as `GetTickCount64`; do not reuse HTTP header/body deadlines implicitly. A strict byte ceiling requires the next RECEIVE length to be limited to the remaining budget, or a separately documented maximum one-buffer overshoot. The current connection receive API posts its existing bounded receive buffer, so exact cap enforcement must be designed at that submission boundary. Drain-budget reservation and release must be exactly once. If capacity is unavailable or a deadline/byte cap ends the drain before ACK confirmation, the close outcome must remain explicitly UNCONFIRMED; never report it as an acknowledged/graceful close. Define whether budget exhaustion skips drain and closes immediately or uses another bounded fallback. Do not leave a socket draining indefinitely.

No timeout, byte-cap, concurrent-drain or poll-interval defaults are approved. NGINX/Tomcat values are not Ckarta defaults. The current managed ingress phase deadlines are not a substitute for this post-response policy.

#### Existing Ckarta primitives and candidate ownership boundary

The code review narrows the next design without selecting product defaults:

- Managed ingress accepts a caller-supplied ck_net_tls_http_ingress_policy_t and copies it by value into the owner. Its phase deadlines use absolute GetTickCount64() values; the single protocol consumer calculates the nearest deadline and waits on the transport event without holding ingress, transport, connection or registry locks. These are request-phase deadlines, not implicit post-response drain values. Define a separate immutable drain policy and copy it into the per-connection close/drain state.
- Keep the existing single protocol consumer as the candidate driver for drain progress and deadlines. The managed ingress next_event_wait API becomes terminal after CLOSE_REQUIRED and must not be repurposed to feed raw discarded bytes to the HTTP parser. Introduce an explicit drain progression/wait path after the response owner reaches its terminal close result.
- The existing ck_net_tls_http_memory_budget_t reserves bytes; it is not a concurrent-drain count. Use a distinct process-wide active-drain admission budget with exactly-once reserve/release. The process shutdown coordinator is not that owner: its run() path closes admission and aborts/drains registered transports for process teardown.
- Reserve drain admission before starting the TLS close-notify / TCP half-close transition. The no-capacity fallback must be selected before implementation; do not leave a connection half-closed without an admitted owner and bounded retirement path.
- If ACK polling is retained, drive it from the same consumer's bounded wait using the nearest of absolute deadline, idle deadline and next poll time. Do not add a per-connection timer thread or spin loop. The timer/event owner must be explicit, and waits remain outside all transport/connection locks.
- The ACK branch remains optional. If omitted, peer EOF plus absolute/idle/byte limits are the bounded stop conditions. If retained, only a successful TCP_INFO_v0 snapshot with BytesInFlight == 0 after every response/TLS-alert SEND has retired and SD_SEND is closed may produce ACK_CONFIRMED.

The connection owner now exposes `ck_net_connection_post_receive_limited()` on its existing RECEIVE chain. It accepts 1..16,384 bytes and preserves the selected bound in the operation-owned `WSABUF` and result capacity; the legacy `ck_net_connection_post_receive()` remains the full-buffer wrapper. The future drain owner must submit the smaller of receive capacity and remaining byte allowance before `WSARecv`, count each retired positive range once, and close before rearming at the cap. This submission primitive does not itself define drain policy or perform raw discard. `CONNECTION_OWNERSHIP.md` owns the operation, buffer and lease details; this document owns the staged-close transition and policy gates.

Next planning/implementation order: (1) settle the immutable drain-policy fields, validated ranges and canonical configuration owner; (2) settle active-drain budget capacity and no-capacity fallback; (3) decide whether ACK polling is retained and who owns the bounded wait; (4) implement raw-discard state on the existing operation chain using the length-limited RECEIVE submission API; (5) add byte-boundary, deadline, admission-exhaustion, ACK/error, cancellation and exactly-once-retirement tests; (6) connect CLOSE_REQUIRED only after these pass.

#### Bounded upstream comparison and security implications

Pinned NGINX 1.30.4 performs TLS shutdown before write-side shutdown, restores raw `ngx_recv` for the lingering phase, reads/discards into a fixed buffer, closes on EOF/error, and bounds each idle wait by the remaining absolute deadline. This supports a raw transport discard phase but does not provide Ckarta's IOCP ownership or a byte/concurrency budget. Tomcat 11.0.25's request-body `maxSwallowSize` is not TCP drain policy; `Http11Processor.endRequest()` disables body swallowing when an error already requires close, so a rejected huge upload does not tie up a worker. Do not copy either project's defaults or thread/event abstractions.

The current NGINX advisories for request-body discard use-after-free (CVE-2026-137663) and a TLS 1.3 request-body infinite loop (CVE-2026-118899) do not establish Ckarta exposure. They motivate Ckarta-specific assertions that the connection/receive buffer remain pinned through every completion, duplicate retirement is rejected, each raw byte is counted once, and every discard loop makes bounded progress.

#### Required regressions and implementation order

- Verify a complete final response and TLS `close_notify` are sent before TCP `SD_SEND`; partial WSASend and a pending response fence must keep half-close BUSY.
- Pipeline extra request bytes before/around close intent: the final response remains exact, extra bytes are discarded, and no next request is parsed or exposed.
- Verify client TCP half-close before response completion does not suppress a response whose HTTP framing is already complete; after the response has finished, the recorded peer EOF can satisfy the peer-close branch.
- Verify positive `BytesInFlight` never yields ACK_CONFIRMED; zero is accepted only after all sends are retired and future SENDs are disabled. Exercise retransmission/delayed-ACK and peer EOF orderings. A failed/short TCP_INFO query is not success.
- Verify receive reset/error, byte-cap boundary and overshoot policy, idle and absolute deadline boundaries, simultaneous-drain admission exhaustion, timer disarm/callback races, and exactly-once budget release.
- Verify ACK/deadline close with a RECEIVE outstanding causes normal cancellation retirement; destroy remains BUSY until operations, results and callbacks are quiescent. Include duplicate/late completion and registry lease release races.

1. Completed: choose Windows 10 version 1703 / Windows Server 2016 and define both build profiles with `_WIN32_WINNT=0x0A00` and `NTDDI_VERSION=0x0A000003`.
2. Implemented: connection-owned `ck_net_connection_shutdown_send()` and synchronous `ck_net_connection_query_tcp_info()`. Existing tests cover SEND half-close admission, preserved RECEIVE, live TCP_INFO query and rejection after socket close; they do not yet test the combined TLS staged-close state.
3. Research refined: the preferred peer-close path is Winsock's documented `SD_SEND → WSARecv until zero → closesocket`. `BytesInFlight == 0` remains an optional early-stop candidate, not a remote-application receipt guarantee.
4. Still blocked: select the timer/poll owner, deadline/byte/concurrent-drain policy and valid ranges; then implement the transport drain state and its IOCP retirement tests.
5. Only after that acceptance, connect response-owner `CLOSE_REQUIRED` to staged close. Production listener admission remains disabled.

This remains a research/design gate for transport integration, not permission to hard-code arbitrary timeout or byte values.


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
