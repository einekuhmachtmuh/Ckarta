# Ckarta implementation report — 2026-12-30

## Scope and branch

Implemented on `UCRT64-dev` and committed as [`60700847f6bdf8bfc18cf6ff8bb404c592e3e2e5`](https://github.com/einekuhmachtmuh/Ckarta/commit/60700847f6bdf8bfc18cf6ff8bb404c592e3e2e5). The work preserves the Windows x64/MSYS2 UCRT64 product baseline.

## Diagnosis of the supplied output

The supplied completion records `status=-1` and `status=-2` and unknown status `7` belong to intentional native completion/error-path tests. The shutdown/bootstrap/dispatch-worker join lines exercise injected `WAIT_FAILED` / `ERROR_INVALID_HANDLE` branches. The Java terminal sink/listener/task and BodySource exceptions are deliberately thrown test inputs. They are not, by themselves, evidence of an ordinary product-path failure.

The Java tests previously propagated these deliberate diagnostics to the default JUL console handler as `SEVERE`, making expected test behavior look like an unhandled application failure. Test-only parent-handler suppression was added; capture handlers and injected reporters still assert the original Throwable. Production logging behavior was not globally disabled.

## Code changes

- **JNI worker lifetime:** count active dispatch workers under the runtime lock, roll back on allocation/thread-creation failure, drain before Java/JVM teardown, pin runtime/queue storage after join failure, and use a race-safe single-owner worker-argument cleanup handoff.
- **Shutdown HANDLE ownership:** serialize bootstrap thread wait/close with `shutdown_joining`; concurrent shutdown callers receive `ERROR_BUSY` rather than joining/closing the same HANDLE. Failed wait retains the HANDLE/runtime for retry.
- **Java AsyncContext:** reserve terminal admission while native arbitration runs outside the lifecycle lock; track accepted tasks until exactly-once retirement; block recycle while work is in flight; only `CLAIMED` may publish Java terminal callbacks/state. `ALREADY_SAME`/`ALREADY_DIFFERENT` enters fail-closed `TERMINAL_PENDING` and blocks new task/listener/recycle operations.
- **Servlet input stream:** thread-local readiness permits, readiness publication/recheck to reduce lost-wakeup races, source queries outside `listenerLock`, terminal-error check before consuming a stale permit, and direct executor-rejection rollback for all-data/error notifications.
- Added deterministic native and Java regressions for worker lifetime, concurrent shutdown, terminal arbitration/admission, in-flight task/recycle, pending state and readiness permit isolation.
- Updated `JNI_ABI.md`, `ERROR_STATE_MATRIX.md`, `SECURITY_BASELINE.md`, `THREAD_MODEL.md`, `SERVLET_INPUT_STREAM_MODEL.md`, `WORK_STATE.md`, `WORK_LOG.md` and this report. `DOCUMENT_MAP.md` did not require a routing change.

## Security-advice reassessment

Root `secure_advice.txt` is a historical review based on `102ba9e`. Before this work, `UCRT64-dev` was 15 commits ahead and 0 behind that baseline. Its 32 findings are review leads, not a verified current vulnerability count; its 16 reported native PoC results were not independently reproduced in this pass.

RT-1 and RT-3 are addressed for the JNI smoke runtime/bootstrap path. JAVA-1 and JAVA-2 are addressed at the current Java/native arbitration boundary. JAVA-3/JAVA-4 were already addressed. JAVA-5 remains partial because already queued callbacks still need per-item rejection/retirement handling. Native-winner-to-Java correlated notification is not implemented: `TERMINAL_PENDING` intentionally blocks reuse but cannot self-complete. Other NET/HTTP/parser/request-state/configuration/runtime findings remain open or not revalidated. This work does not claim the complete list is fixed or the security maturity target achieved.

## Verification

**Windows UCRT64 CI：通過**

Exact tested commit: `60700847f6bdf8bfc18cf6ff8bb404c592e3e2e5`.

[GitHub Actions run #1226 — ID 52702305574](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/52702305574) completed successfully on Windows Server 2022 / MSYS2 UCRT64 / Temurin JDK 21.0.13.

All workflow steps passed: UCRT64 environment verification, `make test` / Debug Build and test, Release build, `scripts/build.sh clean`, and post-job cleanup. The logs include `CKARTA_SERVLET_ASYNC_API_OK`, `CKARTA_SERVLET_REQUEST_ASYNC_OK`, `CKARTA_NATIVE_REQUEST_OK`, `CKARTA_SMOKE_OK`, debug/release `CKARTA_BUILD_OK`, PE mitigation flags `00000160`, JVM import closure `roots=2`, and the OpenSSL app-local-load probe success. Injected join failure diagnostic markers appeared as expected test cases, while the workflow conclusion remained success.

The workflow explicitly scopes this run to JNI/software-completion smoke and standalone IPv4 IOCP loopback tests. Production HTTP dispatch/Servlet integration, TLS, complete server operation and several security findings remain pending. This is CI evidence on the tested commit; no separate local Windows build is claimed.

## Remaining work

Prioritize: correlated native-winner notification/reconciliation for `TERMINAL_PENDING`; queued-callback rejection retirement; Java executor stop timeout/lifetime; JNI completion queue close/wakeup/backpressure; native runtime state publication; production IOCP worker-pool startup/exit and global drain; remaining Winsock/HTTP parser/framing/configuration findings.
