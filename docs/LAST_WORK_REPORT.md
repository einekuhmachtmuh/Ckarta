# Last Work Report — add PE import-closure and isolated-PATH runtime verification

Date: 2026-12-29
Branch: UCRT64-dev
Baseline: `d165b6a75837b159b380ff714803c03ed6459ab9`

## Plan gate

The current WORK_STATE sequence places PE dependency closure and Windows runtime deployment verification before the next Winsock/IOCP implementation slice. The user-reported prior-baseline `make test` and `make release` results close only the JNI/software-completion smoke/build gate; they do not establish dependency closure or clean-runtime loading.

## Changes

- Added `scripts/audit_pe_dependencies.sh`. It recursively inspects `objdump -p` DLL imports for the product EXE and Windows JDK 21 `jvm.dll`, resolving the executable against its output directory/System32 and JVM modules against the JVM DLL directory, `JAVA_HOME/bin`, and System32.
- The static audit rejects unresolved imports, dependencies found only in the UCRT64 toolchain directory, and MSYS/Cygwin/winpthreads runtime imports. `scripts/build.sh` invokes it for both debug and release.
- Added `scripts/verify-windows-runtime.ps1` to run the release JNI/JVM smoke on 64-bit Windows with child PATH limited to System32 and `MSYSTEM`/`MINGW_PREFIX` removed.
- Updated BUILD_SYSTEM, WORK_STATE, WORKING_TREE and README; appended WORK_LOG. No C/Java/network source changed.

## Verification

- Local `bash -n` passed on the new PE audit script.
- The user reported that the preceding baseline `d165b6a75837b159b380ff714803c03ed6459ab9` passed UCRT64 `make test` and `make release`. Those results predate the newly wired audit and do not verify this commit.
- This editing environment has Linux `/usr/bin/gcc` only; MSYS2 UCRT64, Windows `objdump`, Windows PowerShell and Windows loader are unavailable. No PE audit execution, Windows build, PowerShell runtime probe, JVM launch or clean-machine test is claimed.

## Next gates

1. Run `make clean && make test && make release && make clean` in MSYS2 UCRT64 with Windows JDK 21.
2. Run `powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\scripts\verify-windows-runtime.ps1` from 64-bit Windows PowerShell.
3. Verify the release package on a separate clean Windows x64 machine without MSYS2 installed.
4. After those deployment gates have evidence, proceed with Winsock SOCKET ownership, AcceptEx, WSARecv/WSASend, overlapped-operation cancellation/retirement and shutdown drain.
