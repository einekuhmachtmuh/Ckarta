# Last work report

## Slice

Extend the separate MSYS2 CLANG64 ASan/UBSan diagnostic profile to execute the existing real-JVM JNI executor-rejection integration regression, while retaining UCRT64 as the only product build profile.

## Baseline and mandatory startup

- Followed `WORKING_RULES` MANDATORY STARTUP in order: root rules, `WORK_PROMPT.txt`, `DOCUMENT_MAP.md`, `WORK_STATE.md`, live branch/HEAD/tree/PR/CI checks, task-routed canonical owners, source/test callers and the required authoring rules.
- Branch: `UCRT64-dev`. Pre-slice HEAD: `80bd26c5317fd1cf16d976bafd317bbe115da673`. No open PRs. Its log-only exact-head workflow #1436 / ID 53093781815 passed.
- The prior sanitizer source/test baseline `c8f27087a46b0a3f8dd8cd595782a9d42ca6cabc` passed workflow #1434 / ID 53089743570 with UCRT64 build/test and the original 23-test CLANG64 profile.
- Read `log/sanitizer.log` before implementation as required. It contains a manual CLANG64 run using Clang 23.1.7 and JDK 21.0.8 with both expected-failure probes and 23 native C test executions. It predates this slice and does not verify the new JNI integration test.

## Decision and implementation

- Reuse the existing `tests/jni/ck_runtime_rejection_integration_test.c` and `tests/java/CkartaRuntimeTestSupport.java`; do not duplicate test logic or change production behavior.
- The sanitizer script now validates the Windows JDK 21 `javac.exe` and `jvm.dll`, compiles only `NativeRequest.java`, `CkartaRuntime.java` and `CkartaRuntimeTestSupport.java` as the integration class path, and compiles the existing native integration executable and its C dependencies with the same ASan/UBSan flags.
- The integration executable launches the actual JDK 21 JVM through `ck_runtime_init()`, saturates the bounded Java executor, validates native RESOURCE/503 rejection and absence of a completion record, submits the fatal-task callback through the already registered JNI native method, and verifies shutdown/runtime cleanup.
- The profile now runs 23 standalone native C tests plus one ASan/UBSan-instrumented native JNI integration executable (24 executables total). The Java classes and HotSpot/JVM are not instrumented. OpenSSL and Windows system DLLs remain uninstrumented.
- No production C/Java source, JNI ABI, request/HTTP/TLS contract, or UCRT64 product build behavior changed.

## Bounded source review

- NGINX 1.30.4 `src/core/ngx_thread_pool.c`: bounded waiting-queue admission, worker removal/execution/completion handoff and exit acknowledgements before lock/condition destruction.
- Tomcat 11.0.25 `ThreadPoolExecutor.java` / `TaskQueue.java`: executor state recheck, queue-growth/retry behavior and rejection handling.
- OpenJDK 21.0.8 `ThreadPoolExecutor.java`: add-worker / queue-and-recheck / reject flow, `AbortPolicy`, and the distinction between `shutdown()` and `awaitTermination()`.
- OpenJDK 21.0.8 HotSpot `jni.cpp`: process-global single-VM creation guard and `DestroyJavaVM` thread attachment/destruction path.
- Exact pinned source URLs and applicability limits are recorded in `docs/REFERENCE_SOURCES.md`. These implementations were comparison evidence only; no upstream pool or queue implementation was copied.

## Verification and limits

- Exact source/test HEAD `fd12cccba9ab30021521cf960a9b70468f75c3cf` passed Windows workflow [#1437 / ID 53094404640](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/53094404640); both CLANG64 and UCRT64 jobs completed successfully. CLANG64 verified Clang/compiler-rt/LLD 23.1.8-2, OpenSSL 4.1.1-3, JDK 21.0.13.1 and the Windows x64 GNU target; both expected-failure sanitizer probes, Java bridge compilation, all 24 executable builds and all 24 test executions passed. JNI rejection, fatal-completion and cleanup markers all appeared. UCRT64 environment verification, Debug build/test, Release build, PE import-closure/mitigation audit and clean passed.
- No local MSYS2 CLANG64 or UCRT64 execution is claimed. The checked-in `log/sanitizer.log` is intentionally left as the actual pre-slice human log (23 native C tests); remote CI output was not copied into this manual-run log. Replace it only with actual complete output from a local manual run.
- The worker emits an uncaught `AssertionError` from the deliberately injected fatal task; this is the expected integration stimulus, followed by the native fatal-completion and cleanup success markers. It is not an ASan/UBSan report or a failing Actions job.
- ASan/UBSan covers the native integration executable and Ckarta C dependencies, not Java bytecode, the Java heap, HotSpot/JVM, OpenSSL or Windows system DLLs. Leak detection is disabled and TSan is not run on this Windows profile. This does not replace fuzzing, resource-exhaustion testing, full Java tests, Servlet 6.1 TCK, concurrency schedules or deployment checks.

## Documentation and ownership

- Added the fixed manual CLANG64 sanitizer-log location and read-before-continuation rule to `docs/WORK_PROMPT.txt`.
- Updated `docs/BUILD_SYSTEM.md` with the new executable, minimal Java classpath and exact instrumentation boundary.
- Updated `docs/SECURITY_BASELINE.md`, `docs/REFERENCE_SOURCES.md`, `docs/WORK_STATE.md` and `docs/WORK_LOG.md`.
- Replaced this handoff. `docs/DOCUMENT_MAP.md` remains unchanged because canonical ownership and task routing did not move; `docs/JNI_ABI.md` already defines the integration contract.
- All modified documents were re-read with the script diff and their relative links/cross-references checked. No local build or test result is claimed.

## Next gate

1. In a local MSYS2 CLANG64 shell, run `set -o pipefail; bash scripts/build-clang64-sanitizers.sh 2>&1 | tee log/sanitizer.log` and retain the complete output at that fixed path; the parent shell must preserve the script's nonzero exit status through `tee`.
2. After the manual run is captured, continue with the next production integration slice only after checking the corresponding canonical owners, callers, tests and lifecycle gates.
