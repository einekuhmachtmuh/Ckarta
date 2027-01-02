# Last work report

## Result

Implemented and hosted-CI-verified a bounded HTTP response-transaction slice on `UCRT64-dev`: HEAD finalization preserves a known selected-representation length, omits Content-Length when its length is unknown, exposes zero body length so copy adapters do not append staged HEAD bytes, and serializes caller-side close intent without mutating the transaction.

The next request-bound TLS response adapter is not yet implemented. Source inspection found a concrete request-provenance gap; its bridge contract and tests are now recorded in the canonical documents rather than introducing an unverified partial API.

## Source and tests

- `c/output/ck_http_response.h` / `.c`: added `ck_http_response_finish_head()` and `ck_http_response_serialize_headers_with_close()`, plus `head_response` transaction state. HEAD length is explicit or derived from non-empty staged representation bytes; unknown length is omitted; explicit zero denotes a known-empty representation; finalization sets public body length to zero while retaining fixed internal staging storage. The close override accepts only 0/1 and combines caller/response intent without mutation. The old serializer remains a compatibility wrapper.
- `tests/output/ck_http_response_test.c`: covers explicit/derived/unknown HEAD length, explicit zero, body-length suppression, mismatch failure, 204/205/304 metadata and close-override behavior. The existing `scripts/build.sh` registers `http-response`, and its test runner executes `http-response.exe` from `make test`.
- Existing plaintext `c/net/ck_iocp_http_output.c` reads body length through `ck_http_response_body_length()`, so after HEAD finalization it does not copy staged bytes. TLS-owned connections must not use this plaintext adapter.

## Hosted verification

Exact-source workflow #1558 / ID `53277074818` for implementation commit `69d4f57697890998ef8fe7c79ce543b7fb8614f2` passed:

- UCRT64/OpenJDK 21: `make test` (including `http-response.exe`), Release build and clean succeeded.
- CLANG64 ASan/UBSan: success with `CKARTA_CLANG64_ASAN_UBSAN_OK target=x86_64-w64-windows-gnu tests=25`.

Later comment/documentation-only workflows #1559 / IDs `53277178768`, #1560 / `53277383976`, #1561 / `53277522298` and exact-current-head #1562 / `53277645061` also completed successfully. No executable C statement or test assertion changed after the source/test commit covered by #1558.

No local MSYS2/UCRT64 command was run; hosted CI is not a local checkout test. No unobserved output was written to `log/compile.log` or `log/sanitizer.log`.

## Request provenance research and next implementation boundary

Managed `REQUEST_HEADERS` exposes a borrowed pointer to the ingress owner's inline `owner->input.request`. On permitted keep-alive, `response_drained()` calls `ck_http_input_next_request()`, which clears/reinitializes the input and reuses the same request address. Pointer equality therefore cannot distinguish consecutive pipelined requests. `ck_request_init_http_for_connection()` copies parsed metadata and connection generation, but `ck_request_t` has no per-ingress request sequence; the application request/owner/lifetime tuple is not currently minted by managed ingress. The existing standalone egress loopback proves request-to-SEND correlation, not exact managed parser provenance.

The next source slice is a stateless network/request binding bridge. It must obtain the current parsed request internally, validate a managed response-pending request with no outstanding BODY borrow and an OPEN active transport lease, initialize the caller-owned `ck_request_t`, and stamp a nonzero monotonic per-ingress request sequence into a C-only request field. Request stays PENDING for normal dispatch. The response adapter later validates sequence, connection generation and request/owner/lifetime identity together. The sequence must not wrap; fail closed on exhaustion. Never retain the parser pointer or `ck_request_t *`; caller-supplied arbitrary parsed pointers/sequences are not accepted. Any body pointer must be independently owned and live across its descriptor/Java borrow lifetime.

The plan and test requirements are recorded in `WORK_STATE.md`, `HTTP_RESPONSE_STATE.md`, `REQUEST_HANDOFF.md`, `CONNECTION_OWNERSHIP.md` and `JNI_ABI.md`. `DOCUMENT_MAP.md` remains unchanged because no new owner/domain was introduced.

## Remaining integration gates

After the binding bridge: implement one response owner per managed ingress connection with bounded immutable serialized storage; drive TLS WANT retry and exact fence lifecycle; call `response_drained()` exactly once only after the matching fence drains; add two pipelined requests/two client-decrypted responses in order; and cover HEAD/204/205/304, close convergence, cancellation and terminal SEND errors. Decide/test staged TCP close/read-drain for unread pipelined bytes before production close-after-response. Managed 408/413 remain close-without-response. Production listener admission remains disabled. Servlet 6.1 TCK, fuzzing, TSan, clean-machine deployment and benchmarks are not claimed.
