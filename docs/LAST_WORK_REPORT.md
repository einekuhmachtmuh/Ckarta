# Ckarta per-connection IOCP TLS ingress adapter — 2026-12-31

## Branch and current implementation

- Branch: `UCRT64-dev`.
- Initial adapter commit: `58bfe2b370052cd2efa30e06d392c972e805d2a8`.
- Pump-helper correction: `4abb8044c6982b5bd8a96a20227c28f50eed04a2`.
- Added `c/net/ck_iocp_tls_transport.[ch]`, one leased connection per TLS session, RECEIVE/SEND completion retirement, bounded ciphertext staging and 64 KiB plaintext queue, WANT_READ/WANT_WRITE pump, close_notify/EOF handling and fail-closed cancellation.
- Added `tests/net/ck_iocp_tls_transport_test.c`, registered as the Debug `iocp-tls-transport` target in `scripts/build.sh`.
- Added the manual-log procedure as item 8 in `docs/WORK_PROMPT.txt`: manual compilation -> `log/compile.log`; runtime/debug output from main/test executables -> `log/debug.log`; inspect the relevant existing logs when manual testing is required.
- Read the baseline `log/compile.log`; it recorded previous Debug/Release/PE audit success. `log/debug.log` is absent from the Git tree and was not read.
- Canonical event, connection ownership, thread, TLS security, build, working-tree, references and work-history documents were updated. DOCUMENT_MAP routing did not change.

## Verification and diagnoses

- Run [#1319 / ID 52889299587](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/52889299587), matching `58bfe2b370052cd2efa30e06d392c972e805d2a8`, passed UCRT64/JDK setup but failed to compile because the completion callback and plaintext-drain path called the mistyped `ck_net_iocp_tls_transport_pump_locked()`. Correct helper name: `ck_net_tls_transport_pump_locked()`.
- Run [#1320 / ID 52889649601](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/52889649601), matching `4abb8044c6982b5bd8a96a20227c28f50eed04a2`, compiled and ran the Debug suite. Its output contains `CKARTA_IOCP_TLS_TRANSPORT_LOOPBACK_OK`, `CKARTA_TLS_ENGINE_TEST_OK`, `CKARTA_SMOKE_OK` and `CKARTA_BUILD_OK mode=debug`.
- The same run exited 2 after test execution because the added `CKARTA_BUILD_SCOPE` diagnostic at line 374 in `scripts/build.sh` was missing its closing single quote. Bash reported an unexpected EOF while looking for a matching single quote. Release build and Clean were skipped. This is a separate build-script defect; the adapter test itself emitted its success marker.
- The missing quote is corrected in this follow-up build-script change. Its exact-head Actions run is PENDING; the full workflow is not yet accepted.
- No local MSYS2 UCRT64 build/test, sanitizer or fuzz was run in this environment.

## Boundaries

- The transport is not yet installed in the shared multi-listener completion router, process-level shutdown owner set or production `main()`.
- No application TLS write API, HTTP parsing/request dispatch, certificate/trust configuration or authenticated identity is provided.
- Peer trust-chain, certificate time/revocation, DNS/IP reference identity, SNI/Host binding and mTLS remain PENDING/BLOCKED.
- Pinned Nginx 1.30.4 and Tomcat 11.0.25 references and their applicability limits are recorded in `docs/REFERENCE_SOURCES.md`.

## Next action

Read the exact-head Windows UCRT64 Actions run for this build-script fix. Require complete Debug (including `CKARTA_IOCP_TLS_TRANSPORT_LOOPBACK_OK`), Release build, Clean and post-job cleanup before marking the slice accepted. After acceptance, record the exact run and commit in WORK_STATE and this report; the user still needs to run local UCRT64 verification.
