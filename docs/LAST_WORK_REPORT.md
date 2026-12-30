# Ckarta implementation report — 2026-12-30

## Branch and baseline

- Branch: `UCRT64-dev`.
- Base for this implementation: `5abf2925ace954f2b09a417b86fe736885305af2`.
- The worker-lifetime source/test commit `5abf2925ace954f2b09a417b86fe736885305af2` passed exact-commit Windows UCRT64 Actions run #1263 / ID `52762478279`: environment verification, Debug Build and test, Release build, Clean and post-job cleanup all succeeded; `CKARTA_IOCP_WORKER_LIFETIME_RESERVATION_OK` appeared once.
- Upstream-review methodology was committed in `d0b9a6c96c1606f94c407006a00949d3df596056`.
- Accept-dispatch implementation/corrections culminated in source/test commit `f8288e8c5f43f4d08229870c1ffbd21af0d92529`.

## Upstream-reference method

The core work rules now require a bounded Nginx/Tomcat reference-gap review before finalizing a substantial implementation plan, and exact OpenJDK/HotSpot source tracing for JVM/JNI-dependent behavior. Nginx 1.30.4 and Tomcat 11.0.25 are pinned implementation references, not normative authority or code to port blindly. The OpenJDK reference is the unsigned `jdk-21.0.13-ga` tag at commit `ba94eace682733f66e623c089bcafcf4a1b8e39c`; its existence does not prove byte identity with the CI Temurin binary. The source findings and limitations are recorded in `docs/REFERENCE_SOURCES.md` and `docs/OPENJDK_21U_SOURCE_AUDIT.md`.

## Implemented slice

- Added `c/net/ck_iocp_accept_dispatch.[ch]`. It borrows one initialized listener, a matching runtime and its bounded connection registry.
- It maintains at most one pending AcceptEx; worker dispatch retires the AcceptEx through the listener owner, creates the accepted connection owner, publishes it under a process-wide generation handle, and calls a notifier with the value-only handle. No raw connection pointer, SOCKET or OVERLAPPED is sent to the downstream queue.
- The notifier must be a bounded nonblocking enqueue. Its callback runs within runtime admission. A concurrent `ck_net_runtime_begin_shutdown()` therefore cannot return while an admitted notification is in progress. If admission closes before notification begins, the new registry handle is retired and the connection cleaned up. A successful accept observed after shutdown is closed rather than published.
- Notifier rejection triggers registry retirement and connection cleanup. If cleanup fails, one typed resource (socket, connection or registry handle) is retained for retry. The adapter fails closed on unexpected routing/identity errors.
- The dispatcher accepts a fallback callback for other operation kinds and foreign-listener ACCEPT completions. A shared IOCP with multiple listeners must provide the router; this adapter does not itself implement the production multi-listener router.
- Added `tests/net/ck_iocp_accept_dispatch_test.c` and wired product/test source selection and invocation in `scripts/build.sh`. Tests cover successful AcceptEx/registry handle publication, registry lease acquire/release, notifier rejection cleanup and deterministic shutdown-vs-publication ordering.
- Updated `WORK_STATE.md`, `WORK_LOG.md`, `LAST_WORK_REPORT.md`, `CONNECTION_OWNERSHIP.md`, `EVENT_BACKEND.md`, `THREAD_MODEL.md`, `BUILD_SYSTEM.md` and `WORKING_TREE.md`.

## Verification status

- Latest source/test head: `f8288e8c5f43f4d08229870c1ffbd21af0d92529`.
- Exact-commit Windows UCRT64 Actions verification for this source/test head: pending. Previous run #1269 targeted a superseded source head and is not counted.
- Local MSYS2 UCRT64, MinGW compilation, Windows loader, Winsock and IOCP execution: NOT RUN in this environment.
- The user's latest local log reports `CKARTA_IOCP_WORKER_LIFETIME_RESERVATION_OK`, `CKARTA_SMOKE_OK` and `CKARTA_BUILD_OK`, but no tested source SHA was supplied; it is user-reported evidence and does not verify the accept-dispatch code.

## Remaining boundary

This is a standalone AcceptEx → connection owner → generation registry → value-handle notification slice, not a production server. `main()` does not start the listener, dispatcher or worker pool. The next implementation gate is to add the downstream handle consumer, acquire/release leases, post WSARecv and connect the per-connection HTTP input adapter; only then can production request identity, response, Servlet and shutdown drain integration proceed. Global network completion drain, multi-listener routing, process/JVM shutdown integration, TLS, Servlet routing/TCK, sanitizer profile and clean-machine deployment remain pending.
