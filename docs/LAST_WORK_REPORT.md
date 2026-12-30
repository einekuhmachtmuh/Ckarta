# Ckarta implementation report — 2026-12-30

## Branch and exact verification

- Branch: `UCRT64-dev`.
- Latest source/test commit: `b20a25dceb234ce93440b7b8686d9a881d0539a6`.
- Exact source/test commit passed Windows UCRT64 Actions run #1273 / ID `52768628070`; workflow `head_sha` matched. Environment verification, Debug Build and test, Release build, Clean and every post-job cleanup step succeeded.
- The tested job log contains each of these exactly once: `CKARTA_IOCP_ACCEPT_REGISTRY_DISPATCH_OK`, `CKARTA_IOCP_ACCEPT_DISPATCH_REJECTION_CLEANUP_OK`, `CKARTA_IOCP_ACCEPT_SHUTDOWN_PUBLICATION_GATE_OK`, and `CKARTA_IOCP_WORKER_LIFETIME_RESERVATION_OK`.
- Documentation HEAD `f13ec41bb383f0ceef69a9b810a60a947dbbb40c` also passed Windows UCRT64 Actions run #1274 / ID `52768775588`; Debug Build and test, Release build, Clean and all post-job cleanup succeeded. No source/test changes were made after the run-1273 source commit.
- Previous worker-lifetime reservation commit `5abf2925ace954f2b09a417b86fe736885305af2` passed run #1263 / ID `52762478279`.

## Upstream-reference method

The core work rules require a bounded Nginx/Tomcat reference-gap review before finalizing a substantial implementation plan, and exact OpenJDK/HotSpot source tracing for JVM/JNI-dependent behavior. Nginx 1.30.4 and Tomcat 11.0.25 are pinned implementation references, not normative authority or code to port blindly. The OpenJDK reference is the unsigned `jdk-21.0.13-ga` tag at commit `ba94eace682733f66e623c089bcafcf4a1b8e39c`; its existence does not prove byte identity with the CI Temurin binary. Details and evidence boundaries are recorded in `docs/REFERENCE_SOURCES.md` and `docs/OPENJDK_21U_SOURCE_AUDIT.md`.

## Implemented slice

- Added `c/net/ck_iocp_accept_dispatch.[ch]`. It borrows one initialized listener, a matching runtime and its bounded connection registry.
- It maintains at most one pending AcceptEx; worker dispatch retires the AcceptEx through the listener owner, creates the accepted connection owner, publishes it under a process-wide generation handle, and calls a notifier with only the value handle. No raw connection pointer, SOCKET or OVERLAPPED is sent to the downstream queue.
- The notifier must be a bounded nonblocking enqueue. It runs within runtime admission. A concurrent `ck_net_runtime_begin_shutdown()` cannot return while an admitted notification is in progress. If admission closes before notification begins, the new registry handle is retired and its connection cleaned up. A successful accept observed after shutdown is closed rather than published.
- Notifier rejection triggers registry retirement and connection cleanup. If cleanup fails, one typed resource (socket, connection or registry handle) is retained for retry. The adapter fails closed on unexpected routing/identity errors.
- The dispatcher accepts a fallback callback for other operation kinds and foreign-listener ACCEPT completions. A shared IOCP with multiple listeners must provide the router; this adapter does not implement production multi-listener routing.
- Added `tests/net/ck_iocp_accept_dispatch_test.c` and wired product/test source selection and invocation in `scripts/build.sh`. Tests cover successful AcceptEx/registry handle publication, lease acquisition/release before shutdown, notifier rejection cleanup, and deterministic shutdown-vs-publication ordering.
- Updated `WORKING_RULES`, `docs/WORK_PROMPT.txt`, `docs/rules/PROJECT_CONTRACTS.md`, `docs/REFERENCE_SOURCES.md`, `docs/OPENJDK_21U_SOURCE_AUDIT.md`, `WORK_STATE.md`, `WORK_LOG.md`, `LAST_WORK_REPORT.md`, `CONNECTION_OWNERSHIP.md`, `EVENT_BACKEND.md`, `THREAD_MODEL.md`, `BUILD_SYSTEM.md` and `WORKING_TREE.md`.

## CI failure history and corrections

- Run #1267 (`de5d91c`) and run #1272 (`e72c234`) reached the loopback assertions but failed on the same test-contract error: a helper attempted to acquire a new registry lease after `ck_net_runtime_begin_shutdown()`. Registry acquire correctly rejects new leases after shutdown. The success path now performs lease acquire/release before shutdown; teardown retires the existing handle without acquiring a new lease.
- Run #1268 (`d1014ee`) found an implicit `_beginthreadex` declaration and an unused local under `-Werror`; `<process.h>` was added and the unused variable was removed in later commits. Run #1269 (`f8288e8`) still failed on that unused local; those strict-build failures were corrected before run #1273.
- The failed runs are retained as failed evidence and are not counted as passes.

## Remaining implementation boundary

This is a standalone AcceptEx → connection owner → generation registry → value-handle notification slice, not a production server. `main()` does not start the listener, dispatcher or worker pool. The next implementation gate is a downstream handle consumer that acquires/releases leases, owns a per-connection HTTP input context, posts WSARecv and routes RECEIVE completions to `ck_net_http_input`. Production request identity, response/Servlet bridge, multi-listener routing, global network completion drain, process/JVM shutdown integration, TLS, Servlet routing/TCK, sanitizer profile and clean-machine deployment remain pending.

## Local execution status

No local MSYS2 UCRT64, MinGW compilation, Windows loader, Winsock or IOCP execution was performed in this environment. The user's supplied log is user-reported evidence and had no tested source SHA; it is not used as exact-commit verification.
