# Ckarta implementation report — 2026-12-30

## Scope

Work was performed on `UCRT64-dev`, preserving the Windows x64/MSYS2 UCRT64 product baseline. The root `secure_advice.txt` was assessed against its stated historical baseline instead of being copied wholesale into the current security policy.

## Confirmed diagnostic interpretation

The supplied `status=-1` and `status=-2` completion records are the test's application-failure and resource-failure cases. `status=7` is deliberately injected as an unknown private JNI status; the test expects a fatal runtime state. The shutdown/bootstrap/dispatch-worker join messages are injected `WAIT_FAILED` / `ERROR_INVALID_HANDLE` branches. The Java sink/listener/task/BodySource exceptions are deliberately thrown by tests and asserted through diagnostic capture. They are not, on their own, evidence of normal-path application failures.

## Implementation changes

- JNI runtime: active dispatch-worker reservation and drain, failed-join storage pinning with a single-owner worker-argument handoff, and exclusive bootstrap HANDLE join/close ownership. Concurrent shutdown calls return `ERROR_BUSY` while another caller owns the join.
- Java AsyncContext: lifecycle reservation during native arbitration (bridge call remains outside the lock), task/listener admission serialization, in-flight task tracking with exactly-once retirement, recycle protection, fail-closed `TERMINAL_PENDING` for `ALREADY_SAME`/`ALREADY_DIFFERENT`, and native-cycle invalidation before `COMPLETED` publication.
- Servlet input stream: thread-local readiness permits, wait-state publication/recheck to avoid a lost readiness notification, BodySource queries outside `listenerLock`, rejection of reads after terminal source error, and rollback of directly rejected terminal callback flags.
- Tests: deterministic native failed-worker-join lifetime and concurrent bootstrap-shutdown ownership schedules; Java arbitration/admission and in-flight-task/recycle checks; cross-thread and stale-error readiness-permit checks; and diagnostic capture without console noise or loss of Throwable assertions.
- Documents: updated security triage, thread model, Servlet input-stream lifecycle, WORK_STATE, WORK_LOG and this report. `DOCUMENT_MAP.md` was not changed because existing document ownership and routing remain valid.

## Security-advice triage

`secure_advice.txt` identifies 32 historical findings at `102ba9e`; the pre-change HEAD was 15 commits ahead and 0 behind. RT-1, RT-3, JAVA-1 and JAVA-2 are addressed in this change. JAVA-3 and JAVA-4 had already been addressed. JAVA-5 is only partially addressed; queued-callback rejection cleanup remains. The rest are not claimed fixed and remain open/unrevalidated. The current Java bridge also lacks a correlated native-winner notification path to reconcile `TERMINAL_PENDING`; this remains an integration requirement. In particular, the independent IOCP worker-pool race, other Winsock/HTTP/configuration findings, Java runtime stop timeout, JNI queue backpressure and runtime state publication remain follow-up work.

## Verification

The code and documentation blobs have been prepared for a single commit to `UCRT64-dev`. The post-change Windows UCRT64 Actions run is pending; no local Windows/MSYS2 build or Java test is claimed. The previous pre-change HEAD `4414b192a231238aab59872651f27f53c4123014` passed Actions run [#1225](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/52698702322), but that result does not verify this change.

Next handoff remains: verify the exact new commit's Windows workflow, inspect the complete build/test logs, then proceed with the still-open RT-2/RT-5/RT-6/JAVA-9 and IOCP/HTTP/configuration reviews.
