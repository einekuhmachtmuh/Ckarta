# Ckarta implementation report — 2026-12-30

## Baseline and implementation commits

- Branch: `UCRT64-dev`.
- Pre-change verified base: `df9aa0982c3e31b57fdd96ccc419e18b5ddfe948`, Windows UCRT64 Actions run #1258 / ID `52755487910`.
- Registry source/test implementation: `373f2bab47f9044b7fc6ca46fac0c04a8294dcc7`.
- Ownership-state/document reconciliation: `e4dd3f39c59bf53209aaeb905b988bcce4744c9a`.
- Test invocation and generation-initialization correction: `3146ea69d867643d617f5e8092eb28a6f8b945ab`.

## Implementation

- Added `c/net/ck_iocp_connection_registry.[ch]`: fixed-capacity lookup, slot + process-wide monotonic 64-bit generation handles, runtime-admission-gated initialization/publication/acquisition, and explicit connection leases.
- Retirement transitions ACTIVE → RETIRING, rejects new leases, returns `ERROR_BUSY` while existing leases remain, then transfers the connection pointer after the leases are released. Existing leases may release after runtime admission closes.
- Registry lease counts protect borrowed connection-object access only. The connection owner remains responsible for pending OVERLAPPED records, socket buffers, outstanding operations and active result references.
- Added `tests/net/ck_iocp_connection_registry_test.c` covering capacity exhaustion, duplicate publication, lease pinning, stale handles after slot reuse, runtime shutdown admission and retirement after release.
- Added the registry source to the product build, compiled and invoked its test in the Debug test sequence, and updated CONNECTION_OWNERSHIP, EVENT_BACKEND, THREAD_MODEL, BUILD_SYSTEM, WORKING_TREE, WORK_STATE and WORK_LOG.

## Verification

- Exact source/test commit `3146ea69d867643d617f5e8092eb28a6f8b945ab` passed Windows UCRT64 Actions [run #1261 / ID 52758970815](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/52758970815). The workflow `head_sha` matched the tested commit.
- Environment verification, Debug Build and test, Release build, Clean and all post-job cleanup steps passed.
- `CKARTA_IOCP_CONNECTION_REGISTRY_OK` appeared exactly once in the job log. The HTTP input/output connection identity, request identity and SEND continuation markers each appeared once. Debug and Release `CKARTA_BUILD_OK` markers, PE mitigation flags `00000160`, and PE import-closure checks passed.
- The earlier run #1259 passed its workflow but only compiled the registry test; post-run read-back found the test was missing from the executable invocation list. That omission was fixed in the tested commit above. Run #1259 is not used as behavioral verification.
- No local MSYS2 UCRT64/Winsock execution is claimed; the exact-commit evidence is from the Windows UCRT64 GitHub Actions runner.

## Current boundary and remaining gates

The bounded registry is still an isolated foundation. Production `main()` does not start the network listener or worker pool, and the registry is not yet wired into AcceptEx completion or worker callbacks. Production receive → HTTP parser → request lifecycle, production request registry/publisher, response facade/status policy, global network completion drain, ordered process/JVM shutdown, TLS listener/handshake/data path, and Servlet routing/TCK remain pending.
