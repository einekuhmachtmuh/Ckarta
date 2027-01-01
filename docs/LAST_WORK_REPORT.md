# Last work report

## Slice

Add a verified Windows-native ASan/UBSan diagnostic test profile in MSYS2 CLANG64, while preserving UCRT64 as the sole product compiler/profile.

## Baseline and mandatory startup

- Followed the mandatory startup order: root `WORKING_RULES`; `docs/WORK_PROMPT.txt`; `docs/DOCUMENT_MAP.md`; `docs/WORK_STATE.md`; live branch, HEAD, tree, PR/branch and CI state; then the task-routed build, security, project-contract, evidence, runtime, reference, naming and Markdown documents.
- Branch: `UCRT64-dev`. Pre-slice HEAD: `b36246eeb127b1b753e0ea7b8623247d490a9490`. No open PRs. The GitHub remote tree was available, but no local checkout or MSYS2 terminal was available to inspect or run. Therefore this report makes no local build/test claim.
- The pre-slice exact-head UCRT64 workflow #1431 / ID 53088124008 passed before this slice.

## Decision and implementation

- Keep Windows x64 MSYS2 UCRT64 (MinGW-w64 GCC + UCRT) unchanged as the product toolchain. CLANG64 is a separate native diagnostic profile, not an alternative product compiler.
- Added `scripts/build-clang64-sanitizers.sh`, `tests/sanitizers/sanitizer_runtime_probe.c` and an independent `clang64-asan-ubsan` job to `.github/workflows/build-smoke.yml`.
- The script verifies the CLANG64 environment, Windows x64 GNU target, compiler-rt ASan/UBSan runtime artefacts, CLANG64 OpenSSL DLLs and Windows JDK 21 JNI headers; compiles and links with Clang/LLD; runs explicit ASan/UBSan negative probes; then builds and runs 23 native C test executables.
- Diagnostic flags: `-O1 -g3 -fno-omit-frame-pointer -fno-optimize-sibling-calls -fno-inline-functions -fsanitize=address,undefined -fno-sanitize-recover=undefined`. The no-inline flag resolved the HTTP parser test harness stack-overflow under ASan without disabling checks or increasing the Windows stack.
- No production C/Java source, ABI, public interface, HTTP semantics, ownership rule or UCRT64 product build behavior changed.

## Verification

- Exact source/test HEAD `c8f27087a46b0a3f8dd8cd595782a9d42ca6cabc` passed Windows workflow [#1434 / ID 53089743570](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/53089743570); both jobs completed successfully.
- UCRT64/OpenJDK 21 job: environment verification, Debug build/test, Release build, clean and post-job cleanup all passed.
- CLANG64 job: MSYS2 Clang/compiler-rt/LLD 23.1.8-2, OpenSSL 4.1.1-3, Windows x64 GNU target and Temurin JDK 21.0.13.1 verified. The ASan heap-buffer-overflow probe and UBSan signed-integer-overflow probe emitted the expected diagnostics. All 23 native C test executables compiled and ran, including HTTP parser/chunked/input/request body/response and IOCP/TLS tests. Final marker: `CKARTA_CLANG64_ASAN_UBSAN_OK target=x86_64-w64-windows-gnu tests=23`.
- Earlier attempts were not hidden: #1432 failed because `javac` was missing from MSYS2's minimal PATH (fixed by using `JAVA_HOME` directly); #1433 then exposed an ASan stack-overflow in the HTTP parser test harness (fixed by `-fno-inline-functions`). The final #1434 exact-head run passed both jobs.
- The test profile instruments native C test executables only. It does not build the product with CLANG64 or run Java tests / JNI executor-rejection integration; HotSpot/JVM, OpenSSL and Windows system DLLs are not instrumented. Leak detection is disabled; LLVM TSan's platform list does not include Windows. No fuzz, resource-exhaustion, Servlet 6.1 TCK, clean-machine deployment or benchmark was run.
- All results above are remote Windows CI results. No local UCRT64/CLANG64 build or test is claimed.

## Documentation and ownership

- Updated `docs/BUILD_SYSTEM.md` with the isolated profile, exact build/test scope and remaining gates.
- Updated `docs/SECURITY_BASELINE.md` with the verified native diagnostic coverage and its limitations.
- Updated `docs/REFERENCE_SOURCES.md` with MSYS2 package provenance and official LLVM sanitizer platform/contracts.
- Updated `docs/WORK_STATE.md` with the exact-head current verification and remaining work gates; appended `docs/WORK_LOG.md`.
- Replaced this handoff. `docs/DOCUMENT_MAP.md` remains unchanged: existing canonical ownership and task routing remain correct.

## Next gate

Keep the UCRT64 product build unchanged. Continue with one currently owned production integration slice after checking its callers and lifecycle owners. Sanitizer follow-up should prioritize Java/JNI integration coverage where feasible, plus fuzz/resource-exhaustion campaigns and suitable Windows concurrency diagnostics; do not claim TSan/LeakSanitizer coverage on this Windows profile.
