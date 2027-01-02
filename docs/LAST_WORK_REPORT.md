# Last work report

## Slice

Added two managed chunked-body quota boundary regressions to the existing `iocp-tls-transport` loopback executable:
- A cumulative over-limit request delivers and acknowledges a 3-byte BODY span, then rejects a following 2-byte span with 413 under a 4-byte ceiling before exposing that span.
- A four-byte chunked entity at the exact configured ceiling is accepted through BODY acknowledgement and MESSAGE_COMPLETE.

No production behavior, public configuration, timeout/body defaults, or executable target count changed.

## Baseline and startup

- Branch: `UCRT64-dev`.
- Session-start HEAD: `8c3d4bee437948ff8c25d47baf18842b983665ed`.
- Re-read `WORKING_RULES`, `docs/WORK_PROMPT.txt`, `docs/DOCUMENT_MAP.md`, `docs/WORK_STATE.md`, the current CONNECTION_OWNERSHIP/HTTP framing/thread/cancellation/security/build/reference owners, the relevant source and test, and the checked-in compile/sanitizer logs.
- Exact-head pre-slice workflow #1515 / ID 53236789180 passed on the session-start HEAD in UCRT64/OpenJDK 21 and CLANG64 ASan/UBSan. It is baseline evidence, not evidence for the new tests.
- Confirmed 292 recursive tree entries, no open PR, and that the GitHub integration does not expose a local checkout or local working-tree status.

## Implementation

- Replaced the prior single-span chunked 413 test with a 3-byte first span and a second 2-byte span. The first span is acknowledged; the second must cause cumulative 413 without being exposed.
- Added an exact-limit 4-byte chunked request acceptance case and invoked it as managed scenario 10.
- Reused the existing `tests/net/ck_iocp_tls_transport_test.c` executable; no new target.
- Updated the canonical `CONNECTION_OWNERSHIP.md`, `HTTP_FRAMING_POLICY.md` and the `BUILD_SYSTEM.md` test inventory. Updated `WORK_STATE.md` and appended this slice to `WORK_LOG.md`. `DOCUMENT_MAP.md` is unchanged because ownership and routes did not change.

## Verification

- Static source-path review confirmed `ck_http_input_feed()` exposes borrowed BODY spans, `ck_http_input_ack_body()` advances the input-consumed prefix, and `ck_http_chunked_feed()` maintains cumulative `total_decoded` across chunk boundaries. The managed ingress compares that cumulative count to the caller's ceiling before exposing a BODY event.
- Exact-head CI for this source/test commit is pending at this report revision. No local MSYS2 UCRT64 or CLANG64 compile/test is claimed.
- The checked-in `log/sanitizer.log` contains a prior 25-test ASan/UBSan run with the existing nine scenario markers; it does not contain the newly added scenario 10 and is not evidence that the new scenario passed.

## Remaining work

- Finish the remaining pre-admission component regression gates in `CONNECTION_OWNERSHIP.md`: manual-reset event schedules/WAIT_FAILED injection, deadline races, integer-boundary Content-Length and retry/ack accounting, memory reservation concurrency/rollback, response-pending/pipeline ordering, and coordinator/event-loop quiescence.
- Production response/status serialization (current 408/413 values remain event/status outcomes), HTTP-to-Servlet request identity and BodySource lifetime, principal mapping/security routing, startup partial-failure rollback, complete process-memory accounting, Servlet 6.1 TCK, fuzz/resource-exhaustion, a suitable Windows concurrency diagnostic, clean-machine deployment and reproducible UCRT64 benchmarks remain unverified gates.
- Production listener admission remains blocked. Session resumption/tickets remain disabled pending host-bound session identity.
