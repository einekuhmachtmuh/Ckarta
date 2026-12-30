# Ckarta implementation report — 2026-12-30

## Branch and baseline

- Branch: `UCRT64-dev`.
- Parent baseline: `11308cf6802d70de20c86d32f7e9c5f62edaacc0`.
- Scope: close the JNI smoke runtime's RT-5 state-publication data races only.
- No production network dispatch, worker-pool integration, or Servlet implementation is claimed.

## Implemented

- `ck_runtime_init` now snapshots `bootstrap_done` under `runtime->lock` before branching after the wait.
- The bootstrap thread publishes `runtime->vm` under the runtime lock. Dispatch admission snapshots the VM pointer while reserving the active-worker reference; the worker uses that immutable snapshot until its final JNI detach/runtime access.
- Concurrent first-error writes to `shutdown_status` use a lock-taking helper; post-join status and VM reads are captured under the same lock. JVM teardown clears the VM pointer under the lock.
- Updated `THREAD_MODEL.md`, `SECURITY_BASELINE.md`, `WORK_STATE.md`, and appended this work to `WORK_LOG.md`.

## Verification

- Transformation assertions and a complete source-reference inventory were performed before commit.
- Windows UCRT64 Debug tests, Release build, and workflow verification: PENDING exact commit.
- User-side local MSYS2 UCRT64 verification: not performed by this environment; rerun `make test` after syncing this commit.
- This slice does not close RT-2, RT-6, the remaining JAVA-9 findings, NET-1, production network/global drain, Servlet TCK, fuzz/sanitizer, or clean-machine deployment.

## Next step

Verify the exact commit in Windows UCRT64 CI and by user-side `make test`; then take the next remaining shutdown/publication finding (RT-2 or RT-6) as a separate slice.
