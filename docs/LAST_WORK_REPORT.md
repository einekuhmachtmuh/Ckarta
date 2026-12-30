# Ckarta implementation report — 2026-12-30

## Branch and verified baseline

- Branch: `UCRT64-dev`.
- RT-2 native integration commit: `4dcbf527b1700181eb45778af223d3ba3d67b08b` (Windows UCRT64 run #1238 passed).
- RT-6 corrected source/test commit: `fcbb48e7da6c88ddce76232e50a9d70cbbc2d943` (Windows UCRT64 run #1240 passed).
- Exact-commit Windows UCRT64 workflow [run #1238 / ID 52731571771](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/52731571771) completed with conclusion `success`; run head SHA matched the commit.
- Product remains a Windows x64 / MSYS2 UCRT64 JNI/software-completion smoke plus standalone IPv4 IOCP components, not a production HTTP/Servlet server.

## Implemented and verified

- **RT-2:** A test-only Java helper deterministically blocks the executor's single worker and fills its bounded queue. A native integration executable starts the real Windows JVM, submits a real `ck_request_t` through the JNI dispatch worker, and asserts `FAILED` with RESOURCE / RESOURCE_EXHAUSTED / HTTP 503, matching request identity, and no completion publication. It releases the helper and shuts down the runtime.
- Run #1238 log contains `CKARTA_JNI_NATIVE_REJECTION_FAILED_RESOURCE_503_OK`, `CKARTA_JNI_NATIVE_REJECTION_CLEANUP_OK`, `CKARTA_JAVA_EXECUTOR_SATURATED`, and `CKARTA_JAVA_EXECUTOR_RELEASED`, each exactly once. Debug `make test`, Release build, Clean, and post-job cleanup passed.
- Citation/evidence rules were integrated into the canonical `docs/rules/EVIDENCE_AND_VERIFICATION.md`; `WORKING_RULES` and `docs/WORK_PROMPT.txt` link to it. The expanded policy covers source identity/URL, checked metadata, mandatory peer review for academic evidence, reliable public non-academic evidence, exact quotations/translations, premise checking, corroboration and explicit limitations.

## RT-6 work in this commit — verified

- Audited all C source/header files in the current branch: the product callers of `ck_request_fail()` are in the JNI dispatch worker and completion-poll path in `c/jni/ck_jni_runtime.c`. Neither currently calls `ck_request_error()`; the accessor is used by tests after FAILED.
- Clarified that the request owner must pin the request object throughout failure publication and while any borrowed error pointer is used. The acquire/release state transition orders error-record publication but does not provide object lifetime management.
- Added a `CKARTA_TEST_BUILD`-only atomic hook after the actual RUNNING→FAILING CAS, plus `request-failing-state` to observe the intermediate state and test access suppression and competing terminal operations. The hook is absent from the product build. Read-back caught and corrected the test's missing stdio declaration before accepting its CI result.
- Exact commit `fcbb48e7da6c88ddce76232e50a9d70cbbc2d943` passed Windows UCRT64 Actions run [#1240 / ID 52732589191](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/52732589191). The log contains `CKARTA_REQUEST_FAILING_PUBLICATION_OK` once; Debug Build and test, Release build, Clean and post-job cleanup passed. The earlier #1239 attempt failed due to the missing standard I/O include and is not counted as verification.

## Remaining

- Continue with JAVA-9: validate the JNI-facing public-static entry-point contract and define/test Java task `Error` propagation through the fatal completion-status path.
- Production listener/worker wiring, cross-layer network request identity, global network completion drain, HTTP/Servlet integration, TLS, Servlet TCK, fuzz/sanitizer, reproducible benchmarks, and clean-machine deployment remain separate gates.

## User-side verification

No local MSYS2 UCRT64 command was executed in this environment. After syncing the verified commit, run `make clean && make test && make release && make clean` in the MSYS2 UCRT64 shell with Windows JDK 21.
