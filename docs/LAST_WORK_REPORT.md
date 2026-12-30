# Ckarta implementation report — 2026-12-30

## Scope and branch

Work performed on `UCRT64-dev`, based on HEAD `e8a73c270293b6edb154e572410832725cefdc1b`. The product remains Windows x64 / MSYS2 UCRT64.

## Build and PE audit changes

- Removed `%JAVA_HOME%/bin/server/jvm.dll` as a PE audit root. The build no longer recursively inspects the JDK JVM or runtime imports reachable only from that JDK root.
- Retained recursive static import-closure verification for `ckarta.exe`, including rejection of MSYS/Cygwin/winpthreads imports and the PE HIGH_ENTROPY_VA, DYNAMIC_BASE and NX_COMPAT checks.
- Retained OpenSSL direct-import detection, required-`libssl` check for selected TLS source, app-local staging of both `libssl-4-x64.dll` and `libcrypto-4-x64.dll`, and byte-equality verification.
- Changed the PE audit to require those exact OpenSSL DLLs to resolve from the executable directory, then stop traversal at those external DLLs. The OpenSSL DLLs' own PE import tables are no longer audited.
- Retained the debug OpenSSL probe's PE check for its direct imports and the child-`PATH=System32` runtime load test. The probe no longer recursively audits the OpenSSL DLLs.
- No global `VCRUNTIME140_1.dll` exemption was added. A VC Runtime DLL imported through Ckarta's own PE dependency graph remains subject to the normal audit.

## Documentation

Updated `docs/BUILD_SYSTEM.md`, current build state and OpenSSL audit description in `docs/WORK_STATE.md`, appended this work to `docs/WORK_LOG.md`, and replaced this handoff. `DOCUMENT_MAP.md` did not require a routing change.

## Verification

Source and documentation were read from the current branch before editing. The changed strings were guarded by uniqueness assertions, and the Git update uses the inspected HEAD as an expected-SHA lease.

At commit preparation, Windows UCRT64 CI for this change is pending. No local Windows compiler, PE inspection or Windows loader execution is available here. Do not treat these changes as built or tested until the branch workflow succeeds; the user's own MSYS2 verification also remains outstanding.

## Next work

After the build-contract change is verified, resume the outstanding Java/native async lifecycle work, starting with queued-callback rejection retirement and its task/lifetime ownership tests. Production IOCP dispatch/global drain and TLS/Servlet integration remain separate larger gates.
