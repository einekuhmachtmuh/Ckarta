# Ckarta implementation report — 2026-12-30

## Baseline

- Branch: `UCRT64-dev`.
- Live baseline: `a6cef013248c902c9a1dc29aa84f3b02e4b3d82f`.
- Current product remains a Windows x64 / MSYS2 UCRT64 JNI/software-completion smoke target with standalone IPv4 IOCP listener, connection owner, worker pool and HTTP adapters. Production listener/worker dispatch is not wired into `main()`.

## Release optimization decision

- Reviewed `scripts/build.sh`, `docs/BUILD_SYSTEM.md`, `docs/rules/PROJECT_CONTRACTS.md` and `docs/CODE_SIMPLICITY_AND_PERFORMANCE.md`.
- Kept Release at `-O2 -DNDEBUG`. `-O3` is accepted by GCC but project policy requires representative workload/benchmark evidence before a more aggressive compiler option is adopted. The current smoke target has no representative end-to-end production workload or reproducible UCRT64 O2/O3 benchmark. No unmeasured optimization-level change was made.
- Existing `-fstack-protector-strong`, ASLR, HIGH_ENTROPY_VA, NX and PE import audit remain unchanged. Neither `-O2` nor `-O3` is treated as a security mitigation.

## Implemented test slice

- Expanded `tests/net/ck_iocp_listener_test.c::test_http_output_bridge` with a 60,000-byte HTTP body and constrained socket buffers.
- The test withholds peer reads until an initial partial WSASend completion is observed; it then requires `ck_net_connection_retire()` to continue the unsent range, interleaves further receive and IOCP retirement, validates the complete wire image, and checks a nonzero partial-completion count.
- Preserved the request ID/owner/lifetime identity mismatch tests and exact-once final result consumption.
- Updated `BUILD_SYSTEM.md`, `EVENT_BACKEND.md`, `WORK_STATE.md` and this handoff. `WORK_LOG.md` records the decision and implementation.

## Verification

- Source-level review completed for the test's send/receive ordering, single-operation lifetime, final-result release and request-identity mutation/restore sequence.
- Exact-commit Windows UCRT64 Actions verification is pending. No local MSYS2 UCRT64 compiler, Winsock runtime or Windows execution is available in this editing environment.
- Do not claim that partial completion has passed until the new exact-commit workflow run succeeds. Do not claim application-level backpressure or production network integration.

## Next work

- After CI, record the exact tested commit, run URL and observed partial-send marker in WORK_STATE/WORK_LOG.
- Continue with the generation-protected production connection/request registry and the accept → worker → receive → HTTP parse path. Keep TLS, response facade, status mapping and global network drain behind their existing design/security gates.
