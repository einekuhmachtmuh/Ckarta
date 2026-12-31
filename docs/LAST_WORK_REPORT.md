# Last work report

## Slice

Security-review reassessment and HTTP request-framing / response-transaction correction on `UCRT64-dev`.

## Baseline and mandatory startup

- Followed the complete startup order in root `WORKING_RULES`: `WORK_PROMPT.txt`, `DOCUMENT_MAP.md`, `WORK_STATE.md`, then live branch, HEAD, tree, relevant branches/PRs and CI; selected canonical owners using DOCUMENT_MAP; incrementally reviewed RFC 9112, security/advisory and lifetime risks; completed the bounded Nginx/Tomcat upstream-reference review required by PROJECT_CONTRACTS §21.
- Baseline branch/HEAD: `UCRT64-dev` / `12d2ba21554129aa009e2bf5064981b541536341`. No open PR was found. The exact-head Windows x64 MSYS2 UCRT64 + OpenJDK 21 workflow #1395 / ID 53008954052 passed before this slice: https://github.com/einekuhmachtmuh/Ckarta/actions/runs/53008954052 . Environment verification, Debug build/test, Release build and clean succeeded. This is parent-baseline evidence only.
- The assessed file `sr28Lucas_advice.md` has blob SHA `45185af8c5fce3d3f2fbd7082338ad9c7645b5f7` and states baseline `5096d78`; it is not treated as a current issue tracker.

## Assessment

Confirmed current defects at the baseline:
1. The parser retained `Connection: close` for no-body and Content-Length requests but hard-coded zero for chunked requests.
2. The chunked trailer counter could accept the LF that took aggregate trailer bytes beyond the configured maximum.
3. The response transaction accepted non-empty bodies for bodyless status codes and serialized Content-Length without status-specific semantics.
4. The duplicate IP address configuration fixture was run after its configuration object had been destroyed, so the test did not reach duplicate parsing.

Qualified or rejected report claims:
- The later parser validates the reported Host port cases; rejection of versionless HTTP/0.9 is an intentional product policy.
- The TLS IP-ID textual value is checked during SSL_CTX preparation before JVM bootstrap; earlier config-time syntax rejection is a diagnostic improvement, not a demonstrated verification bypass.
- Full leftmost-label wildcard certificate matching is an explicit project contract; partial-label wildcard/CN fallback behavior remains restricted.
- Completion queue destruction requires external publisher stop/join and API exclusion; close notification failure leaves a retryable object and destroy retains resources on failure. This is not an unconditional UAF/permanent deadlock.
- Router destruction requires external worker/API quiescence. Its lock/scanning costs and registry/consumer O(N) scans are performance issues, not demonstrated vulnerabilities.
- The consumer notifier's try-lock can return `ERROR_BUSY`, and the accept dispatcher then retires the accepted connection. This remains an unresolved component-level availability risk pending a safe bounded deferral/backpressure design and explicit Windows concurrency schedule.
- TLS destroy/pump limits, JNI shared-lock duration and stack use, Servlet ByteBuffer behavior, AsyncContext timeout/listener gaps, NativeRequest non-zero position handling, config dump/NUL behavior, generation overflow, TLS 1.2 cipher policy, PE dependency closure, CI action pinning and tracked compile log remain independent review/hardening tasks. They are not claimed fixed by this slice.
- The production executable still does not start the standalone network stack; this is accurately recorded as an integration gate, not as evidence that the standalone components do not exist.

## Implementation

Source/test commit: `95f05ddc4189603747b3d5121084543a126e0ce1`.

- `c/http/ck_http_parser.c`: preserve parsed `Connection: close` when request body mode is chunked.
- `tests/http/ck_http_parser_test.c`: add chunked + close parser regression.
- `c/http/ck_http_chunked.c`: check the aggregate trailer-byte limit before consuming the LF octet of each CRLF.
- `tests/http/ck_http_chunked_test.c`: test exactly 16,384 trailer-section octets (accepted) and 16,385 octets (rejected); this includes field-line and terminal CRLF octets.
- `c/output/ck_http_response.c`: reject body writes for 204, 205 and 304; prohibit Content-Length for 204; omit automatic Content-Length for 304; preserve a caller-supplied 304 length as hypothetical-200 representation metadata; explicitly delimit empty 205 with Content-Length zero. Non-empty writes fail the transaction.
- `tests/output/ck_http_response_test.c`: cover body rejection, status/Content-Length ordering, 204 serialization, 205 empty serialization, 304 no-default-length and explicit representation-length handling.
- `tests/config_load_test.c`: run duplicate-IP directive fixture before destroying the initialized config and assert rollback to its previous snapshot.

## Protocol and upstream review

- RFC 9112 §6.3 governs HTTP/1.1 message-body length and bodyless response delimitation.
- RFC 9110 §8.6 prohibits Content-Length on 1xx and 204 and permits it on 304 only when it equals the selected representation's length that would have been sent in a 200 response.
- RFC 9110 §15.3.6 requires 205 to generate no content; Ckarta uses Content-Length zero to delimit that empty response.
- Pinned Nginx 1.30.4: `ngx_http_process_connection()`, `ngx_http_parse_chunked()`, and `ngx_http_header_filter()`. Nginx keeps Connection state independent of framing, bounds chunked parsing and handles 204/304 header metadata according to HTTP semantics.
- Pinned Tomcat 11.0.25: `ChunkedInputFilter` trailer processing and `Http11Processor.prepareResponse()`. Tomcat uses a void output filter for 204/205/304, sets 205 length zero, and separately handles HEAD.
- These sources are comparative evidence, not normative authority; no upstream implementation was copied. Full commit-pinned URLs and comparison scope are in `REFERENCE_SOURCES.md`.
- No Java/JNI source changed, so OpenJDK/HotSpot implementation tracing was not applicable. Nginx advisories were treated as regression prompts only; no Ckarta exposure was inferred from an upstream CVE.

## Documentation and ownership

- Updated `HTTP_FRAMING_POLICY.md`, `HTTP_RESPONSE_STATE.md`, `SECURITY_BASELINE.md`, `REFERENCE_SOURCES.md`, `WORK_STATE.md`, appended `WORK_LOG.md`, and replaced this report.
- `DOCUMENT_MAP.md` remains unchanged because document ownership and task routing did not move. `BUILD_SYSTEM.md` remains unchanged because the existing test binaries/commands were extended in place.
- `sr28Lucas_advice.md` remains unchanged as historical review input; the accepted security disposition is summarized in SECURITY_BASELINE §17.

## Verification and limitations

- Parent baseline workflow #1395 passed; it predates the source changes and is not verification for this slice.
- Source/test commit `95f05ddc4189603747b3d5121084543a126e0ce1` passed exact-head Windows x64 MSYS2 UCRT64 + OpenJDK 21 workflow [#1396 / ID 53011552612](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/53011552612). Environment/JDK verification, Debug build/test, Release build, Debug/Release PE import-closure and mitigation checks, clean and post-job cleanup all succeeded. Logs include `CKARTA_CONFIG_LOAD_TRANSACTION_OK`, `CKARTA_TLS_ENGINE_TEST_OK`, `CKARTA_SMOKE_OK`, and Debug/Release `CKARTA_BUILD_OK`.
- Documentation-integrated HEAD `f23d45ab546a01265e38223ffb3619226dcb2a8c` also passed exact-head Windows x64 MSYS2 UCRT64 + OpenJDK 21 workflow [#1397 / ID 53011746135](https://github.com/einekuhmachtmuh/Ckarta), including environment/JDK verification, Debug build/test, Release build, PE import-closure/mitigation checks, clean and post-job cleanup.
- This environment has no local MSYS2 UCRT64 toolchain/runtime and no working local clone, so no local product build/test, sanitizer run, fuzz campaign, TSan run, Servlet TCK or workload benchmark is claimed.
- The security reassessment is bounded, not an exhaustive penetration test. Production listener/request dispatch, application response mapping, connection close/reuse, Servlet facade, HEAD handling and the accepted-socket contention gate remain pending.

## Next gate

The implemented HTTP/security slice is exact-head CI-verified. The next implementation slice must first resolve the accepted-socket availability risk at the consumer notifier's `ERROR_BUSY` path, with a bounded ownership-safe deferral/backpressure design and explicit concurrency/shutdown schedules. Production HTTP dispatch and connection reuse/close policy, request-aware HEAD/304 representation handling, response mapping and Servlet integration remain separate gates. Do not infer production readiness from these component-level tests.
