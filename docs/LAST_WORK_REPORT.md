# Ckarta implementation report — 2026-12-30

## Baseline

- Branch: UCRT64-dev.
- Live baseline before this slice: 673ac2790da2e73055da61f689eeb591393e1297.
- The earlier connection-generation adapter slice passed exact-commit Windows UCRT64 Actions run #1248 / ID 52741047657 at 8d7239569de134a4cc4c70d50eccd3e3d83d3d3a.
- Docs-only branch HEAD 673ac2790da2e73055da61f689eeb591393e1297 passed run #1249 / ID 52741866334. This is not evidence for the new source slice.
- Product remains a Windows x64 / MSYS2 UCRT64 JNI/software-completion smoke plus standalone IPv4 IOCP components. Production listener/worker dispatch is not wired into main().

## AssertionError investigation

The end-to-end AssertionError("injected end-to-end task Error") is intentional. The test helper submits a task that throws it; CkartaRuntime.executeTask() publishes the fatal Java-task completion through the registered native callback, then rethrows the same Error. The C integration harness verifies the fatal completion, request identity, absence of an ordinary request error, controlled shutdown and cleanup. The executor worker's uncaught-exception handler prints the rethrown stack trace. Do not swallow this Error or remove the fatal-path test.

## Implemented in this slice

- Added process-local ck_request_t.connection_generation and ck_request_init_http_for_connection(). The existing ck_request_init_http() remains for unbound requests. The descriptor version, JNI method descriptor, metadata wire format and Java ABI are unchanged.
- Added a value-only ck_net_request_identity_t (request ID, owner token and lifetime token). A request-associated SEND operation copies this tuple into its operation-owned record; retirement copies it into ck_net_io_result_t.
- Kept RECEIVE operations connection-scoped because a single receive can contain partial or multiple pipelined requests; assigning one request identity to the whole receive would be incorrect.
- Updated ck_net_http_output_submit() to require a RUNNING request associated with the same connection generation. It captures the tuple before publishing SUBMITTED. The final SEND result is consumed only if connection generation and all three request fields match.
- Expanded tests for unbound/bound request initialization, PENDING-request rejection, wrong connection-generation rejection, request-ID/owner-token/lifetime-token mismatch, retained result ownership and successful final release. Updated the low-level worker test to pass NULL identity for its connection-level SEND.

## Verification

- Source and documentation edits are prepared from fetched current branch contents and checked for unique replacement points.
- Exact-commit Windows UCRT64 runs #1250 and #1251 failed during test compilation because six connection-level SEND calls in tests/net/ck_iocp_listener_test.c still used the old API arity. Those calls were changed to pass NULL identity in 9ec763ad. Run #1252 then compiled the test and failed at link because the iocp-listener target did not include c/jni/ck_request.c and c/error/ck_error.c; scripts/build.sh now adds those real dependencies. No test/runtime assertion has yet run successfully for this slice; the follow-up exact-commit workflow remains pending.
- No local MSYS2 UCRT64, Windows compiler, Winsock runtime or Windows execution was available in this editing environment. No local build/test is claimed.

## Remaining boundaries

- The new tuple propagation is standalone SEND/HTTP-output adapter coverage. It is not a production connection/request registry, does not retain a live request object across I/O, and does not yet publish request lifecycle state from a production network worker.
- Production listener/worker lifecycle, connection registry, multi-connection HTTP dispatch, global network completion drain, HTTP response/status mapping, Servlet response facade, TLS, Servlet 6.1 TCK, fuzz/sanitizer, repeatable Windows benchmarks and clean-machine deployment remain pending.

## User-side verification

After syncing the exact commit, run make clean && make test && make release && make clean in MSYS2 UCRT64 with Windows JDK 21. The GitHub Windows UCRT64 workflow is also required as exact-commit CI evidence.
