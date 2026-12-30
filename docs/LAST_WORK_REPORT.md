# Ckarta implementation report — 2026-12-30

## Baseline and latest verified commit

- Branch: UCRT64-dev.
- Baseline before this slice: d5f7ea95f708305412275cc81fbebe2f7a34807f; docs-only workflow #1246 passed.
- Connection-affinity source commit: 1badfd1d59654575443fb4bf48307223f4a76ff3 (run #1247 passed).
- Corrected test/documentation commit: 8d7239569de134a4cc4c70d50eccd3e3d83d3d3a; exact-commit Windows UCRT64 run #1248 passed.
- Previously verified slices remain: RT-2 run #1238, RT-6 run #1240 and docs #1241, JAVA-9 unit/C run #1242 and end-to-end callback run #1244.
- Product remains a Windows x64 / MSYS2 UCRT64 JNI/software-completion smoke plus standalone IPv4 IOCP components. This change does not wire production listener/worker dispatch into main().

## Implemented and verified

- Replaced per-runtime connection generation counters with a process-wide Interlocked generation counter. Each retired ck_net_io_result_t carries the immutable generation snapshot from its operation record.
- Bound the HTTP input adapter to one initialized connection generation. It rejects a RECEIVE result from another connection before parser mutation and leaves the move-only result owned by the caller.
- Added a BINDING state to HTTP output. It records the connection generation before publishing SUBMITTED, preserving immediate-completion ordering. A wrong-generation SEND result is rejected without changing SUBMITTED or releasing the result.
- The ingress loopback regression opens two live connection owners with distinct generations, routes a real RECEIVE result from A to B's input adapter, verifies rejection and retained result ownership, then passes that same result to A's adapter.
- The egress loopback regression changes a final SEND result's generation, verifies rejection and retained SUBMITTED/result state, restores the correct identity, and then accepts/releases the result normally. The low-level two-worker test asserts positive and distinct connection generations.
- Exact commit 8d7239569de134a4cc4c70d50eccd3e3d83d3d3a passed Windows UCRT64 Actions run #1248 / ID 52741047657. The run head_sha matched the branch HEAD. Both identity regression markers appeared once; Debug tests, Release build, Clean, PE audits, and post-job cleanup passed.

## Verification boundary

- The identity handoff between IOCP operation retirement and the standalone HTTP input/output adapters is now checked.
- The generation is connection identity, not request ID, owner token or lifetime token. Those request-level values are still not propagated into network operations.
- Production listener/worker dispatch is still not connected to main(); there is no production connection registry, multi-connection HTTP dispatch, global network completion drain, production response/status facade, TLS handshake or Servlet response path.
- This environment did not run local MSYS2 UCRT64 or Windows commands. The verification evidence above is the exact-commit Windows Server 2022 / MSYS2 UCRT64 / JDK 21 GitHub Actions run.

## Remaining

- Propagate request ID/owner/lifetime identity into network operations and validate the full request-to-connection tuple before request-state publication.
- Integrate production listener/worker lifecycle, connection registry, global network completion drain, HTTP response/status mapping and process/JVM shutdown.
- TLS, Servlet 6.1 TCK, fuzz/sanitizer, repeatable Windows benchmarks and clean-machine deployment remain separate acceptance gates.

## User-side verification

After syncing the verified commit, run make clean && make test && make release && make clean in MSYS2 UCRT64 with Windows JDK 21. This environment did not execute those commands.
