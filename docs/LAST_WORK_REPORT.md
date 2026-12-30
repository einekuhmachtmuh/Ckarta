# Ckarta implementation report — active-owner IOCP shutdown regression — 2026-12-31

## Branch and verified baseline

- Branch: `UCRT64-dev`.
- Session starting HEAD: `3c15128dfe8d864ef65f266935fbb546f7a4ad83`.
- The process-level coordinator implementation and its original queued-lease test passed exact-commit Windows UCRT64 Actions run [#1300 / ID 52800469454](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/52800469454); workflow `head_sha` matched. Environment verification, Debug Build/test, Release build, Clean and all post-job steps passed.

## Implementation

- Extended `tests/net/ck_iocp_network_shutdown_test.c` to cover three concurrent shutdown ownership states on one two-listener/two-worker stack: a borrowed HTTP POST body span, a second connection with its first WSARecv pending, and a third connection lease still queued.
- The test requires coordinator retries to return `-ERROR_BUSY` while these owners remain; it checks that acceptors are drained, the queued item is discarded, and both IOCP worker reservations remain live. It then acknowledges the existing body span after drain starts, closes client-side sockets before runtime `WSACleanup`, and retries until RECEIVE cancellation and dependency-ordered teardown complete.
- Added marker `CKARTA_IOCP_NETWORK_SHUTDOWN_ACTIVE_DRAIN_RETRY_OK`; retained `CKARTA_IOCP_NETWORK_SHUTDOWN_GLOBAL_DRAIN_OK`.
- Source/test commit: [`dbe5fec354024eca0a00adbef770cf80f0135bc3`](https://github.com/einekuhmachtmuh/Ckarta/commit/dbe5fec354024eca0a00adbef770cf80f0135bc3). No production source or build wiring changed.

## Verification status

- Exact-commit Windows UCRT64 Actions run [#1301 / ID 52862322927](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/52862322927) was in progress at report creation. Its `head_sha` matched the source/test commit; UCRT64/JDK environment verification passed; `Build and test` was still running. Final result: **PENDING** until the workflow and job steps/logs are read back.
- No local MSYS2 UCRT64/Windows build or test, sanitizer, or fuzz run was performed in this environment. User-reported previous local tests are not attributed to this new commit.
- The original process-level coordinator exact-commit run #1300 is verified; run #1301 is a separate extended regression and must not inherit #1300 result.

## Remaining boundaries and next step

- The coordinator remains a standalone owner for an already initialized IOCP stack. Production `main()` does not start listeners/workers or invoke the coordinator.
- Do not wire a plaintext listener into production startup: the project contract requires the default listener to use TLS, while TLS listener/handshake/data path is not implemented. The current config supports `class_path` only; listener/TLS directives remain design candidates rather than a committed public config API.
- Next implementation gate: complete a Windows-native OpenSSL TLS data path and its handshake/close/cancellation/lifetime tests; only then finalize listener configuration and production startup/rollback wiring. HTTP response routing, request registry, Servlet dispatch/TCK and Java/JVM shutdown coordination remain separate gates.