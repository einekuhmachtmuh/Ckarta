# Last Work Report — 2026-12-29

## Scope and baseline

Documentation-only build/platform contract update on branch `UCRT64-dev`.

Task-start HEAD: `cc5ccb428267bfe136f67640fe3aeb845fd9ca9c`.

## Work completed

1. Added `docs/BUILD_SYSTEM.md` as the canonical build-system owner. It defines `scripts/build.sh debug|release|clean`, mode semantics, independent output trees, C preprocessor macros, Java build-time source generation, test isolation, UCRT64 preflight, Windows JDK/JNI linking, MSYS2 runtime separation, PE dependency audit and clean Windows release acceptance.
2. Expanded `docs/WIN32_LINUX_PLATFORM_RESEARCH.md` with UCRT64 environment distinctions, runtime deployment categories, native Win32/Winsock API priority, handle/error distinctions, IOCP/OVERLAPPED lifetime, Windows synchronization/thread requirements and authoritative references.
3. Updated `docs/rules/PROJECT_CONTRACTS.md`, `docs/PTHREAD_COMPATIBILITY_RESEARCH.md` and `docs/THREAD_MODEL.md` to align compiler, thread/synchronization and platform API requirements.
4. Updated `docs/EVENT_BACKEND.md` and `docs/COMPLETION_NOTIFICATION_RESEARCH.md` to define their Windows IOCP/UCRT64 boundary and cross-reference the build contract.
5. Updated `docs/WORK_STATE.md`, `docs/DOCUMENT_MAP.md` and `README.md` with branch-specific status, build-system routing, implementation blockers and verification gates.
6. Appended this session to `docs/WORK_LOG.md`.

## Verified branch facts

- Branch: `UCRT64-dev`; task-start HEAD was `cc5ccb428267bfe136f67640fe3aeb845fd9ca9c`.
- The tree had no `scripts/` directory or `scripts/build.sh`.
- The root Makefile uses Linux-specific JNI include/library paths, ELF rpath, colon Java classpaths, POSIX build utilities and shared `-pthread` flags.
- The current `.github/workflows/build-smoke.yml` configures Ubuntu 24.04/OpenJDK 21 and runs `make test`; no UCRT64 workflow was configured and no run existed on this branch at task start.
- The connection registry uses pthread mutex APIs; this does not prove that a product PE imports `libwinpthread-1.dll`.

## Persisted design constraints

- UCRT64 is the Windows build toolchain environment (x86_64 MinGW-w64 GCC + UCRT), not the product runtime environment.
- `msys-2.0.dll`/Cygwin runtime and MSYS2 PATH are prohibited product dependencies. UCRT, MinGW support DLLs and JDK/JVM are separately classified dependencies and must be audited.
- Native Winsock/Win32 APIs are preferred over a POSIX facade. Windows `SOCKET`, generic `HANDLE`, Winsock errors and Win32 errors remain distinct.
- C debug metrics use preprocessor control; test hooks use a separate test-build macro and test translation units are excluded from release.
- Java has no C-style preprocessor. Release requires build-time source selection/generation before `javac`; a runtime boolean/property is not equivalent.
- Java inline debug blocks use explicit source-generation markers; test-only blocks belong only to test-support manifests. The generator is specified but not implemented.
- Windows debug interval measurements should use documented `QueryPerformanceCounter`/`QueryPerformanceFrequency`, not a POSIX clock dependency; QPC is not UTC wall-clock time.
- Windows JDK 21 JNI import/link/load strategy remains PENDING until a real UCRT64 build/launch verifies the exact toolchain artifacts.
- Windows socket-handle migration, IOCP completion backend and native Windows synchronization are not implemented.

## Verification and limits

- Read branch rules, canonical documents, live branch/tree, current Makefile, README and Linux CI workflow.
- Checked the cited MSYS2 and Microsoft official reference pages and linked them in canonical docs.
- Target file versions were fetched at task-start branch head before editing; subsequent files were fetched again at the branch head for this commit.
- No C/Java source, Makefile, build script, test or workflow was changed.
- No build or test was run. No UCRT64 compile, PE import/delay-import inspection, runtime dependency closure audit or clean Windows launch test was performed.
- The documents specify future acceptance gates; they do not claim UCRT64 support has been implemented.

## Next actionable step

Implement `scripts/build.sh` and its debug/release source-manifest machinery on this branch while preserving Linux CI compatibility. Then complete the cohesive socket-handle and IOCP/thread platform slices, validate the Windows JDK/JNI path, add UCRT64 CI, and claim runtime independence only after PE dependency and clean-machine tests.
