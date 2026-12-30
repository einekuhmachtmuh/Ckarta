# Ckarta implementation report — 2026-12-30

## Baseline and source change

- Branch: `UCRT64-dev`.
- Registry implementation commit: `373f2bab47f9044b7fc6ca46fac0c04a8294dcc7`.
- Follow-up documentation reconciliation: `e4dd3f39c59bf53209aaeb905b988bcce4744c9a`.
- Previous verified baseline: Windows UCRT64 Actions run #1258 / ID `52755487910`.

## Implementation

- Added `c/net/ck_iocp_connection_registry.[ch]`: fixed-capacity lookup, slot + process-wide monotonic 64-bit generation handles, runtime-admission-gated initialization/publication/acquisition, and explicit connection leases.
- Retirement transitions ACTIVE → RETIRING, rejects new leases, returns `ERROR_BUSY` while existing leases remain, then transfers the connection pointer once they are released. Existing leases may release after runtime admission closes.
- Registry lease counts protect borrowed connection-object access only. The connection owner remains responsible for pending OVERLAPPED records, socket buffers, outstanding operations and active result references.
- Added `tests/net/ck_iocp_connection_registry_test.c` for capacity exhaustion, duplicate publication, lease pinning, stale handles after slot reuse, runtime shutdown admission and retirement after release.
- Updated the canonical build source/test configuration and CONNECTION_OWNERSHIP, EVENT_BACKEND, THREAD_MODEL, BUILD_SYSTEM, WORKING_TREE, WORK_STATE and WORK_LOG.

## Verification and correction

- Exact Actions run #1259 / ID `52758495808` tested source commit `373f2bab47f9044b7fc6ca46fac0c04a8294dcc7`; environment verification, Debug Build and test, Release build, Clean and post-job cleanup all passed.
- Read-back of the build script and job log found that the registry test executable was compiled but not invoked. Its test marker `CKARTA_IOCP_CONNECTION_REGISTRY_OK` was absent. Thus #1259 verifies compilation and the rest of the workflow, **not** the registry test assertions.
- The follow-up adds the omitted executable invocation and initializes the generation output variable before use. Exact-commit Windows UCRT64 verification is pending.
- No local MSYS2 UCRT64/Winsock execution is claimed.

## Remaining gates

- Verify the corrected exact commit with the full Windows UCRT64 workflow and confirm the registry marker appears once.
- Wire registry publication/leases into AcceptEx completion and production worker dispatch.
- Implement production receive → HTTP parser → request lifecycle and request registry/publisher.
- Keep global network completion drain, ordered process/JVM shutdown, response semantics/facade, TLS listener/handshake and Servlet routing/TCK as separate gates.
