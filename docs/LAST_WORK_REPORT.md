# Ckarta implementation report — retryable IOCP consumer drain — 2026-12-31

## Branch and baseline

- Branch: `UCRT64-dev`.
- Starting HEAD: `93555dcfe83d883fffa419ce6db262a4c8906462`.
- Baseline Windows UCRT64 Actions run #1295 / ID `52787938896` passed on that exact starting HEAD; this does not verify the new drain changes.
- The user reports their latest local implementation tests pass. This is user-reported evidence; no local MSYS2 environment was used for this new source slice.

## Implementation

- Added consumer-level `ck_net_iocp_connection_consumer_drain()`. It is admitted only after runtime shutdown has closed new submissions and active submitters are zero.
- The drain permanently rejects new consumer publication/dequeue/waiters, signals the queue and active input events, discards queued-but-not-started leases, and initiates close for every active slot.
- It is nonblocking and retryable. `-ERROR_BUSY` indicates pending RECEIVE completion/callback, input waiter, body-span borrow or connection operation/result references. Callers must keep IOCP workers alive and retry; existing body borrowers may still acknowledge their spans. The API does not manage other consumers/listeners/dispatchers/workers or process/JVM lifecycle.
- Added loopback regressions for an event-blocked input waiter with a pending RECEIVE cancellation, a queued accepted lease that is drained without dequeue/WSARecv, and a borrowed body span that remains busy until `ack_body()` after shutdown starts. Markers: `CKARTA_IOCP_CONNECTION_CONSUMER_GLOBAL_DRAIN_OK` and `CKARTA_IOCP_CONNECTION_CONSUMER_DRAIN_BODY_ACK_OK`.
- Updated `EVENT_BACKEND.md`, `CONNECTION_OWNERSHIP.md`, `THREAD_MODEL.md`, `STARTUP_STATE_MACHINE.md`, `BUILD_SYSTEM.md`, `WORK_STATE.md`, `WORK_LOG.md`, and this report. No `main()` or production startup wiring was changed.

## Upstream gap review

- Nginx 1.30.4 pinned `src/os/unix/ngx_process_cycle.c`: graceful shutdown notifies workers before closing listening sockets; the process/signal mechanism is POSIX-specific and was not ported.
- Tomcat 11.0.25 pinned `NioEndpoint.stopInternal()` stops the acceptor, destroys the poller and waits on its stop latch before shutting down its executor; `unbind()` subsequently closes the server socket and releases endpoint resources. Only staged stop/quiescence was retained; the selector and Java executor topology was not ported.
- These are implementation references, not Ckarta correctness evidence. Ckarta correctness remains based on its own ownership contracts and Windows regression tests.

## Verification boundary

- The first source/test attempt `bbcc076edc1cdcf2597630f99b145f247a5c27b1` failed Debug tests in Actions run #1296 / ID `52791687718`: the test closed a client `SOCKET` after `ck_net_runtime_destroy()` had called `WSACleanup()`. The correction moves both test client closes before runtime teardown; the failed run is not counted as successful verification.
- Source/header/test/doc diff and readback for the correction: PENDING until commit.
- Exact-commit Windows UCRT64 Actions for the corrected HEAD: PENDING.
- No local MSYS2 UCRT64 build/test, sanitizer or fuzz run was performed in this environment.
- Even a passing loopback test verifies the specific consumer schedules only. It does not establish process-wide global network drain, production `main()` startup, all-owner teardown, TLS, Servlet dispatch or process/JVM shutdown ordering.
