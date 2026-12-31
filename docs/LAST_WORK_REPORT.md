
# Ckarta per-connection IOCP TLS ingress adapter — 2026-12-31

## Branch and implementation

- Branch: `UCRT64-dev`.
- Initial adapter commit: `58bfe2b370052cd2efa30e06d392c972e805d2a8`.
- Pump-helper correction: `4abb8044c6982b5bd8a96a20227c28f50eed04a2`.
- Build-scope shell quote correction and CI-accepted branch head: `397757336c3356751d33babaa2fc5a55898a7b6e`.
- Added `c/net/ck_iocp_tls_transport.[ch]`, `tests/net/ck_iocp_tls_transport_test.c`, and the Debug target/product source integration in `scripts/build.sh`.
- Added the manual-log rule as item 8 in `docs/WORK_PROMPT.txt`: manual compilation -> `log/compile.log`; runtime/debug output from main/test executables -> `log/debug.log`; inspect the relevant existing logs when manual testing is required.
- Baseline `log/compile.log` was read and contained the previous Debug/Release/PE audit markers. `log/debug.log` was absent from the repository tree and was not read.
- Canonical event, connection ownership, thread, TLS security, build, working-tree, reference, work-state and work-log docs were updated; DOCUMENT_MAP routes did not change.

## CI verification

- Runs [#1319](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/52889299587) and [#1320](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/52889649601) exposed and fixed, respectively, a pump-helper identifier typo and an unmatched quote in the build-scope diagnostic. Both failures and their first failing stages are preserved in WORK_LOG.
- Final exact-head Windows run [#1321 / ID 52890031161](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/52890031161) completed successfully with `head_sha = 397757336c3356751d33babaa2fc5a55898a7b6e`.
- Environment: MSYS2 UCRT64, GCC 16.2.0 (`x86_64-w64-mingw32`), Temurin OpenJDK 21.0.13.1. Environment verification passed.
- Debug build/test passed; the exact job log includes `CKARTA_IOCP_TLS_TRANSPORT_LOOPBACK_OK`, `CKARTA_TLS_ENGINE_TEST_OK`, `CKARTA_SMOKE_OK`, `CKARTA_BUILD_OK mode=debug`, and the complete build-scope diagnostic.
- Release build passed; job log includes `CKARTA_BUILD_OK mode=release` plus successful PE import closure/mitigation audit. Clean passed. Both post-job JDK and checkout cleanup steps succeeded.
- This is CI evidence from GitHub's Windows runner. **Local MSYS2 UCRT64 manual verification on the user's machine has not been run by this session.** No sanitizer or fuzz result is claimed.

## Implemented boundaries and remaining work

- The component is a per-connection TLS ingress adapter with one registry lease/session, RECEIVE/SEND result retirement, bounded ciphertext staging, bounded 64 KiB plaintext ring, WANT_READ/WANT_WRITE progression, reciprocal close_notify, raw TCP EOF/truncation handling and fail-closed cancellation.
- It is not yet installed in the shared multi-listener completion router, process-level shutdown owner set or production `main()`.
- No application TLS write API, HTTP parsing/request dispatch, certificate/trust configuration or authenticated identity is provided.
- Peer trust-chain, certificate time/revocation, DNS/IP reference identity, SNI/Host binding and mTLS remain PENDING/BLOCKED.
- Pinned Nginx 1.30.4 and Tomcat 11.0.25 references and applicability limits are recorded in `docs/REFERENCE_SOURCES.md`.

## Next action

The next implementation slice should integrate the adapter with bounded per-connection dispatch and process-level shutdown ownership, without exposing an authenticated principal or lifting peer-identity gates. Before local handoff is considered complete, run the repository's Debug/test, Release and Clean commands in local MSYS2 UCRT64 and preserve manual compile output in `log/compile.log` and runtime/test debug output in `log/debug.log`.
