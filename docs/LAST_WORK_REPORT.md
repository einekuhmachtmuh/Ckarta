# Ckarta implementation report — 2026-12-30

## Baseline

- Branch: `UCRT64-dev`.
- Base HEAD: `898b4f38c30970a2a1b1139ad6f8adc8bf145a2b` (`docs: record connection registry verification`).
- The base source/test commit `3146ea69d867643d617f5e8092eb28a6f8b945ab` passed Windows UCRT64 Actions run #1261 / ID `52758970815`.
- The base documentation HEAD `898b4f38c30970a2a1b1139ad6f8adc8bf145a2b` passed Windows UCRT64 Actions run #1262 / ID `52759420495`.
- The verified base already includes the bounded generation-protected connection registry and its standalone test; production registry/worker/HTTP integration remains pending.

## Scope and finding

This slice addresses the separate IOCP worker-pool startup/lifetime race identified in the current worker implementation and THREAD_MODEL's worker-lifetime rules. Previously, `ck_net_iocp_worker_main()` incremented `runtime->active_workers` only after the newly created thread entered its start routine. A thread created by `_beginthreadex` but not yet scheduled could therefore be unaccounted for while `ck_net_runtime_destroy()` checked the counters and closed the network IOCP.

## Changes

- Moved the active-worker lifetime reservation to the pool creator, before each `_beginthreadex`. The reservation is acquired while the runtime submission reservation remains active, so runtime teardown cannot interleave with pool setup.
- Added an Interlocked compare/exchange reservation helper that rejects negative or `LONG_MAX` counts rather than overflowing.
- A synchronous `_beginthreadex` failure rolls back only the reservation for that thread. A created worker releases its reservation once, at its final exit path, after its last runtime access.
- Added a `CKARTA_TEST_BUILD`-only start-gate entry point. The regression holds a newly created worker before its first runtime/IOCP read, verifies `active_workers == 1` and `ck_net_runtime_destroy() == -ERROR_BUSY`, then releases and joins the worker before successful runtime destruction.
- The existing two-worker AcceptEx loopback test now asserts both active-worker reservations are present immediately after pool start.
- Worker-pool stop now reads its first-error state after HANDLE/event cleanup, so a cleanup failure is not hidden by an earlier snapshot.
- Updated `THREAD_MODEL.md`, `EVENT_BACKEND.md`, `WORK_STATE.md`, and append-only `WORK_LOG.md`. No new files or document-map routes were needed.

## Verification

- Source inspection and change review were performed against the live base files.
- GitHub Windows UCRT64 workflow for the new source/test commit: PENDING.
- Local MSYS2 UCRT64, MinGW compile, Windows IOCP, and Winsock execution: NOT RUN in this environment.
- The base run #1261/#1262 results are historical baseline evidence only; they do not verify this change.

## Remaining boundary and next step

The reservation fix protects runtime lifetime while the standalone worker pool is being created and joined. It does not integrate the pool into `main()`, connect the connection registry to AcceptEx completion dispatch, implement production receive → HTTP parser → request dispatch, add the global network completion drain, or connect network shutdown to JVM/process shutdown. The next bounded slice remains production accept/connection publication through registry leases and worker dispatch, with connection-operation retirement kept separate from registry lease retirement.
