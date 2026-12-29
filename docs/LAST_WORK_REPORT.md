# Last Work Report — PE audit and UCRT64 Actions environment fix

Date: 2026-12-29
Branch: UCRT64-dev
Prior implementation commit: `a4a92df3e39d977d46e3064370afb7850e741498`

## Changes

- Added a recursive static PE import audit for the product EXE and JDK 21 `jvm.dll`; debug and release invoke it.
- Added a Windows PowerShell release-smoke probe that removes MSYS2 variables and limits the child PATH to System32.
- Read the previous exact-baseline Actions failure and found it stopped in the environment-check step, before build: MSYS2 could not find bare `javac` on PATH.
- Updated the workflow to resolve `javac.exe` and `java.exe` under the configured `JAVA_HOME` using `cygpath`, rather than relying on PATH propagation into the MSYS2 shell.
- Synchronized BUILD_SYSTEM, WORK_STATE and WORK_LOG. No C/Java runtime source was changed.

## Verification

- The user reported the preceding baseline's UCRT64 `make test` and `make release` passed; that does not verify the new audit or workflow fix.
- GitHub Actions run `52551936399` failed at `javac: command not found` in `Verify UCRT64 environment`; build/test and release were skipped. This is a workflow environment-path failure, not evidence of a product compile failure.
- The PE audit script passed local `bash -n`. No Windows PE audit, PowerShell run, build or JVM runtime check has been performed in this editing environment.
- The workflow triggered by commit `a4a92df3e39d977d46e3064370afb7850e741498` was still in progress at inspection; it uses the old workflow version and does not yet validate this path fix.

## Next gates

1. Confirm the next exact-HEAD Actions run passes environment setup, build/tests, PE audit, release and clean.
2. Re-run `make clean && make test && make release && make clean` locally in MSYS2 UCRT64 with Windows JDK 21.
3. Run `powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\scripts\verify-windows-runtime.ps1` in 64-bit Windows PowerShell.
4. Verify the release on a separate clean Windows x64 machine without MSYS2 installed.
5. Only after these deployment gates, continue with Winsock/IOCP networking.
