# Ckarta per-connection IOCP TLS ingress adapter — 2026-12-31

## Branch and current implementation

- Branch: `UCRT64-dev`.
- Adapter implementation commit: `58bfe2b370052cd2efa30e06d392c972e805d2a8`.
- Added `c/net/ck_iocp_tls_transport.[ch]`, one leased connection per TLS session, RECEIVE/SEND completion retirement, bounded ciphertext staging and 64 KiB plaintext queue, WANT_READ/WANT_WRITE pump, close_notify/EOF handling and fail-closed cancellation.
- Added `tests/net/ck_iocp_tls_transport_test.c`, registered as the Debug `iocp-tls-transport` target in `scripts/build.sh`.
- Added the manual-log procedure as item 8 in `docs/WORK_PROMPT.txt`: manual compilation -> `log/compile.log`; runtime/debug output from main/test executables -> `log/debug.log`; inspect the relevant existing logs when manual testing is required.
- Read the baseline `log/compile.log`; it recorded previous Debug/Release/PE audit success. `log/debug.log` is absent from the Git tree and was not read.
- Canonical event, connection ownership, thread, TLS security, build, working-tree, references and work-history documents were updated. DOCUMENT_MAP routing did not change.

## Verification and diagnosis

- Adapter implementation Actions run [#1319 / ID 52889299587](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/52889299587) matched commit `58bfe2b370052cd2efa30e06d392c972e805d2a8`.
- UCRT64/JDK setup and environment verification passed: MSYS2 UCRT64, GCC 16.2.0, Temurin OpenJDK 21.0.13.1.
- **First failing stage: compile**, command `bash scripts/build.sh debug`. GCC reported at `c/net/ck_iocp_tls_transport.c:527:17` an implicit declaration of `ck_net_iocp_tls_transport_pump_locked`; the actual helper is `ck_net_tls_transport_pump_locked`. The same mistaken identifier occurred in the plaintext-drain path. This was a source identifier typo. Tests did not execute; Release build and Clean were skipped. Post-job cleanup succeeded.
- Both calls have been corrected in the follow-up source change; exact-commit workflow for that fix is PENDING.
- No local MSYS2 UCRT64 build/test, sanitizer, fuzz, production main, shared-router integration, HTTP parser/Servlet integration or peer-authentication test has been run for this slice.

## Boundaries

- The transport is not yet installed in the shared multi-listener completion router, process-level shutdown owner set or production `main()`.
- No application TLS write API, HTTP parsing/request dispatch, certificate/trust configuration or authenticated identity is provided.
- Peer trust-chain, certificate time/revocation, DNS/IP reference identity, SNI/Host binding and mTLS remain PENDING/BLOCKED.
- Pinned Nginx 1.30.4 and Tomcat 11.0.25 references and their applicability limits are recorded in `docs/REFERENCE_SOURCES.md`.

## Next action

Read the exact-head Windows UCRT64 Actions run for the identifier-fix commit. Require Debug compile/test (including `CKARTA_IOCP_TLS_TRANSPORT_LOOPBACK_OK`), Release build, Clean and cleanup to pass before marking the slice accepted. Then update WORK_STATE and this report with the exact run and commit; the user still needs to run the local UCRT64 verification procedure on their machine.
