# Ckarta implementation report — retryable IOCP consumer drain — 2026-12-31

## Branch and baseline

- Branch: `UCRT64-dev`.
- Starting HEAD: `93555dcfe83d883fffa419ce6db262a4c8906462`.
- Baseline Windows UCRT64 Actions run #1295 / ID `52787938896` passed on that exact starting HEAD; this does not verify the new drain slice.

## Implementation

- Added consumer-level `ck_net_iocp_connection_consumer_drain()`. It is callable only after runtime shutdown has closed submission admission and active submitters are zero.
- The drain rejects new consumer publication/dequeue/waiters, signals the queue and active input events, discards queued-but-not-started leases, and initiates close on each active slot. It is nonblocking and retryable; `-ERROR_BUSY` means pending RECEIVE completion/callback, input waiter, body-span borrow, or connection operation/result reference remains. Keep IOCP workers running while retrying; existing body borrowers may still call `ack_body()`.
- `consumer_destroy()` now rejects while a drain invocation is in progress.
- Added loopback coverage for (1) pending RECEIVE cancellation with an event-blocked input waiter, (2) an accepted queued lease not yet dequeued/posted to WSARecv, and (3) an outstanding borrowed body span that holds drain busy until `ack_body()` after shutdown begins. Markers: `CKARTA_IOCP_CONNECTION_CONSUMER_GLOBAL_DRAIN_OK` and `CKARTA_IOCP_CONNECTION_CONSUMER_DRAIN_BODY_ACK_OK`.
- Updated `EVENT_BACKEND.md`, `CONNECTION_OWNERSHIP.md`, `THREAD_MODEL.md`, `STARTUP_STATE_MACHINE.md`, `BUILD_SYSTEM.md`, `WORK_STATE.md`, `WORK_LOG.md`, and this report. No `main()` or production-startup wiring was changed.

## CI findings and final verification

- Run #1296 / ID `52791687718` on source/test commit `bbcc076edc1cdcf2597630f99b145f247a5c27b1` failed Debug tests at `closesocket(client) == 0` (test line 315). The test closed its client socket after the teardown helper had called `ck_net_runtime_destroy()` and `WSACleanup()`.
- Run #1297 / ID `52792067301` on `bec9ca23ca63150ecfdfa7d7de20135356d8b1e8` repeated that same failure. These runs are recorded as failures and not counted as passes.
- Corrected source/test commit `096c829786a6f02ccf2bb1122b25db411e744d88` moves the client closes in both new drain tests before runtime destruction. Exact-commit Windows UCRT64 Actions [run #1298 / ID 52792536324](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/52792536324) completed successfully with matching `head_sha`. UCRT64/JDK setup, Debug Build and test, Release build, Clean and every post-job cleanup step passed.
- The two new drain markers and existing consumer, accept-dispatch and worker-lifetime markers appeared once. Debug and Release build markers and PE import-closure/mitigation audits passed.

## Upstream gap review

- Nginx 1.30.4 pinned `src/os/unix/ngx_process_cycle.c`: graceful shutdown notifies workers before closing listening sockets; the process/signal mechanism is POSIX-specific and was not ported.
- Tomcat 11.0.25 pinned `NioEndpoint.stopInternal()` stops the acceptor, destroys the poller and waits on its stop latch before executor shutdown; `unbind()` subsequently closes the server socket and releases endpoint resources. Only staged stop/quiescence was retained; selector and Java executor topology were not ported.
- These are implementation references, not Ckarta correctness evidence.

## Remaining boundary

- `ck_net_iocp_connection_consumer_drain()` drains one consumer only. It does not stop all listeners/dispatchers, close every process-owned endpoint, validate all runtime-wide counters, stop/join the worker pool, destroy the router/registry/runtime, or handle unknown-ACCEPT-route fatal recovery.
- `main()` remains unwired. The process-level network coordinator, global all-owner completion drain, request/Servlet pipeline, TLS data path and process/JVM shutdown ordering remain pending.
- No local MSYS2 UCRT64 build/test, sanitizer or fuzz run was performed in this environment. The GitHub Actions run covers the checked-in Windows test schedules; it does not establish exhaustive scheduling coverage or complete global shutdown correctness.
