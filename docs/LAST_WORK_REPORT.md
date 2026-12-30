# Ckarta implementation report — 2026-12-30

## Branch and baseline

- Branch: `UCRT64-dev`.
- Baseline HEAD before this change: `8acca5ceda821c800838ccdd9b9a4f45e01e333c`.
- Work targets RT-2 native executor-rejection integration and the repository's citation/evidence policy.
- Product remains a Windows x64 / MSYS2 UCRT64 JNI/software-completion smoke plus standalone IPv4 IOCP components, not a production HTTP/Servlet server.

## Implemented in this change

- Added a test-only Java helper that blocks the Java executor's single worker and fills every remaining bounded queue slot.
- Added a native test executable that starts the Windows JVM using the actual C JNI runtime, calls the Java test helper, submits a real native request using the JNI dispatch worker, and asserts `FAILED` plus RESOURCE / RESOURCE_EXHAUSTED / HTTP 503, matching request identity, and no completion record. It releases the helper before orderly runtime shutdown.
- Wired the integration test and helper into the UCRT64 Debug `make test` path.
- Tightened the canonical evidence policy to require verified source identity/URLs, peer-reviewed academic works for academic evidence, reliable public non-academic sources, exact quotations and checked Traditional Chinese translations, premise review, cross-verification where feasible, and explicit reporting of unmet verification conditions.
- Added short pointers from `WORKING_RULES` and `WORK_PROMPT.txt` so a session following the repository startup path encounters the complete evidence rules in their canonical owner.
- Updated BUILD_SYSTEM, JNI_ABI, CKARTA_FUNCTION_FLOW, WORK_STATE and WORK_LOG.

## Verification status

- Source/document transformations and intended test wiring have been read back from the prepared changes.
- Exact-commit Windows UCRT64 GitHub Actions is pending. No local MSYS2 UCRT64, Windows JVM or Windows test execution is claimed.

## Remaining

- Confirm the native test passes on Windows UCRT64 CI; inspect its log markers and the exact workflow head SHA before recording success.
- After RT-2 is verified, continue with RT-6 (`CK_REQUEST_FAILING` caller/lifetime analysis), then JAVA-9 public static entry point and task `Error` handling.
- Production listener/worker wiring, cross-layer network request identity, global network completion drain, HTTP/Servlet integration, TLS, Servlet TCK, fuzz/sanitizer, reproducible benchmarks, and clean-machine deployment remain separate gates.

## User-side verification

After syncing the verified commit, run `make clean && make test && make release && make clean` in the MSYS2 UCRT64 shell with Windows JDK 21. This environment did not run those local commands.
