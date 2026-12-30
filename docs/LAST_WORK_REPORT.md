# Ckarta implementation report — 2026-12-30

## Branch and verified commits

- Branch: `UCRT64-dev`.
- Current source/test commit: `8e37585476427e1e4ff3e119ec57af11a61a47a9`.
- Exact-commit Windows UCRT64 workflow: [run #1236 / ID 52729475730](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/52729475730), conclusion `success`.
- Earlier exact source commits remain verified: RT-5 `443ac5d1d10e2fd6067a2920d3cea3f00ae9803a` (run #1232) and RT-2 executor rejection `1bb9e498d3addf8ecb3f2cd56e52dc911c7df64a` (run #1234).
- Product scope remains JNI/software-completion smoke plus standalone IPv4 IOCP listener/connection/worker loopback tests. Production HTTP dispatch/Servlet integration is pending.

## Implemented

- **RT-5:** serialized JNI smoke runtime publication of `bootstrap_done`, `JavaVM *`, and `shutdown_status` with `runtime->lock`; dispatch workers use the VM pointer captured at admission while active-worker reservation pins lifetime.
- **RT-2 executor rejection (partial):** Java `dispatchAsync` returns ACCEPTED (0) or REJECTED (1); a stopped/saturated executor no longer calls `publishCompletion` on the JNI submission caller. Native dispatch maps rejection to RESOURCE/RESOURCE_EXHAUSTED/HTTP 503.
- **RT-2 partial-start rollback (this commit):** `ck_call_start()` reports whether Java `start()` was entered. If the JNI invocation throws after entry, bootstrap treats the runtime as possibly partially initialized, still calls `stop()`, closes the completion queue, drains active JNI submitters, and calls `awaitStopped()` before DestroyJavaVM. Failed stop/await pins the VM, queue, binding, and runtime storage. The callback binding remains active through close/drain and is unbound only after DestroyJavaVM returns JNI_OK.
- Added Java regression coverage which throws from readiness publication after executor creation and verifies stop/await termination. Added native regression coverage for callbacks against closed queues, successful-destroy unbind, and failed-destroy binding retention.
- Updated STARTUP_STATE_MACHINE, COMPLETION_NOTIFICATION_RESEARCH, THREAD_MODEL, JNI_ABI, CKARTA_FUNCTION_FLOW, SECURITY_BASELINE, BUILD_SYSTEM, WORK_STATE, WORK_LOG and LAST_WORK_REPORT.

## Verification

- Run #1236 passed Windows Server 2022 / MSYS2 UCRT64 / Temurin JDK 21: environment verification, Debug `make test`, Release build, Clean, and all post-job cleanup.
- Debug log contains `CKARTA_JAVA_PARTIAL_START_ROLLBACK_OK` and `CKARTA_JNI_CALLBACK_BINDING_RETIREMENT_OK`, as well as Servlet async API/request, native request, runtime lifecycle and smoke success markers.
- Debug and Release PE mitigation and import-closure audits passed.
- Exact source/test commit is the run's `head_sha`; this is not extrapolated from a later documentation-only commit.
- No local MSYS2 UCRT64 execution is claimed. The user's earlier `make test` output has no exact tested HEAD and does not verify this current commit.

## Remaining work

- RT-2 remains partial: add native-submission saturation coverage proving `ck_request_t` reaches FAILED with RESOURCE/503, not only the Java-side rejection result.
- RT-6 needs deterministic caller/lifetime analysis for transient `CK_REQUEST_FAILING`.
- JAVA-9 public-static-entrypoint and task-`Error` paths remain open.
- Production listener/worker wiring, cross-layer request identity, global network drain, HTTP response integration, TLS, Servlet TCK, fuzz/sanitizer, reproducible benchmarks, isolated-PATH and clean-machine deployment remain open.

## Next step

Complete the native-submission saturation integration test, then continue with RT-6. Do not claim a complete production HTTP/Servlet server until the separately listed integration gates pass.
