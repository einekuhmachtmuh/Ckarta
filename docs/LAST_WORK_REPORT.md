# Latest Work Report — 2027-01-02

## Scope and baseline

Fixed the managed TLS request-sequence exhaustion test and continued with a component-level request-bound TLS HTTP response owner on UCRT64-dev.

The Scenario 19 correction is commit c34fdd5ac53af4af7ba6967b1b4d21cd04bc2d20; exact-head workflow #1570 / ID 53289884437 passed UCRT64/OpenJDK 21 and CLANG64 ASan/UBSan. Response-owner source/test commits are d67efe81421804613050ba3d3ad5abaecbcc3ea3, 4d5ebc2a2f6cf4e43bbc6530255885be7f12c0c8 and 3d48e2270123f94b8cb0ef48813957e1caab6fc8.

## Scenario 19 failure diagnosis

The sequence-exhaustion fixture used double-escaped CRLF and called the parser immediately after SSL_write(). The parser therefore never received a complete HTTP request and did not reach the sequence-overflow guard. The fixture now uses valid C CRLF and waits for the complete decrypted plaintext length with wait_for_managed_tls_plaintext(). No production overflow code was changed.

## Response-owner implementation

- Added ck_net_iocp_tls_http_response_owner.[ch] as a caller-serialized component around the existing TLS transport and response transaction. It creates no socket, IOCP completion handler, receive/send chain, worker or independent lock.
- It reserves a fixed inline serialized buffer from the managed ingress memory budget and stores only request/owner/lifetime identity values, connection generation and ingress request sequence; no request/parser/ingress/transport pointer is retained.
- prepare() accepts a RUNNING request bound to the exact current response-pending ingress. It validates the nonzero identity tuple, active lease, generation and sequence. HEAD requires a COMMITTED representation response, validates method/identity first, then calls ck_http_response_finish_head(); other methods require FINISHED state. It copies finalized headers/body into immutable owner storage and combines request/response close intent.
- progress() preserves the same immutable source through WANT_READ/WANT_WRITE, waits on the existing separate transport write event, then holds the response owner until the exact outbound fence is locally drained and released. Only then does it call managed response_drained() exactly once. CLOSE_REQUIRED prevents parser reuse but intentionally does not initiate local TLS close.
- Scenario 20 sends pipelined HEAD then GET requests on a real TLS loopback. It tests wrong generation/sequence/zero-token rejection, HEAD representation Content-Length with no wire body, exact client-decrypted response bytes in order, source-response mutation after snapshot, request Connection: close, memory reservation/release and next_event_wait() BUSY with cleared outputs during every response-progress wait.
- Added the module to the product source set and UCRT64/CLANG64 iocp-tls-transport test linkage. Exported shared ingress memory-budget reserve/release and synchronized transport last-error access.

## Documentation

Updated HTTP_RESPONSE_STATE.md, CONNECTION_OWNERSHIP.md, BUILD_SYSTEM.md, WORK_STATE.md, appended WORK_LOG.md and replaced this report. DOCUMENT_MAP.md remains unchanged because canonical ownership/routing did not move.

## Verification and limits

- Scenario 19 CRLF/readiness correction: exact-head workflow #1570 passed UCRT64/OpenJDK 21 and CLANG64 ASan/UBSan.
- First response-owner exact-head workflow #1576 / ID 53292664191 failed both Windows profiles at C compile time due to one stale ingress memory-release symbol and one response-owner helper type typo. Both corrections are included in the current follow-up commit; the corrected exact-head UCRT64/OpenJDK 21 and CLANG64 ASan/UBSan rerun is PENDING.
- The next exact-head workflow #1577 / ID 53293035214 compiled both profiles but failed scenario 20 because the test asserted request_bound before calling bind_request(). The test now asserts response_pending, invokes bind_request(), then asserts request_bound. Corrected exact-head UCRT64/OpenJDK 21 and CLANG64 ASan/UBSan rerun: PENDING.
- Local MSYS2/UCRT64 build/test: NOT RUN; GitHub connector access does not expose a local checkout or shell.
- No repository compile/sanitizer log was modified using unobserved output.

## Next slice

Before connecting CLOSE_REQUIRED to ck_net_iocp_tls_transport_graceful_close(), research and implement RFC 9112 §9.6 staged TCP shutdown/read-drain for unread or already-pipelined client bytes. Separately implement the real bounded application request registry/token issuer and production worker/Servlet response wiring, preserving process-coordinator registration/unregister and startup rollback ownership. Keep production listener admission disabled.

## Follow-up after workflow #1578

Workflow #1578 compiled both profiles and exposed a stale terminal request-bound flag after a close response. The terminal `response_drained()` path now clears `request_bound` along with `request_exposed` before setting `closing`. The exact-head UCRT64/OpenJDK 21 and CLANG64 ASan/UBSan rerun is pending.
