# Last work report

## Slice

Research the feasibility and security value of converting Ckarta native memory allocation to Windows APIs.

## Baseline and mandatory startup

- Completed the required startup order: root `WORKING_RULES`, `docs/WORK_PROMPT.txt`, `docs/DOCUMENT_MAP.md`, `docs/WORK_STATE.md`, live branch/HEAD/tree/branches/PRs/CI, then the relevant runtime, security, build, JNI, connection ownership, thread and reference documents.
- Working branch: `UCRT64-dev`. Pre-documentation HEAD: `0f1dbc2764b325db6af9de04615df7ec905b07e0`.
- The exact-head Windows x64 MSYS2 UCRT64 + OpenJDK 21 workflow #1412 / ID 53073457312 passed before documentation changes.
- No local repository checkout or local UCRT64 toolchain was available; source and Git operations used the live GitHub repository.

## Findings

- Direct source-call inventory covered 23 product C files and 25 native-test C files. Product-owned dynamic allocation uses UCRT/CRT `malloc`/`calloc`/`free`; no direct Win32 heap or virtual-memory allocation calls were found. The scan does not cover allocations inside external DLLs, HotSpot or the Windows runtime.
- Ckarta-owned C allocations are technically migratable to `HeapAlloc`/`HeapFree`, but a blanket replacement provides no established memory-safety or isolation benefit. A private heap is still within the same process; `VirtualAlloc` is page-level memory management, not a general small-object replacement.
- IOCP `OVERLAPPED` operation records and buffers must remain address-stable until completion retirement and result release. The maximum accepted SEND is 1 MiB; a fixed-size private heap cannot be assumed to support that single allocation under the documented Windows limits.
- OpenSSL owns its objects and has separate optional allocator hooks/secure heap; Java heap objects remain HotSpot-owned. JNI `NewDirectByteBuffer` does not transfer ownership of the backing native memory to Java.
- Recommendation: retain the current CRT allocator for ordinary Ckarta allocations; prioritize ownership/lifetime, size and resource bounds, failure-path testing and supported memory diagnostics. Consider domain-specific pools or page allocators only for a proven use case.

## Documentation changes

- Added `docs/MEMORY_ALLOCATION_RESEARCH.md` as the sole owner of the feasibility/security assessment.
- Updated `docs/DOCUMENT_MAP.md` registry and task routing.
- Added the Windows memory API source entries to `docs/REFERENCE_SOURCES.md`.
- Added the source-scan result and pre-documentation CI baseline to `docs/WORK_STATE.md`.
- Appended this slice to `docs/WORK_LOG.md` and replaced this handoff.
- No C/Java source, tests, build scripts, ABI, ownership contract or normative allocator policy changed. `WORKING_TREE.md` was not updated because it is a directory guide, not the document registry.

## Verification and limitations

- Workflow #1412 / ID 53073457312 passed its UCRT64/JDK environment check, Debug build/test, Release build, clean and post-job cleanup on the pre-documentation HEAD. It is not a CI run of this documentation commit.
- The job log contains two `CKARTA_BUILD_OK` markers and one each of `CKARTA_IOCP_CONNECTION_CONSUMER_GLOBAL_DRAIN_OK`, `CKARTA_IOCP_ACCEPT_DEFERRED_PUBLISH_AUTO_RETRY_OK` and `CKARTA_IOCP_ACCEPT_DEFERRED_PUBLISH_SHUTDOWN_CLEANUP_OK`.
- No local build/test, post-change CI, Application Verifier/Full Page Heap, UMDH, ETW heap tracing, sanitizer, fuzz, TSan or benchmark was performed or claimed.
- The source scan is a direct-call inventory, not a runtime memory census or exhaustive dependency audit. The fixed-heap threshold wording on two Microsoft API pages differs; the report preserves the discrepancy and requires target-runtime verification before any such design.

## Next gate

Do not start a global allocator migration. A future proposal should select one bounded Ckarta-owned memory domain, state the specific security/resource/performance objective, and prove allocation/free pairing, failure rollback, IOCP completion retirement, JNI/Java borrows, heap teardown, memory diagnostics and measured workload behavior before changing the implementation.
