# Ckarta implementation report — 2026-12-30

## Baseline

- Branch: `UCRT64-dev`.
- Base HEAD: `df9aa0982c3e31b57fdd96ccc419e18b5ddfe948`.
- The previous branch HEAD passed Windows UCRT64 Actions run #1258 / ID `52755487910`; that run predates the connection-registry source and test added in this session.
- User-supplied local output reports successful UCRT64 smoke/build and includes HTTP adapter identity/continuation, Servlet/JNI and cleanup markers. The exact command, tested SHA and toolchain patch versions were not supplied, so it remains user-reported evidence.

## Scope

Implement the first bounded foundation for the pending production listener/worker integration: a generation-protected connection registry with explicit leases and retirement. Do not claim that this completes production HTTP dispatch.

## Changes

- Added `c/net/ck_iocp_connection_registry.h` and `.c`.
- Handles contain a slot index plus a process-wide monotonic 64-bit generation. The generation counter is not reset when a registry is destroyed; generation allocation stops before signed wrap.
- Publication and acquisition enter runtime admission. Acquired leases pin connection-object access. Retirement rejects new acquisition and returns `ERROR_BUSY` until existing leases are released; successful retirement transfers the connection pointer exactly once.
- Existing leases may release after runtime admission closes. Registry leases do not replace the connection owner's outstanding-operation/result counters or global IOCP completion drain.
- Added `tests/net/ck_iocp_connection_registry_test.c` and wired the test plus product source into `scripts/build.sh`.
- Updated CONNECTION_OWNERSHIP, EVENT_BACKEND, THREAD_MODEL, BUILD_SYSTEM, WORKING_TREE, WORK_STATE and WORK_LOG.

## Verification

- Source and documentation edits are committed atomically from the verified base HEAD.
- Exact-commit Windows UCRT64 Actions is pending. This environment cannot execute MSYS2 UCRT64, Winsock or the Windows JDK; no compile/test result is claimed here.
- The new unit test uses initialized runtime state and lightweight connection-owner fixtures to isolate registry semantics. It does not exercise real sockets, concurrent IOCP dispatch, or production runtime wiring.

## Remaining gates

- Verify this exact commit with Windows UCRT64 environment verification, Debug tests, Release build, Clean and post-job cleanup.
- Wire registry publication/leases into AcceptEx completion and production worker dispatch.
- Implement production receive → HTTP parser → request lifecycle and request registry/publisher.
- Keep global network completion drain, ordered process/JVM shutdown, response semantics/facade, TLS listener/handshake and Servlet routing/TCK as separate gates.
