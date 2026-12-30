# Ckarta implementation report — 2026-12-30

## Branch and source commits

- Branch: UCRT64-dev.
- RT-5 state-publication commit: 443ac5d1d10e2fd6067a2920d3cea3f00ae9803a.
- RT-2 executor-rejection commit: 1bb9e498d3addf8ecb3f2cd56e52dc911c7df64a.
- Both exact source commits passed Windows UCRT64 Actions: [RT-5 run #1232](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/52723491314) and [RT-2 run #1234](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/52724758142).
- The product scope remains JNI/software-completion smoke plus standalone IPv4 IOCP listener/connection/worker loopback tests. Production HTTP dispatch/Servlet integration is pending.

## Implemented

- RT-5: serialized JNI smoke runtime publication of bootstrap_done, JavaVM *, and shutdown_status with runtime->lock. Dispatch workers use the VM pointer captured at admission while an active-worker reservation pins its lifetime.
- RT-2 (partial): changed internal Java dispatchAsync to return ACCEPTED (0) or REJECTED (1). A stopped/saturated executor no longer calls publishCompletion on the JNI submission caller. The native worker maps rejection to RESOURCE / RESOURCE_EXHAUSTED / HTTP 503 through ck_request_fail.
- Added a deterministic Java regression that occupies the sole executor worker, fills the bounded queue, and checks that rejection returns without invoking an unregistered native publisher.
- Updated THREAD_MODEL.md, SECURITY_BASELINE.md, JNI_ABI.md, CKARTA_FUNCTION_FLOW.md, ERROR_STATE_MATRIX.md, WORK_STATE.md, and WORK_LOG.md.

## Verification

- RT-5 exact source commit passed Windows Server 2022 / MSYS2 UCRT64 / Temurin JDK 21: environment verification, Debug make test, Release build, Clean and post-job cleanup.
- RT-2 exact source commit passed the same complete workflow. Its Debug log contains CKARTA_JAVA_TASK_REJECTED, CKARTA_RUNTIME_LIFECYCLE_OK, Servlet async API/request, native request, and smoke markers. Debug/Release PE mitigation and import-closure audits passed.
- No local MSYS2 UCRT64 execution of these new commits is claimed. The local make test output supplied in chat has no exact tested HEAD; rerun make test after syncing the branch.
- RT-2 test boundary: the queue-saturation regression runs without the native publisher loaded, so the Java rejection behavior is executed, but full native submission to request FAILED with RESOURCE/503 is not yet end-to-end tested.

## Remaining work

- RT-2 remains partial: ck_call_start failure still unbinds the completion callback before the bootstrap owner closes the queue; separately review/fix/test this teardown ordering. Add a native-submission saturation test for the RESOURCE/503 request-state transition.
- RT-6 needs deterministic caller/lifetime analysis for the transient CK_REQUEST_FAILING state.
- JAVA-9 public-static-entrypoint and task-Error paths remain open.
- Production listener/worker wiring, cross-layer request identity, global network drain, HTTP response integration, TLS, Servlet TCK, fuzz/sanitizer, reproducible benchmarks and clean-machine deployment remain open.
