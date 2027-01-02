# Last work report

## Slice

Added deterministic managed TLS plaintext-event scheduling and WAIT_FAILED regressions to the existing iocp-tls-transport test executable.

- Scenario 13 sends a complete TLS request before entering the managed wait; the owner drains the already-queued plaintext, parses headers/completion, and the event is nonsignalled after the ring drains.
- Scenario 14 uses a one-shot CKARTA_TEST_BUILD hook exactly after NEED_INPUT and before WaitForSingleObject(). It sends two TLS plaintext fragments, waits until both have reached the transport ring, verifies the manual-reset event remains signalled, and checks that the next drain parses the request and resets the event.
- Scenario 15 verifies peer TLS close_notify wakes the owner with PEER_EOF and leaves the terminal event signalled.
- Scenario 16 verifies an abortive peer reset wakes the owner with TRANSPORT_ERROR and preserves a nonzero native transport error.
- Scenario 17 replaces the borrowed HANDLE with a deliberately invalid HANDLE to exercise the real WAIT_FAILED path; it requires WAIT_ERROR and ERROR_INVALID_HANDLE in both the returned error and owner.last_wait_error.
- The hook and fields are guarded by CKARTA_TEST_BUILD; no product API/ABI, timeout policy/default, body ceiling, or listener admission changed. No new executable or test target was added.

## Baseline and startup

- Branch: UCRT64-dev.
- Task-start HEAD: ac0719972260c1d4c0a36cede527ce299432dd3e; recursive tree: 292 entries, not truncated; no open PRs.
- Completed mandatory startup in order: WORKING_RULES, docs/WORK_PROMPT.txt, docs/DOCUMENT_MAP.md, docs/WORK_STATE.md; checked branches, recursive tree and exact-head CI; routed through the owner documents; read existing log/compile.log and log/sanitizer.log.
- Task-start baseline exact-head workflow #1526 / ID 53244225203 passed UCRT64/OpenJDK 21 and CLANG64 ASan/UBSan. This is prior-baseline evidence, not evidence for this new slice.
- The GitHub integration does not expose a local checkout or local working-tree state.

## Design and source review

- Inspected ck_net_iocp_tls_http_ingress_next_event_wait(), the inner parser/transport drain, ck_net_tls_transport_signal_locked(), the manual-reset event creation, read_plaintext() acknowledgement and the existing 12-scenario loopback harness.
- Verified from Microsoft Learn that a manual-reset event remains signalled until ResetEvent and that WAIT_FAILED requires immediate GetLastError() for extended error information. Official links are recorded in docs/REFERENCE_SOURCES.md.
- Re-read pinned Nginx 1.30.4 TLS handshake/event and HTTP request handling paths, and Tomcat 11.0.25 HTTP processor/finalization and endpoint shutdown paths. These are bounded lifecycle comparisons only; no event mechanism or code was copied. No Java/JNI/JVM behavior changed.

## Documentation

Updated CONNECTION_OWNERSHIP.md, EVENT_BACKEND.md, SECURITY_BASELINE.md, ERROR_STATE_MATRIX.md, BUILD_SYSTEM.md, REFERENCE_SOURCES.md, and WORK_STATE.md; appended WORK_LOG.md; replaced this report. DOCUMENT_MAP.md remains unchanged because document ownership/routing did not change.

## Verification

- Static review confirms the wait-window hook is compiled only under CKARTA_TEST_BUILD, is consumed once before the actual wait, and runs with no ingress/transport/connection/registry/coordinator lock held.
- Static review confirms WAIT_FAILED is followed immediately by GetLastError() in production code and the test checks the preserved error.
- Exact-head source/test commit `7b1cb135349784b61a2cafba965d9d1084a11231` passed workflow #1527 / ID 53245202211. UCRT64/OpenJDK 21: environment verification, Debug build/test, Release build and clean all succeeded; managed-owner markers 1–17 are present. CLANG64 ASan/UBSan: all 25 instrumented native/JNI integration tests passed (`CKARTA_CLANG64_ASAN_UBSAN_OK target=x86_64-w64-windows-gnu tests=25`). Updated `log/compile.log` and `log/sanitizer.log` from those exact job logs. This is hosted Windows CI, not a local MSYS2 run; leak detection disabled; TSan not run.
- No fuzz campaign, TSan run, Servlet 6.1 TCK, clean-machine deployment or reproducible benchmark is claimed.

## Remaining work

Continue the remaining gates in CONNECTION_OWNERSHIP.md: producer/read/reset contention beyond the deterministic schedules; absolute deadline and BODY acknowledgement/cancellation races; exactly-once decoded-byte retry/ack accounting; concurrent memory reservation and rollback; response-pending/pipelined ordering; and coordinator/event-loop quiescence.

Production response/status serialization, HTTP-to-Servlet request identity and BodySource lifetime, principal mapping/security routing, startup partial-failure rollback, complete process-memory accounting, Servlet 6.1 TCK, fuzz/resource-exhaustion, Windows concurrency diagnostics, clean-machine deployment and reproducible UCRT64 benchmarks remain unverified. Production listener admission remains blocked; session resumption/tickets remain disabled pending host-bound session identity.
