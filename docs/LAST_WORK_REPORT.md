# Ckarta implementation report — 2026-12-30

## Baseline

- Branch: `UCRT64-dev`.
- Starting HEAD: `d5f7ea95f708305412275cc81fbebe2f7a34807f`; documentation-only workflow #1246 passed exact HEAD.
- Previously verified source slices: RT-2 run #1238, RT-6 run #1240, JAVA-9 unit/C run #1242 and end-to-end callback run #1244.
- Product remains Windows x64 / MSYS2 UCRT64 JNI/software-completion smoke plus standalone IPv4 IOCP modules; this change does not wire the production listener/worker into `main()`.

## Implemented in this change — verification pending

- Connection generations are now process-wide Interlocked identities rather than per-runtime counters. The generation is snapshotted into each retired `ck_net_io_result_t`.
- HTTP input initialization is explicitly bound to one initialized connection generation. A RECEIVE result from another connection is rejected before parser mutation and remains caller-owned.
- HTTP output uses a BINDING state to store its connection generation before publishing SUBMITTED. A SEND result from another generation is rejected without consuming the result or changing the submitted output state.
- Added a real two-connection loopback mismatch test for ingress, a wrong-generation result-preservation regression for egress, and positive/distinct connection-identity checks in the two-worker test. Post-commit read-back removed one redundant parser poll before the BODY assertion.
- Updated the connection-ownership, event-backend, function-flow, build, work-state and work-log documents.

## Verification

- Changes were prepared from the live branch and all guarded edit anchors succeeded.
- Exact-commit Windows UCRT64 CI is pending; no local MSYS2/Windows execution is claimed.

## Remaining

- Confirm the new HTTP adapter identity markers and all Debug/Release/Clean workflow steps on the exact source commit.
- Request ID/owner/lifetime token propagation into network operations and production listener/worker dispatch remain unimplemented. Global network completion drain, process/JVM coordination, HTTP response/status facade, TLS, Servlet TCK, fuzz/sanitizer, benchmarks and clean-machine deployment remain separate gates.

## User-side verification

After syncing the verified commit, run `make clean && make test && make release && make clean` in MSYS2 UCRT64 with Windows JDK 21. This environment did not run those commands.
