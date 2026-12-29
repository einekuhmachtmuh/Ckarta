# Last Work Report — UCRT64-only Platform Direction

Date: 2026-12-29
Branch: UCRT64-dev
Baseline HEAD: f710c3ff70c696b532e62d21ca197189ac916bf0

## User-approved scope

Ckarta on UCRT64-dev is an independent Windows x64/UCRT product. Linux/main requirements, Linux CI, Linux runtime parity, and cross-platform preservation are no longer product requirements or implementation gates. The required implementation direction is aggressive, evidence-based optimization using documented native Win32/Winsock APIs.

## Changes committed

- Root WORKING_RULES and docs/WORK_PROMPT.txt now define the UCRT64-only product mandate.
- docs/rules/PROJECT_CONTRACTS.md now makes documented Win32/Winsock the primary platform contract, prohibits POSIX compatibility layers solely for source similarity, and requires Windows-native completion/lifetime design.
- docs/WORK_STATE.md resets the implementation gates around UCRT64 build, native threading, Winsock ownership, IOCP, Windows CI, PE dependency closure, and Windows product tests.
- docs/DOCUMENT_MAP.md routes platform work to Windows-native contracts.
- docs/EVENT_BACKEND.md now defines IOCP completion semantics, OVERLAPPED lifetime, cancellation races, batching, error domains, and shutdown.
- docs/COMPLETION_NOTIFICATION_RESEARCH.md now defines IOCP-based internal completion delivery.
- docs/BUILD_SYSTEM.md removes Linux build parity as a target and states the Windows-only build contract.
- docs/THREAD_MODEL.md and docs/WORKING_TREE.md now describe native Windows direction.
- Linux platform comparison, pthread, and io_uring research documents are explicitly marked historical/non-normative.

## Verified repository facts

- Current source is still Linux/POSIX, not Windows-native.
- Root Makefile uses Linux JNI paths, ELF rpath, and -pthread.
- c/platform/ck_socket.c uses POSIX int descriptors and errno.
- c/event/ck_event_loop.c uses epoll; c/event/ck_completion_notification.c uses eventfd.
- Connection registry, completion queue, and JNI runtime contain pthread dependencies.
- No Windows IOCP/Winsock implementation, UCRT64 build script, or UCRT64 CI workflow exists in the inspected tree.
- The current branch had no Actions runs and no open PR at the time of inspection. Linux/main CI was intentionally not treated as a gate.

## Not done / not verified

- No C/Java source implementation was changed in this slice.
- No Linux-only source or tests were deleted; their UCRT64 value has not yet been evaluated against a complete Windows replacement.
- No UCRT64 compile, native tests, Windows runtime, JNI bootstrap, PE import/dependency audit, or performance benchmark was run.
- The local container could not clone the repository in the previous attempt because DNS resolution for github.com failed. GitHub repository file APIs were used for this documentation update.

## Next implementation order

1. Create deterministic MSYS2 UCRT64 build entry point and Windows CI; replace Linux-only Makefile flags and JNI paths.
2. Replace pthread use with measured native Win32 synchronization and CRT-compatible worker lifecycle.
3. Replace POSIX socket fd/result/error assumptions with Winsock SOCKET ownership.
4. Replace epoll/eventfd with overlapped Winsock + IOCP, including operation/buffer/OVERLAPPED lifetime, cancellation, completion batching, and shutdown.
5. Port/rewrite tests for Windows semantics; remove obsolete Linux-only source/tests after dependency and reference review.
6. Verify JDK 21 JNI loading, clean-machine dependency closure, and reproducible Windows benchmarks.

Detailed current state and gates are in docs/WORK_STATE.md.
