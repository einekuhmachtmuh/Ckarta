# Ckarta implementation report — 2026-12-30

## Branch and baseline

- Branch: `UCRT64-dev`.
- Base HEAD: `d808662b2cf3d043703833d8b784a02d264196f0`.
- Scope: JNI smoke executor shutdown lifetime and software completion queue wait/close/destroy semantics.
- No production network dispatch or listener wiring was changed.

## Implementation

- `CkartaRuntime.stop()` now closes Java task admission and requests orderly executor shutdown without waiting while native publishers may still be blocked.
- Native bootstrap then closes the completion queue, which wakes blocked publishers; drains all active JNI submission callers; calls Java `awaitStopped()`; and only calls DestroyJavaVM after a positive executor-termination result.
- If Java stop or executor termination cannot be confirmed, bootstrap exits without DestroyJavaVM and retains the VM, closed queue, callback binding and runtime storage.
- The completion ring is authoritative. A coalesced IOCP data packet wakes the single consumer when the ring changes from empty to non-empty. `wait()` retires available notifications and returns the actual ring count, preserving readiness after partial consumption. Close packet posting is retryable.
- Queue destruction prevents new waiters and waits for an existing IOCP waiter to return. It reports failure and keeps storage intact if a close packet cannot wake an active waiter.
- Added C regressions for partial consume + close, publisher wakeup on close, and destroy with an active waiter; added a Java executor stop/restart/termination test and included it in `make test`.

## Documents updated

- `THREAD_MODEL.md`
- `COMPLETION_NOTIFICATION_RESEARCH.md`
- `CANCELLATION_MODEL.md`
- `JNI_ABI.md`
- `STARTUP_STATE_MACHINE.md`
- `SECURITY_BASELINE.md`
- `WORK_STATE.md`
- `WORK_LOG.md`

No document ownership changed; `DOCUMENT_MAP.md` was therefore not modified.

## Verification

- Transformation/read-back assertions were performed while preparing the Git tree.
- Exact-commit Windows UCRT64 GitHub Actions build/test, release build, clean, PE audit and Java/native regression execution are pending.
- No local MSYS2 UCRT64 compiler, Windows kernel/IOCP runtime, or JDK execution is available here. User-side testing has not been represented as passed.

## Next work

After exact-commit CI and user-side `make test` pass, continue the remaining independently owned lifecycle findings: JNI task-error/ByteBuffer handling, native runtime state publication, IOCP worker-pool startup/exit, and production network/global completion drain. Do not treat this smoke-path change as production listener/Servlet integration.
