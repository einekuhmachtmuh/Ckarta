# Ckarta implementation report — 2026-12-30

## Branch and verified baseline

- Branch: UCRT64-dev.
- RT-2 native integration commit: 4dcbf527b1700181eb45778af223d3ba3d67b08b (Windows UCRT64 run #1238 passed).
- RT-6 corrected source/test commit: fcbb48e7da6c88ddce76232e50a9d70cbbc2d943 (Windows UCRT64 run #1240 passed).
- RT-6 documentation verification commit: dcc9ef5f022078b1dcb3531b0bafec0f16d168e1 (Windows UCRT64 run #1241 passed).
- Product remains a Windows x64 / MSYS2 UCRT64 JNI/software-completion smoke plus standalone IPv4 IOCP components, not a production HTTP/Servlet server.

## Implemented and verified

- Citation/evidence policy: integrated into docs/rules/EVIDENCE_AND_VERIFICATION.md; WORKING_RULES and docs/WORK_PROMPT.txt link to the canonical owner. The expanded policy covers source identity/URL, checked metadata, mandatory peer review for academic evidence, reliable public non-academic evidence, exact quotations/translations, premise checking, corroboration and explicit limitations.
- RT-2: A test-only Java helper deterministically blocks the executor's single worker and fills its bounded queue. A native integration executable starts the real Windows JVM, submits a real ck_request_t through the JNI dispatch worker, and asserts FAILED with RESOURCE / RESOURCE_EXHAUSTED / HTTP 503, matching request identity, and no completion publication. It releases the helper and shuts down the runtime. Exact commit 4dcbf527b1700181eb45778af223d3ba3d67b08b passed Windows UCRT64 Actions run #1238; native rejection and cleanup markers each appeared once.
- RT-6: Audited current C callers and clarified borrowed error pointer/request owner lifetime. A CKARTA_TEST_BUILD-only hook pauses the winning writer after RUNNING→FAILING; the regression verifies error read suppression, losing cancel/finish/duplicate failure and publication after FAILED. Corrected exact commit fcbb48e7da6c88ddce76232e50a9d70cbbc2d943 passed Windows UCRT64 Actions run #1240 with CKARTA_REQUEST_FAILING_PUBLICATION_OK.

## JAVA-9 implementation — verification pending

- Confirmed C JNI descriptors for start, stop, awaitStopped, dispatchAsync; added Java reflection assertions for public/static modifiers, parameters and return types. The registered completion callback remains private/static/native and is checked as such.
- Accepted task RuntimeException still maps to APPLICATION status -1. Task Error now attempts to publish a dedicated INT32_MIN fatal completion and then rethrows the same Error. Publisher failure is suppressed onto the original Error where possible.
- C recognizes CK_RUNTIME_COMPLETION_STATUS_FATAL_JAVA_ERROR, writes a dedicated fatal diagnostic, requests controlled shutdown and leaves the request without an ordinary HTTP 500 error record. Unknown status remains a separate fatal ABI violation.
- Added Java regression for injected AssertionError, fatal status publication, identity-preserving rethrow and publisher-failure precedence; extended C completion regression for the named Java fatal sentinel and an independent unknown status.
- Updated JNI ABI, error matrix, exception research, build system, function flow, work state and work log.
- Exact-commit Windows UCRT64 CI is pending. No local MSYS2 UCRT64 run is claimed.

## Remaining

- Verify JAVA-9 with exact-commit Windows UCRT64 CI; inspect Java/C markers, all test/build steps and exact workflow head SHA.
- Continue with production listener/worker wiring, cross-layer network request identity, global network completion drain, HTTP/Servlet integration, TLS, Servlet TCK, fuzz/sanitizer, reproducible benchmarks and clean-machine deployment as distinct acceptance gates.

## User-side verification

No local MSYS2 UCRT64 command was executed in this environment. After syncing the verified commit, run make clean && make test && make release && make clean in the MSYS2 UCRT64 shell with Windows JDK 21.
