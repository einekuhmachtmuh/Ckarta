# Ckarta implementation report — 2026-12-30

## Branch and verified build-contract change

Branch: `UCRT64-dev`.

Build-contract commit: `e360505dbd9382942120bca008da30cfbab75145` — [Narrow PE audit to Ckarta-owned dependency closure](https://github.com/einekuhmachtmuh/Ckarta/commit/e360505dbd9382942120bca008da30cfbab75145).

Windows UCRT64 GitHub Actions run [#1228 / ID 52706145191](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/52706145191) completed successfully for that exact commit. Environment verification, Debug `make test`, Release build, clean, and post-job cleanup all passed. The log confirms:

- Ckarta executable PE audit and mitigation checks passed with `roots=1` and flags `00000160`.
- The OpenSSL probe's direct `libssl-4-x64.dll` import resolved from the app-local test directory and was reported as an external leaf.
- The OpenSSL probe executed with child `PATH=System32` and emitted `CKARTA_OPENSSL_APP_LOCAL_LOAD_OK`.
- Debug and Release emitted `CKARTA_BUILD_OK`.

The run does not test the JDK JVM's internal PE closure or either OpenSSL DLL's own PE import closure. It does retain the Ckarta executable's recursive import checks and the OpenSSL app-local load probe. No global VC Runtime exemption was added; a VC Runtime DLL in Ckarta's own dependency graph remains subject to that audit.

## Servlet callback queue implementation

The current commit adds per-item rejection-retirement actions to the serialized `CkartaServletInputStream` callback queue. On an Executor rejection, the rejected callback and its queued followers are atomically removed from the queue; each rejected item's coalescing flag is restored outside the queue lock, and the dispatch failure is reported. Data callback retirement also republishes `waitingForData`. Initial synchronous submission rejection is still propagated after cleanup; rejection while advancing an already accepted dispatcher is contained and reported.

A deterministic regression queues all-data and error notifications behind an accepted data dispatcher, rejects the next submission, and checks that notification state and queue ownership are retired. JAVA-5 remains partial: a persistently rejecting Executor cannot deliver callbacks, and the production native BodySource/request integration is absent.

## Documentation

Updated `SERVLET_INPUT_STREAM_MODEL.md`, `SECURITY_BASELINE.md`, `WORK_STATE.md`, `WORK_LOG.md`, the PE audit policy in `BUILD_SYSTEM.md`, and this report.

## Verification status of the current commit

The PE audit/build-contract changes passed exact-commit Windows UCRT64 CI run #1228. The newly added Java callback-queue regression has not yet run in CI at the time this report was written. No local JDK compile, UCRT64 build or Windows execution is claimed. Do not treat the current Java changes as tested until a workflow for this commit completes successfully.

## Remaining work

Continue with Java executor stop timeout/lifetime and JNI completion-queue close/wakeup/backpressure, then native runtime state publication and the IOCP worker-pool startup/exit integration. Production listener/HTTP/Servlet wiring, TLS and global network drain remain separate integration gates.
