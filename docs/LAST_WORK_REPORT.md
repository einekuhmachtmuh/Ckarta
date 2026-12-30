# Ckarta implementation report — 2026-12-30

## Branch and baseline

- Branch: `UCRT64-dev`.
- Starting HEAD: `f4fe7532804de679647ee34b3fed277916e6f1c1`.
- Previously verified RT-5 and RT-2 partial commits: `443ac5d1d10e2fd6067a2920d3cea3f00ae9803a` (Actions run #1232) and `1bb9e498d3addf8ecb3f2cd56e52dc911c7df64a` (Actions run #1234).
- Current implementation scope: RT-2 partial-start rollback and callback-binding lifetime. Production HTTP dispatch/Servlet integration remains pending.

## Implemented in this slice

- `ck_call_start()` reports whether Java `start()` was entered. If the JNI call throws after entry, native bootstrap treats the Java runtime as potentially partially initialized.
- Partial-start rollback still calls Java `stop()`, closes the native completion queue, drains active JNI submission workers, and calls `awaitStopped()` before DestroyJavaVM. Stop/await failure pins the VM, queue, callback binding, and runtime storage.
- The callback binding is not removed in `ck_call_start()` on a Java exception. It stays valid while queue close and publisher drain run and is removed only after DestroyJavaVM returns JNI_OK.
- Added a Java test which injects an exception from the final readiness publication after executor creation, then checks stop and termination. Added native callback tests for closed-queue callback behavior and binding retention across JNI_OK/JNI_ERR DestroyJavaVM outcomes.

## Verification

- Source/blob read-back and static ordering assertions: completed.
- Exact-commit Windows UCRT64 Actions: PENDING.
- No local MSYS2 UCRT64/Windows execution is claimed. The user-supplied earlier `make test` output has no exact tested HEAD and does not verify this change.

## Remaining work

- RT-2 remains partial: add native-submission saturation coverage which proves `ck_request_t` reaches FAILED with RESOURCE/503, not only the Java-side rejection result.
- RT-6 needs deterministic caller/lifetime analysis for transient `CK_REQUEST_FAILING`.
- JAVA-9 public-static-entrypoint and task-Error paths remain open.
- Production listener/worker wiring, cross-layer request identity, global network drain, HTTP response integration, TLS, Servlet TCK, fuzz/sanitizer, reproducible benchmarks, isolated-PATH and clean-machine deployment remain open.

## Next step

Verify the exact rollback commit on Windows UCRT64 CI, then build the end-to-end native-submission saturation test before moving to RT-6.
