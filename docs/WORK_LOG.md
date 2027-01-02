# Ckarta Work Log

Append-only record. Add one concise entry per completed work session; keep technical detail in the owning specialist documents.

## 2026-12-29 — Work-document architecture restructuring

- Read the former long-form root rules, all 46 initial docs files, and the relevant Numanoit and Silk reference entry/index/status documents.
- Replaced the large root rules file with a concise plain-text startup entry and preserved all 25 original rule sections in four detailed files under docs/rules/.
- Added docs/WORK_PROMPT.txt and docs/DOCUMENT_MAP.md, and synchronized README, WORK_STATE, WORKING_TREE, and the handoff workflow.
- Scope: documentation/workflow structure only. No C/Java source, build scripts, tests, CI configuration, or runtime implementation changed.
- No build or executable tests were run for that documentation-only task.

## 2026-12-29 — Root rules rename and authoring standards

- Replaced the root rules entry with extensionless WORKING_RULES, written fully in English as plain text.
- Added docs/MARKDOWN_LATEX_RULES.txt and docs/NAMING_CONVENTIONS.txt as the canonical plain-text standards for Markdown/LaTeX and Ckarta naming/formatting.
- Adapted naming rules to the existing ck_/CK_/CKARTA_ and Java org.ckarta conventions; no source identifiers were mass-renamed.
- Updated the document map, startup prompt, README, state, references, detailed rule ownership, and every current document path reference found in the repository search review.
- Fixed a malformed DOCUMENT_MAP table row and kept a single owner for naming rules by delegating from PROJECT_CONTRACTS.
- Verified that the former extension-bearing root path is absent from the live tree and fetches as 404; the extensionless file and both new standards are present.
- Read back the root entry and both new standards; all are English-only and use plain-text structure. Verified both standards are indexed in DOCUMENT_MAP and WORK_PROMPT.
- Compared the task-start and final path/doc commit: changed paths are limited to WORKING_RULES rename, README, and docs. No C/Java source, tests, Makefile, build scripts, or CI files changed.
- No build or executable tests were run because no executable input changed. GitHub code-search snippets remained tied to an older commit snapshot and were not treated as current content.

## 2026-12-29 — UCRT64 portability preflight

- Re-read the mandatory startup documents and routed the task through the Win32/Linux platform, event backend, connection ownership, thread model, and toolchain contracts.
- Verified live `main` baseline `af29b873c567456f500481c6bcd5c8109178d232`; no open PRs were present. The `build-smoke` run for that exact HEAD (`52499953689`) was still `in_progress`, so the Linux verification gate was not marked passed.
- Performed a targeted, not repository-wide, source review of the socket boundary, listener, connection, registry, HTTP reader, output writer, event loop, and their related tests. Confirmed that the shared socket contract still exposes POSIX `int` handles/`ssize_t` and that reader/writer code interprets `errno` directly.
- Confirmed that registry implementation uses pthread mutex APIs, the connection race test uses pthread create/join, and the Makefile applies `-pthread` through shared build flags. Corrected the obsolete contrary statement in `PTHREAD_COMPATIBILITY_RESEARCH.md`; the UCRT64 PE import result remains unverified.
- No C/Java source, tests, Makefile, build script, or CI configuration was changed. No UCRT64 build, Windows runtime test, dependency/import audit, or new Linux test run was performed. The socket-handle migration remains gated on a passing current-HEAD CI run and the subsequent complete source rescan.

## 2026-12-29 — Preserve UCRT64 preflight on UCRT64-dev

- Created `UCRT64-dev` from the then-current main HEAD `abca5c2c31478e223aa246a3579d380a996029ed`, preserving the previous UCRT64 portability preflight commit and its three documentation changes.
- This branch is the active workspace for subsequent UCRT64 work. No source/build/test/CI implementation is implied by the branch creation.
- No pull request has been opened.

## 2026-12-29 — UCRT64 and build-system documentation contract

- Read the UCRT64-dev startup/routing documents, current Makefile, Linux CI workflow, platform/socket/event/thread/pthread research, project/runtime/evidence rules, naming and Markdown rules.
- Verified this branch has no `scripts/` directory or `scripts/build.sh`; root Makefile uses Linux JNI paths, ELF rpath, colon Java classpaths and shared `-pthread` flags. Existing workflow configures Ubuntu 24.04/OpenJDK 21 only; no UCRT64 branch run existed at task start.
- Added `docs/BUILD_SYSTEM.md` as canonical owner for `scripts/build.sh debug|release|clean`, C preprocessor compile-out, Java build-time source generation, test isolation, UCRT64 preflight, JNI link/load, runtime DLL dependency policy and verification.
- Expanded Win32/Linux platform policy to distinguish MSYS2 build tools, UCRT, MinGW support DLLs and forbidden MSYS/Cygwin runtime dependency; documented preferred native Win32/Winsock APIs, distinct handles/errors and QueryPerformanceCounter-based interval timing.
- Specified Java debug source markers and their debug/release/test generation rules; the generator remains unimplemented.
- Synchronized project compiler/platform contracts, pthread and thread implementation guidance, event/completion backend routing, WORK_STATE gates, DOCUMENT_MAP and README status.
- Documentation only: no C/Java source, Makefile, build script, tests or CI workflow changed. No Linux build/test, UCRT64 compile, PE import audit or clean Windows runtime test was performed.
- UCRT64 runtime independence and Windows build remain unverified; these docs define acceptance criteria rather than report implementation completion.

## 2026-12-29 — Index BUILD_SYSTEM in canonical document map

- Re-read branch \`WORKING_RULES\`, startup/workflow instructions, DOCUMENT_MAP, WORK_STATE, DOCUMENT_CONTROL, Markdown rules, and BUILD_SYSTEM.
- Found BUILD_SYSTEM was already listed in task routing but its separate ownership section had been appended after the document-change rules as section 11.
- Moved the Build system and toolchain owner entry before task routing, renumbered subsequent sections, and retained the existing build task route.
- Added BUILD_SYSTEM to WORK_STATE's authority-entry list; no new procedure or technical contract was duplicated.
- Documentation/index-only change. No source, build, test, or CI files changed; no build or executable tests were run.


## 2026-12-29 — UCRT64 readiness and response-workflow review

- Re-read the branch startup rules, work prompt, document map, work state, build contract, Win32/Linux platform research, event backend, pthread/thread contracts, and naming rules.
- Added the concise user-facing response and UCRT64 local-test handoff rule to the canonical `docs/WORK_PROMPT.txt`; did not duplicate it in the compatibility-only CODEX prompt.
- Reorganized WORK_STATE's next-gate sequence, removed duplicated stale Linux follow-up numbering, and made the still-pending main Linux CI prerequisite explicit.
- Clarified that BUILD_SYSTEM section 9 records a historical source baseline, not live branch state.
- Confirmed `scripts/build.sh` is absent; root Makefile remains Linux-oriented; current socket/event/notification implementation still contains POSIX/Linux assumptions; Windows IOCP/thread/JNI implementation and UCRT64 execution verification remain incomplete.
- The current main HEAD's `build-smoke` run was still queued at review. Per the existing WORK_STATE readiness gate, no source/build implementation was started before that Linux baseline was verified.
- No C/Java source, tests, Makefile, build script, or CI workflow changed. No build or executable tests were run. Existing Linux backend sources were retained because they remain the Linux executable baseline and regression reference.


## 2026-12-29 — UCRT64 specialist-document consistency pass

- Read the completion-notification research, historical Win32 source audit, connection-ownership contract, README, document-control rules, and Markdown authoring standard against the current UCRT64 source baseline.
- Corrected the duplicated/out-of-order section numbers in `docs/COMPLETION_NOTIFICATION_RESEARCH.md`; the Linux eventfd decision and future Windows IOCP boundary remain separately described.
- Kept `docs/WIN32_SOURCE_AUDIT_2026-09-10.md` as a dated historical audit, not current status. No Linux backend source was deleted because the Linux socket/event implementation and tests remain the active executable backend and regression reference.
- Reconfirmed that the current `main` root WORKING_RULES is the authoritative work-rule entry and that main's latest `build-smoke` run was still pending at the final review.
- Documentation only; no C/Java source, tests, build scripts, Makefile, or CI workflow changed. No build or executable tests were run.


## 2026-12-29 — Final UCRT64 documentation and source-boundary review

- Restarted from the authoritative main `WORKING_RULES`, branch `WORK_PROMPT`, `DOCUMENT_MAP`, and `WORK_STATE`; rechecked live branch heads, open PRs, and the exact latest-main Actions run.
- Main HEAD remained `8baa3701c76631bea92504cc826f2a102bc7af6f`; its `build-smoke` run `52505953062` remained `queued`. The branch has no UCRT64 CI run and no open PR. The existing WORK_STATE source/build implementation gate therefore remains blocked; no source/build implementation was started.
- Targeted source/blob and GitHub code-search review confirmed pthread use in `c/connection/ck_connection_registry.[ch]`, `c/completion/ck_completion_queue.[ch]`, and `c/jni/ck_jni_runtime.[ch]`; pthread is also used by the connection/error/completion/reader concurrency tests and the JNI thread benchmark. No WinSock/IOCP implementation symbols were found in current C source search.
- Confirmed the Linux platform code and tests remain valuable: `c/platform/ck_socket.c`, `c/event/ck_event_loop.c`, `c/event/ck_completion_notification.c`, `c/event/ck_io_uring_probe.c`, and Linux socket/epoll/eventfd integration tests provide the existing Linux backend and regression/reference behavior. No Linux source was deleted.
- Updated `docs/PTHREAD_COMPATIBILITY_RESEARCH.md` with the complete observed pthread-use inventory and moved its UCRT64 synchronization subsection into the correct section order.
- Updated `docs/THREAD_MODEL.md` to identify all current shared pthread-dependent modules, and reordered `docs/WORK_STATE.md` so the Ckarta-owned thread/synchronization boundary precedes Windows IOCP implementation.
- No C/Java source, tests, Makefile, build script, or CI workflow changed. No Linux build/test or UCRT64 compile/runtime/dependency audit was run. A local Git clone was unavailable because the container could not resolve github.com; GitHub source and tree data were used for static review.


## 2026-12-29 — UCRT64-only platform mandate

- User explicitly changed product scope: UCRT64-dev is an independent Windows x64/UCRT project; Linux/main requirements, CI, runtime parity, and implementation gates no longer apply.
- Updated root WORKING_RULES and docs/WORK_PROMPT.txt with the Windows-native implementation mandate: documented Win32/Winsock first, aggressive Windows-specific optimization, no POSIX facade solely for source compatibility, and Linux source retained only where verified useful.
- Rewrote PROJECT_CONTRACTS platform policy, WORK_STATE implementation gates, DOCUMENT_MAP routing, EVENT_BACKEND IOCP contract, COMPLETION_NOTIFICATION_RESEARCH IOCP delivery contract, BUILD_SYSTEM scope, THREAD_MODEL policy, and WORKING_TREE platform descriptions. Marked Linux epoll/io_uring/pthread/platform comparison documents as historical research.
- Current source remains Linux/POSIX: root Makefile uses Linux JNI paths and -pthread; socket source uses POSIX descriptors; event backend uses epoll; notification uses eventfd; connection/JNI/completion sources use pthread. No source implementation or Linux-source deletion was performed in this documentation slice.
- Live branch baseline before edits: UCRT64-dev HEAD f710c3ff70c696b532e62d21ca197189ac916bf0; latest branch had no Actions runs and no open PR. main HEAD/CI are not acceptance gates under the new scope.
- Local clone was unavailable in the prior attempt because container DNS could not resolve github.com. No UCRT64 compiler, Windows runtime, build, test, PE import audit, or performance measurement was executed in this turn.
- Next implementation slice must establish a native UCRT64 build/Windows CI path, then replace pthread dependencies, POSIX socket representations, epoll/eventfd, and Linux-only tests with native Windows contracts. Do not claim implementation or performance gains until built and tested on Windows.


## 2026-12-29 UCRT64 branch disposition

- Confirmed UCRT64-dev as the independent product branch and read its branch rules and document map.
- Replaced pthread-based runtime concurrency with _beginthreadex, Win32 handles, CRITICAL_SECTION and CONDITION_VARIABLE.
- Replaced eventfd notification with a bounded queue and dedicated software IOCP notification port; data and close-control completion keys are distinct.
- Replaced Linux connection/registry transport ownership with atomic connection lifecycle and SRWLOCK-protected generation handles.
- Added explicit Java TerminalEvent ordinal mapping and corrected JNI dispatchAsync descriptor for two ByteBuffer arguments.
- Added Windows-native queue/request/registry/JNI bridge tests and debug/release/clean UCRT64 build workflow.
- Removed POSIX socket/event/readiness transport and tests that only covered the removed Linux path; retained HTTP parser/framing/input/body/response semantics.
- Windows socket-attached IOCP (AcceptEx/WSARecv/WSASend), operation lifetime/cancellation, full server and Servlet 6.1 TCK remain unimplemented.
- No Windows compilation/runtime/tests were available in this environment; exact-head Windows Actions execution is mandatory before marking tests passed.


## 2026-12-29 — Repair the UCRT64 build path after user-reported compiler errors

- Re-read the live UCRT64-dev WORKING_RULES, WORK_PROMPT, DOCUMENT_MAP, WORK_STATE, BUILD_SYSTEM and source/test callers.
- Diagnosed two independent causes in the old Makefile: it included the Linux JNI platform directory instead of Windows `include/win32`, and it compiled Linux epoll/eventfd/netinet socket sources into the Windows target.
- Replaced the JNI completion queue with a Win32 bounded ring using CRITICAL_SECTION, CONDITION_VARIABLE and a dedicated IOCP software notification port.
- Replaced the pthread JNI runtime with _beginthreadex/Win32 synchronization and dynamic loading of Windows JDK 21 `jvm.dll`; corrected the JNI dispatchAsync descriptor for both ByteBuffer parameters.
- Reworked C main into a software-completion/JNI smoke path without epoll, eventfd or POSIX sockets.
- Ported the completion queue and request terminal/error race tests to Win32 threads.
- Added the UCRT64 build script with checks for the Windows JNI headers (`include/win32/jni_md.h`) and `bin/server/jvm.dll`, plus build/test/release/clean profiles.
- Converted root Makefile to thin aliases; `make test` now delegates to `scripts/build.sh debug` and no longer compiles the Linux source list.
- Replaced Ubuntu/Linux CI with Windows 2022 + MSYS2 UCRT64 + Windows JDK 21.
- Removed obsolete POSIX socket/event/readiness/connection source and Linux-only tests; retained transport-independent HTTP parser/framing/input/body/response components.
- Updated build, architecture, thread, connection, cancellation, event, function-flow, ServletInputStream and work-state documents to distinguish software completion from the still-unimplemented Winsock network IOCP backend.
- Verification limitation: this editing environment has no MSYS2 UCRT64 compiler or Windows runtime. No build, native/Java test, JVM run, PE audit or Windows CI success is claimed. The exact branch HEAD must be tested on a Windows runner and by the user in their UCRT64 shell.

## 2026-12-29 — Repair typed JNI Invocation pointer and UCRT64 Java tool references

- Re-read the active branch startup rules, document-routing and runtime/build owners; confirmed the branch HEAD before editing.
- Reproduced the reported source/header inconsistency by inspection: `ck_jni_runtime.c` resolves, invokes, and clears `runtime->create_java_vm`, but `struct ck_runtime` had no such member.
- Added runtime-owned `ck_jni_create_java_vm_fn_t` with the JDK 21 `JNI_CreateJavaVM(JavaVM **, void **, void *)` signature and `JNICALL` calling convention; cleared it before releasing `jvm.dll`. Cross-checked the declaration and Windows calling convention against OpenJDK 21.0.8-ga `jni.h` and `jni_md.h`.
- Found and repaired latent `set -u` failures in `scripts/build.sh`: Java compile/run commands referenced undefined `JAVAC_WIN` and `JAVA_WIN` although the script defines `JAVAC` and `JAVA`.
- Updated BUILD_SYSTEM, THREAD_MODEL, WORK_STATE and this handoff/log to keep function-pointer ownership, unload order and verification status consistent.
- Verification: static source/document inspection only. No local MSYS2 UCRT64 compiler or Windows runtime is available here; no C build, Java tests, JVM smoke or PE audit is claimed as passed. The updated branch HEAD must complete the Windows Actions workflow and the user's UCRT64 run.


## 2026-12-29 — Repair NativeRequest metadata validation and preserve Java failure diagnostics

- Traced the reported `status=-1` through Java async dispatch and the native completion router. Request ID/owner/lifetime matching succeeded; the negative route result was the expected native mapping of a Java worker failure, not a queue notification or identity error.
- Found that `NativeRequest` compared the complete metadata length against `ByteBuffer.remaining()` after consuming its three 32-bit length fields. The comparison therefore omitted the 12-byte header from one side and rejected valid C-produced metadata.
- Snapshot the original metadata remaining length before reading the fields; retain the existing 13-byte fixed-layout and non-negative field checks.
- Added `NativeRequestTest` for valid metadata, method/target/protocol views, connection-close flag, caller buffer position, and malformed negative length. Wired it into the UCRT64 debug Java test target.
- Added request-correlated Java exception type/message/stack diagnostics to the async worker failure path and a request-correlated diagnostic for executor rejection. No Throwable or stack trace crosses JNI or reaches clients.
- Added durable build/test failure capture and exception-diagnostic requirements to WORK_PROMPT; synchronized WORK_STATE, BUILD_SYSTEM and JNI_ABI.
- The editing environment is Linux without MSYS2 UCRT64; no UCRT64 `make test`, Windows JVM smoke, release build, or PE audit is claimed. Exact-HEAD Windows Actions and user-side UCRT64 verification remain required.


## 2026-12-29 — Correct NativeRequest payload slice offsets found by regression test

- The new Java 21 regression test first exposed a second defect after the total-length check was corrected: `NativeRequest` began all three payload slices at offset 13, although the C wire layout has only 12 bytes of length fields and begins method bytes at offset 12.
- Corrected method, target and protocol slice offsets to use the 12-byte header boundary; the connection-close flag remains at offset `12 + method_length + target_length + protocol_length`.
- Replaced repeated fixed-layout literals with `LENGTH_HEADER_BYTES` and `FIXED_METADATA_BYTES` constants, preserving the 13-byte fixed total for the trailing flag.
- Verified the standalone `NativeRequestTest` with OpenJDK 21 on Linux: `javac --release 21 -Xlint:all -Werror` and `java -ea` completed with `CKARTA_NATIVE_REQUEST_OK`. This is a Java unit check only, not UCRT64 `make test` or Windows JVM smoke.


## 2026-12-29 — Add PE import-closure and isolated-PATH runtime verification

- Added `scripts/audit_pe_dependencies.sh`; debug/release now recursively inspect PE imports for the product executable and Windows JDK 21 `jvm.dll`, using the corresponding application/JVM search directories plus Windows System32. Unresolved imports, UCRT64-bin-only dependencies, and MSYS/Cygwin/winpthreads imports fail the build.
- Added `scripts/verify-windows-runtime.ps1` to launch the release JNI/JVM smoke with child PATH restricted to System32 and MSYS2 environment variables removed; this is an isolated-PATH check, not a separate clean-machine claim.
- Updated BUILD_SYSTEM, WORK_STATE, WORKING_TREE and README. No runtime/network source was changed; the Winsock/IOCP implementation gate remains downstream of deployment verification.
- User-reported `make test` and `make release` passed on the preceding baseline, but do not include these new checks.
- Local validation: `bash -n` passed for the PE audit script. No UCRT64 objdump, Windows PowerShell, PE audit execution, build, JVM launch or clean-machine test was available here; the new checks remain unverified pending Windows execution.


## 2026-12-29 — Fix Windows Actions Java path in the UCRT64 shell

- Inspected the failed Actions run for baseline `d165b6a75837b159b380ff714803c03ed6459ab9`. The failure occurred in `Verify UCRT64 environment` before build: the MSYS2 shell could not resolve bare `javac` from PATH; compile/test and release steps were skipped.
- Updated `.github/workflows/build-smoke.yml` to convert `JAVA_HOME` with `cygpath`, verify the Windows JDK executables, and invoke `javac.exe`/`java.exe` by explicit path. This matches `scripts/build.sh` and removes dependence on setup-java PATH propagation into MSYS2.
- Updated BUILD_SYSTEM, WORK_STATE and this handoff/log. The new exact-HEAD workflow result remains pending; no success is claimed before it completes.


## 2026-12-30 — Audit Winsock/IOCP ownership and cancellation before implementation

- Re-read the UCRT64 branch startup rules, task routing, current work state, and the canonical event, completion, connection, thread, cancellation, error, and build contracts.
- Inspected the current bounded software completion queue and its concurrency test, JNI runtime shutdown, Java executor stop behavior, and current build source/test inventory. Confirmed that no production SOCKET owner, listener, socket-attached IOCP, overlapped operation record, or network worker pool exists.
- Recorded the boundary between software/JNI completion and future socket I/O completion. Specified stable per-operation OVERLAPPED/buffer ownership, pre-submission reservation, synchronous-failure rollback, completion-only retirement, generation validation, serialized closesocket ownership, and shutdown drain before worker/port/WSACleanup teardown.
- Corrected the planned socket-cancellation mechanism against Microsoft Winsock documentation: close the socket through its owner to initiate cancellation; do not use CancelIoEx as the default socket path. Keep all operation storage alive until completion dequeue, because closesocket does not wait for completion.
- Defined the first implementation slice as WSAStartup/WSACleanup ownership, socket-associated IOCP, listener ownership, AcceptEx posting, SO_UPDATE_ACCEPT_CONTEXT, and exact-once accept-operation retirement. WSARecv/WSASend and HTTP transport remain subsequent slices.
- User reports that the preceding requested smoke tests all passed. Exact tested HEAD/commands/raw outputs were not provided in this session; this entry does not claim independent reproduction.
- No source or test code changed in this audit slice. No new Windows build, loopback test, or runtime test was run here.


## 2026-12-30 — Implement standalone Winsock IOCP AcceptEx lifecycle slice

- Added c/net/ck_iocp_listener.[ch]: Winsock 2.2 initialization/cleanup ownership, a dedicated IOCP, an IPv4 overlapped listener, AcceptEx extension-function lookup, per-operation OVERLAPPED/address storage, submission accounting, IOCP completion dequeue, SO_UPDATE_ACCEPT_CONTEXT, accepted-socket association, and explicit socket close/accounting.
- Serialized listener AcceptEx submission, listener close, and completion-side accepted-socket context update with one listener critical section. A successful accept that loses the race to listener shutdown is discarded rather than using a closed/reused listening SOCKET.
- Added tests/net/ck_iocp_listener_test.c for loopback accept, accepted peer inspection, listener close with a pending accept, completion retirement, and runtime drain.
- Added the module to the build source set, linked Mswsock/Winsock libraries, and wired the loopback test into debug build execution.
- This is an isolated IPv4 listener/AcceptEx slice; no WSARecv/WSASend, HTTP network integration, production IOCP worker pool, or JVM shutdown integration is implemented.
- No Windows compiler/runtime is available in this editing environment. The new source and loopback test are uncompiled and unexecuted here; UCRT64 verification is required before proceeding.


## 2026-12-30 — Strengthen AcceptEx verification and generic IOCP routing

- Changed the network dequeue API to return a generic completion record (completion key, OVERLAPPED pointer, transferred bytes, Win32 completion error), so future receive/send operation kinds can share the port without being miscast as AcceptEx records.
- Extended the loopback test to check the accepted socket's local/peer addresses after SO_UPDATE_ACCEPT_CONTEXT and post one WSARecv on the accepted socket. The test verifies that its completion arrives on the same IOCP with the expected listener key and OVERLAPPED pointer. This is a test-only probe, not a production receive pipeline.
- Added runtime active-listener accounting and a test that runtime destruction is rejected until the listener object itself is destroyed.
- Windows compilation and execution remain pending.


## 2026-12-30 — Verify standalone Winsock AcceptEx slice in Windows CI

- GitHub Actions workflow run 959 (ID 52566512742) for source commit 6e33bac6a6dade571bc520d7c3e1bff1e2bb1a07 completed successfully.
- Steps verified: UCRT64 environment, Windows JDK 21, debug build/tests (including the new AcceptEx loopback and accepted-socket WSARecv IOCP-association probe), release build with PE import audit, and clean generated build.
- Subsequent changes before this report updated documentation and header comments only; no network source or build-script logic changed after the tested source commit.
- PowerShell isolated-PATH runtime probe and separate clean Windows machine deployment test remain pending.
- Next implementation slice is production connection ownership and tracked WSARecv/WSASend operation lifecycle; the current listener module remains isolated from the main runtime.


## 2026-12-30 — Verify documentation-updated branch snapshot in Windows CI

- GitHub Actions run 968 (ID 52566699250) for commit 3b5dd275c288c33ce4ac113c331a623d548517b0 completed successfully.
- UCRT64 environment verification, debug build/tests, release build/PE import audit, and clean generated build all passed.
- The implementation source/build/test logic was unchanged from the already successful source run 959; subsequent changes were documentation and header comments.

## 2026-12-30 — tracked Winsock connection operations

- Added a standalone connection owner for accepted sockets, tracked overlapped WSARecv/WSASend, operation-kind routing, generation checks, fixed receive storage, copied bounded send storage, partial-send continuation, closesocket cancellation, and result-lifetime accounting.
- Changed listener and accepted-socket IOCP completion keys to the stable runtime pointer so accepted connection completions do not retain a listener-object address.
- Extended the loopback test for tracked receive data, a 256 KiB send transfer, peer EOF, pending receive cancellation, result/connection destruction guards, and pending AcceptEx shutdown.
- Updated the build/test inventory and the canonical event, connection ownership, cancellation, thread, completion, build, and work-state documents.
- The new code-bearing commit's Windows UCRT64 workflow is pending at handoff; run 975 verifies only the preceding HEAD. User-reported local smoke verification applies to the preceding baseline, not this new operation slice. No production worker pool, HTTP transport integration, or JVM/process network drain is claimed.

## 2026-12-30 — Winsock cancellation test correction

- Investigated Windows UCRT64 run 976 for commit `122f709d0b4fc3c6781e3e3afa995639d05dd7f0`. Environment verification and PE import-closure audit passed; `iocp-listener.exe` failed at the pending-receive cancellation status assertion. The workflow log did not print the actual `io_result.error`, so the observed status is UNKNOWN.
- Source inspection found the connection submission API collapsed immediate WSARecv/WSASend success and `WSA_IO_PENDING` into the same zero return. The test therefore could not prove that the receive was still pending when closesocket was called.
- Updated submission results: zero means pending, one means immediate completion, negative means synchronous failure/no completion packet. Both successful forms remain counted and owned until their IOCP completion is dequeued; rollback/free occurs only on negative synchronous failure.
- Updated the cancellation test to require `CK_NET_SUBMISSION_PENDING` before closesocket, and to print raw completion error, byte count, peer EOF and completion-key context on status mismatch. Updated the partial-send continuation and send submission cleanup paths to retain operations for immediate completion as well.
- Updated EVENT_BACKEND, CONNECTION_OWNERSHIP, CANCELLATION_MODEL, BUILD_SYSTEM, WORK_STATE and LAST_WORK_REPORT. The fix is committed only after review; its Windows UCRT64 workflow remains PENDING at handoff.

## 2026-12-30 — IOCP cancellation status diagnosis

- Windows UCRT64 Actions run 977 (commit `06a247abe7ee011a77f5b567e97347b3266339c6`) confirmed that the cancellation test's WSARecv returned `CK_NET_SUBMISSION_PENDING`; the earlier immediate-completion hypothesis was not the cause on this runner.
- The dequeued IOCP failure completion reported raw Win32 status 1236 (`ERROR_CONNECTION_ABORTED`), bytes=0, peer_eof=0, with the expected runtime completion key. The test had required only 995 (`ERROR_OPERATION_ABORTED`). Run 977 failed at that assertion; release and clean were skipped.
- Microsoft Win32 System Error Codes defines 1236 as `ERROR_CONNECTION_ABORTED`: “The network connection was aborted by the local system.”（「網路連線已由本機系統中止。」） Microsoft closesocket documentation separately specifies WSA_OPERATION_ABORTED for canceled pending Winsock operations. The IOCP API documents that failed completion packets are dequeued with error details available through GetLastError. Keep these evidence layers distinct.
- Added `cancelled_by_close` to the I/O result. It is true only if the connection SOCKET is already invalid because the owner successfully closed it and the raw IOCP status is either `ERROR_OPERATION_ABORTED` (995) or the observed `ERROR_CONNECTION_ABORTED` (1236). The raw `result.error` is preserved unchanged.
- Updated the loopback test to assert both close-cancellation classification and the bounded set of raw completion statuses, and updated the canonical event, connection, cancellation, build and work-state documents. This second correction remains pending Windows UCRT64 CI.

## 2026-12-30 — remove the remaining cancellation assertion mismatch

- Windows UCRT64 Actions run 978 (commit `8c94e9e03dcfe81b6bab2fb69ce452ca3c6d5dd1`) still failed at the final `assert(io_result.error == ERROR_OPERATION_ABORTED)`.
- The run emitted no `CK_NET_CANCEL_COMPLETION_STATUS` diagnostic. Given the preceding condition, this means `cancelled_by_close` was true and the raw completion status was in the allowed set (995 or 1236); the subsequent stale assertion still rejected the observed 1236.
- Replaced the stale assertion with two explicit checks: `cancelled_by_close` must be true, and raw `result.error` must be `ERROR_OPERATION_ABORTED` or `ERROR_CONNECTION_ABORTED`.
- The latest test/documentation commit's Windows UCRT64 workflow is pending; no success is claimed until it completes.

## 2026-12-30 — Windows UCRT64 verification of cancellation fix

- Run 979 (commit `c3e296716e7c7a166498b82e8ec118098664acc9`) repeated the run-978 failure because it still contained the stale `ERROR_OPERATION_ABORTED`-only assertion.
- Commit `1ba415f0e34b208f5f877f25902ae8dda5093d54` replaced that final assertion with explicit checks for `cancelled_by_close` and raw status 995 or 1236.
- GitHub Actions run 980 passed all steps on Windows Server 2022 / MSYS2 UCRT64 / Temurin JDK 21.0.13: environment verification, Build and test (including the Winsock listener/connection loopback test), Release build, and Clean generated build.
- Debug and release PE import audits each reported `CKARTA_PE_IMPORT_CLOSURE_OK roots=2`; both builds reported `CKARTA_BUILD_OK`.
- This verifies the cancellation test correction on the CI runner. PowerShell isolated-PATH runtime probe and independent clean Windows x64 deployment remain pending.


## 2026-12-30 — Harden HTTP/1.1 parser and chunked framing

- Re-read the extensionless WORKING_RULES before inspecting the HTTP parser, chunked decoder, input layer, corresponding tests, and canonical HTTP/security documents. Confirmed that HTTP_FRAMING_POLICY.md and SECURITY_BASELINE.md already own the relevant policies; no duplicate document was added.
- Corrected the proposed RFC interpretation: rejecting CL+TE outright is Ckarta's conservative anti-smuggling policy, not the only RFC 9112 behavior; a syntactically valid but unsupported transfer-coding ending in chunked is classified as 501, while a request whose transfer-coding chain does not end in chunked is malformed framing (400).
- Hardened request-line separators and request-target octets; reject header controls other than HTAB, NUL, bare CR/LF and DEL; enforce one Host field with Host syntax checks; reject malformed/empty Content-Length elements, unequal duplicates, overflow and malformed Transfer-Encoding lists; reject CL+TE.
- Hardened chunk extension parsing and chunk/trailer CRLF handling. Added parser, chunked, and input-layer regression tests, including distinct URI-too-long and not-implemented results.
- Updated the canonical HTTP framing policy, security baseline, and this work-state/log handoff. Absolute-form target authority matching, path normalization/filesystem containment, production response-status mapping/connection-close integration, and fuzzing remain explicit follow-up gates.
- Windows UCRT64 acceptance for the code-bearing commit is pending; no result from earlier baseline CI is reused as evidence for these changes.


## 2026-12-30 — HTTP/1.1 hardening Windows verification

- Fixed the parser test entry-point name after renaming the old CL/TE behavior test, then corrected two stale HTTP/1.1 fixtures that accidentally contained duplicate Host or omitted Host.
- Exact code commit `9f2b4584b4aa68b449f287304dc5b08dac684ca7` passed GitHub Actions run 986 (ID `52648898130`) on Windows Server 2022 / MSYS2 UCRT64 / JDK 21.
- All workflow steps passed: UCRT64 environment verification, complete Build and test, Release build, and Clean generated build. Debug and release PE audits each reported `CKARTA_PE_IMPORT_CLOSURE_OK roots=2`; both builds reported `CKARTA_BUILD_OK`.
- The earlier run failures were test/build integration defects, not reasons to weaken parser policy: ctype declaration, renamed test invocation, and fixtures inconsistent with the required single Host field.
- Updated HTTP_FRAMING_POLICY to preserve the original input/body ownership and test-boundary contract while adding the new parser policy and exact CI evidence. Production response mapping/close behavior, absolute-form authority semantics, path canonicalization, and Windows transport integration remain pending.


## 2026-12-30 — HTTP parser follow-up: zero-length feeds and terminal decoder errors

- Rechecked the current HTTP parser, chunked decoder, input layer, tests, HTTP_FRAMING_POLICY.md, SECURITY_BASELINE.md, and root WORKING_RULES. Root rule 07 already requires incremental RFC 9112/network-security/memory-lifetime review and Nginx-advisory-informed Ckarta tests. The two canonical HTTP/security documents already exist, so no duplicate document or redundant root rule was added.
- Diagnosed run 985: its chunked-input request fixture omitted the HTTP/1.1 Host field required by the parser. Commit 9f2b4584b4aa68b449f287304dc5b08dac684ca7 added Host: x; run 986 then passed the full Windows UCRT64 workflow. Run 988 also passed all workflow steps with temporary diagnostics in the input test; those temporary diagnostics were removed.
- RFC review confirmed that identical Content-Length list/field values may be normalized and accepted; rejecting all repeated Content-Length fields would be unnecessarily strict. Rejecting CL+TE with 400 is expressly permitted by RFC 9112 and is Ckarta's conservative policy. The exact request-target form and absolute-form authority semantics remain explicit follow-up gates rather than being claimed complete.
- Code review found ck_http_input_feed could perform NULL pointer arithmetic on an allowed (NULL, 0) call while a Content-Length or chunked body was pending. The input layer now returns a null/zero body span for empty Content-Length feeds and passes NULL directly to the chunk decoder without pointer arithmetic. Tests cover both framing modes.
- The chunked decoder previously had no terminal error state. It now records BAD_REQUEST or TOO_LARGE, enters CK_HTTP_CHUNKED_FAILED, and returns the same error without consuming later bytes until reinitialized. Regression tests verify the failed decoder cannot resume on a valid-looking suffix.
- Header contracts and canonical HTTP/security docs now state that body spans are borrowed and backing storage must remain valid until ck_http_input_ack_body; they also require terminal parser/decoder failure and safe zero-length feeds.
- The exact current branch HEAD still requires a fresh Windows UCRT64 workflow after these source/test changes. Run 986 and 988 verify earlier commits only; they are not substitutes for that pending exact-HEAD gate.


## 2026-12-30 — Prevent reuse after incomplete or rejected HTTP framing

- A final input-lifecycle review found that ck_http_input_next_request previously reset parser/decoder state unconditionally. That could let a caller resume parsing on the same connection after a framing error, despite the message boundary being unknown.
- Changed next-request advancement to be effective only after message_complete; incomplete or rejected input remains terminal. Added a regression that feeds malformed chunked framing, calls next_request, and proves a following request is still rejected.
- Updated the HTTP framing policy, security baseline, input header contract, and work-state handoff. Fresh Windows UCRT64 CI for this newest guard is pending.


## 2026-12-30 — Validate HTTP request-target form and method association

- Compared the request-line parser against RFC 9112 Section 3.2. The existing ASCII character allowlist did not distinguish the four request-target forms or enforce their method association.
- Added basic form validation: origin-form requires a leading slash; absolute-form requires a URI scheme; authority-form is accepted only for CONNECT and requires a valid host plus non-empty decimal port; asterisk-form is accepted only for OPTIONS. Raw square brackets are rejected in origin-form.
- Added regression cases for valid OPTIONS asterisk-form, absolute-form, and CONNECT authority-form, plus invalid relative target, GET asterisk-form, CONNECT origin-form, empty CONNECT port, origin-form square brackets, and obs-text.
- Updated the canonical HTTP framing policy and work-state handoff. Full absolute-URI authority parsing, Host/target-authority replacement or equivalence, proxy forwarding, and filesystem path canonicalization remain explicit limitations.
- Windows UCRT64 CI run 1011 passed the input reset guard on its exact commit. The request-target changes plus current documentation are pending exact-HEAD Windows UCRT64 workflow run 1013; no pass is claimed before that run completes.


## 2026-12-30 — Verify HTTP request-target and CONNECT port hardening on Windows

- Run 1017 (commit 2a84f24584053540f5979cf252f526779419acb3) passed all Windows UCRT64 workflow steps for the request-target form/method regression set.
- Added a CONNECT port accumulator bound to 65535, rejecting empty, non-decimal and out-of-range ports before any later conversion to a Winsock port type.
- Run 1019 (ID 52651970888) for source/test commit 22566efa8db23b80c07113a47d5da17848e1e1af passed environment verification, Build and test, Release build, and Clean generated build.
- The request-target form rule follows RFC 9112 §3.2; CONNECT's required non-empty, valid port follows RFC 9110 §9.3.6. Full absolute-URI authority matching and forwarding semantics remain pending.
- Documentation-only updates after source/test commit 22566efa are being checked by the latest Windows UCRT64 run.

## 2026-12-30 — Consolidate JNI, Servlet security, IOCP lifecycle and PE hardening review

- Read root WORKING_RULES first and followed WORK_PROMPT, DOCUMENT_MAP, WORK_STATE and the named specialist owners. The root rule already requires incremental RFC/security/memory-lifetime review; no redundant root rule or new specialist document was added.
- Reviewed attachment R1–R14 against current UCRT64-dev source and specifications. R3's asserted missing LocalRef cleanup was not confirmed: all current c/jni C files were inspected; no GetObjectArrayElement loop exists and current runtime class/DirectByteBuffer references are deleted on success/error paths. The ART-specific 512-reference claim was not applied to Windows OpenJDK 21. General loop-local-ref guidance was added.
- R1/R2: confirmed request descriptor metadata/body lengths are bounded to INT32_MAX and tokens/request IDs to INT64_MAX before JNI conversions. Removed the native completion-queue address previously encoded in jlong and passed to Java. Java callback now transmits only request/owner/lifetime/cycle/result/status values; C resolves the process-singleton queue under SRWLOCK.
- Shutdown lifetime: close the native completion queue before DestroyJavaVM to wake blocked publishers, but unbind/free it only after successful JVM destruction. If DestroyJavaVM fails, keep the closed queue and JVM module pinned; ck_runtime_destroy refuses to free storage that a late native publisher might still reference.
- R4/R5: retained checked JNI exception handling; ExceptionDescribe is debug-only and ExceptionClear follows explicit pending-exception detection. Found unknown private completion status was incorrectly mapped to request-level INTERNAL/500. It now emits a fatal diagnostic, requests controlled runtime shutdown and returns CK_RUNTIME_COMPLETION_FATAL without publishing an ordinary request failure. Added tests distinguishing APPLICATION (-1), RESOURCE (-2), and unknown fatal completion status.
- R6: verified existing bounded chunk-extension syntax, exact data/trailer CRLF handling and terminal decoder failure state; existing HTTP tests already cover these properties, so no duplicate parser or unnecessary rewrite was added.
- R7: parser's accepted protocol token remains HTTP/1.1 only. Added explicit versionless GET/HEAD HTTP/0.9 rejection regression cases and documented HTTP/0.9 as unsupported.
- R8/R11/R12/R13: added pre-implementation rules to the owning Servlet, cancellation and security documents for Servlet 6.1 security-constraint combination, protocol-upgrade state retirement, SNI/Host/client-certificate request-context binding, truthful secure-protocol attributes and no reliance on SecurityManager.
- R9/R10: standalone network owner already retains OVERLAPPED/buffers until completion retirement and validates runtime completion key/connection generation. Added ordinary simultaneous receive/send completion loopback coverage. Simultaneous cancellation, close-vs-success races, peer-disconnect/multi-connection drain and request/owner/lifetime token integration remain pending.
- R14: added -fstack-protector-strong, explicit GNU PE --dynamicbase/--high-entropy-va/--nxcompat flags and DllCharacteristics verification. PIE/Full RELRO are not represented as Windows PE equivalents. ASan/UBSan were not added to the UCRT64 GCC profile; a separate Clang/LLVM profile remains an unverified gate.
- Updated canonical owners: RUNTIME_ENGINEERING, PROJECT_CONTRACTS, JNI_ABI, EXCEPTION_HANDLING_RESEARCH, ERROR_STATE_MATRIX, HTTP_FRAMING_POLICY, CONNECTION_OWNERSHIP, CANCELLATION_MODEL, SECURITY_BASELINE, BUILD_SYSTEM, REFERENCE_SOURCES and WORK_STATE. LAST_WORK_REPORT is replaced for this handoff; DOCUMENT_MAP and root rules did not need ownership changes.
- The latest pre-change Windows UCRT64 exact-HEAD baseline is run 1026 (ID 52652446335, commit f9d9ab55b99573294798498f2850dba44c5fbe39), which passed environment verification, debug Build and test, Release build and Clean. All new source/test/build changes recorded here are newer than that baseline and remain pending a fresh Windows UCRT64 workflow; no new pass is claimed yet.

## 2026-12-30 — Windows UCRT64 verification of security follow-up

- Run 1059 (ID 52657364472, commit 1a1360875d18ffc39f495518e4f4a23e0b585415) passed environment verification, Debug Build and test, Release build and Clean. Its logs show the JNI completion-status regression, HTTP/0.9 request tests, JVM smoke and PE audits completed. Both debug and release report PE DllCharacteristics flags 00000160 (HIGH_ENTROPY_VA, DYNAMIC_BASE and NX_COMPAT); import closure reports roots=2.
- Added a further same-connection close race test with a pending WSARecv and WSASend. After closesocket, both IOCP completions must be retired exactly once; the receive must be classified as canceled, and the send may either complete successfully or be canceled depending on which side wins the race. The connection cannot be destroyed while either result remains outstanding.
- Run 1061 (ID 52657987940, commit d8f3319b456c8b1447b58d4208c2778a659f93e0) passed environment verification, Debug Build and test, Release build and Clean, including the simultaneous receive/send cancellation test. Debug and release PE audits again report DllCharacteristics 00000160 and import closure roots=2. The fatal completion test prints its expected diagnostic for unknown status 7, while the overall test/build/JVM smoke succeeds.
- This verifies one deterministic loopback scenario, not all close-vs-success schedules, peer-disconnect races, multi-connection shutdown drains or production IOCP worker integration. Sanitizers and PowerShell isolated-PATH/clean-machine runtime probes remain unverified.

## 2026-12-30 — Fatal completion test now asserts controlled-shutdown state

- Strengthened tests/jni/ck_runtime_completion_test.c to initialize the runtime critical section/condition variable for the fatal case and assert that an unknown private completion status leaves the request RUNNING with no request error while setting shutdown_requested=1 and shutdown_status=-ERROR_INVALID_DATA.
- Windows UCRT64 Actions run 1063 (ID 52658710347, commit 138e4c67664f739c31bdbf06953f3a31d76a3c4c) passed environment verification, Debug Build and test, Release build and Clean. Logs show the expected fatal diagnostic for request 103/status 7, debug/release PE mitigation flags 00000160, JVM smoke success and both build modes successful.

## 2026-12-30 — Distinguish peer reset from EOF and local cancellation

- Added an abortive-close loopback case: client configures SO_LINGER={1,0}, closes its socket while server WSARecv is pending, and the server result must be failed with zero bytes, cancelled_by_close=false and peer_eof=false. Existing graceful FIN coverage continues to require ERROR_SUCCESS, zero bytes and peer_eof=true. Local closesocket cancellation continues to require cancelled_by_close=true.
- The first strict test expected WSAECONNRESET and failed. A diagnostic build/run observed raw completion error 64. Microsoft documents WSAECONNRESET at the Winsock API boundary for a remote stream reset, while GetQueuedCompletionStatus reports the failed I/O operation's status through GetLastError. Microsoft separately defines Win32 error 64 as ERROR_NETNAME_DELETED. The test now accepts WSAECONNRESET or the actually observed IOCP Win32 status ERROR_NETNAME_DELETED, preserves the raw result.error, and retains the independent cancellation/EOF assertions. No error-code normalization was introduced.
- Run 1076 (ID 52661807794, commit 7167ddd5410c6d35f998facffce210fc27bf44c7) passed environment verification, Debug Build and test, Release build and Clean with the corrected peer-reset assertion. Run 1070's diagnostic log established the observed value 64; run 1076 verified the final accepted status set.
- Updated CANCELLATION_MODEL, CONNECTION_OWNERSHIP, EVENT_BACKEND and REFERENCE_SOURCES to distinguish Winsock semantic errors from raw Win32 IOCP completion status. Official Microsoft references are listed in REFERENCE_SOURCES.md.

## 2026-12-30 — Fix runtime storage reclamation on JVM/bootstrap teardown failure

- Found an actual gap in the previous pinned-queue design: ck_runtime_destroy correctly refused to destroy a runtime while vm was non-NULL, but ck_runtime_init's startup-failure rollback still unconditionally destroyed the completion queue, deleted the runtime lock and memset the runtime. main also held runtime/config/request objects on the stack, so returning from main invalidated storage even when destroy intentionally did nothing. Additional normal shutdown error branches freed config.class_path while runtime could remain pinned.
- Changed ck_runtime_init to wait for confirmed bootstrap-thread termination before cleanup. A failed wait requests shutdown, records the OS error and retains the runtime, queue, lock and thread handle. After a successful join, it only calls ck_runtime_destroy when vm is NULL; otherwise it leaves the closed queue/JVM binding and all runtime storage pinned.
- main now gives config, runtime and request objects static duration. cleanup_runtime_if_safe first tries ck_runtime_destroy, then destroys config/class_path only if runtime synchronization was actually destroyed. All post-runtime error exits use this path, including failed normal shutdown.
- ck_runtime_dispatch_async_smoke now heap-allocates its worker arguments. If the worker cannot be joined, its arguments and caller-referenced runtime/request/body storage are not freed; this path intentionally retains memory through process termination instead of risking a late worker use-after-free.
- Added a guard test that sets a non-NULL VM value and proves ck_runtime_destroy leaves runtime synchronization and the completion queue intact; clearing the VM pointer then permits cleanup. This tests the destruction guard but does not simulate a real DestroyJavaVM failure or failed OS thread join.
- Run 1077 (ID 52661892439, commit 481f26d9b5f9a21aaa1734b1049ee3b4cd105e23) passed all Windows UCRT64 workflow steps for the first runtime-storage change. Run 1078 (ID 52661948688, commit 3a33bcef4f05eb3a999681013055e8a8c241f4a5) passed all steps after routing all normal shutdown error exits through cleanup_runtime_if_safe. Both include Debug Build and test, Release build, Clean, PE mitigation flags 00000160 and import closure roots=2.
- Updated JNI_ABI, THREAD_MODEL, STARTUP_STATE_MACHINE and ENTRYPOINT_DESIGN to state process-lifetime storage rules. Fault-injection coverage for actual DestroyJavaVM failure and bootstrap/worker join failure remains pending; do not claim these rare OS failure paths have been directly executed.

## 2026-12-30 — Prevent reuse of pinned JNI runtime and stop admission after worker join failure

- Added an explicit zero-initialized/unused runtime precondition to ck_runtime_init. It now rejects an object with sync_initialized still set before memset, preventing a later init attempt from overwriting storage retained after a failed JVM teardown.
- On dispatch worker WaitForSingleObject failure, the heap worker record remains allocated and the runtime now sets shutdown_requested/shutdown_status and wakes the bootstrap thread. This prevents later async submissions while an earlier submission thread may still be using the VM.
- tests/jni/ck_runtime_completion_test.c asserts that ck_runtime_init rejects the test runtime while its fake non-NULL VM and sync_initialized state pin it; it then verifies the existing destroy guard and successful cleanup after the VM pointer is cleared.
- Windows UCRT64 Actions run 1098 (ID 52663138209, commit f62fcd842b43b152a78131728307805f4484ac61) passed environment verification, Debug Build and test, Release build and Clean with these changes.

## 2026-12-30 — Persist shutdown bootstrap-join failure status

- ck_runtime_shutdown already requested shutdown and preserved runtime storage when its bootstrap WaitForSingleObject failed, but it did not save that OS failure in shutdown_status. It now records the negative Win32 error if no earlier shutdown error exists, emits a diagnostic, and returns without closing the thread handle or reclaiming any runtime storage.
- Corrected the diagnostic format string to emit an actual newline rather than a literal backslash-n.
- Windows UCRT64 Actions run 1104 (ID 52663459919, commit 2b27cfa35439952d48a9a1bc66d7777f03c0da0a) passed all steps for the status-persistence change. Run 1105 (ID 52663495993, commit 0b424687d87ec66bf04ab37e1ce5997119133fdd) passed all steps for the final diagnostic-format revision. Both passed environment verification, Debug Build and test, Release build and Clean; debug/release PE DllCharacteristics was 00000160 and import closure roots=2.
- These tests exercise ordinary teardown plus the state guard. Actual bootstrap/worker join failure and DestroyJavaVM failure remain un-injected exceptional paths; do not claim direct runtime execution of those failures.

## 2026-12-30 — Inject JNI destruction and Win32 join failures in UCRT64 tests

- Factored JVM destruction into the single internal ck_runtime_destroy_jvm() helper. It verifies the runtime/VM pair, calls the JNI Invocation API, and only on JNI_OK clears runtime->vm, unbinds the process-singleton completion queue and unloads the JVM module. JNI_ERR preserves the VM pointer, queue, binding and backing storage while recording shutdown_status.
- Added CKARTA_TEST_BUILD-only hooks in ck_jni_runtime.[ch]. These are excluded from the product build and do not alter the public Java/native runtime ABI.
- Extended tests/jni/ck_runtime_completion_test.c with a fake JNIInvokeInterface_ vtable. Its DestroyJavaVM callback returns JNI_ERR first; the test verifies the VM pointer, queue and singleton binding remain live (a second bind is rejected). The callback then returns JNI_OK; the test verifies the VM pointer is cleared and the singleton binding becomes available. Runtime/queue cleanup then succeeds.
- Added a real Win32 API failure-path test by supplying an invalid thread HANDLE to ck_runtime_shutdown. WaitForSingleObject returns WAIT_FAILED; GetLastError reports ERROR_INVALID_HANDLE (6). The test verifies shutdown_requested, persisted shutdown_status, unchanged thread handle/bootstrap ownership, and retained queue/runtime state before controlled test cleanup.
- Windows UCRT64 run 1113 (ID 52664632513, commit 52e0e95ef522e484932d1f26e07921e4f23292d8) passed Debug Build and test, Release build, Clean and PE audits with both fault paths. Run 1115 (ID 52664812578, commit 8fb5f7791ee1ee21f7859f4138c3ceaa0c38bcd0) passed the final full workflow; its log includes the expected CKARTA_SHUTDOWN_JOIN_ERROR wait=4294967295 os_error=6, successful smoke, Debug/Release builds, PE mitigation flags 00000160 and import closure roots=2.
- Limit: fake JNI invocation verifies the C behavior for JNI_ERR/JNI_OK; it does not reproduce an internal HotSpot failure after partially dismantling a JVM. The invalid-handle test exercises the actual WAIT_FAILED branch, but does not simulate a scheduler-induced or transient kernel thread-wait race. Both distinctions are recorded in the handoff.
- Added Oracle/Windows authority to the owning docs, including Microsoft's WaitForSingleObject function (synchapi.h): https://learn.microsoft.com/en-us/windows/win32/api/synchapi/nf-synchapi-waitforsingleobject.

## 2026-12-30 — Verify final documentation handoff HEAD

- Documentation-only commit 6494185d950b49ace14b6981e012d1cb8c6cb93a passed Windows UCRT64 Actions run 1121 (ID 52665537254). Environment verification, Debug Build and test, Release build and Clean all completed successfully.
- Run log confirms CKARTA_SHUTDOWN_JOIN_ERROR wait=4294967295 os_error=6 from the injected invalid-handle branch, CKARTA_SMOKE_OK, Debug and Release CKARTA_BUILD_OK, DllCharacteristics flags 00000160, and PE import closure roots=2.
- The latest source/test commit remains 8fb5f7791ee1ee21f7859f4138c3ceaa0c38bcd0 and was tested by run 1115; commit 6494185d950b49ace14b6981e012d1cb8c6cb93a changed documentation only.

## 2026-12-30 — Verify final documentation revision

- Final documentation HEAD 4187296122e06be0660167b7b9cacd7d8b7956fe passed Windows UCRT64 Actions run 1122 (ID 52666113094). All workflow steps succeeded: environment verification, Debug Build and test, Release build and Clean.
- Logs confirm CKARTA_SHUTDOWN_JOIN_ERROR for the intentional invalid-handle test, CKARTA_SMOKE_OK, Debug/Release CKARTA_BUILD_OK, DllCharacteristics flags 00000160, and PE import closure roots=2.
- No C/Java source or test file changed after the source/test commit 8fb5f7791ee1ee21f7859f4138c3ceaa0c38bcd0. This final commit only reconciles the handoff state with the completed documentation workflow.


## 2026-12-30 — Reconcile JNI teardown gaps and define the TLS/OpenSSL product contract

- Re-read the root WORKING_RULES, WORK_PROMPT, DOCUMENT_MAP, WORK_STATE, LAST_WORK_REPORT and the owning JNI/build/security/architecture documents against the live `UCRT64-dev` tree and Actions history. The previous report correctly listed startup-failure bootstrap join and dispatch-worker join injection as open; neither was covered by the existing invalid-handle test, which only exercised `ck_runtime_shutdown()`.
- Added a test-only, one-shot wait-failure seam at the three distinct wait call sites. The startup test uses an invalid `JAVA_HOME` child path to make JVM loading fail, injects `WAIT_FAILED` at the bootstrap-init join, confirms the bootstrap thread has actually exited, then performs controlled test cleanup. The dispatch test injects failure at its own join point, retrieves a duplicated test handle, waits for the actual worker to exit, and leaves the runtime/worker argument storage retained as the production failure path requires.
- Reworked the fake `DestroyJavaVM` test to model a partial teardown: admission is stopped, executor shutdown begins and one resource is released, while a native publisher remains active. It verifies that Ckarta retains the VM pointer, queue and singleton callback binding. A distinct mock VM exercises successful `JNI_OK` destruction; the test does not retry destruction on the partially dismantled mock. This is a deterministic model, not an emulation of arbitrary HotSpot internal failure or scheduler races.
- The project files contain no `build.h`. Runtime DLL staging is a build-time operation and belongs to the existing sole build authority, `scripts/build.sh`, rather than a C header.
- Established the TLS product contract in PROJECT_CONTRACTS, ARCHITECTURE, DESIGN_DECISIONS, SECURITY_BASELINE and CORE_CONFIGURATION_CANDIDATES: TLS is core, the default listener/configuration must enable TLS, a missing certificate/key must not cause silent plaintext downgrade, and any plaintext endpoint is explicit and separate. OpenSSL is selected through UCRT64 external shared DLLs; it is not statically linked.
- Added conditional PE import detection and application-local staging to `scripts/build.sh`. If a product or test executable imports either OpenSSL DLL, the build stages both `/ucrt64/bin/libcrypto-4-x64.dll` and `/ucrt64/bin/libssl-4-x64.dll` beside that executable, byte-verifies the copies, then relies on the recursive PE import audit to check their dependency closure. This stages `libcrypto` even when it is only a transitive dependency of `libssl`. Including a `c/tls/*.c` source requires a direct `libssl-4-x64.dll` import and app-local copies of both DLLs. CI now installs the UCRT64 OpenSSL package.
- Verified package filenames against the MSYS2 UCRT64 package page and the application-directory lookup behavior against Microsoft's documented DLL search order; both references are recorded in REFERENCE_SOURCES.md. The app-local location is Ckarta's deployment policy, not a claim that PE format itself mandates the directory. The two DLLs do not include trust stores, OpenSSL configuration, certificates/private keys or other application runtime data.
- Current source still has no production TLS implementation. The dedicated OpenSSL import probe later in this log exercises the conditional DLL staging path; TLS handshake, certificate management, SNI/Host binding and HTTP stream integration remain implementation gates.
- This editing environment does not provide MSYS2 UCRT64 or Windows execution; all new source/build/test changes await exact-HEAD Windows Actions verification. Do not count them as passing before that workflow succeeds.


## 2026-12-30 — Exercise OpenSSL application-local DLL deployment

- Added `tests/build/openssl_import_probe.c`, a deliberately small consumer using `SSL_CTX_new(TLS_method())` and `SSL_CTX_free`. It creates a real dynamic import of `libssl-4-x64.dll`; `libcrypto-4-x64.dll` is also staged even when reached transitively through libssl.
- Debug build now compiles the probe with the UCRT64 shared import libraries, invokes the same `stage_openssl_runtime` function used for product/test executables, runs the existing recursive PE import audit against the probe executable, and launches it with the child `PATH` restricted to Windows `System32`. This checks that the required pair is actually copied beside the EXE, the imported DLL dependency closure is resolvable without the UCRT64 bin directory, and the Windows loader can start the probe through the application-local copies.
- This is a build/deployment contract test only. The production source tree still has no TLS record engine, handshake, certificate lifecycle, SNI mapping, client-certificate handling, or TLS-to-HTTP integration.
- Windows UCRT64 Actions run 1158 passed the probe, including both DLL copies, recursive PE import closure and execution with child `PATH` restricted to `System32`; see `docs/LAST_WORK_REPORT.md` for exact evidence. This is deployment verification only, not a TLS handshake test.


## 2026-12-30 — Add standalone stale-generation completion regression

- Review of `ck_net_connection_retire()` found that the connection owner already compares the completion key and operation generation against the live connection, but the standalone IOCP tests did not exercise the stale-generation branch.
- Extended the first loopback receive/send test. After dequeuing the receive completion but before retirement, the test advances the live connection generation under its critical section, calls `ck_net_connection_retire()`, then restores the current generation. It expects `ERROR_INVALID_DATA`, verifies the receive slot has been cleared, verifies the result remains releasable exactly once, and deliberately does not consume the stale receive payload.
- The test allows either receive/send completion order: only the receive completion is generation-invalidated; a send completion arriving first or second must retain the normal success expectation.
- This is a deterministic generation-mismatch test on a still-live connection object. It does not test stale completion after connection memory has been freed/reused, nor does it integrate request/owner/lifetime tokens into a production network dispatcher.
- Exact-head Windows UCRT64 verification is pending for the current test source revision. Do not mark the regression passing until Debug Build and test, Release build and Clean all complete successfully.


## 2026-12-30 — Verify stale generations and multi-connection peer resets

- The live-owner stale-generation regression passed the full Windows UCRT64 workflow run 1166 (Debug Build and test, Release build, Clean). The newer run 1171 also passed the complete workflow with this test present.
- The test advances a still-live connection generation only after dequeuing its receive completion and before owner retirement; it expects `ERROR_INVALID_DATA`, verifies the receive slot is cleared, restores the generation, and releases the operation result. It does not fake a completion after freeing or reusing the operation/OVERLAPPED allocation.
- Added a two-connection loopback case. Both accepted connection owners post pending receives before either client aborts. Both clients then close abortively; each dequeued receive completion must be a remote reset (raw `WSAECONNRESET` or runner-observed `ERROR_NETNAME_DELETED`), not local cancellation or graceful EOF. The test verifies outstanding operations and active connection counts return to zero and both owners can be destroyed.
- Windows UCRT64 Actions run 1171 (commit `aa1b9ffc38e70e5751861eca400e09c201550d96`) passed environment verification, Debug Build and test, Release build, Clean and all post-job cleanup. The build script invokes `iocp-listener.exe` in its Debug test sequence, so these assertions ran rather than merely compiling.
- A branch-local review of `ck_jni_runtime.c` also confirmed that the JNI smoke path already sends `request_id`, `owner_token`, `lifetime_token` and `cycle_id` in its value-only completion record, then matches the tuple against the live request descriptor before changing request state. It is not yet a production HTTP/Servlet network lifecycle route.
- Added explicit mismatch cases for owner token, lifetime token, request ID and cycle ID; each must be dequeued as unmatched (`-3`) without changing the target request or requesting shutdown. Windows UCRT64 Actions run 1173 (commit `04ead47b52be68610be323c17cc6fc3d4f5ec18e`) passed environment verification, Debug Build and test, Release build, Clean and all post-job cleanup; these four assertions are verified.


## 2026-12-30 — Verify repeated receive-slot reuse on one connection

- Extended the existing loopback connection-owner test after the first receive operation is retired (that first result is deliberately stale-generation-rejected). The same owner posts a new receive, receives a fresh one-byte payload with `ERROR_SUCCESS`, verifies `receive_active` is cleared after retirement, and releases the result.
- The test then posts a further receive on the same connection, shuts down the peer's send side, and confirms the next completion is graceful EOF (`bytes_transferred == 0`, `peer_eof` true), not a reused stale result.
- This checks sequential operation-slot reuse and preserves the distinct data-vs-EOF outcomes. It does not add concurrent same-direction receive support or prove general close/submit race freedom.
- Source/test commit `afce6bc2297159dde3277c9e7efa2d7ed5ea327d` is awaiting Windows UCRT64 Actions verification; do not claim this new case as passing until Debug Build and test, Release build and Clean all complete successfully.


## 2026-12-30 — Verify receive-slot reuse and concurrent close/submit

- Rechecked sequential receive-slot reuse source/test commit afce6bc2297159dde3277c9e7efa2d7ed5ea327d. Windows UCRT64 Actions run #1184 (https://github.com/einekuhmachtmuh/Ckarta/actions/runs/52671063623) completed successfully, including environment verification, Debug Build and test, Release build and Clean. The same live connection accepted a fresh receive after the previous result was retired, then produced a distinct graceful EOF on a further receive.
- Added a loopback race regression in tests/net/ck_iocp_listener_test.c at source/test commit e894d4f4cc593f661e4f52dbc74606c131168b85. Across 16 fresh accepted connections, four CRT threads are released from one manual-reset event to race WSARecv submission, WSASend submission and two calls to ck_net_connection_close().
- Each submit must linearize as an accepted CK_NET_SUBMISSION_PENDING/CK_NET_SUBMISSION_COMPLETED_IMMEDIATELY operation or be rejected with -WSAESHUTDOWN. Each accepted operation must yield one completion and be retired once; receive cancellation status and send success/cancellation are checked; post-close submissions are rejected; operation/result/runtime counts return to zero before connection destruction.
- Windows UCRT64 Actions run #1189 (https://github.com/einekuhmachtmuh/Ckarta/actions/runs/52675728496) completed successfully on the exact source/test commit. Environment verification, Debug Build and test, Release build, Clean and JDK/checkout post-job cleanup all succeeded. The test is exercised by the Debug test sequence.
- The regression covers only the tested schedules over these 16 loopback iterations. It is not an exhaustive proof of all concurrent interleavings, a global IOCP drain test, or production worker/runtime integration. No production network source was changed in this slice.

## 2026-12-30 — Add and verify standalone IOCP HTTP ingress adapter

- Added `c/net/ck_iocp_http_input.[ch]` as a standalone receive-to-HTTP-input bridge. A retired `CK_NET_OPERATION_RECEIVE` result is validated, its completed bytes are copied into a bounded per-reader staging buffer, and the network operation/result is released immediately. The HTTP BODY span therefore borrows the adapter buffer rather than the WSARecv operation buffer, and remains valid until `ck_net_http_input_ack_body()` succeeds.
- The bridge preserves unconsumed pipelined bytes until `ck_net_http_input_next_request()`, and carries the single trailing CR that the chunked decoder can leave unconsumed when its CRLF is split across receive results. Transport errors and peer EOF are distinct from incomplete-request EOF.
- Added loopback coverage to `tests/net/ck_iocp_listener_test.c`: Content-Length body split across receive results, next-request pipelining in the same receive, fragmented headers, chunked CRLF split/carry, body acknowledgement and result release, and EOF during an incomplete request. Added the adapter and `ck_http_input.c` to the product source set and linked parser/chunked/input sources into the IOCP listener loopback test.
- Intermediate Windows UCRT64 runs 1193 and 1194 failed in `make test` before reaching native tests. Their logs showed `make Error 141` immediately after the product PE root audit. The cause was `scripts/audit_pe_dependencies.sh` using an awk action that exited as soon as it printed `DllCharacteristics`; with `set -o pipefail`, the upstream `printf` received SIGPIPE while still writing the captured `objdump -p` output. Changed awk to record the first match but consume the complete input. Do not describe those pre-fix runs as adapter compile/test failures.
- Strengthened `ck_net_http_input_ack_body()` to validate the stored input-consumption count against the remaining adapter buffer before changing input state or advancing the adapter offset. New C files follow the repository Tab/Allman conventions.
- Exact tested HEAD `04155aa275531e6f0f0b4c7479e5e7450e24a577` passed Windows UCRT64 Actions run [#1197](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/52677104166): environment verification, Debug Build and test, Release build, Clean, JDK/checkout post-job cleanup. Debug log confirms PE mitigation flags `00000160`, PE import closure `roots=2`, `CKARTA_SMOKE_OK` and `CKARTA_BUILD_OK`.
- The ingress adapter is compiled into the product source set and has its own passing loopback tests, but no production listener dispatch or IOCP worker currently calls it. At that point in the work sequence, the production response writer/status mapping, output transport, global network drain, and process/JVM shutdown integration remained pending; the standalone output transport adapter was added and verified in the following entry.


## 2026-12-30 — Add and verify standalone IOCP HTTP response output adapter

- Added `c/net/ck_iocp_http_output.[ch]`. It accepts only a `CK_HTTP_RESPONSE_FINISHED` transaction, serializes headers into a bounded header region, appends the staged response body, snapshots the connection-close intent, and submits the combined bytes through `ck_net_connection_post_send()`.
- The connection owner copies send bytes into its owned operation buffer and already performs completion-driven partial-send continuation. The HTTP output adapter waits for the final SEND result, preserves its raw completion error/partial-completion count, consumes/releases a valid result exactly once, and publishes SENT or FAILED. It does not close the SOCKET; callers act on close-after-send only after SENT.
- The output state machine uses Interlocked transitions: IDLE→PREPARING→PREPARED→SUBMITTED→COMPLETING→SENT/FAILED. SUBMITTED is published before the Winsock submit call because an IOCP worker may dequeue an immediate completion before the posting call returns. CAS reserves preparation, submission and final-result acceptance against duplicate consumers.
- Added `test_http_output_bridge()` to the Windows IOCP loopback test. It creates a 201 response with Content-Length 5 and Connection: close, verifies exact serialized bytes (`HTTP/1.1 201`, headers, blank line and `hello`), receives those bytes from the peer, retires the final SEND result, confirms the result was released, and closes the connection only after SENT. A duplicate submit is rejected.
- Updated product source list and the IOCP listener test link inputs to include `ck_iocp_http_output.c` and `ck_http_response.c`.
- Exact final HEAD `0d87fdcd9d38b3b7471a74b796aff42fc23fe4d8` passed Windows UCRT64 Actions run [#1204](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/52678482812): environment verification, Debug Build and test, Release build, Clean, JDK/checkout post-job cleanup. The loopback egress assertions execute in the Debug `iocp-listener` test.
- The adapter test uses a small response and does not force the operating system to produce a partial WSASend completion or exercise backpressure. The existing connection-owner send chain supports partial continuation, but deterministic partial-send/backpressure coverage remains pending. The output adapter is still a standalone/test-only slice; production listener dispatch, HTTP status mapping, Servlet response facade, close policy and global network drain remain pending.

## 2026-12-30 — Fix IOCP worker-test link and add concurrency-security rules

- Inspected root `WORKING_RULES`, startup documents, document routing, current UCRT64 branch, build script, worker/connection declarations and implementations, and the failing Windows Actions job log.
- Actions run #1208 (ID `52680561241`, HEAD `5f90480c2f4ccddda346a221d944a5836966f663`) failed in `make test` at the `iocp-worker` executable link. The test referenced `ck_net_connection_init`, `post_receive`, `post_send`, `close`, and `destroy`; `c/net/ck_iocp_connection.c` defines them and was already in product PRODUCT_SOURCES, but was absent from the test's separate compile_test source list. PE import-closure and OpenSSL app-local loading probes had already passed. This was a missing test-link input, not a missing API implementation.
- Commit `9846f00b2c16d0bc11d6bd8c4d2e66811628871c` adds the connection-owner source to the `iocp-worker` link command; declarations, definitions, ABI and product source selection are unchanged. Actions run #1209 (ID `52682938648`) was still running when recorded; result pending.
- `c/net/ck_iocp_worker.[ch]` already implements a low-level IOCP worker pool, and the test exercises two-worker AcceptEx dispatch plus shutdown admission closure. Production integration with process runtime, listener lifecycle, connection registry, HTTP/Servlet dispatch and global completion drain remains incomplete.
- Reviewed Apache httpd CVE-2019-0217, Tomcat CVE-2024-50379/56337, and Tomcat CVE-2024-52317, including the upstream Tomcat resource-lock and request/response-recycle fixes. Exact version scope and links are preserved in `docs/REFERENCE_SOURCES.md`; the cases are not treated as evidence of Ckarta exposure.
- Added mandatory rules for multi-field invariants, request identity isolation, atomic check/use, exactly-once reclamation, lock/callback boundaries, failure-path parity and controlled interleaving tests. Supporting peer-reviewed studies: Lu et al. (ASPLOS 2008), Qiu et al. (MSR 2022), and Llorente-Vazquez et al. (IEEE Access 2023).
- Updated build, thread, security, reference, runtime-engineering, work-state, work-log and handoff documents. Document ownership did not change, so `DOCUMENT_MAP.md` required no structural update.

## 2026-12-30 — Verify IOCP worker link correction on UCRT64

- Windows UCRT64 Actions run #1209 (ID `52682938648`, exact source/test HEAD `9846f00b2c16d0bc11d6bd8c4d2e66811628871c`) completed successfully. Environment verification, `make test`, Release build, Clean and JDK/checkout post-job cleanup all passed.
- The workflow log contains the Debug PE mitigation/import audit, OpenSSL app-local load probe, Servlet/native request smoke markers and `CKARTA_BUILD_OK mode=debug`; Release likewise completed its PE audits and `CKARTA_BUILD_OK mode=release`. The canonical build script executes `build/debug/tests/iocp-worker.exe` as part of `make test`, so the repaired test was run, not merely linked.
- Updated the worker-model documentation to distinguish the compiled low-level IOCP worker pool and two-worker loopback test from production startup/wiring. `main()` currently does not start the pool; production HTTP/Servlet dispatch and global drain remain pending.

## 2026-12-30 — Clarify IOCP test-link scope and document CI status

- The product source array already contained c/net/ck_iocp_connection.c. The linker failure was specifically caused by the worker test's independently enumerated compile_test inputs; the product source set and API implementation were not missing this file.
- Actions run #1210 (ID 52683508079), for the first concurrency-guidance documentation commit, completed successfully through environment verification, Debug Build and test, Release build, Clean and post-job cleanup.
- Follow-up documentation runs #1211 (ID 52683937966), #1212 (ID 52684001763) and #1213 (ID 52684114604) were active/queued at the time of this entry. The source/build fix itself remains verified by the full successful run #1209; later commits change documentation only.


## 2026-12-30 — Add IOCP completed-before-close and Servlet callback lifetime regressions

- Re-read root WORKING_RULES, WORK_PROMPT, DOCUMENT_MAP, WORK_STATE, and the canonical event, connection, Servlet, HTTP response, security, concurrency, cancellation, JNI and runtime engineering documents before implementation.
- Audited the user security checklist. Existing contracts already cover IOCP OVERLAPPED/buffer lifetime through dequeue and retirement, socket-close cancellation and drain ordering, HTTP request framing and borrowed spans, C11 memory-order/multi-field invariants, JNI thread/reference/queue lifetime and failure cleanup. The current response serializer has no arbitrary application-controlled header API, so a current response-splitting vulnerability was not established; any future header API must be validated before bytes are emitted.
- Found that CkartaServletInputStream invoked onDataAvailable, onAllDataRead and onError while holding listenerLock. Moved listener snapshot acquisition under the lock but all application callback invocation outside it. Readiness/error-interest registration also moved outside the lock because sources may notify synchronously.
- Added a serialized per-stream callback queue so a multi-thread Executor cannot overlap callbacks for the same ReadListener. Added regression probes for lock availability during each callback and callback non-overlap when a terminal source error arrives while onDataAvailable is blocked.
- Fixed a check/use race in stream close with an atomic close gate; concurrent callers now invoke the BodySource close path at most once. Added a two-thread close regression asserting exactly one source close.
- Added a 16-iteration Winsock loopback regression: complete and dequeue one successful receive and send before closesocket, then retire both results after close. It verifies already-completed results retain ERROR_SUCCESS and original receive data, while operation/result references block premature connection destruction.
- Added callback/close requirements to SERVLET_INPUT_STREAM_MODEL.md, response-header injection requirements to HTTP_RESPONSE_STATE.md and SECURITY_BASELINE.md, and exact completed-before-close coverage notes to EVENT_BACKEND.md and CONNECTION_OWNERSHIP.md. Document ownership did not change, so DOCUMENT_MAP.md required no structural update.
- Code commits: f4c848ce7b31ea062b7cc9fc45640b6825cf215b and cbf1cabe1f555c68a5c2e285320375938e908668. The first passed full Windows UCRT64 Actions run #1215 (ID 52686490833); the second run #1216 (ID 52686730069) was in progress when this entry was drafted. Do not mark the second commit's tests as passing until that run concludes.
- Review limits: this does not prove all scheduler interleavings, simulate freeing/reusing OVERLAPPED memory before retirement, implement global network drain, or exercise a production HTTP/Servlet dispatcher. Production connection registry/request identity wiring, response status/close mapping, deterministic partial-send/backpressure, TLS, Servlet TCK, fuzzing, sanitizer and clean-machine deployment gates remain open.
- No local Windows UCRT64 compiler/runtime is available here; no local UCRT64 build, Java execution or native loopback test is claimed.


## 2026-12-30 — Verify Servlet callback serialization and exact-once stream close

- Windows UCRT64 Actions run #1216 (ID 52686730069), exact source/test HEAD cbf1cabe1f555c68a5c2e285320375938e908668, completed successfully. Environment verification, Debug Build and test, Release build, Clean and all post-job cleanup steps passed.
- The workflow log contains CKARTA_SERVLET_ASYNC_API_OK, CKARTA_SMOKE_OK, and CKARTA_BUILD_OK for both debug and release. The Java test includes the multi-thread callback-serialization test and concurrent-close exact-once assertion; both execute before the Servlet async API success marker.
- This verifies the tested Java adapter scenarios on Windows OpenJDK 21. It does not establish Servlet 6.1 TCK compatibility or production native body-source integration.


## 2026-12-30 — BodySource lifetime and async diagnostic failures

- Added the BodySource source-side storage-lifetime contract: close rejects new calls, cancels blocking reads, waits for all in-flight source methods (including readiness and interest calls), then reclaims backing storage. A deterministic model-source test verifies that storage remains live until a blocked read has returned. Exact source/test HEAD `2448ec85b7a4e72195a3338e8523c3c4a0bb859b` passed Windows UCRT64 run #1220 (ID `52687582155`), including Debug Build/test, Release build, Clean and post-job cleanup.
- Removed silent exception handling from AsyncContext terminal sink/listeners, Servlet AsyncListener IOException handling and Servlet ReadListener callback handling. Logs retain Throwable/cause/stack and four-part request identity where available. ReadListener supports an injected diagnostic reporter; until the production BodySource is integrated, its default constructor explicitly records identity as unbound.
- Added regression tests asserting that the same Throwable is retained by AsyncContext logging, Servlet AsyncListener logging includes request_id/owner_token/lifetime_token/cycle_id, and ReadListener callback failures reach the diagnostic reporter.
- Failure record: run #1221 (ID `52687913287`), exact HEAD `cc0853482c42d57634c3d5c7a3de82b2359c514f`, failed in `make test` (`Makefile:10` invokes `bash scripts/build.sh debug`). javac emitted:
  - `CkartaAsyncContextTest.java:34: error: cannot find symbol` — `correlatedDiagnostic`.
  - `CkartaAsyncContextTest.java:38: error: cannot find symbol` — `sinkDiagnostic`.
  - `2 errors`; `make: *** [Makefile:10: test] Error 1`; Actions process exit code 2. Native PE import audit had completed; Release and Clean were skipped because Build and test failed. The correction moved both AtomicReference declarations before the anonymous Handler.
- Failure record: run #1222 (ID `52687986142`), exact HEAD `296f88ccb7f2ef42cdb52726bb84eb18b3b2c30d`, failed at the same `make test` target. javac emitted:
  - `CkartaAsyncContextTest.java:30: error: cannot find symbol` — `records`.
  - `1 error`; `make: *** [Makefile:10: test] Error 1`; Actions process exit code 2. Correction commit `fdce87f8de60cf89cb9499d5ebddee07ff1c54ec` removed the obsolete counter increment.
- Verification: exact corrected HEAD `fdce87f8de60cf89cb9499d5ebddee07ff1c54ec` passed run #1223 (ID `52688263883`) with all steps successful: UCRT64 environment verification, Debug Build and test, Release build, Clean generated build, JDK and checkout post-job cleanup.
- Scope limit: BodySource storage behavior is verified only with a deterministic Java model source. No production JNI/native BodySource, real HTTP-to-Servlet request lifecycle, production network worker dispatch, or global network shutdown drain exists yet.


## 2026-12-30 — Reassess secure_advice and harden Java/native lifecycle ownership

- Reassessed `secure_advice.txt` against the live branch. The report states baseline `102ba9e`; the pre-change branch HEAD `4414b192a231238aab59872651f27f53c4123014` was 15 commits ahead and 0 behind. Its 16 PoC results were not rerun. Only the findings explicitly revalidated in `docs/SECURITY_BASELINE.md` are marked addressed or partial; the remaining IDs stay open/unrevalidated.
- Native JNI runtime change: reserve active dispatch-worker count before thread creation, undo reservation on allocation/create failure, release it after the worker's last runtime access, drain before Java/JVM teardown, and refuse runtime destruction while active. The worker argument record now has a one-owner handoff on join failure. A single shutdown caller owns bootstrap HANDLE wait/close; concurrent callers get `ERROR_BUSY`, and failed waits retain the handle.
- Native regression: block the mock AttachCurrentThread call, inject dispatch-worker WAIT_FAILED, attempt runtime destruction with otherwise-clean destroy preconditions, assert queue/runtime remain live, then release/wait the worker and verify cleanup becomes possible. A second controlled Win32 thread test holds bootstrap HANDLE joining in one caller and verifies another caller receives `-ERROR_BUSY`; after release, the original caller completes the one successful close.
- Java AsyncContext change: reserve terminal admission under one lifecycle lock while keeping native bridge calls outside the lock; map `ALREADY_SAME`/`ALREADY_DIFFERENT` to fail-closed `TERMINAL_PENDING`; count in-flight start tasks with exactly-once retirement; prevent recycle until tasks retire; invalidate the native cycle before publishing COMPLETED. Added deterministic tests for arbitration/admission races, in-flight recycle and duplicate native terminal arbitration.
- Servlet input stream change: thread-local readiness permits, wait-state publication before source readiness checks, readiness recheck after WOULD_BLOCK, BodySource state queries outside listenerLock, reject reads after a previously published terminal source error, and direct-rejection rollback for all-data/error flags. Added cross-thread/stale-permit regressions.
- Diagnostic output: test loggers no longer propagate expected diagnostic failures to the console; tests capture and assert the original terminal sink/listener and async-start-task Throwables. BodySource tests use injected reporters and assert each deliberate failure was reported.
- Verification status at commit preparation: Windows UCRT64 Actions has not yet run on this new tree. No local Windows/UCRT64 build is claimed.


## 2026-12-30 — Windows UCRT64 verification of lifecycle/security commit

- Commit tested: `60700847f6bdf8bfc18cf6ff8bb404c592e3e2e5`.
- GitHub Actions run [#1226 / ID 52702305574](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/52702305574) completed with conclusion `success`.
- Windows Server 2022 / MSYS2 UCRT64 / GCC 16.2.0 / Temurin JDK 21.0.13 environment verification passed.
- `make test` (Debug Build and test), Release build, clean, and all post-job cleanup steps passed. The log includes `CKARTA_SERVLET_ASYNC_API_OK`, `CKARTA_SERVLET_REQUEST_ASYNC_OK`, `CKARTA_NATIVE_REQUEST_OK`, `CKARTA_SMOKE_OK`, debug/release `CKARTA_BUILD_OK`, PE mitigation `flags=00000160`, import closure `roots=2`, and the OpenSSL app-local load probe success.
- Failure-looking join markers in the native test output are deliberate `WAIT_FAILED/ERROR_INVALID_HANDLE` injection branches. They did not fail the tests.
- CI scope remains JNI/software-completion smoke and standalone IPv4 IOCP loopback tests; the log explicitly says production HTTP dispatch/Servlet integration is pending.


## 2026-12-30 — Narrow PE dependency audit to Ckarta-owned closure

- Removed the JDK `jvm.dll` as a static PE audit root. The audit no longer recursively examines JDK modules or dependencies reachable only from the JVM root.
- Kept the Ckarta executable's recursive PE import-closure audit and ASLR/NX mitigation checks. Any VC Runtime DLL imported through Ckarta's own executable closure remains subject to the normal resolution and recursive checks; no global VCRUNTIME exemption was added.
- Kept OpenSSL direct-import detection, conditional staging of both UCRT64 DLLs, byte-for-byte staging verification, and the debug child-`PATH=System32` load probe. The PE audit requires directly imported OpenSSL DLLs to resolve from the executable directory, then treats the exact `libssl-4-x64.dll` and `libcrypto-4-x64.dll` names as external leaves without inspecting their own PE imports.
- The debug probe still calls the PE audit for its own direct imports, so the app-local resolution rule is exercised; it no longer triggers a recursive audit of OpenSSL internals. Release audits only the product executable.
- Updated `docs/BUILD_SYSTEM.md`, current build statements in `docs/WORK_STATE.md`, and this handoff. Document ownership/routing did not change, so `DOCUMENT_MAP.md` is unchanged.
- Verification at commit preparation: source/document read-back and transformation assertions only. Exact post-change Windows UCRT64 CI and user-side MSYS2 verification remain pending; no local Windows PE or loader test is claimed.


## 2026-12-30 — Retire queued Servlet callbacks after Executor rejection

- Replaced raw callback queue entries with callback tasks that each own a rejection-retirement action.
- When `Executor.execute` rejects a dispatcher, the rejected task and all queued followers are captured and removed while holding `callbackQueueLock`; the queue is marked idle before any retirement handler or diagnostic reporter is invoked.
- Retired data callbacks clear `callbackScheduled` and republish `waitingForData`; all-data and error callbacks restore their individual notification flags. The original dispatch rejection is reported once after every affected item is retired. A rejection of an initial synchronous submission is still propagated after cleanup; a rejection while advancing an asynchronous dispatcher is contained and reported rather than escaping from the executor worker.
- Added a deterministic regression that holds an accepted data dispatcher, queues all-data and error callbacks behind it, rejects the next submission, and checks both flags, the queue contents/running state and diagnostic Throwable identity.
- Updated `SERVLET_INPUT_STREAM_MODEL.md`, `SECURITY_BASELINE.md`, `WORK_STATE.md` and this log. JAVA-5 remains partial because persistent Executor rejection cannot deliver the callback and production native BodySource/request failure integration is not implemented.
- Verification at commit preparation: source-level path analysis and guarded transformation/read-back only. The Windows UCRT64 CI for the preceding PE audit change passed run #1228; that run predates this Java change and does not verify this regression. Exact new Java build/test CI is pending. No local JDK compile or Windows execution is claimed.

## 2026-12-30 — Harden JNI executor and completion-queue shutdown

- Replaced Java executor's one-step stop with close-admission/request-shutdown followed by an explicit termination check after native queue closure. Restart is rejected while the prior executor remains live; a failed termination check prevents JVM destruction.
- Changed native shutdown ordering to close Java admission, close the bounded completion queue (waking blocked completion publishers), drain active JNI submission callers, verify Java executor termination, then call DestroyJavaVM. Stop/termination failure preserves the live VM and its queue/binding/runtime storage.
- Made the software completion ring authoritative across partial batch consumption. IOCP data notifications are coalesced on empty-to-nonempty transition; wait polls existing notifications and returns current ring count; close notification can be retried. Queue destruction now waits for an active consumer waiter and returns an error rather than closing the port underneath it.
- Added native regressions for partial consumption with co-pending close, a blocked publisher released by close, and destruction with an active IOCP waiter. Added a Java executor lifecycle test and wired it into `make test`.
- Updated THREAD_MODEL, COMPLETION_NOTIFICATION_RESEARCH, CANCELLATION_MODEL, JNI_ABI, STARTUP_STATE_MACHINE, SECURITY_BASELINE and WORK_STATE. DOCUMENT_MAP ownership did not change.
- Verification is pending exact-commit Windows UCRT64 Actions. No local MSYS2/Windows compile, Java execution or IOCP runtime test is claimed.

## 2026-12-30 — Verify JNI executor and completion-queue update

- Exact source/test commit: `81f021960560e36a5246a026a1e8388563416541`.
- Windows UCRT64 GitHub Actions run [#1231 / ID 52720394725](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/52720394725) completed successfully.
- Debug Build and test, Release build, Clean and post-job cleanup passed. The Debug test target includes `CkartaRuntimeTest` and completion-queue regressions for partial consumption, blocked-publisher close wakeup, and active-waiter destruction.
- This is CI evidence for the exact source/test commit. It does not establish production network dispatch, global network drain, Servlet TCK conformance or exhaustive scheduler coverage.
- User-provided local `make test` output predates this change and applies to base HEAD `d808662b2cf3d043703833d8b784a02d264196f0`; local UCRT64 verification of the new source/test commit remains pending.

## 2026-12-30 — Serialize JNI runtime state publication (RT-5)

- Audited every `bootstrap_done`, `shutdown_status`, and `JavaVM *` access in `c/jni/ck_jni_runtime.c` against the runtime critical-section ownership and active-dispatch-worker lifetime.
- `ck_runtime_init` now snapshots `bootstrap_done` before releasing `runtime->lock`. Bootstrap publishes the VM pointer under that lock. Dispatch admission captures the VM pointer while reserving an active worker; the worker uses the captured pointer, and its active reference remains held through detach/final VM access.
- Shutdown-status first-error writes performed outside an existing locked region now use a helper that serializes the check-and-set; post-join VM/status reads use a lock-protected snapshot. JVM destruction clears the shared VM pointer under the lock.
- Updated the current thread-model and security-baseline owners. No ABI, public API, document ownership, or production network integration changed.
- Verification at commit preparation: transformation assertions and source-level access inventory/read-back only. Exact-commit Windows UCRT64 workflow is pending; no local MSYS2/UCRT64 compile or test is claimed.

## 2026-12-30 — Verify RT-5 runtime publication fix on Windows UCRT64

- Exact source commit: `443ac5d1d10e2fd6067a2920d3cea3f00ae9803a`.
- GitHub Actions [run #1232 / ID 52723491314](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/52723491314) completed with conclusion `success`.
- Windows Server 2022 workflow passed UCRT64 environment verification, Debug `make test`, Release build, Clean, and all post-job cleanup.
- Debug log contains `CKARTA_SERVLET_ASYNC_API_OK`, `CKARTA_SERVLET_REQUEST_ASYNC_OK`, `CKARTA_NATIVE_REQUEST_OK`, `CKARTA_RUNTIME_LIFECYCLE_OK`, and `CKARTA_SMOKE_OK`; debug/release PE mitigation flags and import-closure audits passed, as did the OpenSSL app-local load probe.
- This exact-commit run validates the RT-5 source change through the repository's current test/build workflow. It does not establish production HTTP dispatch/Servlet integration, production network/global completion drain, Servlet TCK compatibility, fuzz/sanitizer coverage, or clean-machine deployment.
- The local `make test` output supplied in the chat has no exact HEAD and is not treated as evidence for this commit. Local MSYS2 UCRT64 verification after syncing the commit remains user-side work.

## 2026-12-30 — Remove synchronous JNI-submitter completion publication on executor rejection (RT-2 partial)

- Changed internal Java `dispatchAsync` from `void` to an integer result: 0 means the bounded executor accepted the task; 1 means the runtime is stopped or the executor rejected the task.
- Removed the rejection-path `publishCompletion` call. A rejected task has no Java executor owner and cannot publish an asynchronous completion. This keeps bounded-queue producer backpressure on accepted executor workers rather than the JNI submission caller.
- Updated JNI method lookup/invocation to consume the integer result. Native dispatch maps rejection to RESOURCE / RESOURCE_EXHAUSTED / HTTP 503 and completes the request through `ck_request_fail`; JNI exceptions and unknown results retain the JNI failure path.
- Added a deterministic Java test that blocks the only executor worker, fills the bounded queue, then verifies `dispatchAsync` returns the rejection code without invoking an unregistered native publisher.
- Updated `JNI_ABI.md`, `CKARTA_FUNCTION_FLOW.md`, `ERROR_STATE_MATRIX.md`, `SECURITY_BASELINE.md`, and `WORK_STATE.md`.
- The separate `ck_call_start` failure cleanup ordering remains open; this is a partial RT-2 correction only.
- Verification before commit: transformation assertions and source/test read-back. Exact-commit Windows UCRT64 workflow remains pending; no local UCRT64 execution is claimed.

## 2026-12-30 — Verify RT-2 executor rejection backpressure fix on Windows UCRT64

- Exact source/test commit: `1bb9e498d3addf8ecb3f2cd56e52dc911c7df64a`.
- GitHub Actions [run #1234 / ID 52724758142](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/52724758142) completed with conclusion `success`.
- Windows Server 2022 workflow passed UCRT64 environment verification, Debug `make test`, Release build, Clean, and all post-job cleanup.
- Debug log contains `CKARTA_JAVA_TASK_REJECTED` and `CKARTA_RUNTIME_LIFECYCLE_OK`, along with the Servlet async API/request, native request, and smoke success markers. Debug/Release PE mitigation flags and import-closure audits passed.
- The deterministic saturation regression holds the single Java executor worker, fills its bounded queue, and verifies that `dispatchAsync` returns the rejection result without calling the native completion publisher from the submitting Java thread. The C JNI integer-return call path and RESOURCE/503 mapping compile in this workflow; the accepted JNI dispatch path is exercised by smoke.
- **Not yet proven end-to-end:** this Java saturation test runs without the native publisher loaded. A JNI integration test that saturates the executor through a native submission and observes `ck_request_t` transition to `FAILED` with RESOURCE/503 remains pending.
- RT-2 is only partially addressed: the `ck_call_start` exception path still unbinds the queue before bootstrap closes it and requires a separate teardown-order review/test. No local MSYS2 UCRT64 execution of this commit is claimed.

## 2026-12-30 — Correct JNI partial-start rollback and callback-binding retirement (RT-2)

- Removed the early `ck_native_completion_queue_unbind()` from `ck_call_start()` when Java `start()` throws. The entry point now reports whether it was invoked, so bootstrap distinguishes pre-entry JNI/setup failure from possible partial Java executor initialization.
- If `start()` was entered, bootstrap calls Java `stop()` even after a pending exception, closes the native completion queue, drains in-flight JNI submission workers, and calls `awaitStopped()` before DestroyJavaVM. A stop/await failure leaves the VM and native storage pinned.
- The singleton callback binding remains installed while the queue is closed and publisher calls retire. `ck_runtime_destroy_jvm()` only unbinds after DestroyJavaVM returns JNI_OK; native tests exercise closed-queue callback results while binding is retained for both JNI_OK and JNI_ERR outcomes.
- Added a Java regression which injects an exception from `start()` readiness publication after the executor is installed, then verifies the executor is stopped and terminated. Added native marker `CKARTA_JNI_CALLBACK_BINDING_RETIREMENT_OK` and Java marker `CKARTA_JAVA_PARTIAL_START_ROLLBACK_OK` for exact CI-log verification.
- Updated STARTUP_STATE_MACHINE, COMPLETION_NOTIFICATION_RESEARCH, THREAD_MODEL, JNI_ABI, CKARTA_FUNCTION_FLOW, SECURITY_BASELINE, WORK_STATE and BUILD_SYSTEM.
- Verification at preparation: source/blob read-back and ordering assertions only. Exact-commit Windows UCRT64 workflow is pending; no local MSYS2/UCRT64 execution is claimed.

## 2026-12-30 — Verify JNI partial-start rollback on Windows UCRT64

- Exact source/test commit: `8e37585476427e1e4ff3e119ec57af11a61a47a9`.
- GitHub Actions [run #1236 / ID 52729475730](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/52729475730) completed with conclusion `success`.
- Windows Server 2022 workflow passed UCRT64 environment verification, Debug `make test`, Release build, Clean and all post-job cleanup.
- Debug log contains `CKARTA_JAVA_PARTIAL_START_ROLLBACK_OK` and `CKARTA_JNI_CALLBACK_BINDING_RETIREMENT_OK`; Servlet async API/request, native request, runtime lifecycle and smoke markers also passed. Debug/Release PE mitigation and import-closure audits passed.
- The Java regression injects an exception from the readiness publication after executor creation and verifies stop/await termination. Native regression verifies closed-queue callback behavior, unbind after JNI_OK, and binding retention after JNI_ERR.
- The separate end-to-end native-submission saturation-to-FAILED/RESOURCE/503 regression remains pending. No local MSYS2 UCRT64 execution of this commit is claimed.

## 2026-12-30 — Add native JNI executor-rejection integration coverage (RT-2)

- Added a dedicated native integration executable that starts the actual Windows JVM through `ck_runtime_init()`, invokes a test-only Java helper to block the executor's sole worker and fill its bounded queue, and submits a native `ck_request_t` through `ck_runtime_dispatch_async_smoke()`.
- The integration assertions cover the complete rejection path: JNI returns the Java rejection status, the native worker transitions the request to `CK_REQUEST_FAILED`, and the stored error must be RESOURCE / RESOURCE_EXHAUSTED / HTTP 503 with the client-visible flag, expected phase and request identity. The native completion queue must remain empty. The test releases the blocked task before Java/JVM shutdown.
- Added the test-only Java saturation helper, compiled it into the existing Java test class directory, and wired the native integration executable into `scripts/build.sh` / `make test`. Updated JNI ABI, function-flow, build-system, and work-state documentation. Citation and premise-review requirements are also being integrated into the canonical evidence policy.
- Verification at commit preparation: source read-back and guarded edit assertions only. Exact-commit Windows UCRT64 Actions and user-side MSYS2 verification are pending; no local Windows/UCRT64 execution is claimed.

## 2026-12-30 — Verify native JNI executor rejection (RT-2)

- Exact source/test commit `4dcbf527b1700181eb45778af223d3ba3d67b08b` passed Windows UCRT64 GitHub Actions [run #1238 / ID 52731571771](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/52731571771); the run's `head_sha` matched the tested commit and conclusion was `success`.
- The native integration markers `CKARTA_JNI_NATIVE_REJECTION_FAILED_RESOURCE_503_OK` and `CKARTA_JNI_NATIVE_REJECTION_CLEANUP_OK` each appeared once. Java saturation/release markers also appeared once.
- Environment verification, Debug `make test`, Release build, Clean and every post-job cleanup step passed. This validates the JNI/software-completion rejection path only; production HTTP/Servlet dispatch remains unimplemented. No local MSYS2 UCRT64 execution is claimed.

## 2026-12-30 — Add deterministic CK_REQUEST_FAILING publication regression (RT-6)

- Audited the exact `UCRT64-dev` source tree: product failure publication is called from the JNI dispatch worker and the completion-poll path; `ck_request_error()` currently has no product caller. The two product paths retain request ownership across the synchronous failure call; this is a current source inventory, not a permanent future-caller guarantee.
- Added a `CKARTA_TEST_BUILD`-only atomic hook immediately after `ck_request_fail()` wins `RUNNING→FAILING` and before it copies the error record. The production build has no hook symbol or hook branch.
- Added `request-failing-state` regression: pause the real publisher in FAILING, assert error accessor returns NULL, cancellation/completion/duplicate failure all lose, resume the writer, and verify the original RESOURCE error is visible only after the release-store to FAILED.
- Clarified the borrowed error-pointer and request-owner lifetime requirements in `ck_request.h` and the canonical `ERROR_STATE_MATRIX.md`; updated function-flow/build/work-state documentation.
- Verification at commit preparation: source and documentation read-back only. Exact-commit Windows UCRT64 Actions is pending; no local Windows/MSYS2 execution is claimed.

## 2026-12-30 — Correct RT-6 regression test declaration

- Read-back caught a missing standard I/O declaration for the test's success marker. Added the explicit stdio header before relying on Windows compiler output.
- The earlier run for the pre-correction commit is not treated as verification; the corrected exact commit has its own workflow.

## 2026-12-30 — Verify CK_REQUEST_FAILING publication regression (RT-6)

- The corrected exact source/test commit `fcbb48e7da6c88ddce76232e50a9d70cbbc2d943` passed Windows UCRT64 GitHub Actions [run #1240 / ID 52732589191](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/52732589191); `head_sha` matched and conclusion was `success`.
- Debug log contains `CKARTA_REQUEST_FAILING_PUBLICATION_OK` once. Environment verification, Debug `make test`, Release build, Clean and every post-job cleanup step passed.
- Earlier run #1239 for the first RT-6 commit failed during compilation because the regression test omitted `<stdio.h>` for `printf`. The declaration was added in the corrected commit; #1239 is recorded as a failed attempt, not as test evidence.
- The passing regression pauses the real error publisher after the CAS to FAILING, verifies unreadable error state and losing terminal competitors, then checks the original error after FAILED publication. The hook remains test-build-only.
- This CI does not prove exhaustive scheduler interleavings or production network/HTTP dispatch integration. No local MSYS2 UCRT64 run is claimed.

## 2026-12-30 — Implement JAVA-9 Java task Error fatal path and entrypoint checks

- Audited JNI lookup calls and confirmed exact entrypoint descriptors: start()V, stop()V, awaitStopped()Z, dispatchAsync(JJJLjava/nio/ByteBuffer;Ljava/nio/ByteBuffer;)I; publishCompletion(JJJJJI)I remains private static native.
- Added reflection regression for the public/static visibility, parameter and return types of the four C-called entrypoints and the private/static/native modifiers of the registered completion callback.
- Refactored accepted-task execution behind a package-private test seam. RuntimeException retains APPLICATION status -1; Error attempts publication with Integer.MIN_VALUE, then the identical Error is rethrown. If completion publication fails while propagating Error, the publisher failure is attached as suppressed (unless self-suppression) so it cannot replace the original Error.
- Added C sentinel CK_RUNTIME_COMPLETION_STATUS_FATAL_JAVA_ERROR (INT32_MIN). Native completion polling emits a dedicated fatal Java-task diagnostic and requests controlled shutdown; the request remains RUNNING and no ordinary HTTP 500 error record is fabricated. The existing unknown-status fatal ABI path remains distinct and tested.
- Added Java injected-AssertionError tests for fatal status, identity-preserving rethrow and publisher-failure precedence; extended the C completion test to check both the named Java fatal sentinel and a separate unknown status.
- Updated JNI ABI, error matrix, exception research, function flow, build system, work state and work log.
- Verification at commit preparation: guarded edits and source/test read-back only. Exact-commit Windows UCRT64 CI pending; no local Windows/MSYS2 execution is claimed.

## 2026-12-30 — Add end-to-end JNI Java task Error integration

- Extended the test-only Java helper to submit an accepted executor task whose work throws AssertionError; it invokes the private RegisterNatives-bound publishCompletion method reflectively, then lets CkartaRuntime rethrow the original Error.
- Extended the native/JVM integration harness with a second RUNNING request. It releases the earlier executor-saturation task, submits the fatal task through JNI, waits for the actual native completion queue, validates matching request identity and CK_RUNTIME_COMPLETION_FATAL without an ordinary error record, then joins the bootstrap thread and verifies cleanup using the expected fatal shutdown status.
- This complements the JAVA-9 unit regression (fake publisher) and C classifier regression (synthetic completion) by exercising the real Java-to-native callback handoff end to end.
- Updated JNI ABI, error matrix, exception research, function flow, build, work state and handoff report.
- Source/read-back only at commit preparation. Exact-commit Windows UCRT64 workflow is pending; no local Windows execution is claimed.

## 2026-12-30 — Remove unused JAVA-9 integration-test flag before CI

- The post-write source review identified a test-only local that was set but never read. Removed it before accepting any CI evidence, keeping the -Wall/-Wextra/-Werror build clean.
- The corrected source commit owns the end-to-end verification; the parent commit is not treated as a successful test result.

## 2026-12-30 — Verify end-to-end Java task Error callback (JAVA-9)

- Corrected exact-commit `1591ffc29302cc7a557824d0937035b645ecf739` passed Windows UCRT64 Actions [run #1244 / ID 52734909687](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/52734909687); `head_sha` matched and conclusion was `success`.
- The log contains `CKARTA_JNI_NATIVE_TASK_ERROR_FATAL_OK` once. It also records the native diagnostic for the fatal request, while Java's uncaught AssertionError is intentionally rethrown after the callback; this visible worker exception is expected behavior, not a failed workflow.
- The e2e test invokes the actual RegisterNatives-bound private publishCompletion callback, receives the fatal status through the real native completion queue, matches the RUNNING request identity, verifies no ordinary ck_error_t/HTTP 500 is fabricated, observes controlled shutdown, and verifies VM/runtime cleanup under the expected fatal shutdown status.
- Windows environment verification, Debug `make test`, Release build, Clean and every post-job cleanup step passed. PE audit markers and smoke marker also appeared; no local MSYS2 UCRT64 execution is claimed.
- Parent commit `6524e71a3dab11337017adf1d7f76e10e7077fa4` run #1243 failed compilation because `fatal_test_passed` was set but unused under `-Werror=unused-but-set-variable`. The flag was removed before corrected commit #1591ffc; #1243 is explicitly not counted as pass evidence.

## 2026-12-30 — Propagate connection generation into HTTP adapter results

- Replaced per-runtime connection-generation counters with a process-wide Interlocked counter. Exhaustion fails closed before connection initialization succeeds; on that error path the caller retains the accepted SOCKET.
- Added the immutable operation generation snapshot to `ck_net_io_result_t`. Each retired RECEIVE/SEND result carries the identity stored when its OVERLAPPED operation was submitted.
- Bound `ck_net_http_input_t` to an initialized connection at initialization and reject mismatched RECEIVE results before parser mutation or result consumption.
- Added a response BINDING state to `ck_net_http_output_t`; it stores connection generation before publishing SUBMITTED so immediate completion on another worker cannot race uninitialized identity. A mismatched SEND result returns `-ERROR_INVALID_DATA` without changing SUBMITTED or consuming the result.
- Expanded Winsock loopback coverage to route a real RECEIVE result from connection A into connection B's reader and verify rejection/non-consumption before delivery to A. The egress regression injects a mismatched generation and verifies state/result preservation before accepting the correct result. The two-worker AcceptEx test asserts positive/distinct connection identities.
- Updated CONNECTION_OWNERSHIP, EVENT_BACKEND, CKARTA_FUNCTION_FLOW, BUILD_SYSTEM, WORK_STATE and handoff documents.
- Verification at commit preparation: guarded source edits only. Exact-commit Windows UCRT64 CI pending; no local Windows/MSYS2 execution is claimed.

## 2026-12-30 — Remove redundant ingress parser poll in identity test

- Post-commit read-back found the first HTTP ingress test event poll was repeated before its BODY assertion. The parser kept returning the same pending body, so this was not an observed semantic failure, but the duplicate call was removed to keep the regression single-step and unambiguous.
- The corrected test commit, not its parent, is the target for exact-commit Windows UCRT64 verification.

## 2026-12-30 — Verify HTTP adapter connection affinity

- Corrected exact-commit 8d7239569de134a4cc4c70d50eccd3e3d83d3d3a passed Windows UCRT64 Actions run #1248 / ID 52741047657; the run head_sha matched the tested commit and branch HEAD.
- Debug log contains CKARTA_HTTP_INPUT_CONNECTION_IDENTITY_OK and CKARTA_HTTP_OUTPUT_CONNECTION_IDENTITY_OK once each. The ingress test rejects a real RECEIVE result from connection A when offered to connection B's adapter, retains the move-only result, and then successfully delivers it to A. The egress test rejects a wrong-generation SEND result while retaining SUBMITTED and the result, then accepts the restored correct-generation result.
- Environment verification, Debug make test, Release build, Clean, PE import/mitigation audits, and all post-job cleanup passed. The Debug/Release build markers and JNI smoke marker are present.
- Parent source commit 1badfd1d59654575443fb4bf48307223f4a76ff3 also passed run #1247. Post-commit review removed one redundant ingress parser poll in 8d72395; #1248 validates the corrected version. No local MSYS2 UCRT64 execution is claimed.


## 2026-12-30 — Propagate request identity into HTTP SEND operations

- Added C-only connection_generation to ck_request_t and ck_request_init_http_for_connection(); the existing JNI request descriptor and metadata ABI remain unchanged.
- Added request ID/owner/lifetime snapshots to explicitly request-associated SEND operation records and retired results. RECEIVE remains connection-scoped because a receive can contain multiple pipelined requests.
- Changed the HTTP output bridge to require a RUNNING request bound to the same connection generation, capture the tuple before publishing SUBMITTED, and reject any mismatched completion tuple without consuming the result.
- Extended request-lifecycle, IOCP egress and worker-pool callers/tests. The egress regression covers PENDING request rejection, wrong connection binding, each of the three request identity mismatches, retention of SUBMITTED/result ownership, and eventual correct release.
- Updated CONNECTION_OWNERSHIP, EVENT_BACKEND, REQUEST_HANDOFF, CKARTA_FUNCTION_FLOW, BUILD_SYSTEM, WORK_STATE and LAST_WORK_REPORT. Exact-commit Windows UCRT64 CI is pending; no local MSYS2/Windows execution is claimed.


## 2026-12-30 — Fix remaining connection-level SEND test call sites

- Exact-commit Windows UCRT64 run #1250 (de4eb5016ca092007cb70a999de9f2dbf8755524) failed during native test compilation. Its diagnostics identified six raw connection-level SEND calls in tests/net/ck_iocp_listener_test.c that still used the old three-argument signature after ck_net_connection_post_send gained an explicit request-identity parameter.
- Updated those calls to pass NULL, preserving their intended connection-level semantics. The request-associated HTTP output path continues to pass its captured request tuple.
- The follow-up run and full Release/Clean stages remain required; this repair is not claimed as tested until exact-commit CI completes.


## 2026-12-30 — Link request lifecycle implementation into IOCP adapter regression

- Exact-commit UCRT64 run #1252 compiled the updated listener test and IOCP output adapter, then failed to link because compile_test iocp-listener did not include c/jni/ck_request.c (undefined ck_request_begin/ck_request_state) or c/error/ck_error.c.
- Added those real implementation sources to the iocp-listener test source list. This is required because the test exercises request state and the adapter calls the production request lifecycle accessors; no stubs or test-only bypass are appropriate.
- Updated BUILD_SYSTEM to document the dependency. Debug tests, Release build and Clean still require a new exact-commit Windows UCRT64 run.


## 2026-12-30 — Exact-commit Windows UCRT64 verification

- Source/build/test commit 8819eaa9a169ce0ca179e80db3ca5543feb5f4f6 passed GitHub Actions run #1253 / ID 52747506201. The workflow head_sha matched both the commit and UCRT64-dev branch HEAD.
- Environment verification, Debug Build and test, Release build, Clean and all post-job cleanup steps succeeded.
- CKARTA_HTTP_INPUT_CONNECTION_IDENTITY_OK, CKARTA_HTTP_OUTPUT_CONNECTION_IDENTITY_OK and CKARTA_HTTP_OUTPUT_REQUEST_IDENTITY_OK each appeared once. CKARTA_JNI_NATIVE_TASK_ERROR_FATAL_OK and CKARTA_JAVA_TASK_ERROR_FATAL_PUBLISHED_OK each appeared once.
- The only workflow log line carrying the GitHub Actions error annotation was the intentionally injected java.lang.AssertionError("injected end-to-end task Error") after fatal completion publication. The JNI fatal-task and Java fatal-published markers both passed; this is expected test output, not a failed test.
- The prior #1250/#1251 compile failures (old test call arity) and #1252 link failure (missing request/error source dependencies) were fixed before this tested commit. No local Windows/MSYS2 execution is claimed.


## 2026-12-30 — Release optimization review and deterministic HTTP partial-send regression

- Reviewed the Release profile against `CODE_SIMPLICITY_AND_PERFORMANCE.md` and `PROJECT_CONTRACTS.md`. Kept `-O2 -DNDEBUG`: although GCC accepts `-O3`, this branch has no representative end-to-end production workload or reproducible UCRT64 benchmark proving a benefit. The existing stack protector and PE mitigations remain unchanged; no speed/security claim is made for either level.
- Expanded `test_http_output_bridge()` to send a 60,000-byte response with accepted-socket `SO_SNDBUF` and client `SO_RCVBUF` constrained to 4 KiB. The peer does not read before the first completion; the test requires a partial completion, verifies that retirement keeps the send operation outstanding and continues the remaining range, then interleaves peer reads and IOCP retirement until the final full response is received.
- The regression also retains the request/owner/lifetime identity mismatch checks and now asserts a nonzero partial-completion count from the final output result.
- Updated BUILD_SYSTEM, EVENT_BACKEND and WORK_STATE. Exact-commit Windows UCRT64 CI is pending; this editing environment cannot run Winsock/Windows tests locally.

## 2026-12-30 — Correct HTTP IOCP continuation test to avoid socket-buffer assumptions

- Investigated user-reported `completion.bytes_transferred < expected_length` failure against exact Windows UCRT64 Actions run #1255 / ID 52751911308 and its job log. The environment and Debug build completed; PE audits and OpenSSL app-local load passed; preceding JNI/request/HTTP ingress tests ran. The first HTTP egress completion violated the test's strict-less-than assertion, and the HTTP output identity markers, Release build and Clean were not reached.
- Root cause: the regression treated `SO_SNDBUF`/`SO_RCVBUF` values as a deterministic way to force one overlapped WSASend to complete short of its full submitted WSABUF. Microsoft documents these options as per-socket reserved buffer space, not a TCP send-window or per-call completion-size control. A successful overlapped completion reports the bytes transferred for that submitted operation; the runner legitimately completed the whole 60,000-byte logical WSASend.
- Replaced the socket-buffer assumption with a `CKARTA_TEST_BUILD`-only per-connection maximum WSASend chunk size. It is protected by the existing connection lock, exists only in test builds, and caps the WSABUF length for each actual Winsock call. The loopback test now sends a 60,000-byte response across multiple real WSASend/IOCP completions, checks each completion against its submitted length, requires a minimum continuation count, verifies the complete wire image, and retains request-identity mismatch/result-release assertions.
- Tightened production completion validation: `ck_net_connection_retire()` now rejects a completion byte count greater than the `WSABUF.len` submitted for that OVERLAPPED operation, rather than comparing only with the entire logical SEND remainder.
- Removed the buffer-size tuning that did not provide a deterministic test condition. Updated EVENT_BACKEND, CONNECTION_OWNERSHIP, BUILD_SYSTEM, WORK_STATE and LAST_WORK_REPORT. Exact-commit Windows UCRT64 CI is pending; no local Windows/Winsock execution is claimed.
- Microsoft API references: WSASend https://learn.microsoft.com/en-us/windows/win32/api/winsock2/nf-winsock2-wsasend ; getsockopt https://learn.microsoft.com/en-us/windows/win32/api/winsock2/nf-winsock2-getsockopt (checked 2026-12-30).

## 2026-12-30 — Deterministic IOCP SEND continuation regression passed Windows UCRT64 CI

- Exact source/test commit `4d1681e49a076f7cffe52de5df46c77bdc6a095a` passed GitHub Actions run #1256 / ID `52754969873`; workflow `head_sha` matched the branch commit.
- UCRT64 environment verification, Debug `make test`, Release build, Clean and all post-job cleanup steps succeeded.
- `CKARTA_HTTP_INPUT_CONNECTION_IDENTITY_OK`, `CKARTA_HTTP_OUTPUT_CONNECTION_IDENTITY_OK`, `CKARTA_HTTP_OUTPUT_REQUEST_IDENTITY_OK` and `CKARTA_HTTP_OUTPUT_SEND_CONTINUATION_OK` each appeared once. Debug and Release `CKARTA_BUILD_OK` each appeared once; PE mitigation flags `00000160` and PE import audits passed.
- This closes the prior run #1255 test-design failure. It verifies deterministic logical SEND continuation through multiple actual WSASend/IOCP operations; it does not claim provider-level short completion for a single WSABUF, application-level queue backpressure, production listener/worker integration, or local user-machine execution.


## 2026-12-30 — Add bounded generation-protected connection registry

- Added `ck_net_connection_registry.[ch]` with fixed capacity, process-wide monotonic 64-bit generation handles, runtime-admission-gated initialization/publication/acquisition, explicit connection leases, and ACTIVE → RETIRING → EMPTY transfer semantics.
- A retiring entry rejects new leases and returns `ERROR_BUSY` until existing leases release. Release remains available after runtime admission closes. The registry does not own or retire socket operations; connection operation/result counters remain authoritative for OVERLAPPED and buffer lifetime.
- Added `iocp-connection-registry` unit coverage for capacity exhaustion, duplicate publication, lease pinning, stale handles after slot reuse, shutdown admission, and retirement after release. Added it to the canonical UCRT64 build source/test lists.
- Updated CONNECTION_OWNERSHIP, EVENT_BACKEND, THREAD_MODEL, BUILD_SYSTEM, WORKING_TREE and WORK_STATE. Production worker/dispatch integration remains pending.
- Exact-commit Windows UCRT64 CI and local user-side verification of this new test are pending; no execution result is claimed.


## 2026-12-30 — Ensure the connection-registry test is executed

- Post-run read-back of Windows UCRT64 Actions #1259 / ID 52758495808 confirmed that `iocp-connection-registry.exe` was compiled successfully but was absent from the Debug executable invocation list. The overall workflow passed, but the registry assertions did not run; the run is not counted as registry behavioral verification.
- Added the missing invocation immediately after the completion-queue test. Initialized the local generation output to zero before the helper call as an additional warning-safe invariant.
- A fresh exact-commit Windows UCRT64 workflow must pass before claiming the registry test verified.


## 2026-12-30 — Verify the connection-registry test on exact Windows UCRT64 commit

- Corrected source/build/test commit `3146ea69d867643d617f5e8092eb28a6f8b945ab` passed Windows UCRT64 Actions run #1261 / ID `52758970815`; workflow `head_sha` matched the tested commit.
- Environment verification, Debug Build and test, Release build, Clean and post-job cleanup all succeeded.
- `CKARTA_IOCP_CONNECTION_REGISTRY_OK` appeared exactly once. The HTTP input/output connection identity, request identity and SEND continuation markers each appeared once; Debug and Release `CKARTA_BUILD_OK`, PE mitigation `00000160`, and import-closure audits passed.
- This is the first run counted as registry behavioral verification. Run #1259 compiled but did not execute the registry test and is not counted for that assertion set.
- Production listener/worker/HTTP dispatch, global network drain and process/JVM shutdown integration remain pending.


## 2026-12-30 — Reserve IOCP worker lifetime before thread creation

- Source review found that `ck_net_iocp_worker_main()` incremented `runtime->active_workers` only after the new thread began running. Between successful `_beginthreadex` and that increment, a just-created worker could be invisible to `ck_net_runtime_destroy()`, which uses the counter to decide whether it may close the network IOCP.
- Moved the lifetime reservation to the creator, before each `_beginthreadex`, while runtime submission admission is active. Failed thread creation rolls back exactly its reservation; the worker releases the reservation at its final exit path. Added signed-overflow rejection to the Interlocked reservation loop.
- Added a `CKARTA_TEST_BUILD`-only worker start gate and a deterministic regression that pauses the created worker before its first runtime/IOCP read. The test checks the reservation, verifies runtime destruction is rejected, then releases and joins the worker before allowing runtime destruction. The existing two-worker AcceptEx test now checks both reservations immediately after start.
- Updated THREAD_MODEL, EVENT_BACKEND, WORK_STATE and LAST_WORK_REPORT. No production network dispatch or main-entry integration was added.
- Source/build/test verification: PENDING on exact commit until Windows UCRT64 Actions completes. This editing environment cannot execute Windows Winsock/IOCP or MSYS2 UCRT64 tests.


## 2026-12-30 — Verify the IOCP worker lifetime reservation on Windows UCRT64

- Exact source/test commit `5abf2925ace954f2b09a417b86fe736885305af2` passed Windows UCRT64 Actions run #1263 / ID `52762478279`; the workflow head SHA matched the tested commit.
- Environment verification, Debug Build and test, Release build, Clean and all post-job cleanup steps passed. The `CKARTA_IOCP_WORKER_LIFETIME_RESERVATION_OK` marker appeared once.
- This establishes the creator-side active-worker reservation regression on that exact commit. It does not establish production `main()` network startup or global shutdown drain. No local MSYS2 UCRT64 execution is claimed.

## 2026-12-30 — Require upstream implementation and HotSpot source gap review

- Added a bounded upstream-reference gap review to `WORKING_RULES`, `docs/WORK_PROMPT.txt`, and `docs/rules/PROJECT_CONTRACTS.md`. Relevant Nginx/Tomcat paths are to be inspected outside the first planned function boundary for security, resource limits, state transitions, error/cancellation, reclamation and shutdown.
- Java/JNI/JVM work must trace the exact selected OpenJDK/HotSpot source call path, including references, exceptions, thread affinity/attachment, direct-buffer ownership, GC interactions and teardown. Normative JLS/JVMS/JNI/Servlet behavior, upstream implementation observation, shipped vendor-binary behavior, and Ckarta's own contract/tests must remain separate claims.
- Fixed an unsigned OpenJDK `jdk-21.0.13-ga` source baseline and documented its relation/limits versus the CI Temurin JDK 21.0.13 build. Nginx 1.30.4 and Tomcat 11.0.25 revisions remain fixed in `docs/REFERENCE_SOURCES.md`. This records source review provenance; it does not claim source-signature verification or vendor-binary identity.

## 2026-12-30 — Add standalone AcceptEx-to-registry worker dispatch

- Added `ck_net_iocp_accept_dispatch.[ch]`: one pending AcceptEx per listener dispatcher; dequeue/retire through the listener owner; initialize a heap-duration connection owner; publish through the generation-protected registry; notify downstream with a value-only handle. It borrows, and does not destroy, runtime/listener/registry.
- Notification failure triggers registry retirement and connection close/destroy. Cleanup failure retains one typed resource for retry rather than silently discarding a socket, connection or handle. Foreign-listener completions require a fallback router when a shared IOCP serves multiple listeners.
- Added `iocp-accept-dispatch` loopback tests for two accepted handles and registry lease use, notifier rejection cleanup, and a Win32-event-controlled shutdown-vs-notifier schedule. The latest test holds the notifier, starts runtime shutdown on another thread, proves shutdown cannot return while the admitted notifier is blocked, releases it, then confirms the handle is available for drain.
- The notifier is protected by a runtime admission reservation. If shutdown already closed admission before notification begins, the dispatcher retires the new registry entry and cleans the connection. A successful accept observed after shutdown is closed instead of published.
- Updated CONNECTION_OWNERSHIP, EVENT_BACKEND, THREAD_MODEL, BUILD_SYSTEM, WORKING_TREE, WORK_STATE and LAST_WORK_REPORT. This adapter is not started by `main()` and does not submit WSARecv, parse HTTP, create request tokens, call JNI/Servlet, or implement global network drain.
- Exact-commit Windows UCRT64 Actions verification for the latest source/test commit is pending. This editing environment cannot execute Windows MinGW/Winsock/IOCP tests. The user's local log contains the earlier worker-lifetime marker but does not identify a tested source SHA, so it is not evidence for this new dispatcher.


## 2026-12-30 — Exact Windows UCRT64 verification of AcceptEx-to-registry dispatch

- The first accept-dispatch runs exposed test issues and were read back individually: #1267 failed on a post-shutdown registry acquire; #1268/#1269 failed strict compilation due missing `<process.h>` and an unused local; #1272 repeated the post-shutdown acquire misuse after the compile fixes.
- The test helper now obeys the production registry contract: acquire/release the lease while runtime admission is open; after shutdown, retire the existing registry entry without attempting a new acquire. The `<process.h>` include and unused-local correction are also present.
- Exact source/test commit `b20a25dceb234ce93440b7b8686d9a881d0539a6` passed Windows UCRT64 Actions run #1273 / ID `52768628070`; workflow `head_sha` matched. Environment verification, Debug Build and test, Release build, Clean and all post-job cleanup steps succeeded.
- The three accept-dispatch markers `CKARTA_IOCP_ACCEPT_REGISTRY_DISPATCH_OK`, `CKARTA_IOCP_ACCEPT_DISPATCH_REJECTION_CLEANUP_OK`, and `CKARTA_IOCP_ACCEPT_SHUTDOWN_PUBLICATION_GATE_OK` each appeared exactly once. The worker-lifetime reservation marker also appeared exactly once.
- Documentation HEAD `f13ec41bb383f0ceef69a9b810a60a947dbbb40c` passed run #1274 / ID `52768775588` with every step and cleanup successful. It contains no source/test changes beyond the tested b20a25d commit.
- This verifies the standalone accept-to-registry slice only, not production `main()` startup or HTTP/JNI/Servlet integration. No local MSYS2 UCRT64 execution is claimed.


## 2026-12-30 — Implement and verify the downstream IOCP connection consumer

- Added `ck_net_iocp_connection_consumer.[ch]` with a bounded `{handle, lease}` queue, per-registry-slot HTTP input context, tracked initial/subsequent WSARecv submission, RECEIVE retirement/copy-and-release routing, body acknowledgement, and explicit connection/queued-item cleanup paths.
- The notifier obtains the registry lease before publication. A nested call to ordinary registry acquire would fail once `begin_shutdown()` closed new admission, even though the accept dispatcher was still holding an earlier submission reservation. Added `ck_net_connection_registry_try_acquire_admitted()` as a nonblocking registry lookup for that exact already-admitted context; it does not create a second reservation and must not be used elsewhere. Registry handle generation and connection generation were also kept distinct in completion lookup.
- Added the `iocp-connection-consumer` Debug loopback test and product source selection. The tests cover Content-Length request body receipt/ack, request advancement, pending RECEIVE cancellation and retryable close, and event-gated publication while another thread closes runtime admission.
- Initial commits triggered several unsuccessful intermediate Actions runs (#1283–#1289). Run #1289 exposed an unused local under `-Werror`; the local was removed before the tested commit. Those failed attempts are preserved and are not counted as successful evidence.
- Exact source/test commit `9bd59bef18436c8fa3640de9dda10288327ffbd3` passed Windows UCRT64 Actions run #1290 / ID `52778467058` with matching workflow `head_sha`. Environment verification, Debug Build and test, Release build, Clean and all post-job cleanup steps passed. Both new consumer markers and the existing worker/accept-dispatch markers appeared exactly once; Debug and Release PE audits/build success markers were present.
- Upstream source review was bounded to Nginx 1.30.4 accept/request paths and Tomcat 11.0.25 socket processor/HTTP input paths. The relevant invariants (per-connection state, failed-init cleanup, socket serialization, and incomplete input retention) were applied without copying upstream code.
- This is a standalone, tested consumer component. No local Windows/UCRT64 execution, `main()` production startup, multi-listener routing, global network drain, request/response/Servlet integration, or coordinated process/JVM network shutdown is claimed.

## 2026-12-30 — Add the shared multi-listener IOCP completion router

- Added `ck_net_iocp_completion_router.[ch]`, a bounded listener-to-AcceptEx-dispatch route table shared by one network runtime, registry and consumer. Registration verifies exact listener/runtime/registry/dispatcher identity, rejects duplicate route owners, and takes runtime admission while changing the table. Sealing validates every dispatcher is still READY/idle and makes the table immutable.
- A single network worker callback routes ACCEPT via the listener pointer retained by its AcceptEx operation; RECEIVE/SEND go to the common connection consumer and its required SEND fallback. The router releases its own route lock before invoking downstream callbacks. A missing ACCEPT route fails closed and leaves the operation pinned rather than misrouting or freeing an unknown owner.
- Added a two-listener/two-worker loopback test for independent ACCEPT dispatch, shared consumer RECEIVE/HTTP parsing, shared SEND fallback/result release, duplicate registration rejection, unsealed router rollback, sealed-table immutability, cancellation completion routing, and worker join before owner destruction. Added the source and test to product/build inventories. The router remains standalone and is not started from `main()`.
- Upstream review was bounded to pinned Nginx 1.30.4 accept/event/worker lifecycle and Tomcat 11.0.25 NioEndpoint/SocketProcessor lifecycle. The concrete invariants and non-applicable POSIX/selector mechanisms are recorded in WORK_STATE and EVENT_BACKEND. No upstream source was copied.
- Exact source/test commit `749e053f2cd9a8725796111d6cc40923904c4655` passed Windows UCRT64 Actions run [#1292 / ID 52784701751](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/52784701751), with matching `head_sha` and branch HEAD. Environment verification, Debug Build and test, Release build, Clean, and every post-job cleanup step succeeded. Both router markers appeared exactly once; existing connection-consumer, accept-dispatch and worker-lifetime markers also appeared once. Debug/Release PE import-closure and mitigation audits passed. No local Windows/MSYS2 UCRT64 run was performed.

## 2026-12-30 — Add explicit JNI network-boundary coding rules

- Reviewed the proposal against `WORKING_RULES` and `DOCUMENT_MAP.md`. The map already assigns `docs/JNI_ABI.md` as the canonical owner for JNI ABI, descriptor, buffer and exception contracts, so the proposal was refined rather than changing ownership or creating a new document.
- Tightened the existing numeric rule to name signed `jint`/`jsize` validation before `size_t`/`DWORD` conversion, `memcpy`, pointer arithmetic and `NewDirectByteBuffer` capacity checks. Added explicit `NewGlobalRef`/`DeleteGlobalRef` ownership, bounded live-reference counts, and an independent Type/String/Lifetime/Memory-model checklist in `RUNTIME_ENGINEERING.md`.
- Added Java SE 21 Modified UTF-8/`NewStringUTF` and network string-decoding rules, plus direct-buffer address/capacity mismatch and bounded-copy/fail-closed behavior in `JNI_ABI.md`. Added the C/Java borrow boundary cross-reference in `ARCHITECTURE.md` and the Java SE 21 JNI types page in `REFERENCE_SOURCES.md`.
- Corrected the suggested `hasMemoryAddress` phrasing: it is not the Java SE 21 JNI capability API. JNI specifies `GetDirectBufferAddress` and `GetDirectBufferCapacity`; wrapper flags are not authority.
- The source review found a benchmark GlobalRef path whose `NewGlobalRef` result/exception check needs follow-up before `GetStaticMethodID`. No code was changed in this documentation-only task. No security vulnerability or runtime fix is claimed.
- Exact post-edit keyword, owner-routing, cross-reference and raw-diff checks are recorded in `WORK_STATE.md`. Windows UCRT64 Actions for the documentation commit: PENDING at commit creation. No local MSYS2 test was run.
- A final JNI-specification check tightened the `NewDirectByteBuffer` address precondition: `address` is non-NULL even when capacity is zero. This was corrected in the follow-up documentation commit.


## 2026-12-31 — Add retryable downstream IOCP consumer drain

- Added `ck_net_iocp_connection_consumer_drain()` as a component-level retryable cleanup primitive. It requires runtime admission closed and zero active submitters, rejects new consumer publication/dequeue/waiters, wakes queued/input waiters, discards queued leases and closes active entries.
- The API returns `-ERROR_BUSY` while pending RECEIVE cancellation completions, callbacks, input waiters or body-span borrows remain. The network IOCP worker pool must remain alive while the caller retries. Existing `ack_body()` remains available to retire an outstanding body span. The caller must stop other new consumer API entrants.
- Extended `iocp-connection-consumer` loopback coverage with a blocked input waiter plus pending RECEIVE cancellation, an unconsumed queued lease, and a borrowed body span that must be acknowledged after shutdown starts. Added `CKARTA_IOCP_CONNECTION_CONSUMER_GLOBAL_DRAIN_OK` and `CKARTA_IOCP_CONNECTION_CONSUMER_DRAIN_BODY_ACK_OK`.
- Updated EVENT_BACKEND, CONNECTION_OWNERSHIP, THREAD_MODEL, STARTUP_STATE_MACHINE, BUILD_SYSTEM, WORK_STATE and LAST_WORK_REPORT. `main()` and the process-wide coordinator were not changed.
- Bounded upstream review: Nginx 1.30.4 `ngx_master_process_cycle()` graceful shutdown notifies workers before closing listening sockets; Tomcat 11.0.25 `NioEndpoint.stopInternal()` stops acceptor/poller and awaits its stop latch before executor shutdown, while `unbind()` closes the server socket and releases endpoint resources. Only staged shutdown/quiescence principles were retained; no POSIX or selector mechanism was ported.
- Run #1296 / ID `52791687718` for source/test commit `bbcc076edc1cdcf2597630f99b145f247a5c27b1` failed in Debug tests at `closesocket(client) == 0` because the test closed its client socket after the runtime helper called `WSACleanup()`. The client close has been moved before runtime destruction in both newly added drain schedules; the failed run remains recorded as a failure.
- Exact source/test commit Windows UCRT64 Actions for the corrected current HEAD: PENDING. No local UCRT64 build/test was executed in this environment.


## 2026-12-31 — Correct consumer-drain test teardown and verify the exact source/test commit

- Run #1297 / ID `52792067301` on commit `bec9ca23ca63150ecfdfa7d7de20135356d8b1e8` repeated run #1296's failure at `closesocket(client) == 0`: both new schedules closed the test client after the teardown helper had called `WSACleanup()`.
- Commit `096c829786a6f02ccf2bb1122b25db411e744d88` closes each test client before `ck_net_consumer_stop_runtime()` destroys the runtime. No product lifecycle implementation was changed in this correction.
- Exact source/test commit `096c829786a6f02ccf2bb1122b25db411e744d88` passed Windows UCRT64 Actions run #1298 / ID `52792536324` with matching workflow `head_sha`. UCRT64/JDK environment verification, Debug Build and test, Release build, Clean and all post-job cleanup steps passed.
- Both new drain markers (`CKARTA_IOCP_CONNECTION_CONSUMER_GLOBAL_DRAIN_OK`, `CKARTA_IOCP_CONNECTION_CONSUMER_DRAIN_BODY_ACK_OK`) and existing consumer HTTP ingress/cancel and admitted-lease markers each appeared once. Debug/Release build markers, PE import-closure and mitigation audits passed.
- This remains a per-consumer drain slice only; global process coordination, `main()` startup, worker-wide completion drain, TLS, Servlet and JVM shutdown are still pending. No local MSYS2 UCRT64 run was performed.


## 2026-12-31 — Add process-level retryable IOCP network shutdown coordinator

- Added `ck_net_iocp_network_shutdown.[ch]` as the teardown owner for an already-running stack using one runtime, sealed multi-listener router, worker pool, consumer and registry. Initialization validates the object graph, requires `runtime.active_listeners == router.route_count`, verifies every dispatcher publishes to the supplied consumer, and snapshots every registered listener/dispatcher route.
- The retryable run sequence first stops every AcceptEx dispatcher and closes every listening socket while runtime admission remains open; only after all stop calls succeed does it close runtime admission and wait for already-entered submitters. It then waits for ACCEPT operations/callbacks and retries retained dispatcher cleanup, drains the shared consumer while IOCP workers stay alive, verifies runtime operation/socket/connection counters, joins workers, then destroys router → dispatchers → listener objects → consumer → registry → runtime.
- Router/dispatcher errors fail closed. Early error checks also prevent an unknown ACCEPT route from making the coordinator wait forever for an idle dispatcher. Every dispatcher publisher is validated against the supplied consumer; other runtime connection owners must be retired before the global counter gate can pass.
- Source review found and fixed an impossible worker-stop precondition: `active_listeners` tracks listener object lifetime, but each listener must outlive its dispatcher and each dispatcher must outlive worker callbacks. Worker stop now requires zero operations/open sockets/active connections but permits closed listener objects to remain until dispatcher destruction. Runtime destroy retains the final `active_listeners == 0` check.
- Corrected existing router, consumer, accept-dispatch and worker tests to retain listener objects until all borrowing dispatchers/workers have joined and been destroyed. Added a two-listener global network-shutdown loopback regression with two queued registry leases.
- Bounded Nginx 1.30.4 and Tomcat 11.0.25 source review retained staged stop, quiescence and delayed resource reclamation principles; POSIX signals, selectors and Java executor internals were not ported.
- Exact-commit Windows UCRT64 Actions verification is pending; no local UCRT64 build/test result is claimed.

## 2026-12-31 — Extend process-level IOCP shutdown with active-owner drain coverage

- Reconciled coordinator verification from pending to passed: source/test commit `3c15128dfe8d864ef65f266935fbb546f7a4ad83` passed exact-commit Windows UCRT64 Actions run #1300 / ID `52800469454`; workflow `head_sha` matched, and environment verification, Debug Build/test, Release build, Clean and all post-job cleanup succeeded.
- Extended `tests/net/ck_iocp_network_shutdown_test.c` only. The new schedule keeps a POST body span borrowed on one connection, a first WSARecv pending on a second, and a third accepted registry lease queued while the two-listener/two-worker coordinator begins global drain.
- The test requires coordinator retries to remain `-ERROR_BUSY` while consumer owners are live, verifies the worker pool remains initialized with both worker reservations, acknowledges the pre-existing body span after drain starts, then closes external clients and retries until cancellation completion and all owner teardown finish. Added `CKARTA_IOCP_NETWORK_SHUTDOWN_ACTIVE_DRAIN_RETRY_OK`.
- Source/test commit: `dbe5fec354024eca0a00adbef770cf80f0135bc3`. Exact-commit Windows UCRT64 Actions run #1301 / ID `52862322927` was in progress at documentation update: environment verification passed; Build and test had not yet reported completion. Its result remains PENDING pending final workflow/job readback.
- No local MSYS2 UCRT64/Windows test, sanitizer or fuzz was run. No production source, `main()`, TLS, configuration or Servlet/JVM integration changed.

## 2026-12-31 — Verify active-owner process-level IOCP shutdown regression

- Exact source/test commit `dbe5fec354024eca0a00adbef770cf80f0135bc3` passed Windows UCRT64 Actions run #1301 / ID `52862322927`; workflow `head_sha` matched exactly.
- UCRT64/JDK environment verification, Debug Build and test, Release build, Clean, and every post-job cleanup step succeeded. The new `CKARTA_IOCP_NETWORK_SHUTDOWN_ACTIVE_DRAIN_RETRY_OK` marker and existing `CKARTA_IOCP_NETWORK_SHUTDOWN_GLOBAL_DRAIN_OK` marker each appeared exactly once. Debug/Release build markers and PE import-closure/mitigation audits passed.
- This verifies the added body-span/pending-RECEIVE/queued-lease schedule on the Windows Actions runner. No local MSYS2 UCRT64 execution, sanitizer, fuzz, exhaustive scheduler proof or production integration is claimed.

## 2026-12-31 — Add standalone OpenSSL BIO-pair TLS server-session engine

- Added `c/tls/ck_tls_engine.[ch]`, a nonblocking server-side TLS session component. The engine uses a bounded OpenSSL BIO pair and owns SSL_CTX/SSL/BIO state only; it does not own a Winsock SOCKET or perform WSA/IOCP calls. The future transport adapter must transfer ciphertext between this component and the tracked socket-operation owner.
- The context requires TLS 1.2+, loads a PEM certificate chain and unencrypted PEM key, checks key-pair matching, and rejects encrypted keys without prompting. Compression, renegotiation, tickets/session cache, and TLS 1.3 early data are disabled. ALPN selects HTTP/1.1 when the client offers it and rejects a non-overlapping offer; no-ALPN clients can still complete the handshake. Client certificate verification is disabled. SNI is exposed only as client-provided metadata; trust-chain, validity-period, SAN/hostname, revocation, SNI/Host binding and mTLS policy remain unimplemented.
- Session APIs cover bounded ciphertext feed/pull, nonblocking handshake, plaintext read/write, exact same-buffer retry after WANT_READ/WANT_WRITE, transport EOF notification and TLS close_notify. A raw TCP EOF without close_notify is treated as an error. The transport owner must retire all overlapped operations and borrowed application buffers before destroying the session.
- Added `tests/tls/ck_tls_engine_test.c` and test-only fixtures for the localhost self-signed certificate, matching key, mismatched key and encrypted key. Tests cover TLS 1.2/1.3, protocol floor, ALPN, SNI metadata, request/response encrypted round-trip, bounded 256 KiB outbound backpressure, same-buffer retry, close_notify, malformed/truncated handshake and abrupt transport EOF. Fixture private keys are not production credentials.
- Updated the UCRT64 build script so the product source set includes the engine, Debug builds and runs the functional TLS component regression, and OpenSSL shared DLL staging applies to the engine/test executables. The separate OpenSSL import probe still tests app-local DLL loading only.
- Upstream review pinned Nginx 1.30.4 and Tomcat 11.0.25 source paths and checked OpenSSL BIO-pair/handshake/error/ALPN/shutdown API docs. The relevant links are now in `docs/REFERENCE_SOURCES.md`; Nginx advisories informed regression prompts only and are not treated as Ckarta findings.
- Development-only verification on Linux used a temporary `windows.h` critical-section shim plus host OpenSSL 3.5.x. Strict C11/`-Werror` compile and functional test, Release compile, and AddressSanitizer/UndefinedBehaviorSanitizer test all passed. The test emitted the TLS 1.2/1.3 round-trip, BIO backpressure, unsupported ALPN, malformed/truncated input, local close_notify exchange and unexpected EOF rejection markers. This is not an MSYS2 UCRT64 build/test result.
- The exact-commit Windows UCRT64 Actions result is pending at this entry's creation. It remains the acceptance gate for source/API/linker/fixture/build integration; no target-platform success is claimed here.


## 2026-12-31 — Integrate five C network security rule groups

- Re-read root `WORKING_RULES`, `docs/WORK_PROMPT.txt`, `docs/DOCUMENT_MAP.md`, `docs/WORK_STATE.md`, and the canonical security/C-language/evidence/thread-model documents before editing.
- Added fixed-literal format-string requirements and a default prohibition of `%n` to SECURITY_BASELINE §5; the rule explicitly treats format interpretation/arbitrary-write risk separately from length and integer-overflow checks (CWE-134).
- Added independent protocol-semantic validation and composite-state-machine composition requirements. Invalid cross-field/state combinations must be rejected and logged before side effects. The Beurdouche et al. paper is recorded as a 2015 IEEE S&P proceedings publication; its empirical subject is TLS, while policy coverage of SCTP/HTTP/2 is labelled as a Ckarta engineering extension.
- Extended SECURITY_BASELINE §12 to cover check-then-act on cross-thread connection/session/configuration state and counters, with references to the existing THREAD_MODEL §71 synchronization checklist. Added a concise handler rule that points to PROJECT_CONTRACTS §7.3.
- Added PROJECT_CONTRACTS §7.3 for the stricter C/UCRT signal-handler contract: handler only sets a `volatile sig_atomic_t` notification flag and returns; no heap, stdio/logging, shared ordinary state, locks, waits, or network/OS work. The text distinguishes ISO C11 and UCRT handler rules from POSIX terminology and Win32 console-control callbacks.
- Replaced the TLS prose-only "not implemented" note with explicit peer-certificate requirements for time validity, trust-chain, revocation, DNS/IP reference identity, SNI/Host binding and verification-result/credential-presence checks. Status is PENDING; production identity-bearing/secure-transport paths are BLOCKED until implemented. The current TLS engine's `SSL_VERIFY_NONE` is explicitly identified as non-compliant with this gate.
- Added official CWE IDs/URLs and the peer-reviewed research/ISO C draft/Microsoft UCRT/OpenSSL API sources to REFERENCE_SOURCES; updated DOCUMENT_MAP ownership and security task routing. Root WORKING_RULES was left unchanged because its general work-entry scope is not the owner of these technical rules.
- Corrected WORK_STATE §34 with the exact Windows UCRT64 Actions run #1304 outcome: environment verification and product/test compilation plus OpenSSL staging/PE audit passed, but Debug Build and test failed at the mismatched-key diagnostic assertion in `tests/tls/ck_tls_engine_test.c:165`; the actual diagnostic was not emitted, so the underlying cause remains UNKNOWN. Release and Clean were skipped.
- This change modifies policy and documentation only. No source compliance audit, build, tests, sanitizer, fuzz, or runtime check of the five rule groups was performed.


## 2026-12-31 — Replace malformed standalone TLS test certificate fixture

- Recovered the live `UCRT64-dev` branch at `6061272ba58fe30dc7730172d753a4445ff33805`; its parent was the previously recorded `107d453ffd9b353438f159c0e6ccaadd718a32e9`. The preceding source/test correction was run #1306 and remained failed.
- Inspected the full TLS initializer and mismatch test. `ck_tls_server_init()` loads the certificate chain before loading/checking the private key, so malformed certificate ASN.1 prevents the mismatch path from being exercised. Commit `6061272` improved test diagnostics but its replacement certificate still failed OpenSSL 3.5.5 X.509 parsing.
- Replaced only `tests/tls/fixtures/server-cert.pem` in commit `12375792b0bdd751e6cdf21ce4d75fa6271e21dc`. The new PEM parses as X.509, includes `DNS:localhost` SAN, and its public key matches the existing `server-key.pem`. The mismatched fixture remains a distinct key.
- Host-side OpenSSL 3.5.5 checks: X.509 parsing succeeded; matching certificate/key pair passed; the mismatched key was rejected with the OpenSSL `key values mismatch` error. These checks do not substitute for UCRT64/Windows execution.
- Exact-commit Windows UCRT64 Actions run #1307 / ID `52875328423` for commit `12375792b0bdd751e6cdf21ce4d75fa6271e21dc` was in progress when this entry was written. No UCRT64 pass is claimed. No product TLS source, test logic, build script, security policy or production wiring was changed in this slice.
- Next gate: inspect the exact-commit Windows UCRT64 Debug test, Release build and Clean results. After the fixture regression is green, resume the TLS security work under SECURITY_BASELINE §8; the existing `SSL_VERIFY_NONE` and missing certificate identity policy remain explicit production blockers.


## 2026-12-31 — Reject expired and not-yet-valid local TLS server certificates

- Added a fail-closed server-context initialization check using OpenSSL 4.1 `X509_check_certificate_times()` on the configured leaf certificate after certificate/key matching and before publishing the context. Diagnostics retain the OpenSSL verification error code and description.
- Added test-only expired and future-dated certificate fixtures and regression cases for both rejection paths. The future fixture is dated 2099 so it remains not-yet-valid for the practical lifetime of this test.
- Pinned Nginx 1.30.4 and Tomcat 11.0.25 certificate-loading and client-certificate trust/CRL paths were reviewed to confirm that server credential loading and peer verification are separate concerns. No upstream code was copied.
- Host OpenSSL 3.5.5 confirmed the fixture classifications with `openssl verify`; it cannot compile the OpenSSL 4.0+ API used by the source. Exact-commit UCRT64 run #1310 for final source/fixture commit `feeb20e7966828480d1a2eea830070461b86e8b9` is PENDING. No local UCRT64 build/test is claimed.
- Peer trust, revocation, hostname/SAN, SNI/Host identity binding, mTLS, TLS socket transport and production runtime integration remain pending; the existing security gate is not lifted.


## 2026-12-31 — Correct TLS validity regression test compilation

- Actions run #1309 exposed a source-generation error in the new test helper: a raw newline split the C diagnostic string and GCC reported a missing terminating quote at lines 177–178. The job stopped during Debug test compilation; no TLS test, Release build or Clean result was produced.
- Corrected the diagnostic to use the escaped C newline sequence and documented the local leaf-time behavior in the public `ck_tls_server_init()` header comment. Clarified that remaining certificate expiry work concerns peer verification.
- The corrected exact-commit UCRT64 workflow is the acceptance gate; the failed #1309 and runs against the same malformed test source remain failures/non-acceptance evidence.


## 2026-12-31 — Exact-commit verification of local TLS leaf-time rejection

- Corrected source/header commit `1dcd4f36c2fe81eefe1f60bb5fa53d8f0b85d310` passed Windows UCRT64 Actions run #1312 with exact matching `head_sha`. UCRT64/JDK verification, Debug Build and test, Release build, Clean and post-job cleanup all succeeded.
- The Debug log contains `CKARTA_TLS_CERTIFICATE_VALIDATION_OK` and `CKARTA_TLS_ENGINE_TEST_OK`, as well as TLS 1.2/1.3 round-trip, minimum protocol, backpressure, ALPN, malformed/truncated input, close_notify and abrupt EOF markers. Debug/Release PE import-closure and mitigation audits passed.
- The follow-up documentation synchronization is run #1313 on commit `3d6f0908e31fb773b2cbc87ed3c4a9e38f2bdd3d`, still in progress at this entry. No local MSYS2 UCRT64 build/test was run.


## 2026-12-31 — TLS regression compile-failure record and NGINX advisory review

- Failed workflow command: Windows Actions step `Build and test` ran `make test`; root Makefile target `test` delegates to `bash scripts/build.sh debug`. The first failing subcommand was the `tls-engine` `compile_test` invocation in `scripts/build.sh`, before the TLS executable or any TLS regression test ran.
- The compile argv is assembled by `compile_test()`: `gcc` + `COMMON_FLAGS` + `-DCKARTA_TEST_BUILD tests/tls/ck_tls_engine_test.c c/tls/ck_tls_engine.c` + `LINK_FLAGS` + `-Wl,-Bdynamic -lssl -lcrypto -o build/debug/tests/tls-engine.exe`. For Debug, `COMMON_FLAGS` are `-std=c11 -Wall -Wextra -Wpedantic -Werror -fstack-protector-strong -D_WIN32_WINNT=0x0602 -DWIN32_LEAN_AND_MEAN -DUNICODE -D_UNICODE -I"$JAVA_HOME_UNIX/include" -I"$JAVA_HOME_UNIX/include/win32" -O0 -g3 -DCKARTA_DEBUG`; `LINK_FLAGS` are `-static-libgcc -Wl,--dynamicbase -Wl,--high-entropy-va -Wl,--nxcompat -lmswsock -lws2_32`. The workflow log does not print the fully expanded compiler argv or resolved JDK include paths; those path values are UNKNOWN, and the command structure above is reconstructed directly from the current build script.
- Toolchain observed in the same Windows runner: MSYS2 package `mingw-w64-ucrt-x86_64-gcc 16.2.0-9`, `mingw-w64-ucrt-x86_64-openssl 4.1.1-3`, and `javac 21.0.13.1`. UCRT64/JDK environment verification and earlier PE/OpenSSL app-local-load checks succeeded before the first failing test compile.
- Complete GCC diagnostic from run #1309 (runs #1310 and #1311 emitted the same diagnostics):
```text
tests/tls/ck_tls_engine_test.c: In function 'test_reject_server_certificate_time':
tests/tls/ck_tls_engine_test.c:177:33: error: missing terminating " character [-Werror]
  177 |                                 "TLS invalid certificate time was not rejected: result=%d diagnostic=%s
      |                                 ^
tests/tls/ck_tls_engine_test.c:177:33: error: missing terminating " character
  177 |                                 "TLS invalid certificate time was not rejected: result=%d diagnostic=%s
      |                                 ^~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~
tests/tls/ck_tls_engine_test.c:178:1: error: missing terminating " character [-Werror]
  178 | ",
      | ^
tests/tls/ck_tls_engine_test.c:178:1: error: missing terminating " character
  178 | ",
      | ^~
tests/tls/ck_tls_engine_test.c:179:33: error: passing argument 2 of 'fprintf' makes pointer from integer without a cast [-Wint-conversion]
  179 |                                 init_result, diagnostic);
      |                                 ^~~~~~~~~~~
      |                                 |
      |                                 int
In file included from D:/a/_temp/msys64/ucrt64/include/openssl/err.h:26,
                 from tests/tls/ck_tls_engine_test.c:3:
D:/a/_temp/msys64/ucrt64/include/stdio.h:398:75: note: expected 'const char * restrict' but argument is of type 'int'
  398 | int __cdecl fprintf(FILE * __restrict__ _File,const char * __restrict__ _Format,...);
      |                                               ~~~~~~~~~~~~~~~~~~~~~~~~~~^~~~~~~
cc1.exe: all warnings being treated as errors
make: *** [Makefile:10: test] Error 1
```
- GCC emitted no stdout for the failed compile invocation; the diagnostics above and Make failure were stderr. The exact cause was the raw newline inserted into the new C string literal. The literal was corrected in commit `1dcd4f36c2fe81eefe1f60bb5fa53d8f0b85d310`; exact-commit run #1312 then passed the TLS regression, Release and Clean.
- NGINX advisory review: the official index lists CVE-2026-132779 and CVE-2026-120967 with affected ranges that include pinned Nginx 1.30.4. The linked F5 CVE-2026-120967 detail page did not render; only the NGINX index and official HTTPS configuration documentation were used. No Ckarta exposure is inferred. The derived regression ideas are recorded in SECURITY_BASELINE §8 and REFERENCE_SOURCES.md.


## 2026-12-31 — Exact-commit verification of TLS security/reference documentation

- Documentation commits `3d6f0908e31fb773b2cbc87ed3c4a9e38f2bdd3d`, `78721cee32e57df7e38a4660764ae22c9a756a98`, and `3252f33a6d5a3e259af30e1d06ce08eb80139b9c` passed exact-commit Windows UCRT64 Actions runs #1313, #1314 and #1315. Each run matched its commit `head_sha`; UCRT64/JDK verification, Debug Build/test, Release build, Clean and post-job cleanup passed.
- Corrected OpenSSL and NGINX reference metadata against the opened source pages: OpenSSL Project Authors for `X509_check_certificate_times`; Igor Sysoev (written by) and Brian Mercer (edited by) for NGINX `Configuring HTTPS servers`.
- The latest tested documentation tree is commit `3252f33a6d5a3e259af30e1d06ce08eb80139b9c`. This final metadata/status-only documentation update will trigger a new exact-commit workflow; no source or test code changed after the source acceptance run #1312.

## 2026-12-31 — Add per-connection IOCP TLS ingress transport and manual-log procedure

- Re-read MANDATORY STARTUP files and the owning event-backend, connection-ownership, thread, TLS-security, build, naming, Markdown and evidence contracts. Live baseline was `UCRT64-dev` HEAD `729db6767353fce0c67a9c132c6c1673f7dd198c`; exact-commit Actions run #1318 completed successfully before these changes.
- Added `c/net/ck_iocp_tls_transport.[ch]`: one registry lease and TLS session per accepted connection, bounded ciphertext staging and plaintext queue, explicit WANT_READ/WANT_WRITE pump, RECEIVE/SEND result retirement and generation check, authenticated close_notify exchange, raw EOF rejection and fail-closed cancellation.
- Added the one-connection Windows TLS/IOCP loopback `tests/net/ck_iocp_tls_transport_test.c`; registered its Debug target and the adapter in product sources in `scripts/build.sh`.
- Added the manual-log rule to `docs/WORK_PROMPT.txt`: manual compilation output belongs in `log/compile.log`; debug output from running the main executable or tests belongs in `log/debug.log`; read the relevant available log(s) when the preceding slice requires manual tests. Do not infer success from a missing/incomplete log.
- Inspected `log/compile.log` on the starting HEAD. It records prior Debug test success, Release build success, PE import-closure/mitigation audit and OpenSSL 4.1.1. The tracked tree did not contain `log/debug.log`; no claim is made that this file was read.
- Updated EVENT_BACKEND, CONNECTION_OWNERSHIP, THREAD_MODEL, SECURITY_BASELINE, BUILD_SYSTEM, WORKING_TREE, WORK_STATE, REFERENCE_SOURCES and LAST_WORK_REPORT. The shared completion router, process shutdown coordinator and production startup remain separate; no peer-authentication gate was lifted.
- Bounded review: pinned Nginx 1.30.4 TLS handshake/receive/send paths and Tomcat 11.0.25 OpenSSLEngine wrap/unwrap/shutdown and endpoint stop paths. Adopted explicit pump/backpressure/close-notify/quiescence principles, not their readiness or Java SSLEngine topology. No upstream code copied.
- No local MSYS2 UCRT64 build/test ran in this environment. New source/test compile and loopback outcome remain PENDING until exact-commit Windows UCRT64 Actions completes; no result is fabricated.

## 2026-12-31 — Diagnose and correct first IOCP TLS adapter CI compile failure

- Exact-commit Windows UCRT64 Actions run [#1319 / ID 52889299587](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/52889299587) matched adapter implementation commit `58bfe2b370052cd2efa30e06d392c972e805d2a8`.
- Environment verification passed: MSYS2 UCRT64, x86_64-w64-mingw32 GCC 16.2.0, Temurin OpenJDK 21.0.13.1. `bash scripts/build.sh debug` failed to compile `c/net/ck_iocp_tls_transport.c:527:17` because the completion callback called the misspelled `ck_net_iocp_tls_transport_pump_locked()`; the defined helper is `ck_net_tls_transport_pump_locked()`. A second occurrence existed in the plaintext-drain path. GCC reported an implicit declaration under the strict build. The first failing stage was compile; no tests ran, and Release/Clean were skipped. Post-job cleanup succeeded.
- Corrected both occurrences of the identifier in the source. The follow-up exact-commit workflow remains PENDING; no compile or test pass is claimed until its result is read.

## 2026-12-31 — Fix shell quote in build-scope diagnostic after loopback tests executed

- Exact-head UCRT64 Actions run [#1320 / ID 52889649601](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/52889649601) matched fix commit `4abb8044c6982b5bd8a96a20227c28f50eed04a2`. Environment checks passed.
- The Debug step successfully compiled the product and all test binaries. The run log contains `CKARTA_IOCP_TLS_TRANSPORT_LOOPBACK_OK`, `CKARTA_TLS_ENGINE_TEST_OK`, `CKARTA_SMOKE_OK` and `CKARTA_BUILD_OK mode=debug`.
- The overall `bash scripts/build.sh debug` command nevertheless exited 2 after those tests because the added line 374 `CKARTA_BUILD_SCOPE` printf had an unmatched single quote; Bash reported an unexpected EOF while looking for a matching single quote. Release build and Clean were skipped. The first adapter compilation issue was fixed; this is a separate shell-quoting defect in the build-script tail.
- Restored the closing quote and newline in the build-scope diagnostic. Exact-commit verification remains pending; no full Debug/Release/Clean pass is claimed.

## 2026-12-31 — Accept per-connection IOCP TLS ingress adapter CI slice

- Follow-up commit `397757336c3356751d33babaa2fc5a55898a7b6e` fixes the `CKARTA_BUILD_SCOPE` shell quote.
- Exact-head Windows UCRT64 Actions [#1321 / ID 52890031161](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/52890031161) completed successfully with matching `head_sha`.
- Environment: MSYS2 UCRT64, x86_64-w64-mingw32 GCC 16.2.0, Temurin OpenJDK 21.0.13.1. Environment verification passed.
- Debug build/test passed. Job log explicitly contains `CKARTA_IOCP_TLS_TRANSPORT_LOOPBACK_OK`, `CKARTA_TLS_ENGINE_TEST_OK`, `CKARTA_SMOKE_OK`, `CKARTA_BUILD_OK mode=debug`, and the complete `CKARTA_BUILD_SCOPE` line.
- Release build passed; job log contains `CKARTA_BUILD_OK mode=release` and PE import closure/mitigation audit success for the Release product. Clean passed. JDK and checkout post-job cleanup both passed.
- This verifies the component-level TLS ingress adapter and repository Debug/Release build on GitHub's Windows runner. It does not claim local MSYS2 UCRT64 execution, sanitizer/fuzz, shared-router/process-shutdown integration, production `main()`, HTTP/Servlet dispatch, or peer identity/authentication.

## 2026-12-31 — Route per-connection IOCP TLS completions through the shared router

- Re-read startup rules, document map, current work state, connection/IOCP/thread/cancellation/security/build ownership, naming and Markdown contracts. Starting live branch was `UCRT64-dev` at `c1e7073ddf78d52164e25c4f39ccdf4981996828`; exact-head Windows UCRT64 Actions run #1323 / ID 52897213746 completed successfully before this slice.
- Read `log/compile.log`: it contains the earlier `CKARTA_IOCP_TLS_TRANSPORT_LOOPBACK_OK`, `CKARTA_IOCP_COMPLETION_ROUTER_MULTI_LISTENER_OK`, `CKARTA_IOCP_COMPLETION_ROUTER_SEND_FALLBACK_OK`, Debug/Release build markers and PE import/mitigation audit markers. The tracked tree does not contain `log/debug.log`.
- Added per-connection native RECEIVE/SEND handler registration, dispatch pinning outside the connection lock, exact-handler removal only after all dispatch/operation/result references drain, and connection-destroy checks for handler/pin emptiness.
- Changed shared router precedence to connection handler first, existing shared-consumer fallback second. Registered TLS adapter during init and clear it before TLS session destruction.
- Reworked TLS loopback to publish from AcceptEx through the accept dispatcher; all subsequent TLS completions use the sealed shared router and two-worker pool. Added a real-IOCP callback-pin test which blocks after dequeue and checks handler clear and connection destroy remain busy until callback retirement/release and return.
- Updated EVENT_BACKEND, CONNECTION_OWNERSHIP, THREAD_MODEL, CANCELLATION_MODEL, SECURITY_BASELINE, BUILD_SYSTEM, WORKING_TREE, REFERENCE_SOURCES, WORK_STATE and LAST_WORK_REPORT. DOCUMENT_MAP routing is unchanged.
- Bounded upstream review: Nginx 1.30.4 pinned commit `017cf98dcce217946572a896f0992370475e189f` IOCP/event/AcceptEx modules; Tomcat 11.0.25 pinned commit `cbe6e15ee81e2fc6232954292a80cca5d1e84009` NioEndpoint attachment dispatch and atomic socket close. These inform callback selection and lifetime review only; no code copied.
- CI status at authoring time: PENDING exact-head Windows UCRT64 Actions. The starting HEAD's run #1323 is prior-baseline evidence only. No local MSYS2 build/test or sanitizer run is claimed.

- Post-commit contract review tightened `clear_completion_handler()`: removal now also requires the SOCKET to be closed, not merely zero operations/results/callback pins. The callback-pin test explicitly verifies an idle but still-open connection cannot detach its handler; this matches the API comment and TLS adapter destruction order.

- Exact-head Windows UCRT64 Actions run #1324 / ID 52899417505 for `d6bb5f3d32d73e1f4f6267e49c292b8d063b2cc8` failed at the new `iocp-connection-handler` test compile: `_beginthreadex` argument 6 expected `unsigned int *` but received `DWORD *`. Environment setup and PE import/mitigation audit completed; Debug Build/test then failed, so Release build and Clean were skipped. Corrected the test's thread-id variable to `unsigned int` in the next source commit. This is a real failure, not a passing test result.

- A post-implementation canonical-doc audit found older pre-router wording still present in EVENT_BACKEND and SECURITY_BASELINE. Updated it to reflect the shared-router TLS loopback while retaining the accurate limitations: production `main()`, process-level network shutdown ownership, peer authentication and HTTP/Servlet dispatch are still pending.

- Final contract cross-check aligned CONNECTION_OWNERSHIP, THREAD_MODEL and EVENT_BACKEND with the enforced detach precondition: a handler cannot be cleared until its SOCKET is closed, in addition to zero in-flight dispatch pins, operations and results.

- Intermediate exact-head run #1325 / ID 52899637136 for commit `5ab8d66f335484b09d085fed52dc81a6b560be73` failed on the same `_beginthreadex` argument-6 type mismatch: that commit tightened handler removal but still contained the old `DWORD thread_id` test declaration. The source/test correction was committed as `71cfc6967bab00f1e9d61280f058c64954409a99`.
- Exact-head Windows UCRT64 run #1326 / ID 52899731823 passed on source commit `71cfc6967bab00f1e9d61280f058c64954409a99`: environment verification, Debug Build/test, Release build, Clean and post-job cleanup all succeeded. The log contains exactly one each of `CKARTA_IOCP_CONNECTION_COMPLETION_HANDLER_PIN_OK`, `CKARTA_IOCP_TLS_TRANSPORT_LOOPBACK_OK`, `CKARTA_IOCP_COMPLETION_ROUTER_MULTI_LISTENER_OK` and `CKARTA_IOCP_COMPLETION_ROUTER_SEND_FALLBACK_OK`; Debug and Release build markers each appear once. PE import closure and mitigation audit markers are present.
- Documentation consistency commit `5baa7210a9b02798028c8ed0ddaf1b45a686c3f4` passed exact-head run #1327 / ID 52899922155. The final canonical teardown wording commit `06ee58199ea03e2b8966fd19596a8815d5c1c96c` passed exact-head run #1328 / ID 52900185402; all environment, Debug Build/test, Release, Clean and post-job steps succeeded. The final job log repeats the four IOCP markers exactly once each and both build markers exactly once.
- These are GitHub-hosted Windows UCRT64 CI runs. No new local MSYS2 UCRT64 run, sanitizer run or fuzz run was performed in this environment; `log/compile.log` remains evidence for the previously completed local tests, not this new slice.


## 2026-12-31 — Register per-connection TLS transports with process-level IOCP shutdown

- Re-read live `WORKING_RULES` MANDATORY STARTUP, `WORK_PROMPT`, `DOCUMENT_MAP`, `WORK_STATE`, latest handoff, recent commits, full branch tree, open PR state and exact current-head Windows Actions run before implementation.
- Reviewed the current shutdown coordinator, consumer queue/active-slot cleanup, registry lease/retire contract, TLS adapter init/abort/destroy, connection completion-handler pin, completion router, existing loopback tests, and build target. Confirmed that a TLS handler must be installed before the consumer posts its first HTTP WSARecv; a protocol-specific lease transfer is therefore required.
- Added queued-lease transfer, TLS init-from-lease, explicit process-shutdown TLS-owner registration (with a persistent first-run registration barrier) and bounded retryable abort/drain/handler-detach/session-destroy/lease-release/registry-retire/connection-destroy sequencing.
- Extended the network-shutdown loopback to exercise a real TLS 1.2 client handshake and application-data decryption, then shutdown cancellation with workers alive, while retaining the HTTP body borrow, pending RECEIVE and queued-lease cases.
- Updated WORKING_TREE, CKARTA_FUNCTION_FLOW, EVENT_BACKEND, CONNECTION_OWNERSHIP, CANCELLATION_MODEL, THREAD_MODEL, SECURITY_BASELINE, BUILD_SYSTEM, WORK_STATE and LAST_WORK_REPORT to distinguish the tested component graph from production main/JVM integration. Existing document routing is sufficient; DOCUMENT_MAP remains unchanged.
- Bounded upstream gap review reuses the pinned Nginx 1.30.4 TLS record pump/close path and Tomcat 11.0.25 OpenSSLEngine/AbstractEndpoint stop-path references recorded in REFERENCE_SOURCES. No source was copied. RFC 9112 parsing/framing and Java/JNI/JVM behavior are unchanged.
- Verification: the new source/test commit must pass its exact-head Windows UCRT64 Actions run. This environment did not run MSYS2 UCRT64 or Winsock tests locally; existing compile-log markers are not evidence for this slice.


## 2026-12-31 — Exact-head UCRT64 verification for the IOCP TLS shutdown slice

- GitHub Actions Windows UCRT64 run #1331 (ID `52912278433`) completed with conclusion `success` and exact `head_sha` `70bae5110a666754803f2d061ec37920567d2cdb`.
- The Debug `Build and test` step and Release build completed successfully. The new `CKARTA_IOCP_NETWORK_SHUTDOWN_TLS_TRANSPORT_DRAIN_OK`, existing `CKARTA_IOCP_NETWORK_SHUTDOWN_ACTIVE_DRAIN_RETRY_OK`, and `CKARTA_IOCP_NETWORK_SHUTDOWN_GLOBAL_DRAIN_OK` markers each appeared exactly once.
- PE import-closure checks, the app-local OpenSSL load probe, `Clean generated build`, and post-job cleanup all completed successfully.
- No local MSYS2/UCRT64 execution is claimed; this verification was performed by the exact-head Windows Actions runner.


## 2026-12-31 — Retire Linux-only benchmark harness and pin TLS early-data-off regression

- Completed the mandatory startup review on live `UCRT64-dev` HEAD `5a66c122c0056a5a2eca125392af9cd8b122e92e`: root `WORKING_RULES`, `WORK_PROMPT`, `DOCUMENT_MAP`, `WORK_STATE`, recent commits, branch/tree/open-PR state, current-head Actions run, relevant canonical docs, naming/Markdown rules and tracked manual compile log.
- Confirmed baseline Actions run #1333 / ID `52915327906` passed on the exact baseline HEAD. It is not evidence for this new regression.
- Audited all `bench/` contents. The only non-placeholder implementation was a Linux-only primitive JNI benchmark under `bench/jni/`; its POSIX thread primitives, Linux JDK include path and Linux linker/rpath do not satisfy the UCRT64-only product contract. It was not included by `scripts/build.sh` and did not measure Ckarta's actual request/IOCP/TLS/Servlet workload. Removed the four harness files and five empty-directory placeholders. Retained and updated `docs/THREAD_BENCHMARK_PLAN.md` as the UCRT64 plan; there are currently no benchmark executables or results in the tree.
- Added a TLS engine regression that checks the context and per-connection maximum early-data allowance are both zero, the TLS ticket count is zero, the session cache is off, and compression/renegotiation/tickets remain disabled. The expected marker is `CKARTA_TLS_EARLY_DATA_DISABLED_OK`; product TLS code and runtime behavior were not changed.
- Bounded source review: OpenSSL 4.1 documents context/session maximum early-data getters and the replay/security implications; pinned Nginx 1.30.4 defaults `ssl_early_data` off and enables OpenSSL early data only on the explicit configured path; the inspected Tomcat 11.0.25 `OpenSSLContext` path covers ticket and client-certificate configuration but has no early-data enablement call. No upstream source was copied.
- Updated SECURITY_BASELINE, REFERENCE_SOURCES, BUILD_SYSTEM, THREAD_BENCHMARK_PLAN, WORK_STATE and LAST_WORK_REPORT. DOCUMENT_MAP remains unchanged because existing owners and routing are sufficient. No RFC 9112 parser/framing, JNI ABI, IOCP ownership, production startup or peer-authentication behavior changed.
- Post-commit read-back caught an over-escaped newline in the new test marker; corrected it in a follow-up source commit before accepting the test result. The initial implementation commit's Actions run is not treated as final verification; the corrected exact-head Windows UCRT64 run is PENDING. No local MSYS2 UCRT64 run, sanitizer or fuzz run is claimed.


## 2026-12-31 — Consolidate documentation ownership and current-state routing

- Re-executed the mandatory startup on `UCRT64-dev` HEAD `d9ed8754289c563f944febb8c8c675727717fe88`: root `WORKING_RULES`, `WORK_PROMPT`, `DOCUMENT_MAP`, `WORK_STATE`, live Git/tree/PR/branch/CI, current handoff, all documentation headings, and the specialist owners relevant to architecture, build, HTTP, concurrency, ownership, JNI, TLS and evidence.
- Confirmed exact-source/test Windows UCRT64 Actions run #1335 / ID `52916411532` passed on baseline HEAD `d9ed875...`: environment verification, Debug Build/test, Release build, Clean and post-job cleanup. New TLS early-data and TLS engine markers each appeared once. No source or test change is part of this documentation-only task.
- Followed both required audit routes: WORKING_RULES → task routing → canonical owners, and a full file/title/heading inventory. Identified stale executable/network boundary statements, current status mixed with historical run logs, repeated authority tables, repeated software-completion material, and dated audits whose Linux/main-era paths and conclusions no longer describe this product branch.
- Reworked README, architecture/hot-path and working-tree guides to distinguish the JNI executable smoke path from standalone Winsock/IOCP/TLS components and production integration still pending. Replaced WORK_STATE's historical slice chronology with a current-state snapshot; WORK_LOG remains append-only and LAST_WORK_REPORT is the session handoff.
- Consolidated high-level concurrency and cancellation routing into their canonical owners; removed duplicated run-number evidence from current specialist contracts, retaining technical test scope and lifecycle invariants.
- Updated BUILD_SYSTEM and HTTP/security status descriptions to avoid stale CI snapshots and to preserve the current gates. Corrected JNI_ABI's outdated statement that no production-like network worker/router/shutdown components exist; these components remain standalone, not wired to `main()`.
- Retired `docs/COMPLETION_NOTIFICATION_RESEARCH.md` after checking that its software queue contract is owned by THREAD_MODEL and network IOCP behavior by EVENT_BACKEND. Retired the two September 2026 consistency audits and the September 2026 Win32 source audit after routing their still-valid platform conclusions to PROJECT_CONTRACTS/REFERENCE_SOURCES and confirming their legacy Linux/main-era implementation descriptions were stale.
- Preserved `secure_advice.txt` as a historical review input, but removed its old issue-by-issue status snapshot from SECURITY_BASELINE; its baseline finding count is not a current vulnerability count. Git history retains the retired audit files and previous text.
- Updated DOCUMENT_MAP, DOCUMENT_CONTROL and REFERENCE_SOURCES so canonical routing has one owner. No product source, test, build script or runtime contract was changed.
- Verification is documentation-focused: re-read every changed file and the final diff; scan changed documents for local links and retired-file references; compare the final branch tree and commit contents. The exact-source/test baseline CI result above is retained as evidence, not reported as a test of these documentation edits.


## 2026-12-31 — Correct final documentation readback and status distinctions

- Final readback found remaining stale run-number references and pre-network-implementation wording in EVENT_BACKEND, plus THREAD_MODEL still described process-level network drain as pending. Removed dated Actions run numbers from current technical owners while retaining operation/result semantics, exact test scope and WORK_LOG provenance.
- Clarified the two separate concepts in JNI_ABI: the socket-associated IOCP router handles AcceptEx/RECEIVE/SEND I/O; application request-level multi-worker completion ownership and Java native-winner notification remain incomplete.
- Updated THREAD_MODEL to distinguish the tested component-level network shutdown coordinator (including registered TLS-owner drain) from production main() startup and Java/JNI/JVM-coordinated shutdown, which remain pending.
- Corrected SECURITY_BASELINE heading numbering and DOCUMENT_MAP's verification/evidence section title. No product source, tests, build scripts or runtime behavior changed.
- Re-read the modified paragraphs against EVENT_BACKEND, CONNECTION_OWNERSHIP, THREAD_MODEL, SECURITY_BASELINE, JNI_ABI and WORK_STATE to ensure the same component/production boundary is stated consistently.


## 2026-12-31 — Correct documentation inventory wording

- Removed an unsupported numeric file-count claim from LAST_WORK_REPORT. The mandatory heading inventory covered the full documentation tree; the verified final tree contains 48 files under docs/ and DOCUMENT_MAP maps all 48 exactly once.


## 2026-12-31 — Make configuration file loading transactional

- Re-read the live root WORKING_RULES MANDATORY STARTUP, WORK_PROMPT, DOCUMENT_MAP, WORK_STATE, branch/tree/PR state, exact-head CI, relevant configuration/build/runtime rules and the existing manual compile log. The branch baseline was 213d5f6462f6a5fcd3dfee7a8c4c963fe3be51bc; its exact-head Windows UCRT64 Actions run #1339 / ID 52920035369 passed.
- Reviewed current ck_config_load_file() callers and handler contract. Before this change, directive handlers mutated the caller's configuration as each line was parsed; a later unknown directive or syntax/read error returned failure but left earlier changes visible in the same object.
- Changed loading to deep-copy the current core-owned ck_config_t fields into a staging object, apply all handlers only to that object, check stream read and close results, and swap the completed object into place only on full success. Every failure destroys the staging copy and leaves the original object unchanged. Documented that handlers may only mutate their supplied staging configuration and must not perform external side effects. The clone is intentionally limited to current core-owned fields; future owned fields require corresponding clone/destroy updates.
- Added a regression covering a valid first directive followed by an unknown directive, malformed missing-semicolon input, file-open failure, successful commit, and preservation of a previously committed value after a subsequent failed load. Updated the build script to run the consolidated test and changed the valid fixture to prove an actual value change.
- Bounded upstream review per PROJECT_CONTRACTS §21: pinned Nginx 1.30.4 ngx_conf_parse() routes token/handler failures through a cleanup path; ngx_init_cycle() creates a distinct pool/configuration and destroys the new pools on parse or init_conf failure without replacing the old cycle. Pinned Tomcat 11.0.25 Catalina.load() follows its server lifecycle, parses server.xml before Server.init(), and documents no retry after load failure. These were comparison points only; no upstream code was copied. No Java/JNI/JVM path changed, so an OpenJDK implementation trace was not applicable. RFC 9112 and HTTP/network protocol state are unchanged; the review checked that this configuration-only change adds no socket/network operations and that staged allocations are freed on every failure path.
- Updated STARTUP_CONFIGURATION_RESEARCH to record the implemented transaction invariant. BUILD_SYSTEM, WORK_STATE, WORK_LOG and LAST_WORK_REPORT are aligned with the source/test change; DOCUMENT_MAP routing is unchanged because the existing configuration and build owners are sufficient.
- New exact-head Windows UCRT64 Actions run #1340 / ID 52920978296 for commit bd8f528392634b42c99d2ed4890d3fc98a16d08e was IN PROGRESS at this log entry. No pass is claimed until its conclusion is read. No local UCRT64/MSYS2 build or test was run in this environment; the local working-tree status is not accessible without the user's checkout.


## 2026-12-31 — Verify transactional configuration loader and normalize C indentation

- Exact-head Windows UCRT64 Actions run #1340 / ID 52920978296 completed with conclusion success on implementation commit bd8f528392634b42c99d2ed4890d3fc98a16d08e. UCRT64 and JDK 21 setup, environment verification, Debug Build/test, Release build, Clean and post-job cleanup all succeeded. The job log contains exactly one CKARTA_CONFIG_LOAD_TRANSACTION_OK marker.
- A final NAMING_CONVENTIONS audit found that the new C helper/function and test used spaces rather than the mandated Tab indentation. Corrected only leading indentation in c/config/ck_config.c and tests/config_load_test.c; no tokens or behavior changed. The formatting-only commit is 9f78699cd0ec145cee886188d5dd30990e8af1c5.
- Exact-head Windows UCRT64 Actions run #1342 / ID 52921354521 for the formatting commit was IN PROGRESS at this entry. The functional implementation is verified by #1340; the final whitespace-only follow-up remains pending its own exact-head run.


## 2026-12-31 — Exact-head verification of final C source formatting commit

- Windows UCRT64 Actions run #1342 / ID 52921354521 completed with conclusion success on exact source/test HEAD 9f78699cd0ec145cee886188d5dd30990e8af1c5.
- Environment verification, Debug Build/test, Release build, generated-build cleanup and all post-job cleanup steps completed successfully.
- The job log contains exactly one CKARTA_CONFIG_LOAD_TRANSACTION_OK marker, exactly one CKARTA_BUILD_OK mode=debug marker, and exactly one CKARTA_BUILD_OK mode=release marker. The PE import-closure audit marker appears three times for the product and relevant test/probe executables; this is expected by the build targets, not a duplicate config-test result.
- The only source/test change after the previously functionally verified bd8f528 commit was leading-whitespace normalization in c/config/ck_config.c and tests/config_load_test.c to comply with the repository's Tab indentation rule. No behavior was changed by that follow-up.


## 2026-12-31 — TLS credential configuration and pre-JVM SSL_CTX preparation

Baseline: branch \`UCRT64-dev\`, source HEAD \`ef28d19a25f75f25156eed98e54c4c57c9016723\`; previous exact-head UCRT64 Actions run #1345 passed before this slice. That prior run is not evidence for the changes below.

Scope:
- Added required paired directives \`tls_certificate_chain\` and \`tls_private_key\`; the loader rejects absent/partial pairs before committing the staging configuration.
- Extended \`ck_config_t\` ownership, clone/rollback and destruction to both new path strings and configured flags.
- \`main()\` now prepares the OpenSSL server context before JVM bootstrap and during \`-t\`/\`-T\`; PEM loading, private-key match and local leaf validity failure are fatal. No plaintext fallback is added. \`-T\` redacts the private-key path.
- Added config rollback cases for no TLS pair and a partial pair, plus a main-level mismatched-key regression that must fail before JVM startup.
- Kept test certificates/keys confined to test fixtures and the build-generated smoke configuration. The tracked default config points to operator-provisioned files.

Bounded upstream review:
- Nginx 1.30.4 \`ngx_http_ssl_module.c\` and \`ngx_event_openssl.c\`: server chain/key loading is separate from client trust, client-certificate verification, CRL and OCSP configuration; certificate/chain ownership lasts through SSL_CTX cleanup, with explicit failure cleanup.
- Tomcat 11.0.25 \`OpenSSLContext.java\` / \`SSLHostConfigCertificate.java\`: server certificate/key/chain and client trust/verification are separate inputs.
- Nginx security advisories CVE-2026-141128 (TLS 1.3 keepalive), CVE-2026-132779 (early data) and CVE-2026-120967 (SNI/client-cert policy) are regression prompts only. No Ckarta exposure or version equivalence is inferred. This slice changes neither HTTP framing nor keepalive/body ownership.
- RFC 9112 parsing/framing code is untouched. No Java/JNI/JVM behavior changed, so an OpenJDK/HotSpot source trace is not applicable.

Verification boundary at commit preparation:
- This environment has no local MSYS2 UCRT64 checkout/toolchain; no local compile or test is claimed for this slice.
- Exact-head GitHub Actions status must be checked after commit. The user's previous local test result refers to the previous implementation state, not this new code.


### Verification follow-up — 2026-12-31

The initial source commit \`7855f9251894e0a1812cfe3dc86b902671030e28\` failed its first exact-head compile because the \`ck_config_set_class_path()\` closing return statement contained a literal backslash-plus-\`t\` rather than a tab. Corrected that one character in \`0e615a58abc38468f21ad66fb1c0a78e5ca79ed5\`. Exact-head Windows UCRT64 workflow #1348 (run ID 52927468608) completed successfully: UCRT64/JDK 21 environment verification, Debug build/test, Release build, clean and post-job cleanup all passed. \`CKARTA_CONFIG_LOAD_TRANSACTION_OK\`, \`CKARTA_TLS_CONFIG_FAIL_CLOSED_OK\` and \`CKARTA_TLS_CONFIGURATION_OK\` each appeared once; Debug/Release \`CKARTA_BUILD_OK\` markers each appeared once. The corrected code commit is the verified source/test commit for this slice.


## 2026-12-31 — Required TLS client-certificate verification (standalone engine)

Source/test commit: `f4ff07c9a378d666876fe9c43fad076572089173` (parent `70955964e4a8915fbcb1dbeb8164e67b3bb446f7`). Exact-head Windows UCRT64 Actions run #1351 / ID 52939185478 completed successfully.

Implementation:
- Added opt-in `tls_client_auth "none"|"required"` and `tls_client_ca` directives. Default is `none`; `required` requires a PEM CA bundle, while an unused CA path is rejected.
- Extended transactional `ck_config_t` clone/destroy/rollback ownership for `tls_client_ca_path` and the mode flags; `-T` prints the mode/CA path while preserving private-key redaction.
- Added `ck_tls_server_init_with_options()`; preserved `ck_tls_server_init()` as a default-no-client-auth wrapper. Required mode separately loads trust anchors and acceptable CA issuer names, enables `SSL_VERIFY_PEER | SSL_VERIFY_FAIL_IF_NO_PEER_CERT`, and guards handshake completion on peer certificate presence plus `X509_V_OK`.
- Added test-only trusted and untrusted client identities and regression cases for trusted handshake success, absent-client-certificate rejection, untrusted-chain rejection, invalid option combinations, and transactional config cross-field failures.
- Build-generated smoke configuration explicitly uses `tls_client_auth "none"`; tracked `conf/ckarta.conf` documents how an operator would opt in with a CA bundle.

Bounded reference review:
- Nginx 1.30.4 and Tomcat 11.0.25 keep client verification mode, trust store, acceptable CA names and revocation configuration as distinct controls; their richer policies are reference evidence, not features attributed to Ckarta.
- OpenSSL 4.1 API documentation was checked for required peer-certificate flags, trusted-location loading and acceptable CA-name list semantics. Ckarta loads the trust bundle separately from the client CA name list.
- No upstream code was copied. No HTTP parser/framing changes were made, so RFC 9112 review was not applicable. No Java/JNI/JVM behavior changed, so no OpenJDK source trace was required.

Verification:
- Exact-head UCRT64/JDK 21 run #1351 passed environment verification, Debug Build/test, Release build, Clean and post-job cleanup.
- The job log contains exactly one each of `CKARTA_TLS_CLIENT_CERT_AUTH_REQUIRED_OK`, `CKARTA_CONFIG_LOAD_TRANSACTION_OK`, `CKARTA_TLS_CONFIG_FAIL_CLOSED_OK`, `CKARTA_TLS_CONFIGURATION_OK`, `CKARTA_BUILD_OK mode=debug` and `CKARTA_BUILD_OK mode=release`.
- The local OpenSSL command-line check confirmed the trusted client fixture verifies for `sslclient` purpose and the different-key/untrusted chain fails verification. This is fixture validation, not a substitute for the Windows engine tests.
- No local MSYS2 UCRT64 execution was run from this environment; the authoritative test evidence is the exact-head Windows UCRT64 workflow.

Limits retained:
- No CRL/OCSP, explicit verification-depth configuration, certificate-to-application-principal mapping, client reference-identity verification, SNI selection/co-binding, HTTP Host/authority binding or production listener/request-dispatch integration. A successful component handshake is not an application authorization identity.


### 2026-12-31 — Opt-in TLS client-certificate CRL checking

- Baseline branch/head: `UCRT64-dev` at `cb63efcedfdb9b4604dace64a1442c48a8e55b4d`.
- Implementation commit: `91c6caddd5090ae427cf67390b13ebb8b54f4c2e`; CRL fixture correction: `b5caaa627eac0ff72b36dee2afa06b469da4050f`.
- Added optional `tls_client_crl` PEM configuration, accepted only with `tls_client_auth "required"`. The TLS engine loads the CRL into the `SSL_CTX`-owned `X509_STORE` and enables leaf plus full-chain CRL checking. Unconfigured behavior is unchanged; configured verification fails on revoked peers, expired CRLs or absent applicable CRLs. CRLs are loaded at context initialization and are not automatically refreshed.
- Extended transactional configuration clone/destroy/rollback, main startup handoff and `-T` reporting; the server private-key path remains redacted.
- Added test-only client CA/identity/CRL fixtures and tests for valid, revoked, expired, foreign-issuer, malformed and missing CRLs; added a CRL-without-required-auth negative configuration and a main-level CRL smoke.
- First exact-head UCRT64 run #1354 / ID 52946156761 failed at the `main -T` smoke because the original test CRL fixture had a malformed PEM footer (`PEM routines::bad end line`). Replaced the complete test-only CRL PKI fixture set; local OpenSSL 3.5.5 CLI and TLS socket probes then confirmed the expected pass/fail outcomes.
- Final exact-head Windows UCRT64/OpenSSL 4.1.1/JDK 21 run #1355 / ID 52946832519 passed environment verification, Debug build/test, Release build, clean and post-job cleanup. Its log contains `CKARTA_TLS_CLIENT_CRL_CONFIG_OK`, `CKARTA_TLS_CLIENT_CERT_CRL_CHECK_OK`, config fail-closed/transaction markers, TLS configuration marker, and Debug/Release `CKARTA_BUILD_OK`.
- No local MSYS2 UCRT64 execution, sanitizer run, fuzz campaign, or production listener integration is claimed. CRL rotation/reload, OCSP, identity mapping and production TLS integration remain open gates.


## 2026-12-31 — Configure mTLS client-certificate verification depth

- Baseline: branch `UCRT64-dev`, parent `e9d826941fd68c43cbb28b69689fb5874967d846`. The parent exact-head UCRT64 workflow #1359 passed before this source change; it is not evidence for this slice.
- Added optional `tls_client_verify_depth`, parsed as a strict decimal integer in the range 0–100 and accepted only with `tls_client_auth "required"`. The value and explicit-presence flag are included in transactional clone/commit/rollback and reset/destruction. `-T` reports the setting; server private-key redaction is unchanged.
- Passed the value/presence flag through `main()` to `ck_tls_server_init_with_options()`. The TLS engine rejects inconsistent/invalid options, applies `X509_VERIFY_PARAM_set_depth()` only when explicitly configured, and reads the result back with `X509_VERIFY_PARAM_get_depth()`. Absent configuration leaves the OpenSSL default depth of 100 unchanged. Added tests for default 100, explicit 0/1, invalid values, use without required mTLS, and configuration parse/transaction failures.
- Bounded upstream review: Nginx 1.30.4 `ngx_http_ssl_module.c` separates `ssl_verify_depth` from `ssl_verify_client`, defaults its depth to 1 and passes it to client certificate verification. Pinned Tomcat 11.0.25 `SSLHostConfig` stores a separate depth (default 10 and explicit-configured flag); `OpenSSLContext` passes it independently to `SSLContext.setVerify`. OpenSSL 4.1 documents the default 100 and intermediate-CA semantics. Ckarta preserves its existing OpenSSL default unless the directive is present; no upstream code was copied.
- No HTTP parser/framing changes, so RFC 9112 review was not applicable. No Java/JNI/JVM changes, so OpenJDK/HotSpot tracing was not applicable. Configuration remains startup-time/single-owner; no new concurrent state or borrowed-buffer lifetime was introduced.
- Verification at commit preparation: no local MSYS2 UCRT64 build/test was run from this environment. Exact-head Windows UCRT64 Actions for this source/test change is pending. No test result is claimed.


## 2026-12-31 — Correct OpenSSL unset-depth test semantics

- Exact-head UCRT64 run #1361 / ID 52963461783 built the native targets and passed config transaction, TLS fail-closed and `main -T` config/redaction checks, then failed at the TLS engine test assertion expecting `X509_VERIFY_PARAM_get_depth(SSL_CTX_get0_param(ctx)) == 100`.
- OpenSSL 4.1.1 source inspection showed that `X509_VERIFY_PARAM_new()` initializes the raw field to `-1`, and `X509_VERIFY_PARAM_get_depth()` returns that stored field. The `default` parameter table separately specifies depth 100; `X509_STORE_CTX_init()` applies that default to the actual verification context. This is the intended distinction: raw context setting is unset (-1), effective verification default is 100.
- Corrected the test in commit `d174e5d51998c4cec7c1d8aec5d9df88d575ef31` to assert both the raw `SSL_CTX` sentinel and the effective `X509_STORE_CTX` default, while retaining explicit 0/1 readback tests. No production depth-setting code was changed for this correction. Exact-head UCRT64 run for the correction is pending.
- Pinned source links: `crypto/x509/x509_vpm.c` lines 372–383 and 935–948; `crypto/x509/x509_vfy.c` lines 3239–3252 at OpenSSL tag `openssl-4.1.1`. No OpenSSL source was copied.


## 2026-12-31 — Exact-head Windows UCRT64 verification completed

- Source/test commit `d174e5d51998c4cec7c1d8aec5d9df88d575ef31` passed exact-head Windows x64 MSYS2 UCRT64/OpenSSL 4.1.1 + OpenJDK 21 Actions run #1363 / ID 52964066907: environment verification, full Debug build/test, Release build, generated-build cleanup and post-job cleanup.
- TLS markers included `CKARTA_TLS_CLIENT_CERT_VERIFY_DEPTH_OK`, `CKARTA_TLS_CLIENT_CERT_CRL_CHECK_OK`, `CKARTA_TLS_EARLY_DATA_DISABLED_OK` and `CKARTA_TLS_ENGINE_TEST_OK`. Config/startup markers included `CKARTA_CONFIG_LOAD_TRANSACTION_OK`, `CKARTA_TLS_CLIENT_CRL_CONFIG_OK` and `CKARTA_TLS_CLIENT_VERIFY_DEPTH_CONFIG_OK`. Debug and Release `CKARTA_BUILD_OK` markers appeared.
- Documentation-aligned HEAD `9aea40d8ae2783df4b67b927700a365230856c33` also passed exact-head Actions run #1364 / ID 52964200327 through the same environment, Debug, Release and cleanup stages.
- This is GitHub Actions evidence; no local MSYS2 UCRT64 execution is claimed. No sanitizer, fuzz campaign, multi-intermediate client-chain handshake test, Servlet TCK or production listener/identity integration is claimed.

## 2026-12-31 — Exercise mTLS verification depth with an intermediate client chain

- Baseline: `UCRT64-dev` HEAD `c27f8b761edfc06bb7b2775771174bdca622a0b8`; its exact-head Windows UCRT64 workflow #1366 / ID 52965853219 passed before this slice.
- Added a test-only client hierarchy consisting of a root trust anchor, one intermediate CA, and a client leaf. The TLS 1.3 memory-BIO handshake test requires explicit depth 0 to reject the chain with `X509_V_ERR_CERT_CHAIN_TOO_LONG`, and depth 1 to complete with `X509_V_OK`. Existing tests continue to cover unset/default and explicit option values.
- Corrected the existing depth-test success marker so its C newline escape emits an actual line break rather than a literal `\n` sequence merged with the following CRL marker.
- Bounded upstream review: pinned Nginx 1.30.4 `ngx_http_ssl_module.c` keeps `ssl_verify_depth` separate from client-verification mode and passes it to `ngx_ssl_client_certificate()`; `ngx_event_openssl.c` applies it with `SSL_CTX_set_verify_depth()`. Pinned Tomcat 11.0.25 `SSLHostConfig` stores verification depth and explicit configuration separately; `OpenSSLContext` passes the depth to `SSLContext.setVerify()`. Ckarta's OpenSSL default and 0–100 policy remain unchanged; no upstream code was copied.
- Fixture preflight with OpenSSL CLI 3.5.5 verified the same chain fails at depth 0 (`error 22`, certificate chain too long) and succeeds at depth 1. A separate local OpenSSL 3.5.5 memory-BIO handshake probe also returned server verification error 22 at depth 0, and completed both peers with verify result 0 at depth 1. These probes validate the fixture and OpenSSL semantics, not Ckarta's Windows product binary.
- Source/test commit `94d75484fe0ca2076c2968cc2581e6c565b37556` passed exact-head Windows x64 MSYS2 UCRT64/OpenSSL 4.1.1 + OpenJDK 21 Actions run #1367 / ID 52966821322. Environment verification, Debug build/test, Release build, clean and post-job cleanup all passed.
- The run #1367 job log contains exactly one each of `CKARTA_TLS_CLIENT_CERT_VERIFY_DEPTH_OK`, `CKARTA_TLS_CLIENT_CERT_CHAIN_DEPTH_OK`, `CKARTA_TLS_CLIENT_CERT_CRL_CHECK_OK`, `CKARTA_TLS_ENGINE_TEST_OK`, `CKARTA_BUILD_OK mode=debug` and `CKARTA_BUILD_OK mode=release`. The depth marker and CRL marker appear on separate lines.
- No HTTP parser/framing, Java/JNI/JVM or production TLS integration code changed. RFC 9112 review and OpenJDK/HotSpot tracing were not applicable. No local MSYS2 UCRT64 build/test, sanitizer, fuzz campaign or Servlet TCK is claimed.


### 2026-12-31 — Validate local TLS server-certificate purpose

- Baseline: `UCRT64-dev` HEAD `568863e51f513c047d94ce2c9654649e5e12b724`; exact-head Windows UCRT64 run #1369 / ID 52968987353 passed before this slice.
- Added a local-leaf check after certificate/key matching: `X509_check_purpose(..., X509_PURPOSE_SSL_SERVER, 0)` must return 1 before the server context can be accepted. An unsuitable certificate or OpenSSL error fails initialization. This checks the configured leaf's key usage, extended key usage and basic constraints for the server role; it does not check SAN/hostname, build a trust path for the local chain, or implement SNI/HTTP authority binding.
- Reused the test-only `client-cert.pem` / `client-key.pem` fixture for the negative initializer test. OpenSSL CLI 3.5.5 preflight reports SSL client purpose = Yes and SSL server purpose = No for that certificate; the existing `server-cert.pem` reports SSL server purpose = Yes. This CLI check validates the fixture semantics, not the Windows product binary.
- Added the `CKARTA_TLS_SERVER_CERT_PURPOSE_OK` regression marker and documented the local-leaf role check, fixture purpose, OpenSSL API semantics and bounded upstream review.
- Bounded upstream review: pinned Nginx 1.30.4 `ngx_ssl_certificate()` loads local certificate/key material while `ngx_ssl_client_certificate()` configures peer trust separately; pinned Tomcat 11.0.25 `OpenSSLContext.addCertificate()` installs local credentials while `OpenSSLContext.init()` configures client verification separately. No explicit local-leaf purpose check was found in the inspected functions/files; this is not generalized to all upstream paths. No upstream code was copied.
- OpenSSL 4.1 official API references distinguish local leaf purpose checking from the default TLS-server peer-path purpose (`X509_PURPOSE_SSL_CLIENT`). RFC 9112 and OpenJDK/HotSpot tracing are not applicable: this slice changes neither HTTP framing nor Java/JNI/JVM behavior.
- Source/test commit `f185c6f3cba9ac92b0d78a2d6318271a6eb1d151` passed exact-head Windows x64 MSYS2 UCRT64/OpenSSL 4.1.1 + OpenJDK 21 Actions run #1370 / ID 52970101032. UCRT64/JDK environment verification, Debug build/test, Release build, generated-build cleanup and post-job cleanup all passed.
- The full job log contains exactly one each of `CKARTA_TLS_SERVER_CERT_PURPOSE_OK`, `CKARTA_TLS_CLIENT_CERT_VERIFY_DEPTH_OK`, `CKARTA_TLS_CLIENT_CERT_CHAIN_DEPTH_OK`, `CKARTA_TLS_CLIENT_CERT_CRL_CHECK_OK`, `CKARTA_TLS_ENGINE_TEST_OK`, Debug `CKARTA_BUILD_OK` and Release `CKARTA_BUILD_OK`.
- This verifies standalone server-context validation and the TLS engine suite; it does not implement or verify production listener, SNI/HTTP-authority identity binding or request dispatch. No local MSYS2 UCRT64 user-machine test, sanitizer, fuzz campaign or Servlet TCK is claimed.

### 2026-12-31 — Optional local TLS server DNS-ID preflight

- Slice baseline: branch `UCRT64-dev`, source HEAD `11df623fafac89d74d5e005e99628af68e95b641`. The previous local-leaf time and server-purpose checks remained intact.
- Added the optional `tls_server_dns_name` directive and wired it through transactional `ck_config_t` clone/set/validate/destroy, `-T` reporting, startup `ck_tls_server_options_t`, and server-context preparation. The option is absent by default, so existing configuration behavior is unchanged when it is not set.
- Input is one ASCII DNS name in A-label form (maximum total length 253; each label 1–63 characters; alphanumeric/hyphen labels without empty labels or leading/trailing hyphens). The parser does not convert IDNs or validate Punycode payloads, and rejects configured wildcards and dotted-quad IPv4 literals. A SAN wildcard in the certificate remains permitted only by OpenSSL's default complete-leftmost-label, single-label matching.
- The first implementation used deprecated `X509_check_host()`; UCRT64 workflows #1373 and #1374 exposed the OpenSSL 4.1.1 deprecation under the repository's warnings-as-errors policy. The final implementation commit `84da8d23cc6e3446fd858256f867d11c2f212e21` instead uses `X509_VERIFY_PARAM_set1_host()`, `X509_VERIFY_PARAM_set_hostflags()` and `X509_verify_cert()` in a temporary `X509_STORE_CTX`. The temporary store contains only the local leaf and uses `X509_V_FLAG_PARTIAL_CHAIN`, so the check terminates at that leaf and does not assert issuer-chain trust or mutate the production `SSL_CTX` trust policy.
- TLS regression cases: SAN match succeeds; configured-name mismatch fails; CN-only/no-SAN fails despite a matching CN; a complete `*.example.com` SAN matches `one.example.com` but not `deep.one.example.com`; partial wildcard SAN `www*.example.com` fails; configured wildcard input is rejected. New certificate fixtures reuse the existing test-only server key; no new private-key files were added.
- Configuration regressions reject wildcard, IPv4 literal and duplicate directives, verify the configured value is committed, and verify a later failed load preserves the already committed DNS field. The build smoke writes `tls_server_dns_name "localhost"` and checks that `main -T` reports it.
- Local API probe used the available OpenSSL 3.5.5 with `-Werror=deprecated-declarations`; all six SAN/CN/wildcard cases above returned the expected result. This was an isolated API probe, not a local build of the Windows product.
- Exact-head Windows x64 MSYS2 UCRT64/OpenSSL 4.1.1 + OpenJDK 21 workflow [#1375 / ID 52976340603](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/52976340603) passed for implementation commit `84da8d2`. UCRT64/JDK verification, Debug build/test, Release build and both cleanup stages passed. The log contains exactly one each of the DNS preflight/configuration markers, client verification-depth/chain-depth/CRL markers and TLS engine marker; Debug and Release each emitted one `CKARTA_BUILD_OK`.
- Reviewed pinned Nginx 1.30.4 and Tomcat 11.0.25 TLS host-selection paths; both keep SNI context selection distinct from later HTTP authority handling. Also reviewed RFC 9112 §§3.2.2–3.3: for absolute-form, the origin server uses the request-target authority rather than the Host field. This slice therefore does not claim SNI selection, HTTP Host/authority binding, IP-ID checking, client reference-identity validation, issuer-chain trust, production listener integration or an authenticated application identity.
- Canonical docs updated: `SECURITY_BASELINE.md`, `STARTUP_CONFIGURATION_RESEARCH.md`, `DESIGN_DECISIONS.md`, `ARCHITECTURE.md`, `BUILD_SYSTEM.md`, `REFERENCE_SOURCES.md`, `CORE_CONFIGURATION_CANDIDATES.md`, `WORK_STATE.md`, and this report/log. `DOCUMENT_MAP.md` is unchanged because canonical ownership did not move.


## 2026-12-31 — Add local TLS server IP-ID preflight

- Added the optional `tls_server_ip_address` startup directive and `ck_tls_server_options_t.server_ip_address`. The configuration snapshot owns and clones/destroys the new string, preserves its configured flag across transaction commit/rollback, and includes it in `-T` output; the server private-key path remains redacted.
- The TLS initializer configures OpenSSL `X509_VERIFY_PARAM_set1_ip_asc()` in the existing temporary leaf-only `X509_STORE_CTX`. It requires the configured IPv4/IPv6 literal to match `subjectAltName:iPAddress` by address bytes. The optional DNS-ID and IP-ID checks share the same verification context and must both pass when configured. This does not change the server `SSL_CTX` peer-verification policy, validate the issuer chain, perform peer reference-identity verification, select an SNI certificate, or bind HTTP authority.
- Added a test-only certificate with SAN `DNS:localhost`, `IP:127.0.0.1` and `IP:::1`, reusing the existing test-only server key. TLS regressions cover IPv4, compressed/expanded IPv6, mismatch, invalid input, and combined DNS-ID/IP-ID success/failure. Configuration regressions cover valid snapshot ownership, invalid empty/overlong input, duplicate directive rollback and preservation across failed loads. The build smoke now exercises the identity in `main -T`.
- Bounded reference review: RFC 9525 §§6.2, 6.4 and 7.4 define exact IP-ID/iPAddress SAN matching and note that SNI carries only domain names; OpenSSL 4.1 documents `X509_VERIFY_PARAM_set1_ip_asc()` as matching `iPAddress` SANs. Nginx 1.30.4 and Tomcat 11.0.25 source reviews still distinguish SNI host-context selection from HTTP authority handling; this slice does not add either routing layer. No Java/JNI/JVM code changed, so OpenJDK behavior is outside this slice.
- Windows UCRT64 exact-head CI: PENDING. This environment has no local MSYS2 UCRT64 toolchain/runtime; no local product build or Windows test is claimed. The new certificate was parsed locally with OpenSSL and its SAN/EKU/server purpose inspected; this is fixture inspection, not product regression execution.


## 2026-12-31 — Verify IP-ID default certificate when ClientHello omits SNI

- Slice baseline: `UCRT64-dev` HEAD `8cc0671dc5133a57d9d7f7c49b047fe17d1b833f`; its exact-head Windows UCRT64 workflow #1381 / ID 52989199522 passed. The preceding IP-ID implementation commit `97f45118e6fa3f4fea011c8821cc8ea86c45e38b` passed exact-head workflow #1380 / ID 52987989155.
- Made the TLS test peer helper optionally omit SNI while preserving the existing default of sending `localhost` for all prior tests. Added TLS 1.3 memory-BIO cases for `127.0.0.1` and `::1`; each asserts that the server reports no SNI, retrieves the actual server leaf from the client's `SSL`, and checks the expected IP-ID using `X509_VERIFY_PARAM_set1_ip_asc()` and `X509_verify_cert()`.
- The observed leaf is the only certificate in the test's temporary trust store, with `X509_V_FLAG_PARTIAL_CHAIN`; this tests the SAN of the certificate presented by the single-context engine and deliberately does not validate its issuer chain. Marker: `CKARTA_TLS_SERVER_IP_ID_NO_SNI_OK`.
- The OpenSSL 4.1 API review avoided deprecated `X509_check_ip_asc()`; the new test uses the same non-deprecated verification-parameter path as the production local-leaf preflight.
- Bounded upstream review: in pinned Nginx 1.30.4, `ngx_http_ssl_servername()` leaves the default SSL context unchanged when `SSL_get_servername()` returns NULL; pinned Tomcat 11.0.25 `AbstractEndpoint.getSSLHostConfig(null)` resolves to its configured default SSL host. Ckarta currently has one SSL_CTX and no SNI selection callback, so no upstream callback/virtual-host mapping was copied. RFC 9525 §7.4 says SNI carries DNS names only; RFC 9112's effective HTTP authority remains a separate later-layer value. Multi-host selection, production listener/default policy and HTTP authority binding remain out of scope.
- Code and documentation were updated together; `DOCUMENT_MAP.md` is unchanged because no document ownership or routing changed. Windows exact-head CI for this new test is pending. This environment has no local MSYS2 UCRT64 compiler/runtime, so no local product compile or test is claimed.


## 2026-12-31 — Verify IP-ID default certificate on the Winsock/IOCP TLS transport without SNI

- Baseline: `UCRT64-dev` HEAD `692efe32fd8ef67dd8a7d3a81afa4e18aed98b08`; exact-head workflow #1383 / ID 52991690027 passed and includes the preceding TLS-engine no-SNI tests. This slice extends that coverage into the standalone encrypted-socket transport.
- Parameterized the existing shared-router TLS transport loopback so it preserves a TLS 1.2 handshake with `localhost` SNI and separately runs TLS 1.3 with the ClientHello `server_name` extension omitted. Both runs use the existing test-only `ip-server-cert.pem` / `server-key.pem` fixture, which includes DNS SAN `localhost` and IP SANs `127.0.0.1` and `::1`.
- The TLS 1.3 transport case waits until encrypted application data has been delivered through the IOCP adapter, asserts `ck_tls_session_get_info()` reports an empty SNI name and TLS 1.3, retrieves the actual server leaf from the client SSL object, and checks `127.0.0.1` against its iPAddress SAN using `X509_VERIFY_PARAM_set1_ip_asc()` and `X509_verify_cert()` in a temporary store containing only that leaf with `X509_V_FLAG_PARTIAL_CHAIN`. The existing plaintext `Host: localhost` bytes remain unchanged; this is not an HTTP authority parsing/binding test.
- The regression marker `CKARTA_IOCP_TLS_TRANSPORT_NO_SNI_IP_ID_OK` is printed only after the transport, socket, registry connection, server context and network runtime have been torn down successfully. The existing `CKARTA_IOCP_TLS_TRANSPORT_LOOPBACK_OK` marker is emitted after both SNI and no-SNI runs complete.
- No production C source, Win32/Winsock API contract, Java/JNI code or public configuration changed. The fixture's existing private key is reused; no production identity is introduced.
- Bounded upstream review: pinned Nginx 1.30.4 `src/http/ngx_http_request.c:ngx_http_ssl_servername()` leaves the initially selected context unchanged when `SSL_get_servername()` is NULL; its TLS handshake/event path retains pending handshake state across retryable I/O. Pinned Tomcat 11.0.25 `SecureNioChannel.processSNI()/handshake()` treats a missing SNI extension separately from encrypted-channel handshake progress, while `AbstractEndpoint.getSSLHostConfig(null)` falls back to the configured default host. Ckarta has only one SSL_CTX and no SNI host table, so no upstream callback, selector or NIO mechanism was copied. OpenJDK tracing is not applicable because this slice changes no Java/JNI/JVM behavior.
- Security advisory gap review: F5 `CVE-2026-120967` requires a non-default Nginx stream virtual server with client-certificate verification; Ckarta currently has no per-host SNI context selection. `CVE-2025-23419` requires TLS 1.3 session resumption across name-based hosts; the Ckarta engine disables the session cache and tickets. These advisories remain future review gates for multi-host/mTLS design and are not evidence that current Ckarta code is vulnerable.
- Verification: exact-head UCRT64 workflow for this source/test and documentation commit is pending. This environment has no local MSYS2 UCRT64 compiler/runtime, so no local product build or Windows test is claimed.
- Boundaries: the new network regression covers one IPv4 loopback address and one configured SSL_CTX; IPv6 no-SNI remains covered only by the memory-BIO engine test. Issuer-chain trust, peer reference-identity authentication, multi-host SNI selection, mTLS identity mapping, HTTP authority binding, production listener startup, OCSP and CRL refresh remain outside this slice.

## 2026-12-31 — Exact-head UCRT64 verification of the no-SNI IOCP transport regression

- Commit `55f77390754dc2b2e37b8e1e808b72efefd83ed3` passed Windows x64 MSYS2 UCRT64 + OpenJDK 21 workflow #1384 / ID 52993049490: https://github.com/einekuhmachtmuh/Ckarta/actions/runs/52993049490 .
- The `Build and test` step succeeded. Its output contains `CKARTA_IOCP_TLS_TRANSPORT_NO_SNI_IP_ID_OK`, `CKARTA_IOCP_TLS_TRANSPORT_LOOPBACK_OK`, the existing IPv4/IPv6 memory-BIO marker `CKARTA_TLS_SERVER_IP_ID_NO_SNI_OK`, and `CKARTA_TLS_ENGINE_TEST_OK`.
- Debug and Release emitted `CKARTA_BUILD_OK`; the workflow completed the release build's PE import-closure and mitigation audits and the clean step successfully. The workflow conclusion is `success`.
- The log also contains the existing intentionally injected Java task `AssertionError` diagnostic together with its expected negative-path marker `CKARTA_JNI_NATIVE_REJECTION_FAILED_RESOURCE_503_OK`; this did not fail the test step or workflow.
- This is CI execution on Windows UCRT64, not a local build in the editing environment. Production listener/main integration, HTTP authority binding and issuer-chain trust remain outside the tested slice.

## 2026-12-31 — IPv6-only Winsock/IOCP listener and TLS 1.3 no-SNI transport coverage

- Baseline branch/HEAD: UCRT64-dev / 1b15c206d8a6dae67737f551b0991e29c1215018; the immediately preceding exact-head baseline workflow #1386 / ID 52994740458 completed successfully for that older source tree. It does not verify this new slice.
- Added ck_net_listener_open_sockaddr() and ck_net_listener_get_local_sockaddr() for exact-size SOCKADDR_IN and SOCKADDR_IN6 addresses. The legacy open/local-address functions remain IPv4-only wrappers. The listener records its address family; listener and AcceptEx sockets use that family. IPv6 sockets set IPV6_V6ONLY=1 before bind, so the implementation explicitly does not enable dual-stack operation.
- Enlarged the AcceptEx operation's address buffer to two SOCKADDR_STORAGE regions with 16 bytes of transport padding per region, and passes the corresponding length for both local and remote addresses. This follows Microsoft's documented AcceptEx length requirement; operation/buffer ownership through completion retirement is unchanged.
- Parameterized the standalone shared-router TLS transport loopback. It retains TLS 1.2 with localhost SNI and TLS 1.3 with no SNI over IPv4 127.0.0.1 and IPv6 ::1. The new IPv6 case verifies listener family and IPV6_V6ONLY, rejects a truncated sockaddr length before resource creation, exchanges application data through AcceptEx/IOCP/TLS, checks the actual leaf presented to the client against its ::1 iPAddress SAN in a leaf-only verification context, completes reciprocal close_notify, and retires callback pins, operations, results, lease, registry entry, sockets, workers and runtime before emitting CKARTA_IOCP_TLS_TRANSPORT_IPV6_NO_SNI_IP_ID_OK.
- The existing IPv4 no-SNI marker remains CKARTA_IOCP_TLS_TRANSPORT_NO_SNI_IP_ID_OK; the loopback aggregate marker is emitted after all three cases have completed cleanup. The IPv6 identity test checks the presented leaf's IP SAN only; the temporary trust store contains that leaf with X509_V_FLAG_PARTIAL_CHAIN, so it does not prove issuer-chain trust or production client reference-identity authentication.
- Reviewed Microsoft AcceptEx, dual-stack Winsock and IPV6_V6ONLY documentation; reviewed pinned Nginx 1.30.4 ngx_sockaddr_t/ngx_event_accept() and Tomcat 11.0.25 NioEndpoint.bind()/accept paths. The address-family/length contracts support generic sockaddr storage and preserving the configured family. No upstream implementation code was copied. No Java/JNI behavior changed, so no new OpenJDK/HotSpot tracing was applicable; RFC 9112 framing and HTTP authority parsing are untouched.
- Security review: the 2026-12-31 Nginx advisory index was checked. Request-body-discard and underscore-header issues do not apply to this low-level listener diff; the TLS 1.3 keepalive advisory remains a future regression prompt because this test covers a single application exchange and orderly TLS close, not HTTP keepalive. This is not a finding of equivalent Ckarta exposure. The existing SNI/client-auth advisory gates remain unimplemented because production multi-host SNI selection is absent.
- Exact source/test commit `ce79d565ea2c27a503b5026a50db95219487ee52` passed Windows x64 MSYS2 UCRT64 + OpenJDK 21 Actions workflow [#1388 / ID 52996575009](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/52996575009), with overall conclusion `success`. UCRT64 setup/JDK verification, Debug `Build and test`, Release build, PE import-closure and mitigation audits, clean and post-job cleanup all passed. Its log contains exactly one each of `CKARTA_IOCP_TLS_TRANSPORT_NO_SNI_IP_ID_OK`, `CKARTA_IOCP_TLS_TRANSPORT_IPV6_NO_SNI_IP_ID_OK`, `CKARTA_IOCP_TLS_TRANSPORT_LOOPBACK_OK`, `CKARTA_TLS_SERVER_IP_ID_NO_SNI_OK` and `CKARTA_TLS_ENGINE_TEST_OK`; Debug and Release each emitted `CKARTA_BUILD_OK`. The log also contains the deliberately injected Java task `AssertionError` negative-path diagnostic together with the expected rejection/fatal-status markers; the test step and workflow succeeded. Documentation updated: EVENT_BACKEND.md, CONNECTION_OWNERSHIP.md, BUILD_SYSTEM.md, ARCHITECTURE.md, REFERENCE_SOURCES.md, WORK_STATE.md, this log and LAST_WORK_REPORT.md. DOCUMENT_MAP.md is unchanged because canonical document ownership/routing did not move. This is CI execution on Windows UCRT64; no local MSYS2 UCRT64 build/test is claimed.

## 2027-01-01 — Mixed IPv4/IPv6-only shared-router loopback coverage

- Baseline: branch `UCRT64-dev`, pre-slice HEAD `0031367188da84db0b01175ea61172ca5764ed2a`. Its exact-head Windows x64 MSYS2 UCRT64 + OpenJDK 21 workflow #1390 / ID 52998994176 completed successfully before this change: https://github.com/einekuhmachtmuh/Ckarta/actions/runs/52998994176.
- Scope: strengthen the existing `iocp-completion-router` regression only. One AF_INET listener bound to `127.0.0.1` and one AF_INET6 listener bound to `::1` now share the same runtime/network IOCP, registry, consumer, sealed route table and two-worker pool. The IPv6 listener is explicitly asserted to have `IPV6_V6ONLY == 1`; clients are created with each destination's address family and exact sockaddr size.
- The test checks the parsed request target for each connection (`/listener-one` and `/listener-two`) before sending its response, while retaining duplicate registration, unsealed rollback, shared SEND fallback, cancellation/completion retirement and dependency-ordered teardown. Shutdown follows the dispatcher contract: stop and close every listener first, close runtime submission admission second, wait for pending ACCEPT callbacks to retire while workers remain active, and join workers before destroying the router/dispatchers. It emits `CKARTA_IOCP_COMPLETION_ROUTER_MIXED_IPV4_IPV6_OK` only after runtime and all listener/worker/consumer owners have been destroyed successfully.
- No production networking source, public config, protocol framing, TLS policy, Java/JNI code or production `main()` path changed. This verifies a standalone mixed-family router component; it does not start a production server or implement dual-stack sockets.
- Lifetime/error review: both accepted sockets continue through the existing owner/registry lease and consumer queue. The existing router dispatches ACCEPT by the listener pointer embedded in the live AcceptEx operation; dispatch rejects a completion presented to a dispatcher for another listener. The test keeps router and dispatchers alive until workers join and retains the existing completion/connection cleanup path. No new OVERLAPPED, buffer or cross-thread ownership was introduced.
- Bounded upstream review: pinned Nginx 1.30.4 `src/event/ngx_event_acceptex.c:ngx_event_post_acceptex()` creates the pending AcceptEx socket from `ls->sockaddr->sa_family`, stores `c->listening = ls`, and `ngx_event_acceptex()` recovers that listening object before calling its handler. This supports preserving listener provenance through asynchronous accept completion; Ckarta's sealed route table is its own abstraction. Pinned Tomcat 11.0.25 `Acceptor.run()` calls the endpoint's `serverSocketAccept()`, then applies socket options or destroys the accepted socket on a stop/pause race; `NioEndpoint.serverSocketAccept()` delegates to that endpoint's bound `ServerSocketChannel`. Neither endpoint implementation was copied. Microsoft `WSASocketW` documents AF_INET/AF_INET6 selection; `getsockname()` returns the actual sockaddr length; `IPV6_V6ONLY` specifies IPv6-only behavior; AcceptEx's per-address padding remains unchanged from the previous slice.
- Security review: the Nginx advisory index was rechecked on 2027-01-01. It currently lists 2026 request-body-discard UAF, TLS 1.3 keepalive, underscore-header buffer-overflow and other HTTP/2/HTTP/3 advisories. These code paths are not reached by the listener-family/router test. Request-body and TLS keepalive advisories remain future integration/regression prompts, not evidence of equivalent Ckarta exposure.
- RFC 9112 request framing and HTTP authority handling are unchanged; no parser/input/output source changed. No Java/JNI/JVM behavior changed, so OpenJDK/HotSpot implementation tracing is not applicable to this test-only slice.
- Documentation ownership remains unchanged: `EVENT_BACKEND.md` owns router behavior, `BUILD_SYSTEM.md` owns test inventory, `REFERENCE_SOURCES.md` owns API/upstream evidence, and `WORK_STATE.md` owns current state. `DOCUMENT_MAP.md` is unchanged.
- Verification: source/test commit `95da3e3bb083abb2202cc6b3cbbc4ee82f82f6ce` passed exact-head Windows x64 MSYS2 UCRT64 + OpenJDK 21 workflow #1391 / ID 53001220817: https://github.com/einekuhmachtmuh/Ckarta/actions/runs/53001220817. Environment verification, Debug build/test, Release build, PE import-closure and mitigation audits, clean, and post-job cleanup succeeded. The job log contains exactly one each of the mixed-family, legacy multi-listener and SEND-fallback markers, and one Debug plus one Release `CKARTA_BUILD_OK`. This environment did not run a local MSYS2 UCRT64/Windows Winsock test.

## 2027-01-01 — HTTP/1.1 effective request authority parsing

- Baseline: branch `UCRT64-dev`, pre-slice HEAD `5096d78856299cdf8342bd4ae2b74e0fbbe82481`. Exact-head Windows x64 MSYS2 UCRT64 + OpenJDK 21 workflow #1393 / ID 53004094799 passed before this slice: https://github.com/einekuhmachtmuh/Ckarta/actions/runs/53004094799.
- Scope: extend the existing transport-independent HTTP parser result with `effective_authority` and `authority_source`. No JNI metadata/wire format, listener, TLS engine, SNI selection, Servlet dispatch, response policy or public configuration was changed.
- Contract: origin-form and asterisk-form select the single validated Host field; absolute-form selects the raw authority component from the request-target; CONNECT selects its authority-form request-target. Absolute-form still requires exactly one syntactically valid Host field, but the parser does not use it to override the target authority or reject a syntactically valid mismatch. An absolute URI with no authority produces an empty span rather than falling back to Host. HTTP(S) absolute targets lacking `//` authority, with an empty host or with userinfo are rejected. Other URI schemes retain syntactically valid userinfo in the returned raw authority span.
- Representation and lifetime: the result stores the original authority octets without case folding, default-port insertion, percent decoding, DNS resolution or normalization. `effective_authority` is borrowed from the fixed parser buffer. `ck_http_input_t` owns both parser and request state; `ck_http_input_next_request()` resets that state, after which previous request spans are invalid. No new allocation or independent authority owner was introduced.
- Regression matrix: Host-derived origin-form and asterisk-form; absolute-form with a deliberately different but syntactically valid Host; bracketed IPv6 authority; CONNECT target authority; an absolute URI with no authority and a non-empty Host; generic-scheme userinfo preservation; HTTP(S) empty authority, missing `//`, userinfo and malformed IP-literal rejection.
- RFC review: RFC 9112 §§3.2.2–3.3 is normative. It requires a Host field in HTTP/1.1, requires clients to send its value matching a present target authority, and separately requires origin servers to ignore received Host on absolute-form and use the request-target authority. CONNECT authority-form uses the request-target. RFC 9110 §§4.2.1–4.2.2 require a non-empty host for HTTP(S) URIs; §4.2.4 recommends treating HTTP(S) userinfo as an error. Ckarta follows the recipient-side absolute-form rule; this is not a proxy Host-rewrite implementation.
- Bounded upstream review: pinned Nginx 1.30.4 `ngx_http_parse_request_line()` captures absolute URI host/port, while `ngx_http_process_host()` validates Host without overwriting a request-line host already established. Pinned Tomcat 11.0.25 `Http11Processor.prepareRequest()` compares Host to the absolute request-line host and rejects inconsistency; that behavior is not copied because RFC 9112 §3.2.2 specifies the origin-server rule. Exact paths and fixed commits are recorded in `REFERENCE_SOURCES.md`.
- Security review: the 2027-01-01 Nginx advisory index includes 2026 request-body-discard UAF, TLS 1.3 keepalive and `underscores_in_headers` buffer-overflow advisories. Those code paths are not modified by this parser authority slice; they are regression prompts, not evidence of equivalent Ckarta vulnerabilities. The new span introduces no allocation or lifetime transfer. Parser/IOCP request-span lifetime was traced through `ck_http_input_t` reset.
- Java/JNI/JVM and Win32 APIs: no Java, JNI, JVM or Windows API behavior changed; OpenJDK/HotSpot tracing and additional Windows API review are not applicable to this slice.
- Documentation ownership: `HTTP_FRAMING_POLICY.md` owns parser semantics; `SECURITY_BASELINE.md` records borrowed-span/security boundaries; `REFERENCE_SOURCES.md` records pinned RFC/Nginx/Tomcat evidence; `WORK_STATE.md` records current status. `DOCUMENT_MAP.md` remains unchanged because no canonical owner or routing moved. `BUILD_SYSTEM.md` remains unchanged because the existing parser regression binary and Debug test gate were extended in place.
- Verification at this commit: exact-head UCRT64 workflow is pending. No local Windows/MSYS2 UCRT64 execution is claimed. The source/test slice is not treated as verified until the exact-head workflow succeeds.


## 2027-01-01 — Reassess sr28Lucas security review and correct HTTP framing/response contracts

- Mandatory startup followed on `UCRT64-dev`: root `WORKING_RULES`, `WORK_PROMPT.txt`, `DOCUMENT_MAP.md`, `WORK_STATE.md`, live branch/HEAD/tree/PR/CI, then the canonical HTTP, response, security, thread, reference, build and coding-rule owners. Baseline HEAD was `12d2ba21554129aa009e2bf5064981b541536341`; the exact-head Windows x64 MSYS2 UCRT64 + OpenJDK 21 workflow #1395 / ID 53008954052 passed before this slice.
- Reassessed `sr28Lucas_advice.md`, whose stated source baseline is `5096d78`, against current source/tests and explicit lifetime/API contracts. The report's Linux ASan/UBSan observations do not establish Windows UCRT64 results; the report itself says Windows Winsock/IOCP/JNI binaries, fuzzing and TSan were not executed.
- Fixed three source findings and added regressions in source/test commit `95f05ddc4189603747b3d5121084543a126e0ce1`: preserve parsed `Connection: close` for chunked requests; enforce the aggregate chunked trailer-section byte cap at exactly 16,384 inclusive (reject 16,385); enforce response content semantics for 204/205/304, including no Content-Length for 204, an empty 205 delimited with length zero, and no automatically generated Content-Length for 304. A caller-supplied 304 Content-Length is treated only as the corresponding hypothetical-200 representation length and cannot be verified by this request-unaware component.
- Repaired the duplicate `tls_server_ip_address` configuration test: it previously invoked the fixture after destroying its configuration object, so it only exercised the uninitialized guard. The duplicate fixture now runs against a live object and asserts transactional rollback.
- Security disposition: current findings and rejected/stale claims are recorded in `SECURITY_BASELINE.md` §17. The accepted-socket notifier `ERROR_BUSY` path remains an unresolved component-level availability gate; it needs a bounded ownership-safe retry/backpressure design and concurrency schedule. The queue destruction API's external publisher-quiescence precondition, retryable close behavior, and router's external quiescence precondition are not relabelled as unconditional UAF/deadlock findings. O(N) scans are recorded as performance concerns, not security defects. Production request/response wiring remains a separate gate.
- Normative/upstream review: RFC 9112 §6.3; RFC 9110 §§8.6 and 15.3.6; pinned Nginx 1.30.4 request connection parsing, chunked parser and response header filter; pinned Tomcat 11.0.25 ChunkedInputFilter and Http11Processor.prepareResponse. Exact URLs, commits and comparison limits are in `REFERENCE_SOURCES.md`. No upstream code was copied.
- No Java/JNI code changed; OpenJDK/HotSpot tracing was not applicable. `DOCUMENT_MAP.md` remains unchanged because canonical ownership and task routing did not move. `BUILD_SYSTEM.md` remains unchanged because existing test binaries and build commands were extended in place. `sr28Lucas_advice.md` remains intact as historical input.
- Verification: source/test commit `95f05ddc4189603747b3d5121084543a126e0ce1` passed exact-head Windows x64 MSYS2 UCRT64 + OpenJDK 21 workflow #1396 / ID 53011552612: environment/JDK verification, Debug build/test, Release build, Debug/Release PE import-closure and mitigation checks, clean and post-job cleanup all succeeded. The run log includes `CKARTA_CONFIG_LOAD_TRANSACTION_OK`, Debug/Release `CKARTA_BUILD_OK` and the TLS/runtime regression markers.
- Documentation-integrated HEAD `f23d45ab546a01265e38223ffb3619226dcb2a8c` also passed exact-head Windows x64 MSYS2 UCRT64 + OpenJDK 21 workflow #1397 / ID 53011746135 with environment/JDK verification, Debug build/test, Release build, PE import-closure/mitigation checks, clean and post-job cleanup all successful.
- These are GitHub-hosted Windows/UCRT64 results. No local MSYS2 UCRT64 environment or checkout was available; no local product build/test, sanitizer run, fuzz campaign, TSan run, Servlet TCK or benchmark is claimed.


## 2027-01-01 — Defer IOCP ACCEPT publication on transient notifier contention

- Mandatory startup followed on UCRT64-dev: read WORKING_RULES, WORK_PROMPT.txt, DOCUMENT_MAP.md, WORK_STATE.md, checked live branch/HEAD/tree/branches/PRs/CI, then reviewed the canonical thread, concurrency, IOCP, error, ownership, build and reference owners. Baseline HEAD was 184987c244f887ab312b5178432284429e61229d; exact-head Windows x64 MSYS2 UCRT64 + OpenJDK 21 workflow #1399 / ID 53013458031 passed before this slice.
- Root cause: the bounded consumer notifier can return -ERROR_BUSY when either its queue critical section or the registry's admitted try-acquire is contended. The accept dispatcher previously treated every notifier error as permanent and immediately retired the accepted registry handle/connection.
- Contract change: -ERROR_BUSY is now the transient contention result. The dispatcher keeps the accepted generation handle as its sole owner, with at most one deferred handle per listener, and does not post another AcceptEx for that listener while it remains pending. No lease is claimed by the consumer until a later successful notifier call acquires the registry lease and enqueues {handle, lease}. Queue capacity exhaustion and other nontransient errors keep the existing rejection/cleanup path.
- Added ck_net_iocp_accept_dispatch_retry_publish(): each retry requires the dispatcher to be RUNNING and its prior ACCEPT callback to be quiescent; concurrent/active retry returns -ERROR_BUSY. The attempt acquires a fresh runtime submission reservation only around the bounded notifier and never waits for a consumer/registry lock. Repeated contention preserves the same handle. Successful transfer permits the next AcceptEx. STOPPING + wait-idle + retry_cleanup() retires a deferred handle that was never transferred. wait_idle() alone is not evidence that no deferred handle exists.
- Added gate-controlled Windows regressions in tests/net/ck_iocp_connection_consumer_test.c: (1) hold the consumer lock from a helper thread, check initial and repeated ERROR_BUSY, release and verify exactly one queue transfer; (2) repeat with the registry lock held so the consumer lock succeeds and the admitted registry try-acquire is the failing operation; (3) stop with a pending handle and verify retryable shutdown cleanup retires it. Markers: CKARTA_IOCP_ACCEPT_DEFERRED_PUBLISH_RETRY_OK and CKARTA_IOCP_ACCEPT_DEFERRED_PUBLISH_SHUTDOWN_CLEANUP_OK.
- Bounded source review: Microsoft Learn TryEnterCriticalSection documents immediate nonblocking failure when another thread owns the lock; pinned Nginx 1.30.4 ngx_event_acceptex.c preserves listener provenance and uses a different repost/handler order; pinned Tomcat 11.0.25 Acceptor.run() destroys a socket when stop/pause wins after endpoint accept. These are comparative lifecycle evidence only; no upstream code was copied. Exact URLs and scope are in REFERENCE_SOURCES.md.
- Documentation ownership: updated THREAD_MODEL.md, CONCURRENCY_MODEL.md, EVENT_BACKEND.md, ERROR_STATE_MATRIX.md, BUILD_SYSTEM.md, REFERENCE_SOURCES.md, WORK_STATE.md; appended this log and replaced LAST_WORK_REPORT.md. DOCUMENT_MAP.md remains unchanged because canonical ownership and task routing did not move. CANCELLATION_MODEL.md remains unchanged because the slice changes notification backpressure/ownership, not I/O cancellation semantics.
- Final source/test HEAD: 17d8ac1c52bea031c5e2de8f00b3dcec931009cb. Source/test HEAD 17d8ac1c52bea031c5e2de8f00b3dcec931009cb exact-head workflow #1402 / ID 53014949394: completed / failure (https://github.com/einekuhmachtmuh/Ckarta/actions/runs/53014949394).
- No local MSYS2 UCRT64 checkout/toolchain was available; no local product build/test, sanitizer, fuzz, TSan, Servlet TCK or benchmark is claimed. A successful component test does not establish production main() integration.


## 2027-01-01 — Correct the registry-contention regression schedule

- The first registry-lock regression held `registry.lock` before the accepted connection was published. That prevented `ck_net_connection_registry_publish()` from completing, so the consumer's later `try_acquire_admitted()` was never reached; the old test timed out in `ck_net_consumer_wait_pending_publish()` (CI #1402 and the docs-only replay #1403 used that same pre-fix source/test parent).
- Corrected the schedule with a `CKARTA_TEST_BUILD`-only pair of Win32 event hooks in `ck_net_connection_registry_t`. The hook is placed after the registry entry is published and immediately before `TryEnterCriticalSection(&registry->lock)` in `ck_net_connection_registry_try_acquire_admitted()`. The test waits for this exact phase, starts a helper that acquires the registry lock, then releases the hook so the intended try-lock must fail. Product builds do not compile the fields or hook.
- Updated the consumer test to clear the hook pointers and close both event handles after the schedule. Re-read the final patch; no registry lock is held across the earlier registry publish anymore.
- Corrective source/test commit: `00975a5bd66ef28b1ac71e27784bbaa1aa08199c`. Exact-head UCRT64 workflow #1404 / ID 53015825761 was still running when this correction note was written; no success is claimed here.


## 2027-01-01 — Verify the corrected deferred-publication regression

- Exact source/test HEAD `00975a5bd66ef28b1ac71e27784bbaa1aa08199c` passed Windows x64 MSYS2 UCRT64 + OpenJDK 21 workflow [#1404 / ID 53015825761](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/53015825761).
- Confirmed in the workflow job log that each new regression marker was emitted: `CKARTA_IOCP_ACCEPT_DEFERRED_PUBLISH_RETRY_OK` and `CKARTA_IOCP_ACCEPT_DEFERRED_PUBLISH_SHUTDOWN_CLEANUP_OK`. The run also emitted `CKARTA_BUILD_OK` for Debug and Release; the workflow completed successfully after its clean step.
- This verifies the fixed deterministic test schedule, including the post-`registry_publish()` test-only gate that makes the registry try-lock contention deterministic. The earlier #1402/#1403 failures remain in history as the pre-fix test-schedule failures; they are not hidden or reclassified.
- No local MSYS2 UCRT64 run was performed. Sanitizer, fuzz, TSan, Servlet TCK and benchmark gates remain open.
- The deferred retry API remains explicit and is not driven by production `main()`; production process/control-plane retry scheduling and full listener/HTTP/Servlet integration remain future gates.

## 2027-01-01 — Automatically retry deferred IOCP ACCEPT publication with a bounded timer

- Mandatory startup was completed on `UCRT64-dev`: root `WORKING_RULES` and its complete startup sequence, `WORK_PROMPT.txt`, `DOCUMENT_MAP.md`, `WORK_STATE.md`, live branch/HEAD/tree/PR/CI, and the IOCP, thread, concurrency, error, security, build and reference owners were read. Pre-slice HEAD was `92efdd0d1e82860291ba9ecc5cb0d53e5bdf69e7`; exact-head Windows x64 MSYS2 UCRT64 + OpenJDK 21 workflow #1407 / ID 53061341263 passed before this slice.
- The explicit retry API left an integration gap: even after a transient notifier try-lock collision had cleared, the accepted handle remained pending indefinitely if no control-plane caller invoked retry. A process-lifetime retry thread or IOCP worker polling loop would add an independent owner or interfere with completion dequeue. The existing per-listener dispatcher already owns the sole deferred handle, so the retry timer is owned by that same dispatcher.
- Each dispatcher now creates one `PTP_TIMER` during initialization. A transient `-ERROR_BUSY` retains the same generation handle, suppresses further AcceptEx for that listener, and starts one-shot retries at 1 ms with exponential backoff capped at 64 ms. Each timer callback obtains a fresh short runtime submission reservation around the same nonblocking notifier. Success transfers the lease once, clears the pending handle/backoff and permits the next AcceptEx; repeated contention reschedules; queue-capacity exhaustion and other nontransient errors retain their separate cleanup behavior. The former public manual retry API was removed.
- STOPPING is serialized under the dispatcher lock and disarms the timer before releasing that lock. The dispatcher then calls `WaitForThreadpoolTimerCallbacks(timer, TRUE)` outside the lock before closing the listener. This handles callbacks already running and callbacks queued but not yet started; no callback may rearm after STOPPING. `wait_idle()` alone is not timer quiescence. Destroy defensively repeats disarm/wait and closes the timer only after worker/API quiescence. The dispatcher object address remains stable because it is the timer callback context. The notifier callback must not call dispatcher `stop()`, which waits for timer callbacks.
- Tests now let the timer perform the transfer, with no public/manual retry calls. They cover consumer-lock and post-`registry_publish()` registry-lock contention, preservation and exact one-time transfer of the same generation handle, 64 ms backoff saturation, and STOPPING while the consumer lock remains held. After STOPPING, releasing that lock must not publish the queued handle; retryable cleanup retires the registry entry.
- Windows contract research was added to `REFERENCE_SOURCES.md`: Microsoft Learn `CreateThreadpoolTimer`, `SetThreadpoolTimer`, `WaitForThreadpoolTimerCallbacks` and `CloseThreadpoolTimer`; Nginx 1.30.4 event-cycle/AcceptEx handling; Tomcat 11.0.25 blocking acceptor backoff; and the Nginx advisory index checked on 2027-01-01. These sources guide lifecycle design only; no upstream implementation is copied and no Ckarta exposure to the cited Nginx CVEs is inferred.
- No Java/JNI code changed, so OpenJDK/HotSpot tracing was not applicable. `DOCUMENT_MAP.md` remains unchanged because canonical ownership and task routing did not move. `CANCELLATION_MODEL.md` remains unchanged because this slice changes notification retry and timer lifetime, not socket I/O cancellation semantics.
- Source/test commit: `9d14c9ae6844b12b149296739d7f0ebfe6fc2b19`. Exact-head UCRT64 workflow [#1408 / ID 53069761745](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/53069761745) passed. The job log contains exactly one each of `CKARTA_IOCP_ACCEPT_DEFERRED_PUBLISH_AUTO_RETRY_OK` and `CKARTA_IOCP_ACCEPT_DEFERRED_PUBLISH_SHUTDOWN_CLEANUP_OK`, plus exactly two `CKARTA_BUILD_OK` markers (Debug and Release).
- No local MSYS2 UCRT64 execution is claimed for this session. Production `main()` still does not assemble/start the network stack; this slice removes the component manual retry-driver requirement, not production listener/HTTP/Servlet/JVM integration. Sanitizer, fuzz, TSan, Servlet TCK, clean-machine deployment and performance benchmark gates remain open.
## 2027-01-01 — Fix IOCP deferred-publication test synchronization and callback idle accounting

- Startup was repeated in the mandated order: `WORKING_RULES`, `WORK_PROMPT.txt`, `DOCUMENT_MAP.md`, `WORK_STATE.md`, live branch/HEAD/tree/PR/CI, then the IOCP/thread/concurrency/error/build/reference owners. Pre-fix HEAD was `9eba01a6b5022f2954491815d6c84d5e52cc5e8d`; its exact-head workflow #1409 passed, showing the reported test failure is schedule-dependent rather than a deterministic compile failure.
- User-supplied output ends at `Assertion failed: !dispatch.pending_publish` in `tests/net/ck_iocp_connection_consumer_test.c`. The complete failing command/output and toolchain version were not supplied. The repository's tracked `log/compile.log` is an older manual run containing the former `CKARTA_IOCP_ACCEPT_DEFERRED_PUBLISH_RETRY_OK` marker, not the reported timer-backed run; `log/debug.log` is absent from the live tree. No local MSYS2 UCRT64 checkout/toolchain exists in this session, so local reproduction is not claimed.
- Root cause: `ck_net_iocp_connection_consumer_publish()` inserts `{handle, lease}`, increments the queue count and signals `queued_event` before returning to the dispatcher. The timer callback clears `pending_publish` only after the notifier returns and the dispatcher reacquires `dispatch.lock`. The test treated `wait_queued()` as though it also waited for this later dispatcher state transition, then dequeued and immediately asserted `!pending_publish`. Both the consumer-lock and registry-lock success phases contained the same race. `wait_queued()` is only a queue-availability notification.
- Related lifecycle defect: the retry callback previously decremented `active_accept_callbacks` and updated `idle_event` before calling `ck_net_accept_dispatch_post_next()`. That allowed the idle event to be observable in the gap before the callback's next-AcceptEx submission attempt returned, contrary to the active-callback/idle contract. The retry callback now retains its active reference through `post_next()` and decrements it / updates idle only after that call returns, matching the ACCEPT completion path's callback lifetime ordering.
- Added `ck_net_consumer_wait_auto_publish_complete()`. After queue availability, the test waits under `dispatch.lock` until state is RUNNING, `pending_publish` and `publish_retry_in_progress` are clear, backoff is zero, the next AcceptEx is marked pending, and `active_accept_callbacks` is zero. Both lock-contention phases now use this completion predicate before dequeueing and inspecting dispatcher state; no arbitrary sleep is used as proof of completion.
- Clarified `ck_net_iocp_accept_dispatch_wait_idle()` and `ck_net_iocp_connection_consumer_wait_queued()` header contracts, plus the canonical EVENT_BACKEND/THREAD_MODEL/BUILD_SYSTEM descriptions. `wait_queued()` does not imply notifier return or dispatcher commit; `wait_idle()` includes the active retry callback through next-AcceptEx posting, but still does not quiesce a timer callback that has not started. `stop()` remains the timer-quiescence operation.
- The preceding JNI fatal-task, unknown-completion, and invalid-thread-handle diagnostics in the supplied output are intentional negative-path tests: `ck_runtime_completion_test.c` injects `CK_RUNTIME_COMPLETION_STATUS_FATAL_JAVA_ERROR`, unknown status 7, a real invalid HANDLE, and `ck_runtime_test_fail_next_wait()` failures for bootstrap/dispatch joins. Its assertions expect the corresponding fatal markers and pinned-resource behavior. They are not the IOCP assertion's root cause.
- Bounded upstream review: pinned Nginx 1.30.4 `src/event/ngx_event_acceptex.c` posts the next AcceptEx before invoking the listener handler within its event-loop architecture; `src/event/ngx_event.c` owns event/timer polling. Pinned Tomcat 11.0.25 `Acceptor.run()` retries exceptions from blocking endpoint accept through `handleExceptionWithDelay()` and resets delay after a successful accept. Neither upstream path has Ckarta's split consumer-enqueue/dispatcher-state-commit boundary; no code or synchronization pattern was copied. No RFC 9112 parsing or wire semantics changed, and no Java/JNI behavior changed, so no OpenJDK/HotSpot trace was applicable. Existing Nginx advisory review remains regression context only; no Ckarta security exposure is inferred.
- Corrected source/test commit: `38efd31d6fd8a64d380e880f5761066cde9f8f92`. Exact-head Windows x64 MSYS2 UCRT64 + OpenJDK 21 workflow [#1410 / ID 53071451646](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/53071451646) passed environment/JDK verification, Debug build/test, Release build, clean and post-job cleanup. The decoded job log contains exactly one each of `CKARTA_IOCP_ACCEPT_DEFERRED_PUBLISH_AUTO_RETRY_OK`, `CKARTA_IOCP_ACCEPT_DEFERRED_PUBLISH_SHUTDOWN_CLEANUP_OK`, and `CKARTA_IOCP_CONNECTION_CONSUMER_GLOBAL_DRAIN_OK`, plus two `CKARTA_BUILD_OK` markers.
- No local product build/test, sanitizer, fuzz, TSan, Servlet TCK or benchmark is claimed. Production listener startup and HTTP/Servlet/JVM process integration remain separate gates.

## 2027-01-01 — Assess Windows native memory allocation strategy

- Mandatory startup was completed on `UCRT64-dev` in the required order. Pre-documentation HEAD was `0f1dbc2764b325db6af9de04615df7ec905b07e0`; the live tree, source, relevant ownership/build/security/reference owners and exact-head CI were checked before writing.
- A direct source-call inventory covered 23 product C files and 25 native-test C files. Ckarta-owned product allocations use the UCRT/CRT `malloc`/`calloc`/`free` family; no direct Win32 heap/virtual-memory allocator calls were found. This is a bounded source scan, not a runtime census or third-party/JVM audit.
- Reviewed Microsoft heap/virtual-memory contracts, UCRT allocation-family pairing, OpenSSL 4.1 allocator hooks/secure heap, NGINX 1.30.4 pool implementation and Apache Tomcat 11.0.25 Java socket buffers. The report records the documented fixed-private-heap single-allocation limit and the conflicting exact thresholds shown by two Microsoft API pages; Ckarta's current maximum SEND size is 1 MiB.
- Conclusion: no blanket Win32 allocator migration is recommended. No code, tests, build profile, normative allocator contract, ABI or ownership model changed. Added the canonical research report, indexed it, catalogued external sources, updated current state and replaced the latest handoff.
- Exact-head Windows x64 MSYS2 UCRT64 + OpenJDK 21 workflow #1412 / ID 53073457312 passed on the source baseline before this documentation-only change: environment/JDK verification, Debug build/test, Release build, clean and post-job cleanup. The log contains two `CKARTA_BUILD_OK` markers and one each of the ACCEPT retry/cleanup and connection-consumer drain markers. This run does not verify the documentation commit.
- No local checkout or local UCRT64 toolchain was available, so no local build/test or post-documentation CI is claimed. Application Verifier, Full Page Heap, UMDH, ETW heap tracing, ASan/UBSan, fuzzing, TSan and benchmarks were not run.


## 2027-01-01 — Deepen native memory allocation and cross-runtime lifetime research

- Mandatory startup completed in order on UCRT64-dev: WORKING_RULES, WORK_PROMPT.txt, DOCUMENT_MAP.md, WORK_STATE.md, live branch/HEAD/tree/PR/CI, then the canonical memory, security, runtime, project-contract, JNI ABI, connection ownership, thread, build, reference and Markdown rules. Live pre-slice HEAD was 253ee219cdb93dac6c32e9fa310e30f410a2a5f0; no open PRs. GitHub exposes the committed remote tree, not a local working-tree state; no local checkout or MSYS2 UCRT64 toolchain was available.
- Compared the source-inventory baseline 0f1dbc2764b325db6af9de04615df7ec905b07e0 with pre-slice HEAD. The three intervening commits changed documentation only, so the previous inventory of 23 product C files and 25 native-test C files remains applicable to the current source set. Exact-head UCRT64 workflow #1415 / ID 53082838704 passed environment/JDK verification, Debug build/test, Release build, clean and post-job cleanup.
- Extended MEMORY_ALLOCATION_RESEARCH.md with root-cause categories and pinned NGINX 1.30.4 pool/request-lifecycle inspection; current NGINX advisory examples CVE-2026-97205 (8-bit pending-operation count wrap) and CVE-2026-137663 (duplicate body-discard/reference decrement); Tomcat 11.0.25 request/response recycle, direct-buffer/cache, class-loader-retention and JNI/OpenSSL APR/Cleaner lifecycles; and OpenJDK 21.0.8 JNI DirectByteBuffer ownership plus NMT scope.
- Inspected Ckarta's current ck_request_t embedded metadata storage, JNI dispatch closure/NativeRequest read-only views, bodyless GET smoke limitation, 64 KiB native SPSC body FIFO boundary, per-submit IOCP operation/buffer allocations, and fixed-capacity registry/consumer structures. Production Java Servlet body ownership remains incomplete; no production body-borrow safety claim is made.
- Decision recorded in DESIGN_DECISIONS.md: retain UCRT/CRT for ordinary Ckarta-owned allocations; no independent process-wide pool/private heap is currently justified. Bounded IOCP operation reuse and a future request-scope scratch arena remain conditional experiments requiring hard caps, quiescent borrowers and reproducible UCRT64 measurements.
- Updated the canonical rules in RUNTIME_ENGINEERING.md §8 and JNI_ABI.md §13 to make pool use conditional and make JNI DirectByteBuffer's non-owning lifetime explicit. Added a short security-baseline cross-reference, extended REFERENCE_SOURCES.md with pinned/official sources, updated WORK_STATE.md, and replaced this handoff. DOCUMENT_MAP.md remains unchanged because document ownership and task routing did not move.
- No C/Java source, tests, allocator implementation, build profile, ABI layout or runtime behavior changed. No local build/test, post-documentation CI, sanitizer, Application Verifier, Full Page Heap, UMDH, ETW heap trace, fuzz, TSan or benchmark was run in this session. Exact-head workflow #1415 verifies the unchanged source/test baseline, not the resulting documentation commit.


### Follow-up source verification and final CI status

- Cross-checked both OpenJDK 21.0.8 GA and 21.0.11 GA source tags. The relevant jni_NewDirectByteBuffer() → env->NewObject() path, NewObjectV/A allocation/local-handle/constructor path, and Direct-X-Buffer JNI constructor behavior are the same in the inspected source; the constructor sets Cleaner and attachment to null. This is pinned source evidence, not proof of byte identity with a vendor-supplied Windows JDK binary.
- Added the existing peer-reviewed Llorente-Vazquez et al. (IEEE Access, 2023) and Lu et al. (ASPLOS, 2008) studies as general concurrency/memory-corruption cross-checks only; neither is used to infer a Ckarta vulnerability or product-specific prevalence.
- At pre-handoff documentation HEAD d263e8fb61d1644ad036dbd3eb58fb2bd1437a30, exact-head UCRT64 workflow #53088026034 was still in progress. No completed post-documentation CI result is claimed. The prior exact-head source/test baseline #1415 passed. This final handoff-only documentation commit will trigger another workflow; its result is likewise pending until reported by GitHub.


## 2027-01-01 — Add and verify the CLANG64 ASan/UBSan native diagnostic gate

- Mandatory startup was completed in the required order: root `WORKING_RULES`, `docs/WORK_PROMPT.txt`, `docs/DOCUMENT_MAP.md`, `docs/WORK_STATE.md`, live branch/HEAD/tree/PR/CI, then the task-routed build, security, project-contract, evidence, runtime, reference, naming and Markdown owners. The pre-slice branch was `UCRT64-dev`, HEAD `b36246eeb127b1b753e0ea7b8623247d490a9490`, with no open PRs. Only the remote Git tree was available; no local checkout or local MSYS2 toolchain was available in this session.
- Decision: retain Windows x64 MSYS2 UCRT64 (MinGW-w64 GCC + UCRT) as the only product compiler/platform. Add a separate MSYS2 CLANG64 (LLVM/Clang + UCRT) CI diagnostic profile rather than changing `scripts/build.sh` or treating a CLANG64 build as the product build. The pre-slice UCRT64 workflow #1431 / ID 53088124008 passed.
- Reviewed the MSYS2 environment/package contracts and LLVM ASan, UBSan and TSan platform documentation; also boundedly inspected the pinned Nginx pool/request cleanup paths, Tomcat HTTP/2 stream recycling path and the current Nginx advisory index. These upstream materials are diagnostic/regression context only; no upstream code or ownership pattern was copied and no Ckarta vulnerability is inferred.
- Added `scripts/build-clang64-sanitizers.sh`, `tests/sanitizers/sanitizer_runtime_probe.c` and an independent `clang64-asan-ubsan` job in `.github/workflows/build-smoke.yml`. The script validates CLANG64/MSYSTEM, the x86_64 Windows GNU target, compiler-rt runtime files, CLANG64 OpenSSL DLLs and Windows JDK 21 JNI headers. It builds in its own `build/clang64-sanitizer` directory and leaves the product build contract unchanged.
- The diagnostic build uses Clang/LLD with `-O1 -g3 -fno-omit-frame-pointer -fno-optimize-sibling-calls -fno-inline-functions -fsanitize=address,undefined -fno-sanitize-recover=undefined`. It first requires the runtime probe to produce the expected ASan heap-buffer-overflow and UBSan signed-integer-overflow diagnostics, then compiles/runs 23 native C test executables spanning configuration/error/request lifecycle, completion queue, IOCP/Winsock, HTTP and TLS. Java tests and the JNI executor-rejection integration executable are excluded because this profile is for native C test executables only.
- CI failures and corrections are retained explicitly. Workflow #1432 / ID 53089316482 installed CLANG64 and JDK successfully but failed the environment step because `javac` was not on MSYS2's minimal PATH; the sanitizer command did not run. Commit `6260438b7d1e7a8bfb9f8aaea650a2e31d7e2e49` changed the check to invoke JDK executables under `JAVA_HOME` after `cygpath` conversion. Workflow #1433 / ID 53089482865 passed its UCRT64 job but the sanitizer suite stopped at `http-parser` with an ASan stack-overflow. The test harness has several large parser/request stack objects (the parser buffer is 32 KiB) behind one driver; commit `c8f27087a46b0a3f8dd8cd595782a9d42ca6cabc` added `-fno-inline-functions` to prevent large test frames being combined. It retained `-O1` and did not suppress sanitizer instrumentation or increase the default stack.
- Exact source/test HEAD `c8f27087a46b0a3f8dd8cd595782a9d42ca6cabc` passed both jobs in Windows workflow #1434 / ID 53089743570. Observed packages: Clang 23.1.8-2, compiler-rt 23.1.8-2, LLD 23.1.8-2, CLANG64 OpenSSL 4.1.1-3; target `x86_64-w64-windows-gnu`; Windows Temurin JDK 21.0.13.1. Both negative probes emitted the required diagnostics; all 23 test builds and all 23 test executions emitted success markers, including `http-parser`; the log ended with `CKARTA_CLANG64_ASAN_UBSAN_OK target=x86_64-w64-windows-gnu tests=23`. The UCRT64 job also passed environment/JDK verification, Debug build/test, Release build, clean and post-job cleanup.
- Scope limits: no product executable was built under CLANG64; no Java test, JNI executor-rejection integration, JVM/HotSpot, OpenSSL or Windows system DLL was instrumented. Leak detection is disabled on Windows. LLVM's TSan supported-platform list does not include Windows. Fuzzing, resource-exhaustion campaigns, Servlet 6.1 TCK, clean-machine deployment and reproducible UCRT64 benchmarks remain pending. This diagnostic gate does not prove absence of memory defects.
- Updated the canonical build, security and reference owners, current state and this handoff. `DOCUMENT_MAP.md` remains unchanged because build profiles/test inventory, security baseline and source provenance already have the correct owners; no document ownership or task-routing boundary moved. Read-back and cross-reference checks are performed against the combined source/document diff. No local build or test is claimed.


## 2027-01-01 — Extend CLANG64 sanitizers to the JNI executor integration

- Completed the mandatory startup and task-routed document review. The pre-slice branch HEAD was `80bd26c5317fd1cf16d976bafd317bbe115da673`; its log-only workflow #1436 passed. The previous sanitizer source/test baseline `c8f27087a46b0a3f8dd8cd595782a9d42ca6cabc` passed workflow #1434 with 23 native C tests.
- Read the existing human `log/sanitizer.log` before changing the profile. It records Clang 23.1.7 / Windows JDK 21.0.8 and 23 successful native C test executions. It is a pre-slice run and does not contain or verify the integration test added here.
- Extended `scripts/build-clang64-sanitizers.sh` to validate the JDK 21 `javac.exe` and `jvm.dll`, compile only the three required Java bridge/test-fixture sources, compile the existing `tests/jni/ck_runtime_rejection_integration_test.c` and C dependencies with ASan/UBSan, and run it with the generated Windows class path. The native integration test exercises bounded executor saturation, native RESOURCE/503 rejection without completion publication, the actual registered JNI fatal-completion callback, and runtime shutdown/cleanup. The success marker now counts 24 executables: 23 standalone native C tests plus this JNI/JVM integration executable.
- No production C/Java source, JNI ABI, request/HTTP/TLS contract, or UCRT64 product build was changed. The Java classes and HotSpot/JVM are not instrumented; sanitizer instrumentation applies to the Ckarta native integration executable and its C dependencies. OpenSSL and Windows system DLLs remain external and uninstrumented; leak detection remains disabled, and TSan is not run on Windows.
- Bounded upstream review: pinned NGINX 1.30.4 `ngx_thread_pool.c` admission cap, worker completion handoff and exit acknowledgements; Tomcat 11.0.25 `ThreadPoolExecutor` / `TaskQueue` admission and rejection paths; OpenJDK 21.0.8 `ThreadPoolExecutor.execute()`, `AbortPolicy`, orderly shutdown and `awaitTermination()`; and HotSpot JNI VM creation/destruction paths. Findings and pinned source URLs are recorded in `REFERENCE_SOURCES.md`. These implementations are comparison evidence only; no upstream queue or thread-pool code was ported. No HTTP parser/TLS behavior changed.
- Updated the mandatory startup procedure, build/security/reference owners, current state and this handoff. `DOCUMENT_MAP.md` remains unchanged because the existing owners still match; `JNI_ABI.md` already owns the tested JNI contract.
- Exact-head Windows CI for the new profile is pending at handoff. No local CLANG64/UCRT64 execution is claimed. The existing manual sanitizer log was not overwritten with fabricated output; after local CLANG64 verification, record the actual complete output at `log/sanitizer.log`.


### Exact-head CI verification

- Exact source/test HEAD `fd12cccba9ab30021521cf960a9b70468f75c3cf` passed Windows workflow [#1437 / ID 53094404640](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/53094404640); both jobs completed successfully.
- CLANG64: Clang/compiler-rt/LLD 23.1.8-2, CLANG64 OpenSSL 4.1.1-3, Windows JDK 21.0.13.1, target `x86_64-w64-windows-gnu`. Both expected-failure probes produced their expected ASan/UBSan diagnostics; the minimal Java bridge class compilation succeeded; all 24 executable builds and all 24 executions succeeded. The JNI integration emitted `CKARTA_JNI_NATIVE_REJECTION_FAILED_RESOURCE_503_OK`, `CKARTA_JNI_NATIVE_TASK_ERROR_FATAL_OK`, `CKARTA_JNI_NATIVE_REJECTION_CLEANUP_OK`, and the final `tests=24` marker.
- The intentionally injected Java `AssertionError` is printed by the worker's uncaught-exception path and appears as an Actions `##[error]` annotation, but the native fatal-completion assertion and cleanup markers follow it and the integration executable exits successfully. It is an expected failure-path stimulus, not an ASan/UBSan finding or job failure.
- UCRT64/OpenJDK 21: environment verification, Debug build/test, Release build, PE import-closure/mitigation audit and clean all passed. CI results are remote Windows runs; no local MSYS2 run is claimed.
- The manual `log/sanitizer.log` remains the pre-slice 23-test human run. CI output was not written into a file designated for manual runs; update it only after a real manual CLANG64 run.


## 2027-01-01 — Plan the production listener and TLS virtual-host integration gate

- Completed MANDATORY STARTUP in order on `UCRT64-dev`: root `WORKING_RULES`, `docs/WORK_PROMPT.txt`, `DOCUMENT_MAP.md`, `WORK_STATE.md`, then live branch/HEAD/tree/branches/PRs/CI and the task-routed configuration, startup, security, reference, IOCP, thread, connection-ownership, build, evidence, Markdown and naming owners. Pre-slice HEAD was `a03ef2da56378475bf97950c4d99a49e11e14190`; no open PRs. GitHub exposed the committed remote tree only; local working-tree state was not available through the repository connector.
- Read the fixed manual `log/sanitizer.log` before continuing. It records MSYS2 CLANG64 / Clang 23.1.7 / Windows JDK 21.0.8, both expected-failure sanitizer probes, 23 standalone native C tests and the native JNI executor-rejection integration executable; all 24 executions end in success markers. The injected Java `AssertionError` is the intentional fatal-task stimulus and is followed by native fatal-completion and cleanup markers.
- Exact current HEAD #1439 / ID 53097488211 passed both Windows jobs: UCRT64 environment/JDK, Debug build/test, Release build and clean; CLANG64 runtime probes and all 24 ASan/UBSan executable tests. No local UCRT64 run is claimed.
- Source review confirmed that `main()` still only prepares one global `SSL_CTX`, starts the JNI smoke runtime and dispatches synthetic requests. The current `ck_config_t` has no listener or virtual-host model; the configuration grammar has no blocks. The network shutdown coordinator accepts only a fully assembled/running stack and cannot alone roll back partial initialization.
- Bounded upstream review: pinned NGINX 1.30.4 `nginx.c`, `ngx_event_acceptex.c` and `ngx_http_request.c`; Tomcat 11.0.25 `Bootstrap`, `StandardServer`, `AbstractEndpoint` and `Acceptor`; OpenSSL 4.1 SNI callback documentation; and NGINX CVE-2026-120967 fix. Key finding: per-host TLS client-certificate verification must use the SNI-selected policy even when the handshake completes synchronously; the NGINX fix re-reads the selected server configuration before checking the verification result. Other advisory patterns were classified by applicability; none is treated as evidence of a Ckarta vulnerability. Exact source URLs and limits are in `REFERENCE_SOURCES.md`.
- No production C/Java source was changed. Added the configuration gate to `STARTUP_CONFIGURATION_RESEARCH.md`, the partial-startup/production lifecycle plan to `STARTUP_STATE_MACHINE.md`, and SNI/authority acceptance requirements to `SECURITY_BASELINE.md`. Updated `REFERENCE_SOURCES.md`, `BUILD_SYSTEM.md`, `WORK_STATE.md` and this log; replaced `LAST_WORK_REPORT.md`. `DOCUMENT_MAP.md` remains unchanged because all existing owners already cover these topics.
- No build or test was run for this documentation-only planning slice. All modified documents were re-read after commit and cross-references checked; no production readiness claim is made.

## 2027-01-01 — Clarify production startup and authority prerequisites

- Read back the first plan commit and corrected two ambiguities before handoff: the current JNI bootstrap does not initialize a Servlet container, so container readiness must be a separate future stage; TLS context preparation is a distinct phase after side-effect-free config parsing, not work performed by directive handlers.
- Rechecked RFC 9112 §§3.2–3.3: absolute-form routing uses the request-target authority and ignores Host for routing; HTTP/1.1 Host validation remains mandatory; CONNECT uses authority-form. Added these constraints and wildcard-listener certificate-coverage handling to the configuration plan.
- No source code changed and no tests were run for this documentation correction.

## 2027-01-01 — Implement the bounded listener and virtual-host configuration slice

- Re-ran MANDATORY STARTUP in order on UCRT64-dev: read WORKING_RULES, WORK_PROMPT.txt, DOCUMENT_MAP.md, WORK_STATE.md, live branch/HEAD/tree/branches/open PRs/CI, task-routed canonical owners, log/sanitizer.log, current configuration/core/test/build source and applicable naming/Markdown/evidence rules. Pre-slice HEAD was 668ecf4d61287723f4be055a35b4f6256d2bc290; no open PRs. The preceding documentation-only HEAD had completed exact-head workflow #1442 successfully. The connector exposed committed remote files only; local working-tree state was unavailable.
- Bounded upstream gap review inspected NGINX 1.30.4 ngx_conf_read_token(), ngx_conf_handler(), ngx_http_core_listen() and ngx_http_core_server_name(), plus Tomcat 11.0.25 AbstractEndpoint.bindWithCleanup()/init()/start()/stop()/destroy(), SSLHostConfig.setHostName()/addCertificate() and AbstractEndpoint.getSSLHostConfig()/checkSni(). NGINX's block/regex/wildcard configuration machinery was not copied; Tomcat's wildcard/default fallback was rejected for Ckarta's supplied-unknown-SNI policy. Exact pinned source URLs and limits are recorded in REFERENCE_SOURCES.md.
- Implemented flat explicit-ID directives for numeric IPv4/IPv6 listeners, backlog and per-listener max connections; listener-scoped default/named virtual hosts; DNS names; per-host certificate/key paths and client-auth/CA/CRL/depth. Added caps of 16 listeners, 64 virtual hosts and 16 names per host; normalized IDs and DNS names; parsed address bytes for duplicate endpoint rejection; rejected wildcard/unspecified/multicast/link-local endpoints, duplicate IDs/endpoints/names, missing defaults, nameless named hosts, incomplete cert/key and inconsistent client-auth fields. Legacy global TLS config and listener/vhost mode are mutually exclusive.
- Extended ck_config_t clone, transaction commit/rollback and destroy to include the listener/vhost arrays. Added main directive handlers. main() rejects this new mode before TLS context preparation or JVM/network startup until the per-host TLS context set and production listener owner exist. No socket/Winsock/OpenSSL/JVM side effect is performed by the new parser handlers.
- Expanded the existing config-load tests and added fixtures for IPv4/IPv6 parsing, equivalent IPv6 endpoint collision, malformed IPv6, missing default/name, duplicate case-insensitive names, per-host mTLS cross-field validation, legacy/per-host mode mixing, listener capacity, wildcard/port/name policy and rollback of previously committed listener/vhost arrays.
- Updated the listener/vhost grammar, endpoint limits and deferred TLS/HTTP identity gates in STARTUP_CONFIGURATION_RESEARCH.md; updated startup sequence in STARTUP_STATE_MACHINE.md, config candidates, security baseline, source review, build-test inventory, WORK_STATE, WORK_LOG and this handoff. DOCUMENT_MAP remains unchanged because ownership and task routing did not change.
- The new exact-head Windows UCRT64 build/test result is PENDING. Do not claim compilation, test success, TLS SAN coverage, SNI selection, production listeners or local MSYS2 verification.
- Next: resolve any exact-head UCRT64 compiler/test failures; then implement the separate immutable multi-host TLS context prepare/handshake slice.


## 2027-01-01 — Prepare per-virtual-host TLS contexts

- Re-ran MANDATORY STARTUP in order on UCRT64-dev: WORKING_RULES, WORK_PROMPT.txt, DOCUMENT_MAP.md, WORK_STATE.md, live branch/HEAD/tree/branches/PR/CI, task-routed canonical owners, log/sanitizer.log, current config/TLS/main/test/build source, and naming/Markdown/evidence rules. Pre-slice HEAD was e35fbace1765e8bc2a8395249e9d344f491e4488. No open PRs; connector access covered committed remote files only, not local working-tree status.
- Implemented ck_config_validate() as the shared cross-field validation entry point. Extended ck_tls_server_options_t to accept a bounded list of DNS names and validate every name independently against SAN dNSName. Added ck_tls_context_set_init()/destroy(): one SSL_CTX-backed server wrapper per virtual host; default host also requires a SAN iPAddress match for its listener endpoint; each context loads its host's client-auth CA/CRL/depth policy; partial preparation rolls back in reverse order; destroy is retryable while a contained server has an active session.
- main -t/-T now prepare and destroy the multi-host context set. A normal production invocation prepares the set then returns CKARTA_STARTUP_BLOCKED before JVM, Winsock, socket or listener startup. Added positive/negative config fixtures and regression tests for multiple DNS SANs, IPv4/IPv6 default IP SANs, per-host mTLS policy, DNS/IP SAN mismatch, rollback after a later host fails, retryable destroy with an active session, key redaction and production fail-closed behavior.
- Reviewed pinned OpenSSL 4.1.1 source tag (commit e6d19b7ea82019f3b12f1dc6c291e4d7bda36e39): SSL_set_SSL_CTX() does not update per-SSL verify mode/callback/depth; SSL_set_verify() does not clear a callback when passed NULL; ClientHello callback runs before server version selection and built-in SNI extension parsing; TLS 1.2 SNI is session-associated while TLS 1.3 uses handshake SNI. Added source paths and a bounded ClientHello/SNI design plan to REFERENCE_SOURCES.md and STARTUP_CONFIGURATION_RESEARCH.md. NGINX's selected-host verify/depth/options handling and CVE-2026-120967 are treated as regression-pattern evidence, not proof of a Ckarta vulnerability.
- Workflow evidence: #1444 / ID 53115612385 passed UCRT64 Debug/Release/clean; its CLANG64 job did not yet include the new context-set test. Updated the CLANG64 sanitizer script; #1445 / ID 53115841729 passed both UCRT64 and CLANG64, with tls-context-set executed under ASan/UBSan and tests=25 (24 native C + one JNI integration). Strengthened the DNS negative test so the first name matches and the second fails, and added the production fail-closed CLI test; exact-head #1446 / ID 53116109437 passed both jobs. Its UCRT64 log contains CKARTA_TLS_CONTEXT_SET_PRODUCTION_BLOCKED_OK, CKARTA_TLS_CONTEXT_SET_CONFIG_TESTS_OK and CKARTA_TLS_CONTEXT_SET_TEST_OK; CLANG64 records tests=25.
- The checked-in log/sanitizer.log remains an older manual CLANG64 run (23 native C tests plus one JNI integration); it was read before work and was not rewritten to pretend the remote workflow was a local run. No local UCRT64/CLANG64 execution, fuzz campaign, TSan, Servlet TCK or benchmark is claimed.
- Updated STARTUP_CONFIGURATION_RESEARCH, STARTUP_STATE_MACHINE, SECURITY_BASELINE, CORE_CONFIGURATION_CANDIDATES, REFERENCE_SOURCES, BUILD_SYSTEM, WORK_STATE, this log and LAST_WORK_REPORT. DOCUMENT_MAP remains unchanged because the existing canonical owners and task routing remain correct. All changed documents are read back after commit; exact-head source/test verification is #1446.
- Remaining work is not production-ready: ClientHello SNI selection, explicit per-SSL verification policy application, set-level session/configuration lifetime pinning, host-bound resumption policy, HTTP authority binding, production process/listener owner and stage-aware rollback remain pending.


## 2027-01-01 — Documentation commit verification

- Documentation commit 6eecb816f9b29fc55235834171541b5c5503a01d passed exact-head workflow #1447 / ID 53116507779. Both UCRT64 Debug/Release/clean and CLANG64 ASan/UBSan succeeded. This was a documentation-only commit; the source/test baseline remains the #1446-verified commit a365a17737d2fd0b66baaf41aa11dd66eecdb0f6.

## 2027-01-01 — Listener-scoped TLS ClientHello SNI selection

- Added an owner-aware TLS session constructor and selected-host state. A session retains its original server reservation while the set-level owner pin protects all host wrappers, the fixed-size listener/vhost routing snapshot and callback arguments until SSL/BIO retirement. Set-owned server contexts reject direct destruction and low-level direct session construction; the context set is the sole retirement owner.
- Added an early OpenSSL ClientHello callback to every prepared host context. The parser checks raw extension/list/entry bounds, unique name types, ASCII A-label hostname syntax, embedded NUL, and exact listener-scoped lookup. Absent SNI selects only that listener's explicit default; malformed, unsupported-only or unknown supplied SNI fails with a fatal alert.
- After SSL_CTX selection, the TLS engine applies the selected verify parameters, mode, stable non-NULL verification callback, depth and SSL options. The selected SSL_CTX remains the source of the host's trust/CRL store and acceptable-CA list. Session cache/tickets remain disabled.
- Extended the existing tls-engine executable with TLS 1.2/1.3, no-SNI default, case-insensitive exact selection, valid/revoked mTLS, one-byte fragmented TLS 1.3 input, unknown SNI, cross-listener isolation and set-pin/destroy regressions. Updated both UCRT64 and CLANG64 build scripts to link the context-set and config sources into that executable. The executable count remains 24 native C plus one JNI integration test.
- Bounded upstream review: RFC 6066 §3 supports the wire/hostname constraints and permits either fatal reject or continue for an unknown name; Ckarta chooses fatal. OpenSSL 4.1 source/docs support early ClientHello selection, SSL-level verification parameter transfer and context CA-list fallback. Pinned NGINX 1.30.4 applies selected verify/callback/depth/options; pinned Tomcat 11.0.25 lowercases names and unbinds after bind failure. These are reference observations, not evidence of equivalent Ckarta vulnerabilities.
- No source changes were committed to production listener/main; HTTP authority co-binding and stage-aware production startup rollback remain gates. No local UCRT64/CLANG64 run, fuzz, TSan, Servlet TCK or benchmark is claimed. Exact-head CI for the new source/test commit is pending at this work-log snapshot.

## 2027-01-01 — SNI slice exact-head CI verification

- Source/test commit `69e51360405532a0f83b55a979caec81c830e7e3` passed exact-head workflow #1452 / ID 53128778803. UCRT64/OpenJDK 21 environment verification, Debug build/test, Release build, clean and post-job cleanup all succeeded; the log includes `CKARTA_TLS_SNI_SELECTION_POLICY_OK`, `CKARTA_TLS_ENGINE_TEST_OK`, `CKARTA_TLS_CONTEXT_SET_TEST_OK` and two `CKARTA_BUILD_OK` markers.
- CLANG64 sanitizer job passed toolchain verification, ASan/UBSan native tests (24 standalone C plus one JNI integration executable, tests=25) and cleanup. Its log includes the SNI/TLS/context-set success markers and `CKARTA_CLANG64_ASAN_UBSAN_OK`.
- No local MSYS2 run is claimed. The manually checked-in `log/sanitizer.log` remains older than this slice. Production listener, HTTP authority binding, resumption policy, startup rollback, fuzz, TSan, Servlet TCK and benchmarks remain pending.


## 2027-01-01 — Bind IOCP TLS transports to listener-scoped context sets

- Re-ran the relevant MANDATORY STARTUP sequence on `UCRT64-dev`: reviewed root rules, startup prompt, document map/current state, live branch/tree/PR/CI, canonical connection/HTTP/security/build/evidence owners, the older recorded sanitizer log, and the current source/test/build files. Pre-slice HEAD was `0107d5a598137d13106ee7d0bb89032b9f0ac8a4`; the exact-head workflow baseline passed as run 53133201314. No open PRs. GitHub connector access exposed committed files; no local working-tree or local MSYS2 execution was available in this environment.
- Bounded upstream gap review used the pinned NGINX 1.30.4 and Tomcat 11.0.25 source paths already recorded in `REFERENCE_SOURCES.md`. NGINX's request-line parser and HTTP request processing preserve the absolute-form request-target authority, while RFC 9112 §§3.2–3.3 requires Host validation but ignores Host for absolute-form routing; Tomcat's `Http11Processor.prepareRequest()` comparison behavior is not copied as a Ckarta routing rule. The NGINX SNI/client-certificate advisory/fix remains a synchronous-versus-asynchronous selected-policy regression prompt, not evidence of Ckarta exposure. Tomcat's endpoint bind cleanup reinforces reverse-order resource rollback. No Java/JNI/JVM implementation changed, so an OpenJDK source trace was not applicable.
- Added `ck_tls_session_get_virtual_host_index()`, which returns the selected index only for a successful, non-failed context-set-owned handshake and serializes access with the session lock.
- Refactored IOCP TLS transport initialization around one session-initializer path while preserving the legacy single-server API. Added listener-aware handle and transferred-lease APIs that call `ck_tls_session_init_for_listener()`; they keep the set owner pin through SSL/BIO teardown. The listener index is an explicit AcceptEx-dispatcher association supplied by the caller, not inferred from the SOCKET or client input. Lease ownership still transfers only on successful initialization.
- Expanded the existing `iocp-tls-transport` loopback to build a three-host context set (IP-SAN default, `localhost`, and `www.example.com` wildcard DNS host). It checks TLS 1.2 localhost SNI → index 1; TLS 1.3 absent-SNI IPv4 and IPv6 → default index 0; and TLS 1.3 www.example.com SNI → index 2. It validates the presented leaf DNS/IP SAN and proves context-set destruction is busy while the transport session pin exists, then succeeds after transport teardown. Added the context-set/config sources to this test's UCRT64 and CLANG64 build commands; executable count is unchanged.
- No production `main()`, listener admission, HTTP authority comparison, request routing, or startup rollback was changed. Production remains fail-closed. HTTP binding must still define normalization/port semantics for origin/asterisk, absolute-form and CONNECT; the request parser's authority span remains borrowed. Session resumption/tickets remain disabled.
- Source/test commit `ae6a80ad1fa89e97218781348049b1a93f71e891` was pushed. Exact-head workflow run 53133981309 was pending when this entry was written; do not claim its UCRT64 or CLANG64 jobs passed yet. No local UCRT64/CLANG64 test, fuzz, TSan, Servlet TCK or benchmark is claimed.
- Updated `CONNECTION_OWNERSHIP.md`, `BUILD_SYSTEM.md`, `WORK_STATE.md`, this log and `LAST_WORK_REPORT.md`. `DOCUMENT_MAP.md` remains unchanged because the canonical ownership and task routing did not change. Code/test/docs are in the same source/test commit; final verification details will be added only after exact-head CI.


## 2027-01-01 — Correct TLS session initializer argument order

- Exact-head workflow #1455 / ID 53133981309 failed in both UCRT64 and CLANG64 before tests. The compiler reported incompatible argument types at the wrapper call to `ck_tls_session_init_for_listener()`: the implementation passed `session, context_set, listener_index`, while the declared API is `context_set, listener_index, session`.
- Corrected the call to the declared argument order in `c/net/ck_iocp_tls_transport.c`. Also aligned the continuation indentation in the CLANG64 test source list; this was formatting only and not the failure cause.
- Corrected source commit: `06ef81a511ab1f7e4846675629069101354483bb`. Exact-head workflow for this commit is pending. The later docs-only run #1456 still targets the previous source commit and cannot verify this fix.


## 2027-01-01 — Link context-set dependencies in all IOCP TLS test targets

- Exact-head workflow #1457 / ID 53134250824 reached link stage in both UCRT64 and CLANG64, then failed with undefined symbol `ck_tls_session_init_for_listener`. Source inspection showed the `iocp-network-shutdown` test target also compiles `c/net/ck_iocp_tls_transport.c`, but its source list omitted `c/tls/ck_tls_context_set.c` and `c/config/ck_config.c`; the dedicated `iocp-tls-transport` target already included them, and the product source list already contained them.
- Added both dependencies to the `iocp-network-shutdown` test target in `scripts/build.sh` and `scripts/build-clang64-sanitizers.sh`. No product source or runtime behavior changed in this correction.
- Build-source commit: `8f1bc16731f527a9cf5622935206cb3e3a64ad19`. Exact-head workflow #1459 / ID 53134554919 is pending. Earlier failures remain recorded: #1455 was the argument-order compile failure; #1457 was the missing link dependency. Docs-only #1456/#1458 ran against older failing source commits.


## 2027-01-01 — Correct build-script continuation for shared TLS dependencies

- Exact-head workflow #1459 / ID 53134554919 failed in both toolchains after the dependency list was added: CLANG64 reported `CKARTA_SANITIZER_ERROR=missing source for iocp-network-shutdown: \\`, while UCRT64's linker reported `cannot find \\`. Reading the committed scripts showed the inserted continuation contained two literal backslashes, so the command boundary was not escaped as intended.
- Rewrote the continuation line to contain one literal backslash in both `scripts/build.sh` and `scripts/build-clang64-sanitizers.sh`. Re-read both remote files and confirmed the following `ck_tls_context_set.c` / `ck_config.c` line is now part of the same `compile_test` invocation.
- Build-script commit: `1e7bcc865eadcd070f976c455c0cf2afecfab06c`. Exact-head workflow #1461 / ID 53134784170 is pending; #1459 remains a recorded failure and must not be described as passing.


## 2027-01-01 — Replace deprecated DNS SAN test helper

- Exact-head workflow #1461 / ID 53134784170 failed in both UCRT64 and CLANG64 when the new loopback test called `X509_check_host()`; OpenSSL 4.1 marks the API deprecated and the build uses `-Werror`.
- Replaced the helper with a temporary leaf-only `X509_STORE`/`X509_STORE_CTX`, configured `X509_VERIFY_PARAM_set1_host()` with the project's strict host flags, enabled `X509_V_FLAG_PARTIAL_CHAIN`, and called `X509_verify_cert()`. This mirrors the already established TLS engine preflight technique and deliberately does not assert issuer-chain trust.
- Test commit: `619d316b48ac651277de5636ff505293fc7be76c`. Exact-head workflow #1463 / ID 53135052567 is pending. No warning suppression or deprecation exemption was added.


## 2027-01-01 — Verify listener-scoped IOCP TLS transport slice

- Exact-head workflow #1463 / ID 53135052567 passed for source/test commit `619d316b48ac651277de5636ff505293fc7be76c`.
- UCRT64/OpenJDK 21 passed environment verification, Debug build/test, Release build, generated-build cleanup and post-job cleanup. The Debug log contains `CKARTA_IOCP_TLS_TRANSPORT_VHOST_BINDING_OK`, `CKARTA_IOCP_TLS_TRANSPORT_LOOPBACK_OK`, `CKARTA_TLS_ENGINE_TEST_OK`, `CKARTA_TLS_CONTEXT_SET_TEST_OK`, `CKARTA_BUILD_OK mode=debug` and the Release `CKARTA_BUILD_OK mode=release`.
- CLANG64 passed toolchain verification and the ASan/UBSan native test suite. The log contains the vhost/loopback markers and `CKARTA_CLANG64_ASAN_UBSAN_OK target=x86_64-w64-windows-gnu tests=25`. The loopback cases run within the existing transport test executable; the sanitizer executable count remains 25 (24 standalone C plus one JNI integration).
- This is GitHub Actions evidence, not a local MSYS2 execution. The manually checked-in sanitizer log was not used as evidence. Fuzz, TSan, Servlet TCK, startup integration, HTTP authority binding and benchmarks remain unverified/pending.

## 2027-01-01 — Bind HTTP request authority to the TLS-selected virtual host

- Executed the applicable MANDATORY STARTUP sequence on UCRT64-dev: root WORKING_RULES, WORK_PROMPT.txt, DOCUMENT_MAP.md, WORK_STATE.md, live branch/HEAD/tree/branches/open PRs/CI, task-routed HTTP/security/connection/error/build/evidence owners, compile/sanitizer logs, and relevant source/test/build/style rules. Pre-slice HEAD was 3d1bbfceefa1b88d0ce5450d8826eb805c34c191; there were no open PRs. Pre-slice workflow #1466 / ID 53137778885 succeeded on that logs-only HEAD; the source/test baseline 619d316b48ac651277de5636ff505293fc7be76c had passed #1463 in both jobs. The repository connector exposes committed files and Git operations, not a local MSYS2 working tree.
- Added c/http/ck_http_tls_authority.[ch]. It validates that the TLS session is owned by the supplied context set and that its handshake-selected host is available; maps the request's parser-selected authority source to the selected host/listener; compares DNS names after lowercase/A-label and unreserved percent normalization; compares IPv4/IPv6 literals by InetPtonA address bytes; and compares the normalized authority port with the listener port. It retains no parser span.
- The contract follows RFC 9112 absolute-form and CONNECT distinctions, RFC 9110 HTTPS default-port/421 semantics and RFC 3986 unreserved percent normalization. An origin/asterisk request uses Host; absolute-form uses request-target authority and requires HTTPS on this TLS path; empty/omitted port is 443; explicit port must equal the listener; port zero is syntactically valid but cannot match a configured listener. CONNECT is not a supported tunnel operation and returns 501. Malformed authority returns 400, a scheme/host/port mismatch returns 421, and an invalid session is an internal fail-closed result.
- Extended the existing real Winsock/IOCP/TLS transport loopback: each case parses the exact decrypted request buffer while it remains live and invokes the validator before that buffer expires. Additional parser cases test OPTIONS asterisk-form, absolute-form Host mismatch, uppercase/percent-encoded DNS, expanded IPv6 equality, no/empty/leading-zero/zero port, wrong host/port, out-of-range port, non-HTTPS absolute scheme, CONNECT, valid-but-unsupported IPvFuture, and foreign context-set ownership. No test executable was added.
- Updated both UCRT64 and CLANG64 test compile commands and the product source list with the new C source. Updated HTTP framing, security, connection ownership, IOCP, error mapping, build inventory, source routing, working-tree, reference-source, state, log and handoff documents. DOCUMENT_MAP now routes HTTP/SNI authority-binding work to the exact canonical owners.
- Bounded source review used the pinned NGINX 1.30.4 request-line/HTTP virtual-server functions and Tomcat 11.0.25 Http11InputBuffer/Http11Processor paths. Tomcat's Host comparison for absolute-form was explicitly not adopted because RFC 9112 directs an origin server to use request-target authority. No Java/JNI/JVM changes were made.
- Source/test/docs commit verification is pending exact-head UCRT64 and CLANG64 workflows. No local build/test, fuzzing, TSan, Servlet TCK or benchmark is claimed. Production main() still fails closed; the new validator has no production caller yet.

## 2027-01-01 — Verify HTTP authority binding and plan the TLS/HTTP owner bridge

- Final source/test HEAD 81a537e8648de58b97fd4de171673ab4104ca354 passed exact-head GitHub Actions workflow #1468 / ID 53140515276: both ucrt64-openjdk-21 and clang64-asan-ubsan jobs completed successfully. UCRT64/JDK 21 passed environment verification, Debug build/test, Release build and generated-build cleanup; its decoded job log contains CKARTA_HTTP_TLS_AUTHORITY_BINDING_OK, CKARTA_IOCP_TLS_TRANSPORT_VHOST_BINDING_OK, and Debug/Release CKARTA_BUILD_OK. CLANG64 passed the instrumented native suite and emitted both HTTP/TLS markers and CKARTA_CLANG64_ASAN_UBSAN_OK target=x86_64-w64-windows-gnu tests=25. Exact run: https://github.com/einekuhmachtmuh/Ckarta/actions/runs/53140515276.
- This is hosted Windows CI evidence. No local MSYS2 UCRT64/CLANG64 build was run; no fuzz campaign, TSan, Servlet 6.1 TCK or benchmark is claimed. The manually checked-in log/sanitizer.log was not used as evidence.
- Reviewed the actual request/transport owners before selecting the next slice. ck_net_iocp_connection_consumer_entry owns a plain ck_net_http_input_t and posts raw WSARecv; it has no TLS session or context-set. ck_net_iocp_tls_transport_t owns the connection lease, its single native completion handler, TLS session, encrypted staging, decrypted-plaintext ring and plaintext event; it independently posts the encrypted socket I/O. Its read_plaintext() copies bytes from that ring.
- ck_net_iocp_connection_consumer_take_next() transfers a queued lease without creating the plain HTTP input slot or posting the first WSARecv. Therefore the next integration must add one TLS-aware HTTP request owner that takes this lease, initializes the listener-aware TLS transport, feeds copied plaintext through a bounded staging/FIFO into ck_http_input_t, preserves pipelined bytes and body spans until acknowledgement, and calls the authority validator before request dispatch. Do not combine both existing input paths on one socket or install a second WSARecv/completion handler.
- The current network shutdown owner tracks TLS transports but cannot, by itself, prove that external HTTP parser/body borrowers have quiesced. The integration slice must register/track the combined protocol owner or extend shutdown ordering so request APIs/body borrowers drain before transport/session destruction and registry retirement. This ownership design is now recorded in CONNECTION_OWNERSHIP.md, WORK_STATE.md, DOCUMENT_MAP.md and LAST_WORK_REPORT.md.


## 2027-01-01 — Preserve AcceptEx listener identity across queued lease transfer

- Executed the applicable MANDATORY STARTUP sequence on UCRT64-dev. Pre-change HEAD was `5d935dfb97e71cfd9ef726ec9f078ce778ab098a`; the recursive tree was complete, only UCRT64-dev was present among the relevant UCRT64 branches, and there were no open PRs. Baseline workflow #1470 / ID 53143258027 subsequently completed successfully on that exact HEAD. Read the current connection/TLS/HTTP/shutdown ownership, framing/security/error/build/evidence rules, the prior sanitizer log and the actual source/test call paths before choosing this slice.
- Added an immutable `listener_index` value to each accepted connection. An AcceptEx dispatcher may set its route index only while READY; `start()` freezes it. The dispatcher stamps that index after connection initialization and before registry publication, so the index follows the exact accepted listener route rather than being inferred from a socket address, SNI or Host.
- Added `ck_net_iocp_connection_consumer_take_next_for_listener()`, which transfers the queued handle and registry lease together with the connection's listener index. The existing `take_next()` remains as a compatibility wrapper for callers that discard listener provenance; listener-aware TLS owners must use the new API and range-check its result against the exact context-set listener ordering before TLS initialization.
- Extended the existing accept-dispatch, connection-consumer and shared completion-router tests. They cover pre-start index assignment, rejection of mutation after start, value propagation through registry publication, explicit 0/1 values across IPv4/IPv6 listeners, and listener-index transfer with a lease without starting plain HTTP input or posting WSARecv. No new test executable or build-script source-list entry was needed.
- Updated the canonical `CONNECTION_OWNERSHIP.md` with the accept-route identity contract and a concrete next-owner design for TLS-decrypted plaintext staging, parser/body-span borrowing, authority validation and borrower-aware shutdown. Updated `WORK_STATE.md` to distinguish this completed provenance prerequisite from the still-unimplemented combined TLS/HTTP request owner, and `BUILD_SYSTEM.md` to extend the existing three native-test inventory entries without adding targets or source-list commands. `DOCUMENT_MAP.md` is unchanged because the implementation and next-task routing remain owned by the existing CONNECTION_OWNERSHIP entry; no new canonical document or ownership boundary was introduced.
- Bounded upstream review used pinned NGINX 1.30.4 request/SNI/virtual-server functions and Tomcat 11.0.25 request-input/keep-alive reset paths already recorded in `REFERENCE_SOURCES.md`. The design does not copy upstream behavior over RFC 9112; it only carries a server-assigned route value. No Java/JNI/JVM or HTTP parsing/framing behavior changed.
- Exact-head UCRT64 and CLANG64 verification for this source/test/docs commit is pending. The GitHub connector does not expose a local MSYS2 working tree or shell, so no local build/test is claimed. Fuzzing, TSan, Servlet 6.1 TCK and benchmarks remain unclaimed.

- Follow-up documentation review consolidated the TLS-decrypted HTTP request-owner design into one canonical section in `CONNECTION_OWNERSHIP.md`, retaining the distinct plain/TLS ingress boundaries, exact listener-index handoff, parser/body borrower lifetime, authority check, retryable shutdown order and acceptance gates. The new API's return contract was moved into its declaration comment.


## 2027-01-01 — Implement the TLS-decrypted HTTP/1.1 ingress owner

- Executed the applicable MANDATORY STARTUP sequence on `UCRT64-dev`: root `WORKING_RULES`, `docs/WORK_PROMPT.txt`, `docs/DOCUMENT_MAP.md`, `docs/WORK_STATE.md`, live branch/HEAD/tree/branch/open-PR/CI checks, canonical connection/HTTP/security/error/build/thread/evidence owners, prior build/sanitizer logs, relevant source/tests/build scripts, and Markdown/naming rules. Pre-change HEAD was `6c09dbaa603a9b168e74601c01fe1765979212ae`; the tree was complete, the branch was unprotected, and there were no open PRs. Workflow #1474 / ID 53149328649 for that pre-change HEAD was still in progress at inspection time; it is not evidence for this slice.
- Added `c/net/ck_iocp_tls_http_ingress.[ch]`. The owner takes the handle/lease/listener-index tuple from `ck_net_iocp_connection_consumer_take_next_for_listener()`, range-checks listener provenance against the supplied context set, initializes the listener-aware TLS transport with the moved lease, and retains an initialized rollback owner after any post-handoff failure.
- Added a fixed 64 KiB staging bridge from copied TLS plaintext to `ck_http_input_t`. Parser-consumed bytes are the only bytes compacted; BODY spans remain borrowed until explicit acknowledgement; chunked-framing consumption is included in the input layer's acknowledgement count; and pipeline leftovers survive body acknowledgement and `next_request()`. TLS-selected authority is validated before the request-header event is exposed. Parser/authority status values remain component events, not durable `ck_error_t` or serialized responses.
- The owner distinguishes empty peer `close_notify` from incomplete HTTP input by calling `ck_http_input_eof()` only after TLS plaintext is drained. Raw TCP EOF without `close_notify` remains a TLS transport failure. Shutdown is retryable, refuses outstanding request/body borrows, and drains the TLS transport before releasing the lease and retiring/destroying the registry connection.
- Reworked the existing `iocp-tls-transport` loopback to pass the actual queued lease into the new owner. The test covers fragmented Host header, Content-Length, chunked body with trailers whose data-terminating CR/LF is split across TLS plaintext deliveries, three pipelined requests, a split Content-Length body, 421 rejection before request exposure, incomplete-header close_notify → 400, borrowed-body shutdown BUSY/release and final teardown. Success markers identify authority rejection-before-exposure, split Content-Length acknowledgement, chunk-data CR/LF split, incomplete close_notify EOF, borrowed shutdown and owner completion. No new test executable was added.
- Added the new source to the UCRT64 product source list and both UCRT64/CLANG64 `iocp-tls-transport` compile commands; the CLANG64 sanitizer executable count remains 25.
- Updated `CONNECTION_OWNERSHIP.md`, `HTTP_FRAMING_POLICY.md`, `SECURITY_BASELINE.md`, `ERROR_STATE_MATRIX.md`, `THREAD_MODEL.md`, `BUILD_SYSTEM.md`, `REFERENCE_SOURCES.md`, `WORK_STATE.md` and this log. `DOCUMENT_MAP.md` remains unchanged because the existing canonical routing rows already cover these source and contract owners.
- Bounded source review used pinned NGINX 1.30.4 `ngx_http_process_request_line()`, `ngx_http_process_request_headers()`, `ngx_http_read_client_request_body()` and request-body filters/pipelined-header preservation, plus Tomcat 11.0.25 `Http11InputBuffer.fill()`, `parseRequestLine()`, `parseHeaders()`, `endRequest()` and `available()`. The design adopts only buffer/lifecycle invariants, not upstream code or platform APIs. No Java/JNI/JVM source behavior changed, so OpenJDK review was not in scope under PROJECT_CONTRACTS.md §21.2.
- Static source/document cross-read completed: the seven header declarations match their C definitions; source/header/test delimiters balance; authority validation precedes request exposure; body acknowledgement is the only BODY-span release/compaction path; shutdown checks outstanding borrows; the UCRT64 product/test source lists and CLANG64 test target each contain the new source once; and the sanitizer executable count remains 25. These are static checks, not compilation or runtime-test results. The GitHub connector does not provide a local MSYS2 shell or local working tree, so no local UCRT64/CLANG64 test execution is claimed. Exact-head Windows CI for this new source/test/docs commit is pending. Fuzzing, TSan, Servlet 6.1 TCK and benchmarks are not claimed.



## 2027-01-01 — Correct chunk-tail regression literal and record production policy gates

- Exact-head workflow #1475 for `cafb38a2520dd33e910a404e08397a8ede27821b` built the CLANG64 sanitizer test suite and reached the new `iocp-tls-transport` loopback, then failed at `tests/net/ck_iocp_tls_transport_test.c:699`: the second `strstr()` needle had one extra C escape level and searched for literal backslashes rather than CR/LF. The failure was in test data positioning, not a compiler diagnostic or sanitizer finding.
- Corrected the second needle to match the first exact C literal, `"\\n0\\r\\nX-Test: value"` at source-text level (one C escape before each control character), and checked both occurrences are identical. A rerun is required; no pass is claimed from the first attempt.
- Expanded the pinned upstream review for timeout ownership: NGINX 1.30.4 request/handshake wait and keep-alive handling in `ngx_http_request.c`, plus `client_body_timeout` timer arm/cancel in `ngx_http_request_body.c`; Tomcat 11.0.25 `AbstractProtocol` connection/keep-alive timeout contracts and `Http11Processor` upload-timeout application.
- Recorded the missing production gates in CONNECTION_OWNERSHIP, HTTP_FRAMING_POLICY and SECURITY_BASELINE: this component has no timer/deadline owner or aggregate body quota; 64 KiB staging bounds only transient per-connection plaintext. Production must enforce handshake/header/body-progress/body-idle/keep-alive deadlines, declared and cumulative decoded body limits, global resource budgets, downstream acknowledgement backpressure, and HTTP connection reuse semantics.
- Updated REFERENCE_SOURCES with the pinned timeout review and WORK_STATE next-slice plan. DOCUMENT_MAP remains unchanged because these additions remain within existing canonical owners.


## 2027-01-01 — Exact-head Windows CI result for TLS/HTTP ingress owner

- The first implementation HEAD `cafb38a2520dd33e910a404e08397a8ede27821b` failed exact-head workflow #1475 / ID 53152245929 on both CLANG64 and UCRT64 at `tests/net/ck_iocp_tls_transport_test.c:699`: the second chunk-tail `strstr()` needle was double escaped. Both jobs compiled the new target and reached the loopback; this was a test assertion failure, not an ASan/UBSan diagnostic or product compile error.
- Follow-up commit `5da7ae3a8b5756197b8e983d4b6333c01a05ee15` corrected the literal to match the first chunk-tail search and added the caller-owned handshake/header/body/keep-alive timeout, request body quota, global budget, backpressure and connection-reuse boundaries to the existing canonical documents.
- Exact-head workflow #1476 / ID 53152760122 passed with conclusion `success` on 2027-01-01. UCRT64/OpenJDK 21 passed environment verification, Debug build/test, Release build, clean and post-job cleanup. Debug and Release each emitted `CKARTA_BUILD_OK`; the TLS loopback emitted the chunk-CRLF-split, authority-reject-before-exposure, fragmented-body-ack, close_notify-incomplete-400, borrowed-shutdown and owner-complete markers.
- CLANG64 `clang64-asan-ubsan` passed its complete test step and emitted `CKARTA_CLANG64_ASAN_UBSAN_OK target=x86_64-w64-windows-gnu tests=25`. The new ingress test remains inside the existing `iocp-tls-transport` executable; total sanitizer executable count remains 25.
- This is hosted exact-head Windows CI, not a local MSYS2 run. No fuzz campaign, TSan run, Servlet 6.1 TCK run or reproducible workload benchmark is claimed.


## 2027-01-01 — Register TLS/HTTP protocol owners in process shutdown

- Added `ck_net_iocp_network_shutdown_register_tls_http_ingress()` and a bounded protocol-owner table sized to registry capacity. Registration validates the embedded TLS transport's active lease, registry handle, runtime and completion-handler identity; duplicate registration across protocol and generic TLS owner tables is rejected.
- The shutdown state machine now drains registered TLS/HTTP owners after ACCEPT/dispatcher drain and before generic TLS transports or the ordinary consumer queue. Owner shutdown closes protocol admission; `ERROR_BUSY` preserves request/body borrows for explicit release/acknowledgement, and retries keep IOCP workers alive until TLS cancellation callbacks, lease release and registry connection retirement finish.
- Extended `iocp-network-shutdown` with a TLS/HTTP owner whose request borrow blocks the first drain attempt, then is released before transport cancellation and connection retirement. Updated UCRT64 and CLANG64 test link inputs for the ingress and authority-validator sources.
- Updated CONNECTION_OWNERSHIP, EVENT_BACKEND, THREAD_MODEL, BUILD_SYSTEM, WORK_STATE and this handoff. DOCUMENT_MAP remains unchanged because all responsibilities remain within its existing canonical owners.
- Source/test/build-script commits were written to `UCRT64-dev`; exact-head Windows CI has not yet been confirmed. No local MSYS2 UCRT64/CLANG64 build or runtime test is claimed. The checked-in `log/sanitizer.log` is prior-slice evidence and is not verification for this change.
- No fuzz campaign, TSan/concurrency diagnostic, Servlet 6.1 TCK, clean-machine deployment or reproducible benchmark is claimed.

## 2027-01-02 — Verify protocol-owner shutdown and define the next event-owner slice

- Completed MANDATORY STARTUP against UCRT64-dev: read root WORKING_RULES, WORK_PROMPT, DOCUMENT_MAP and WORK_STATE; routed through the existing connection/HTTP/security/thread/event/build/evidence owners; read the previous log/sanitizer.log; inspected the TLS/HTTP ingress and transport headers/sources, HTTP input/parser/chunked contracts, relevant tests and build scripts. The branch head was resolved by fetching ref UCRT64-dev: 8be0006fbf6caaa6f12419369778c1bbc01f481e. Branch comparison against 5da7ae3a8b5756197b8e983d4b6333c01a05ee15 reported 16 commits ahead and zero behind. No open PRs were returned. The connector does not expose a recursive repository-tree/working-tree listing; no claim is made about an unobserved local tree.
- Exact-head workflow #1492 / ID 53205615323 passed on HEAD 8be0006fbf6caaa6f12419369778c1bbc01f481e. UCRT64/OpenJDK 21 environment verification, Debug build/test, Release build and clean succeeded. Logs include CKARTA_IOCP_NETWORK_SHUTDOWN_TLS_HTTP_PROTOCOL_OWNER_DRAIN_OK, CKARTA_IOCP_TLS_HTTP_INGRESS_OWNER_OK, and both CKARTA_BUILD_OK markers. CLANG64 ASan/UBSan passed with tests=25. This is hosted Windows CI; no local MSYS2 execution is claimed. The updated compile/sanitizer logs were read and their protocol-owner marker confirmed.
- The existing TLS plaintext event is a borrowed manual-reset event set for queued plaintext or terminal transport state and reset when the ring empties under the transport lock. The HTTP owner remains externally serialized; next_event() drains before NEED_INPUT and the caller must wait without owner/transport/connection/registry locks, then re-enter the drain path. A wake is not a completion count.
- The next production event-owner slice requires more policy design before source changes: public timeout/body/memory values are still only candidates, and the current shutdown coordinator is process-wide rather than per-connection. A timeout must not run the global drain for one connection or destroy an owner while the coordinator retains its pointer. Recorded the event/wait contract, phase deadlines, body accounting, global memory reservation, backpressure, response-drain-aware reuse, unresolved policy values, cancellation ownership issue and regression matrix in CONNECTION_OWNERSHIP.md; cross-referenced the HTTP, security, thread and event owners. Updated WORK_STATE, including the corrected exact-head CI status. DOCUMENT_MAP remains unchanged because no document ownership or routing changed.
- This slice is documentation/design only. No source implementation or new tests were added. No local UCRT64/CLANG64 build, fuzzing, TSan, Servlet 6.1 TCK, clean-machine deployment or benchmark is claimed.


## 2027-01-02 — Refine deadline/backpressure and coordinator ownership findings

- Read the exact network-shutdown public header and implementation. Registration stores a raw TLS/HTTP ingress pointer in the process coordinator's protocol-owner table; there is no per-owner unregister/drain API, and the table is released only after process-wide shutdown completes. This confirms that per-connection timeout handling cannot safely destroy a registered owner or call the global coordinator as a per-connection operation.
- Refined the event-owner plan: peer body-idle timing is active only while waiting for peer bytes and is suspended while a BODY span is borrowed under server-side backpressure. Whether a separate body-total deadline counts downstream processing time remains an explicit policy decision. Added separate body-total/body-idle candidates to CORE_CONFIGURATION_CANDIDATES.md; no defaults or public directives were committed.


## 2027-01-02 — Refresh UCRT64-dev head and resolve the coordinator ownership design

- Re-read the mandatory startup documents and routed connection/HTTP/security/thread/event/build/evidence owners. Read the checked-in sanitizer log, then inspected exact-head coordinator/ingress sources and tests, the recursive Git tree, branch refs, open PRs and exact-head CI.
- Live `UCRT64-dev` HEAD is `697c704278080272869397e6ef9c89fdcfc068fe`; recursive tree contains 292 entries. Compared with the prior recorded HEAD `8be0006fbf6caaa6f12419369778c1bbc01f481e`, it is 13 commits ahead and 0 behind, with documentation-only changes. No open PR was returned. No local working-tree state is exposed by the GitHub integration.
- Exact-head workflow #1505 / ID 53221646264 passed: UCRT64/OpenJDK 21 environment, Debug build/test, Release build, clean and post-job cleanup; CLANG64 ASan/UBSan completed 25 instrumented test executables. The CI logs include protocol-owner/ingress markers and Debug/Release `CKARTA_BUILD_OK`. This is hosted Windows CI, not a local MSYS2 run. The checked-in `log/sanitizer.log` predates #1505 and was not treated as its evidence.
- Inspected the current coordinator: `active_calls` serializes register/run/destroy; protocol-owner entries retain raw ingress pointers; ingress shutdown zeroes the owner; and there is no per-owner unregister. Added a concrete proposed unregister/retirement contract to CONNECTION_OWNERSHIP.md, including BUSY/retry semantics, safe pointer clearing, slot reuse, run/unregister ordering and regression requirements. No source/API implementation is claimed.
- Completed the bounded pinned upstream review of Nginx request/body/TLS event paths and Tomcat HTTP input/processor/endpoint lifecycle paths. Reviewed the official Nginx advisory index for body-discard lifetime, TLS 1.3 body progress, TLS keep-alive and session-ticket regression prompts; no Ckarta vulnerability or equivalence is inferred. No Java/JNI/JVM behavior changed, so no HotSpot trace was required.
- Timeout durations/ranges, body-total behavior under server-side backpressure, request-body ceiling, global memory budget and public configuration defaults remain unresolved; no values were invented. Updated WORK_STATE and this handoff. DOCUMENT_MAP remains unchanged because ownership/routing did not change.
- No source or test files changed in this slice. No local UCRT64/CLANG64 build, fuzz campaign, TSan, Servlet 6.1 TCK, clean-machine deployment or benchmark is claimed.


## 2027-01-02 — Implement coordinator per-owner unregister and table-slot reuse

- Re-established the live UCRT64-dev baseline at task-start HEAD `9f299625d286b51a650a83d9e399997854dff783` (292-entry recursive tree; no open PRs). Exact-head workflow #1507 passed on that parent baseline; it is not evidence for this implementation.
- Added `ck_net_iocp_network_shutdown_unregister_tls_http_ingress()` using the existing `active_calls` gate. It performs exact pointer lookup before dereference, returns NOT_FOUND for an absent entry, retains the entry on BUSY/error, clears it only after successful ingress shutdown, and trims trailing empty high-water slots.
- Protocol-owner registration now reuses the first empty slot and preserves duplicate pointer/handle checks. Process-wide drain skips empty slots and clears pointers after successful owner shutdown, preventing stale raw pointers to zeroed ingress objects.
- Extended the existing `iocp-network-shutdown` executable with gate-contention, BUSY/retry, injected non-BUSY failure retention, NOT_FOUND, slot reuse, duplicate registration, unregister-first/run-first ordering and global-drain pointer-clearing assertions. No new executable or build target was introduced.
- Updated CONNECTION_OWNERSHIP, EVENT_BACKEND and BUILD_SYSTEM to record the implemented contract and test inventory. WORK_STATE reflects the next event-owner slice; DOCUMENT_MAP is unchanged because canonical ownership and routing did not change.
- Exact-head UCRT64/OpenJDK 21 and CLANG64 ASan/UBSan CI for this implementation commit was pending when this entry was prepared. No CI pass is claimed here. No local MSYS2 build, fuzzing, TSan, Servlet TCK, deployment qualification or benchmark is claimed.
- This is a native C ownership change; no Java/JNI/JVM behavior or HTTP framing policy changed. Timeout/body/memory policy remains unresolved and no defaults were invented.

## 2027-01-02 — Implement managed TLS/HTTP deadlines, quotas and response-drained reuse

- Re-read the live UCRT64-dev branch, mandatory startup rules, current component ownership, build/test inventory, thread/event/cancellation contracts, HTTP framing/security policy, configuration candidates, work log/report and checked-in verification logs. The exact parent source/test commit `64bc77b980045f267380d1ce8c58a47cfbf9000a` passed workflow #1508 / ID 53229709526; the task-start log-update HEAD was `e2d2717de1c9f5e40a5830617ee12616d52f63cc`. No open PRs were returned. GitHub access does not expose a local working tree.
- Added a managed single-consumer ingress mode with caller-supplied handshake/header/body-total/body-idle/keep-alive durations and an explicit BODY_TOTAL/backpressure choice. `next_event_wait()` drains before waiting, uses absolute GetTickCount64 deadlines, captures WAIT_FAILED errors, and returns phase-tagged TIMEOUT/WAIT_ERROR events.
- Added the TLS handshake-complete transition to the transport's manual-reset event predicate. The event now wakes the protocol consumer when the handshake reaches OPEN even if no application plaintext is queued; read_plaintext acknowledges the one-shot transition under the transport lock.
- Added Content-Length pre-exposure and cumulative decoded chunked-body ceilings, exact-limit acceptance, BODY acknowledgement backpressure and response-drained HTTP/1.1 reuse gating. Managed owners cannot bypass the wait/response APIs through legacy next_event()/next_request().
- Added an atomic 128 KiB reservation per managed owner for the current fixed 64 KiB TLS plaintext ring plus 64 KiB ingress staging buffer. Admission failure precedes lease handoff; release follows transport destruction and staging free. This deliberately does not claim to cap OpenSSL, OVERLAPPED, metadata or total process allocations.
- Extended the existing `iocp-tls-transport` executable with nine managed Winsock/TLS loopback scenarios plus a below-budget pre-handoff rejection check. No new target or production listener integration was introduced.
- Updated CONNECTION_OWNERSHIP, THREAD_MODEL, EVENT_BACKEND, HTTP_FRAMING_POLICY, SECURITY_BASELINE, CANCELLATION_MODEL, REFERENCE_SOURCES, BUILD_SYSTEM, WORK_STATE and this report. DOCUMENT_MAP remains unchanged because no canonical owner or document route changed.
- Exact-head CI for this source/test/documentation commit is pending. No local UCRT64/CLANG64 build, fuzz campaign, TSan, Servlet 6.1 TCK, clean-machine deployment or benchmark is claimed. No public timeout/body defaults were invented; production listener admission remains disabled.

## 2027-01-02 — Preserve legacy TLS event timing while opting managed ingress into handshake notification

- Exact-head workflow #1510 / ID 53233783806 showed CLANG64 ASan/UBSan success (25 tests; all nine new managed ingress scenarios passed) and UCRT64 failure in the pre-existing `iocp-network-shutdown` assertion at `tests/net/ck_iocp_network_shutdown_test.c:342`.
- Root cause: the first implementation made HANDSHAKING-to-OPEN signal the shared TLS transport event for every consumer. A legacy test waits for that event after sending TLS application data; the handshake event could win the wait before the request bytes became plaintext, so its immediate read returned zero. This changed the established plaintext/terminal-only event timing.
- Corrected the design to make handshake notification explicit opt-in. Added `handshake_event_enabled` transport state and `ck_net_iocp_tls_transport_enable_handshake_event()`, which is valid only before start. Managed ingress calls it before starting TLS; legacy transports keep the original signal predicate. The managed header-timeout loopback remains the regression for handshake success with no immediate application bytes.
- Updated CONNECTION_OWNERSHIP, THREAD_MODEL, EVENT_BACKEND and WORK_STATE to document the opt-in compatibility boundary. Exact-head CI for this follow-up is pending.

## 2027-01-02 — Exact-head Windows acceptance for managed TLS/HTTP event owner

- Corrective source commit: `6e7f49aea1963c818e550bfd593a62bf136ecbc2`; exact branch HEAD read back at verification.
- Workflow #1511 / ID 53234232468 completed with overall conclusion `success`.
- UCRT64/OpenJDK 21 job completed successfully: environment verification, debug `Build and test`, release build, PE mitigation/import-closure audit and cleanup. Its log contains all nine managed TLS/HTTP loopback markers `CKARTA_IOCP_TLS_HTTP_MANAGED_OWNER_1_OK` through `_9_OK`, plus the pre-existing network-shutdown test markers.
- CLANG64 ASan/UBSan job completed successfully with `CKARTA_CLANG64_ASAN_UBSAN_OK target=x86_64-w64-windows-gnu tests=25`; all nine managed loopbacks and `iocp-network-shutdown` passed.
- The earlier #1510 UCRT failure was traced to the handshake event being enabled for legacy consumers. #1511 verifies the pre-start opt-in correction and preserves the original default event behavior.
- No local MSYS2 checkout/build was available through the GitHub connection; all acceptance claims above are from hosted exact-head Windows CI. No fuzz, TSan, Servlet 6.1 TCK, clean-machine deployment or benchmark is claimed.

## 2027-01-02 — Documentation-only verification reconciliation

- Re-read `WORK_STATE.md`, `WORK_LOG.md` and `LAST_WORK_REPORT.md` after the source/test CI completed.
- Recorded workflow #1511 / ID 53234232468 as the exact-head acceptance for source/test commit `6e7f49aea1963c818e550bfd593a62bf136ecbc2`.
- Clarified that the subsequent branch movement is documentation-only and leaves the already-tested executable source tree unchanged. No additional test result is inferred from the documentation update.

## 2027-01-02 — Preserve explicit remaining regression plan

- Final CONNECTION_OWNERSHIP readback showed that high-level production gates were recorded but the next concurrency/boundary test plan was not explicit enough.
- Added a canonical pre-admission regression checklist covering manual-reset event schedules, deadline races, multi-span decoded chunk quotas, memory-budget concurrency/rollback, response/pipeline ordering and coordinator/event-loop quiescence.
- The checklist distinguishes unexecuted tests from the nine loopbacks already verified by workflow #1511; no test coverage is overstated.

## 2027-01-02 — Add managed chunked-body quota boundary regressions

- Extended existing managed TLS/HTTP loopback scenario 4 so a 3-byte chunked BODY span is exposed and acknowledged before a following 2-byte span takes the cumulative decoded count above the configured 4-byte ceiling; the second span must be rejected with 413 and must not be exposed.
- Added scenario 10 for a four-byte chunked body at the exact configured ceiling; it must expose the BODY span, accept acknowledgement, and reach MESSAGE_COMPLETE.
- Updated CONNECTION_OWNERSHIP, HTTP_FRAMING_POLICY, BUILD_SYSTEM, WORK_STATE and this handoff. DOCUMENT_MAP remains unchanged because canonical ownership and routing did not change.
- No production implementation, public configuration, timeout/body defaults, or test executable count changed. Exact-head CI for this source/test commit is pending; no new local MSYS2 build or test is claimed.


## 2027-01-02 — Add managed Content-Length uint64 boundary regressions

- Extended the HTTP parser unit test to prove `UINT64_MAX` is accepted as a syntactically valid Content-Length while the next decimal integer is rejected as overflow.
- Added managed TLS/HTTP loopback scenarios 11 and 12: `UINT64_MAX` exceeds the configured four-byte quota and yields a pre-exposure 413 event; `UINT64_MAX + 1` is malformed framing and yields 400. Both assert that no request/body borrow is exposed.
- Updated the HTTP framing contract, connection-owner regression inventory, build test inventory and WORK_STATE. DOCUMENT_MAP remains unchanged; no ownership or routing changed.
- Exact-head CI for this source/test/documentation slice is pending. No local MSYS2 UCRT64/CLANG64 build, fuzz campaign, TSan, Servlet TCK, deployment qualification or benchmark is claimed.

## 2027-01-02 — Add managed TLS event-scheduling and wait-error regressions

- Re-established MANDATORY STARTUP on UCRT64-dev: read WORKING_RULES, docs/WORK_PROMPT.txt, docs/DOCUMENT_MAP.md and docs/WORK_STATE.md in the required order; checked live HEAD/tree/branches/open PRs/CI; routed through connection ownership, event backend, thread/cancellation, HTTP framing, build, evidence and naming owners; read the current compile and sanitizer logs.
- Live task-start HEAD was ac0719972260c1d4c0a36cede527ce299432dd3e (recursive tree 292 entries, not truncated; no open PRs). Exact-head workflow #1526 / ID 53244225203 passed UCRT64/OpenJDK 21 and CLANG64 ASan/UBSan on that baseline. The GitHub connector exposes no local checkout or working-tree state.
- Inspected the exact managed ingress drain/wait loop and TLS transport event implementation. The event is created as manual-reset; transport SetEvent/ResetEvent calls are protected by its critical section and depend on queued plaintext, terminal state, and the managed-only handshake transition. The managed caller drains before NEED_INPUT, releases locks before waiting, and re-enters drain after wake. WAIT_FAILED captures GetLastError immediately and reports WAIT_ERROR.
- Added a CKARTA_TEST_BUILD-only one-shot hook immediately before the managed blocking wait; it is absent from product compilation and does not change product API/ABI. Extended the existing iocp-tls-transport executable with managed scenarios 13–17: prequeued plaintext and final reset; two TLS plaintext fragments injected precisely between NEED_INPUT and WaitForSingleObject; graceful TLS close_notify wake; abortive peer-reset wake; and a real WAIT_FAILED using an invalid HANDLE with ERROR_INVALID_HANDLE checked in last_wait_error.
- No new test executable, build target, timeout default, body limit, production event behavior, or production listener admission was added. Updated CONNECTION_OWNERSHIP, EVENT_BACKEND, SECURITY_BASELINE, ERROR_STATE_MATRIX, BUILD_SYSTEM, REFERENCE_SOURCES, WORK_STATE and this log; replaced LAST_WORK_REPORT. DOCUMENT_MAP is unchanged because document ownership/routing did not change.
- Bounded upstream review re-read pinned Nginx 1.30.4 TLS handshake/read-event and HTTP request-finalization paths plus Tomcat 11.0.25 HTTP processor/request completion and endpoint executor shutdown. These inform lifecycle/finalization checks only; no upstream event API/mechanism was copied. Microsoft Learn event-object, SetEvent, ResetEvent and WaitForSingleObject contracts were verified and added to REFERENCE_SOURCES. The current Nginx advisory index was also reviewed and its relevant/out-of-scope items are recorded with a dated boundary in SECURITY_BASELINE and CONNECTION_OWNERSHIP. No Java/JNI/JVM behavior changed; HotSpot review is not applicable.
- At the time this source/test commit was created, its exact-head CI had not completed; the final successful result is recorded in the following verification entry. No local UCRT64/CLANG64 execution is claimed. Fuzzing, TSan, Servlet 6.1 TCK, clean-machine deployment and reproducible benchmark remain unverified.

## 2027-01-02 — Verify managed TLS event-scheduling slice

- Exact source/test commit `7b1cb135349784b61a2cafba965d9d1084a11231` passed exact-head GitHub Actions workflow #1527 / ID 53245202211. Both `ucrt64-openjdk-21` and `clang64-asan-ubsan` jobs completed successfully.
- UCRT64 completed environment verification, Debug build/test, Release build and clean. The log contains all `CKARTA_IOCP_TLS_HTTP_MANAGED_OWNER_1_OK` through `_17_OK` markers, including the five new event/wait scenarios.
- CLANG64 ASan/UBSan completed all 25 instrumented native/JNI integration tests and emitted `CKARTA_CLANG64_ASAN_UBSAN_OK target=x86_64-w64-windows-gnu tests=25`. Leak detection is disabled; this is not TSan or full JVM instrumentation.
- Replaced `log/compile.log` and `log/sanitizer.log` with the marker/toolchain output extracted from these exact completed hosted jobs. No local MSYS2 build or test is claimed. Fuzzing, TSan, Servlet TCK, deployment qualification and reproducible benchmark remain unverified.


## 2027-01-02 — Add managed response-pending and pipelined-request regression

- Re-established MANDATORY STARTUP on `UCRT64-dev`: read the no-extension `WORKING_RULES`, then `docs/WORK_PROMPT.txt`, `docs/DOCUMENT_MAP.md` and `docs/WORK_STATE.md` in order; checked the live recursive tree, branch head, branches, open PRs, exact-head workflows, canonical source/docs and existing compile/sanitizer logs. The tree had 292 entries and was not truncated; no open PRs were returned. The GitHub connector does not expose a local checkout or working-tree state.
- Task-start HEAD was `1bc7723207d3a6309eec875afd43b096eca71a65`. Comparing it with the previously verified source/test commit `7b1cb135349784b61a2cafba965d9d1084a11231` showed only three documentation/log commits in between; no executable source/test file had changed. Workflow #1527 / ID 53245202211 passed on that source/test tree. Workflow #1530 / ID 53247588621 subsequently completed successfully on the task-start HEAD, with both UCRT64/OpenJDK 21 and CLANG64 ASan/UBSan jobs successful; it covered documentation/log-only changes, not this new test.
- Extended the existing `iocp-tls-transport` test executable with managed-owner scenario 18. It sends two GET requests in one TLS plaintext sequence, verifies the first MESSAGE_COMPLETE leaves the second request in the bounded staging buffer, verifies `next_event_wait()` returns `-ERROR_BUSY` and clears all output fields while `response_pending`, then confirms `response_drained()` advances the parser and exposes the second request with the correct target. The test closes after the second request via the existing deny-keep-alive transition. No new executable/target or product behavior was added.
- Reviewed RFC 9112 §§9.3 and 9.3.2 and the pinned Nginx 1.30.4 request-finalization/keepalive and pipelined-header paths, plus Tomcat 11.0.25 `Http11Processor.service()`, `dispatchEndRequest()`, `endRequest()` and `Http11InputBuffer.nextRequest()`. Both upstreams tie input-buffer reuse and connection persistence to request/response lifecycle transitions; neither platform's event or buffer APIs are copied. The Ckarta regression proves only its managed parser gate and staging-tail preservation, not production wire-response ordering because a response writer is not connected.
- Updated `CONNECTION_OWNERSHIP.md`, `HTTP_FRAMING_POLICY.md`, `REFERENCE_SOURCES.md`, `BUILD_SYSTEM.md`, `WORK_STATE.md` and this log. `DOCUMENT_MAP.md` remains unchanged because no document ownership or routing changed. `LAST_WORK_REPORT.md` records the source/test slice and the mixed exact-head CI state (CLANG64 passed; UCRT64 still running) at report time.
- Exact-head CI for this new source/test slice is pending at commit creation. No local UCRT64/CLANG64 build, fuzz, TSan, Servlet 6.1 TCK, deployment qualification or benchmark is claimed.


## 2027-01-02 — Reconcile exact-head managed pipeline CI status

- Workflow #1531 / ID 53248213540 ran on source/test commit `ecb9a4886f9c483ba15f9fec046fa7d9bebfcf94`. CLANG64 ASan/UBSan job 164899159602 completed successfully and emitted `CKARTA_IOCP_TLS_HTTP_MANAGED_OWNER_18_OK`; the final marker is `CKARTA_CLANG64_ASAN_UBSAN_OK target=x86_64-w64-windows-gnu tests=25`.
- UCRT64/OpenJDK 21 job 164899159877 had completed environment verification and was still in its Release build at the latest check. Workflow #1531 therefore remains in progress; this report does not claim exact-head UCRT64 acceptance.
- Replaced `log/sanitizer.log` with the filtered exact CLANG64 job output. `log/compile.log` remains the earlier exact successful UCRT64 output from commit `7b1cb135349784b61a2cafba965d9d1084a11231`; it does not yet include scenario 18.
- The GitHub connector exposes no local checkout or local working-tree status. No local MSYS2 run, TSan, fuzzing, Servlet 6.1 TCK, deployment qualification or benchmark is claimed.


## 2027-01-02 — Verify managed response-pipeline regression on exact-head Windows CI

- Exact-head workflow #1531 / ID 53248213540 completed successfully for source/test commit `ecb9a4886f9c483ba15f9fec046fa7d9bebfcf94`.
- UCRT64/OpenJDK 21 job 164899159877 passed environment verification, Debug `Build and test`, Release build and `Clean generated build`. The UCRT64 job log contains `CKARTA_IOCP_TLS_HTTP_MANAGED_OWNER_1_OK` through `_18_OK`, including scenario 18, and the existing IOCP/TLS smoke markers.
- CLANG64 ASan/UBSan job 164899159602 passed all 25 instrumented native/JNI integration tests and emitted `CKARTA_CLANG64_ASAN_UBSAN_OK target=x86_64-w64-windows-gnu tests=25`. Its log also contains `CKARTA_IOCP_TLS_HTTP_MANAGED_OWNER_18_OK`.
- Replaced `log/compile.log` and refreshed `log/sanitizer.log` from the corresponding exact job logs. Both logs now include scenario 18. This is hosted Windows CI; no local MSYS2 run is claimed.
- This verifies the managed parser/owner response-pending gate and staging-tail handoff. It does not verify a production response writer, wire-level response ordering, or the 408/413 serialization-or-close policy.


## 2027-01-02 — Define the TLS response-writer integration boundary

- Re-ran MANDATORY STARTUP in order from the no-extension `WORKING_RULES`; checked live branch/HEAD, the complete recursive tree (292 entries, not truncated), open PRs (none), latest workflow runs, specialist owners and existing compile/sanitizer logs. Remote `UCRT64-dev` HEAD was `262a0169fd9104be18e4c0adbdd0572b7367c950`. The user's statement that local Git Desktop is synchronized is accepted; this connector cannot independently inspect local Git Desktop or a local working tree.
- Confirmed exact-head workflow #1533 / ID 53248714610 completed successfully on HEAD `262a0169...` with both UCRT64/OpenJDK 21 and CLANG64 ASan/UBSan jobs. This is a documentation-only HEAD; the most recent source/test verification remains #1531 on `ecb9a4886f9c483ba15f9fec046fa7d9bebfcf94`.
- Source inspection found that `ck_net_http_output` serializes plaintext and calls `ck_net_connection_post_send()`, whereas `ck_net_iocp_tls_transport_t` owns the only TLS connection completion handler and its encrypted SEND chain. `ck_tls_session_write_plaintext()` requires the identical immutable source pointer/size during WANT_READ/WANT_WRITE retries. The transport currently has no public application-write path and no outbound ciphertext-drain fence; `send_pending` and TLS BIO pending bytes alone do not prove that a complete response has reached the socket.
- Completed a bounded output-path review of pinned NGINX 1.30.4 `ngx_http_header_filter()` / `ngx_http_write_filter()` and Tomcat 11.0.25 `Http11OutputBuffer.doWrite()`, `flush()`, `end()`, `writeHeaders()` and `Http11Processor.service()/endRequest()`. Applicable pattern: keep response serialization, output acceptance, physical send completion and parser/input reuse as separate milestones. No upstream code or event/buffer abstraction was copied; no Java/JNI/JVM behavior changed.
- Updated `HTTP_RESPONSE_STATE.md` with the TLS output boundary and acceptance requirements; `CONNECTION_OWNERSHIP.md` with the staged implementation order; `REFERENCE_SOURCES.md` with the pinned output-path review; `ERROR_STATE_MATRIX.md` with the explicit 408/413 response-or-close requirement; and `WORK_STATE.md` with the next implementation sequence. Replaced `LAST_WORK_REPORT.md`. `DOCUMENT_MAP.md` remains unchanged because existing canonical owners already cover these topics and routing did not change. No source, test, build, or manual log file was changed.
- No new source behavior was implemented or claimed in this planning slice. The next source slice is the TLS transport's single serialized plaintext-write operation and outbound ciphertext-drain fence, followed by a TLS-aware response adapter and client-side wire-order regressions. Production listener admission remains blocked.


## 2027-01-02 — Implement TLS transport plaintext write and outbound fence

- Re-ran the mandatory startup on `UCRT64-dev`: read the no-extension `WORKING_RULES`, `WORK_PROMPT`, `DOCUMENT_MAP`, `WORK_STATE`, checked the recursive tree/branch/open-PR/CI state, and read the response, connection ownership, event, thread, error, TLS engine and build canonicals before editing. Starting remote HEAD was `52b195ef6025fe5ab4c1adb0d1d18e06079b1f54`; its recursive tree had 292 entries and was not truncated, no open PR was returned, and workflow #1534 / ID 53251015565 passed on that starting HEAD. That CI result predates this source/test change.
- Implemented `ck_net_iocp_tls_transport_write_plaintext()` inside the existing TLS transport. It permits one application write at a time, retains the caller's exact pointer/size identity across WANT_READ/WANT_WRITE, avoids interleaving SSL_read_ex during a pending write retry, and uses a separate manual-reset write event for retry progress. The caller owns the source buffer and must keep it unchanged until a retry returns non-WANT; the transport does not retain ownership or free it.
- Added cumulative overflow-checked ciphertext submitted/completed counters and a single-active outbound fence. Fence capture includes already-submitted bytes and the remaining TLS BIO bytes. Completed advances only after the connection owner returns the complete logical SEND result, including its internal partial-WSASend continuation. The exact fence must drain and be released before a subsequent application write. Terminal failure clears retry/fence state and wakes the writer. `CK_TLS_MAX_WRITE_SIZE` is now declared in the TLS public header and remains 16 MiB.
- Added transport-loopback coverage for two sequential HTTP response byte blocks with exact client-side decryption checks; monotonic fence tokens; overlapping-write, stale-token and early-release rejection; and a 128 KiB application write under a test-only 1 KiB WSASend chunk cap, requiring retry and observing partial-send continuations. This is transport-level coverage only; it does not yet bind responses to request identities or prove managed pipeline release after a matching response fence.
- Source review: OpenSSL 4.1 `SSL_write` documentation requires the same arguments when retrying WANT_READ/WANT_WRITE; its default all-or-nothing write behavior applies because the current Ckarta context does not enable `SSL_MODE_ENABLE_PARTIAL_WRITE`. Microsoft `WSASend` documentation distinguishes immediate overlapped completion from `WSA_IO_PENDING`, requires send storage to remain valid, and warns that successful completion does not prove peer delivery. The fence therefore means local Winsock/IOCP logical completion, not peer receipt. Rechecked the pinned NGINX 1.30.4 TLS write/retry path and Tomcat 11.0.25 output/finalization path; only lifecycle invariants were adopted, not their event/buffer APIs.
- Updated `HTTP_RESPONSE_STATE.md`, `CONNECTION_OWNERSHIP.md`, `EVENT_BACKEND.md`, `THREAD_MODEL.md`, `ERROR_STATE_MATRIX.md`, `REFERENCE_SOURCES.md`, `WORK_STATE.md` and this log; replaced `LAST_WORK_REPORT.md`. `DOCUMENT_MAP.md` remains unchanged because the existing owners and routing already cover the TLS transport/write and HTTP response lifecycle; no connection or completion ownership was transferred.
- No new source build or test execution is claimed at commit creation. Workflow #1534 verifies only the starting HEAD, not these changes. No local MSYS2/UCRT64 run, fuzzing, TSan, peer-delivery guarantee, Servlet 6.1 TCK, production listener admission or response-adapter integration is claimed. `log/compile.log` and `log/sanitizer.log` were not changed because no new test result exists.



## 2027-01-02 — Verify TLS write/fence slice and recover next response integration gate

- Recovered live `UCRT64-dev` after disconnect. The branch had advanced beyond the previously reported planning HEAD: latest commit `1e0748b44e40ebd9e3513ea798d50631f366343b` implements serialized TLS plaintext writes and the cumulative outbound ciphertext fence. Its parent is `52b195ef6025fe5ab4c1adb0d1d18e06079b1f54`. The recursive tree and latest branch were inspected; no open PR exists. The user's synchronized local Git Desktop state is accepted; the GitHub connector cannot inspect the local checkout/working tree.
- Re-read MANDATORY STARTUP in order: root `WORKING_RULES`, `docs/WORK_PROMPT.txt`, `docs/DOCUMENT_MAP.md`, `docs/WORK_STATE.md`, then live branch/tree/PR/CI and routed canonical owners. Read current response, connection ownership, event, thread, error, security, build, evidence, project/runtime rules, naming/Markdown rules, source and existing manual compile/sanitizer logs. The recursive tree has 292 entries; no PR is open.
- Inspected the latest transport diff and implementation, managed ingress response-pending transition, request/connection identity declarations, plaintext response adapter and serializer. The TLS write/fence implementation preserves the single transport completion owner and the exact retry buffer tuple. Static review found the expected ownership boundary: local fence drain is not peer receipt. No source defect was established by this bounded review; this is not a substitute for new runtime testing.
- Exact-head workflow #1535 / ID 53254827989 passed on `1e0748b44e40ebd9e3513ea798d50631f366343b`: UCRT64/OpenJDK 21 environment verification, Debug build/test, Release build, clean and post-job cleanup all succeeded; log marker `CKARTA_IOCP_TLS_TRANSPORT_WRITE_FENCE_OK` appears once. CLANG64 ASan/UBSan passed all 25 native/JNI executables and emitted `CKARTA_CLANG64_ASAN_UBSAN_OK target=x86_64-w64-windows-gnu tests=25`. This is hosted Windows CI; no local MSYS2 run is claimed. Existing `log/compile.log` and `log/sanitizer.log` predate this slice and were not overwritten with incomplete or filtered new evidence.
- Updated `WORK_STATE.md` to mark the transport write/fence slice verified and identify the next gates. Expanded `HTTP_RESPONSE_STATE.md` and `CONNECTION_OWNERSHIP.md` with the concrete request-bound response-owner contract and prerequisites. Selected close-without-response for managed 408/413 in this phase and recorded it in `ERROR_STATE_MATRIX.md`. `DOCUMENT_MAP.md` remains unchanged because no document owner or routing changed. Replaced `LAST_WORK_REPORT.md`.
- No response-adapter source code was added: source inspection identified a prerequisite not covered by the previous high-level plan—the current TLS transport has no server-initiated graceful `close_notify`/local-close operation, and the current ingress does not itself prove that a supplied `ck_request_t` belongs to its exact current parsed request. The next implementation must design those two contracts first, then add the adapter and two-request/two-response wire regression. Production listener admission remains disabled.


## 2027-01-02 — Implement server-initiated TLS local close

- Re-read MANDATORY STARTUP in order and checked live `UCRT64-dev` HEAD/tree/PR/Actions. Source baseline was `bf7b2fe0358e86a04b45cb6b0ea150acf7a7ff8a`; tree: 292 entries, not truncated; no open PR. Reviewed the routed TLS engine/transport/ingress and canonical HTTP response, connection ownership, event, thread, error, security, build and evidence documents. Section 21's already-pinned NGINX 1.30.4 and Tomcat 11.0.25 output/finalization paths were reused; no Java/JNI/JVM source changed, so no HotSpot trace was needed.
- Added `ck_tls_session_shutdown_local()`. It is distinct from the existing peer-close two-direction shutdown. OpenSSL 4.1 `SSL_shutdown()` result 0/1 is treated as local shutdown completion; negative results are mapped through `SSL_get_error()` and retain WANT progress. Static review caught and removed an initial `SSL_SENT_SHUTDOWN` shortcut because OpenSSL documents that flag as an attempt indicator, not proof that alert output succeeded.
- Added `CK_NET_TLS_TRANSPORT_LOCAL_CLOSING` and `ck_net_iocp_tls_transport_graceful_close()`. The transition returns BUSY with an outstanding application write retry/fence, pending SEND, incomplete submitted-byte drain, pending transport EOF or pending TLS ciphertext. It uses the existing transport/session locks and single IOCP completion path, sends local close_notify, drains the alert ciphertext through the existing logical SEND path, then calls the existing connection close. A RECEIVE already pending is still retired; expected close cancellation is not promoted to failure; successful late data is discarded because the connection is terminal. Destroy still requires zero outstanding operations/results/callbacks. Ingress shutdown now recognizes LOCAL_CLOSING instead of attempting an abort.
- Extended `tests/net/ck_iocp_tls_transport_test.c` with a fifth TLS 1.2 loopback. It requires the client to observe server close_notify, checks graceful close is rejected with `-ERROR_BUSY` while an outbound fence is unreleased, and asserts socket-close initiation/RECEIVE retirement before destruction. Marker: `CKARTA_IOCP_TLS_TRANSPORT_GRACEFUL_CLOSE_NOTIFY_OK`. This regression has been added but not yet run successfully on the current exact HEAD.
- OpenSSL 4.1 `SSL_shutdown` docs, RFC 8446 §6.1, Microsoft Learn `closesocket`, and RFC 9112 §§9.6/9.8 were checked and recorded in `REFERENCE_SOURCES.md`. Explicit limitation: this is TLS fast-close plus full local socket close after local SEND completion; this is neither peer delivery/ACK nor RFC 9112 staged TCP half-close/read-drain. The response adapter must resolve RST risk when unread pipelined client bytes may remain. The caller must not reuse the connection or process further peer application data after this transition.
- Commits: `070fcc4c17f9e67d75bc6b35e2906873f4467e1a` adds the API/state/loopback; `ec9c8c8c3b76fad7524f45fe12687624b6dc8d7f` removes the unsafe shutdown-attempt shortcut and adds an outstanding-fence BUSY assertion. The current source HEAD is `ec9c8c8...`.
- At the last Actions status read, workflow #1546 / ID 53271054072 on the first source commit was still running (CLANG64 ASan/UBSan succeeded; UCRT64/OpenJDK 21 remained in progress); workflow #1547 / ID 53271188270 on the corrected source HEAD was also running with both jobs in progress. Neither is reported as passing. Prior #1545 passed only the source baseline before this slice. No local build/test was run or claimed; existing `log/compile.log` and `log/sanitizer.log` were not altered.
- Updated `WORK_STATE.md`, `HTTP_RESPONSE_STATE.md`, `CONNECTION_OWNERSHIP.md`, `EVENT_BACKEND.md`, `ERROR_STATE_MATRIX.md`, `REFERENCE_SOURCES.md`, `BUILD_SYSTEM.md`, `THREAD_MODEL.md` and replaced `LAST_WORK_REPORT.md`. `DOCUMENT_MAP.md` remains unchanged: canonical ownership and routing did not change; no subsystem or resource owner was transferred. Readback is required after the doc commit.
- Next source slice remains the request-bound TLS HTTP response adapter: prove exact parsed-request-to-`ck_request_t` binding; serialize bounded immutable response storage; retain exact bytes across WANT retries and through the matching local fence; release the exact fence and invoke managed ingress `response_drained()` once; cover pipelined ordering, HEAD/204/205/304, close intent, terminal errors and cancellations. Keep 408/413 close-without-response and production listener admission disabled until all integration gates pass. Timeout/body/memory/config policy values remain unresolved and must not be guessed.


## 2027-01-02 — Exact-source CI result for local TLS close

- Workflow #1547 / ID 53271188270 completed successfully on exact source/test HEAD `ec9c8c8c3b76fad7524f45fe12687624b6dc8d7f`. The UCRT64/OpenJDK 21 job passed environment verification, Debug build/test, Release build, cleanup and post-job cleanup; its log includes `CKARTA_IOCP_TLS_TRANSPORT_GRACEFUL_CLOSE_NOTIFY_OK`. The CLANG64 ASan/UBSan job also passed; its log includes the same marker and `CKARTA_CLANG64_ASAN_UBSAN_OK target=x86_64-w64-windows-gnu tests=25`. The regression therefore executed in both hosted Windows CI profiles.
- Workflow #1546 / ID 53271054072 on first source commit `070fcc4...` also completed successfully in both jobs. #1547 is the exact verification for corrected source/test HEAD; #1546 is not substituted for it.
- At this check, documentation commits #1548 / ID 53271733183 (`c7f13417...`) and #1549 / ID 53271774526 (`b5a97ab...`) remained in progress. They contain only canonical documentation updates. No local UCRT64/MSYS2 build/test was run or claimed; hosted CI is not described as a local run.


## 2027-01-02 — Documentation CI status correction

- Workflow #1548 / ID 53271733183 for documentation commit `c7f13417...` has since completed successfully. At this read, #1549 / ID 53271774526, #1550 / ID 53271816297, #1551 / ID 53271914459 and #1552 / ID 53271951708 were still in progress; they correspond to documentation-only commits and do not modify source/test code.
- The exact source/test verification remains #1547 / ID 53271188270, already successful on `ec9c8c8...` in both hosted UCRT64/OpenJDK 21 and CLANG64 ASan/UBSan jobs. No local UCRT64/MSYS2 build/test is claimed.
## 2027-01-02 — Add HEAD response-transaction finalization primitives

- Re-ran the required startup sequence on `UCRT64-dev`: read the extensionless `WORKING_RULES`, `docs/WORK_PROMPT.txt`, `docs/DOCUMENT_MAP.md` and `docs/WORK_STATE.md` in order; checked the live recursive tree, branch head, open PRs and Actions; then read the routed HTTP response, connection ownership, error, event, thread, security, build, evidence, project/runtime, Markdown and naming owners. Task-start HEAD was `4b98e7c3a24c76a7dd6508932788e673a06fe47e`; the tree had 292 entries and was not truncated; no open PR was returned.
- Reused the existing bounded upstream review in `REFERENCE_SOURCES.md`: pinned NGINX 1.30.4 header-filter/write-filter paths and Tomcat 11.0.25 `Http11OutputBuffer`/processor finalization paths already establish the relevant distinction between header serialization, output completion and request reuse. This slice changes native response-transaction semantics only; no Java/JNI/JVM behavior changed, so no OpenJDK/HotSpot trace was applicable.
- Added `ck_http_response_finish_head()`. It allows an explicit selected-representation Content-Length without staging HEAD body bytes, derives the representation length from staged body bytes when no explicit length exists, rejects a staged-body/explicit-length mismatch, preserves 204 without Content-Length, requires empty 205 with Content-Length zero, and preserves 304's optional explicitly supplied hypothetical-200 representation length. The API finalizes metadata only; the future writer must still suppress HEAD body bytes.
- Added `ck_http_response_serialize_headers_with_close()` with a strict 0/1 caller-side close override. It emits Connection: close when either response policy or the caller override requires it, without mutating the response object. The old header serializer delegates with override 0, preserving existing callers.
- Added regression cases to `tests/output/ck_http_response_test.c` for HEAD explicit/derived lengths, mismatch failure, 204/205/304 metadata, non-mutating force-close serialization and invalid override values. The existing `scripts/build.sh` already compiles this file as `http-response`; no build-system edit was needed.
- Updated the canonical response contract and `WORK_STATE.md`, appended this design record to the work log, and replaced `LAST_WORK_REPORT.md`. `DOCUMENT_MAP.md` remains unchanged because the existing response transaction remains the canonical owner and no component, subsystem or ownership boundary moved. The changes do not add arbitrary headers or a network/TLS writer.
- No local UCRT64/MSYS2 build or test was run. No result was added to `log/compile.log` or `log/sanitizer.log`; task-start workflow #1554 / ID 53275615621 was still in progress and predates this source/test change. Exact-head CI is not claimed until the new commit's workflow completes.
- Remaining: exact parsed-request-to-`ck_request_t` binding; immutable response-owner buffer; TLS WANT retry and matching-fence ownership; exactly-once managed ingress `response_drained()`; actual HEAD body suppression; two-request/two-response wire-order tests; close cancellation and terminal SEND regressions; staged TCP close/read-drain; Servlet/production dispatch and startup rollback. Keep managed 408/413 close-without-response and listener admission disabled.
## 2027-01-02 — Reconcile response-adapter gates after HEAD foundation

- Post-commit comparison exposed stale wording in the earlier current-gates paragraph: it still listed the now-verified server-initiated TLS local-close prerequisite as pending, and described HEAD representation-length metadata as untested.
- Reconciled `WORK_STATE.md` with the exact completed boundaries: TLS local-close is complete but remains fast-close/full local close without staged TCP half-close; HEAD representation-length finalization has transaction-level unit coverage in `9c15ce0`; actual HEAD body suppression and 204/205/304 wire behavior remain response-adapter tests. The acceptance list now distinguishes these levels.
- Applied the same unit-versus-wire distinction to the canonical `HTTP_RESPONSE_STATE.md`. No code, test, ownership or `DOCUMENT_MAP.md` changes were made in this documentation correction.
## 2027-01-02 — Correct unknown-length HEAD finalization

- A follow-up contract check found that deriving Content-Length from an empty body buffer would incorrectly turn an unknown HEAD representation length into `Content-Length: 0`. HEAD responses may omit Content-Length when the corresponding representation length is not known; zero is valid only when the caller knows the representation is empty.
- Added a HEAD state bit to the response transaction. `ck_http_response_finish_head()` now derives length only from non-empty staged representation bytes, preserves an explicit length (including explicit zero), leaves an unknown length unset, and resets the exposed body length to zero before FINISHED. The serializer omits Content-Length for a HEAD response whose length remains unknown. The existing plaintext output adapter uses the body-length accessor, so its normal copy path also sees no HEAD response payload.
- Added tests for omitted unknown length, explicit zero, unchanged normal empty-response Content-Length zero, and exposed body-length zero after deriving a non-empty HEAD representation. The request-aware TLS adapter still needs exact request binding and actual TLS wire-order tests.
- Updated the response contract, work-state gate/acceptance text and last-work handoff. No new resource owner or document owner was introduced; `DOCUMENT_MAP.md` remains unchanged. No local build was run; workflow #1556 on the previous source commit is not evidence for this correction.
## 2027-01-02 — Reconcile final HEAD suppression wording

- Cleaned the request-bound adapter handoff so it invokes `ck_http_response_finish_head()` only after validating the current request method and consumes the finalizer's zero body length through `ck_http_response_body_length()`. The fixed staging array remains intact; no TLS response owner or wire-order proof is claimed.
- Corrected the slice boundary in `WORK_STATE.md` to distinguish adapter-visible payload suppression from request-method validation, `ck_request_t` binding and TLS response delivery. Aligned the canonical `HTTP_RESPONSE_STATE.md` adapter requirement with the same contract.
- Documentation only; the source/test implementation remains commit `69d4f576...`. Exact-head CI for that source commit remains pending at the time of this correction.
## 2027-01-02 — Tighten HEAD test wording and source reference

- Corrected the HEAD test comment: the selected representation bytes may remain in the fixed internal staging array, but after finalization the response's exposed body length is zero. This accurately distinguishes retained internal storage from adapter-visible response content.
- Updated the current-gate source reference to the final HEAD semantics in source/test commit `69d4f576...`, expanded the recorded regression list for unknown-length omission/explicit zero/body-length suppression, and corrected the prior-workflow run number (ID 53275615621 is run #1555, not #1554).
- Workflow #1558 / ID 53277074818 was still being checked at this point; its status is reported only from the exact Actions result. No local test result is claimed.
## 2027-01-02 — Record exact-source response transaction CI

- Hosted workflow #1558 / ID `53277074818` on source/test commit `69d4f57697890998ef8fe7c79ce543b7fb8614f2` completed successfully. The UCRT64/OpenJDK 21 job passed `make test` (which runs `http-response.exe`), Release build and clean; the CLANG64 ASan/UBSan job passed with `CKARTA_CLANG64_ASAN_UBSAN_OK target=x86_64-w64-windows-gnu tests=25`. The UCRT64 log includes successful Debug/Release build markers and existing TLS/ingress regressions.
- After source/test commit `69d4f576...`, commit `8d7848a1...` changed only a test comment plus documentation/status; commit `6b6231d...` changed only status/report documentation. No executable C or test assertion changed after #1558. Workflow #1559 / ID `53277178768` completed successfully; #1560 / ID `53277383976` and #1561 / ID `53277522298` were in progress at this status read.
- No local UCRT64/MSYS2 command was run. No hosted output was copied into `log/compile.log` or `log/sanitizer.log`.
## 2027-01-02 — Resolve managed TLS ingress request-provenance gate

- Inspected the managed ingress event path, `response_pending` transition, `response_drained()` parser advance, `ck_http_input_next_request()`, transport lease, `ck_request_init_http_for_connection()` and the existing standalone egress identity tests.
- The `REQUEST_HEADERS` event exposes a borrowed pointer to the inline `owner->input.request`. The pointer remains current only through the response-pending interval. On keep-alive, `response_drained()` calls `ck_http_input_next_request()`, which clears/reinitializes the input and reuses the same inline address. Pointer equality is therefore insufficient to distinguish consecutive pipelined requests.
- The `ck_request_t` process-local connection generation is copied by `ck_request_init_http_for_connection()`, and the descriptor has the application request/owner/lifetime tuple, but no ingress request sequence or source provenance. Since connection generation is shared by all requests on one connection, this tuple does not prove that a RUNNING request object came from the exact current parser request. The existing standalone egress test proves request-to-SEND value correlation only.
- Chose the next implementation boundary: a stateless network/request binding bridge that internally obtains the current parsed request from a managed ingress owner, validates the complete response-pending/no-BODY-borrow/OPEN-lease preconditions, initializes the caller-owned `ck_request_t`, and stamps a monotonic per-ingress request sequence into a C-only request field. The request remains PENDING for the normal dispatch path. The eventual response adapter checks the request/owner/lifetime tuple, connection generation and sequence as one binding. No parsed-request pointer or `ck_request_t *` is retained after the binding call.
- Sequence issuance must happen once on first authority-validated REQUEST_HEADERS exposure, stay stable through MESSAGE_COMPLETE and response_pending, increment only when the next request is exposed after `response_drained()`, never wrap, and fail closed at exhaustion. A caller-supplied arbitrary parsed pointer/sequence is rejected by design. Application body storage must outlive descriptor/Java borrowing; ingress BODY spans cannot be retained past acknowledgement.
- Keep `ck_request_descriptor_t`, JNI descriptor v2 and the Java metadata wire view unchanged; sequence and connection generation are native process-local routing values. Do not introduce a second connection/request registry, socket, IOCP completion owner, worker or lock.
- Updated `WORK_STATE.md`, `HTTP_RESPONSE_STATE.md`, `REQUEST_HANDOFF.md`, `CONNECTION_OWNERSHIP.md` and `JNI_ABI.md` with the verified pointer-reuse facts, the unimplemented bridge contract and regression requirements. `DOCUMENT_MAP.md` remains unchanged: all changes are additions to existing canonical owners and no ownership domain was created or transferred.
- Exact-source response transaction workflow #1558 / ID `53277074818` remains successful; docs/comment follow-up workflows #1559–#1562 all completed successfully. No source/test behavior changed in this research-planning slice and no local build/test was run.


## 2027-01-02 — Managed TLS ingress request-provenance bridge

- Reviewed the managed ingress/parser, request descriptor, connection lease, response-pending transition, loopback tests and build target at task-start HEAD `bd062637f19636176b2dcf807e27262e14a82bab`. The parser reuses the same inline request address across keep-alive pipeline requests; connection generation alone cannot distinguish those requests.
- Completed the bounded NGINX 1.30.4 / Tomcat 11.0.25 source review recorded in `REFERENCE_SOURCES.md`. Adopted only internal request handoff and independent identity-across-reuse invariants; did not import upstream object pools/event abstractions or change the Java/JNI boundary.
- Added monotonic managed-ingress request sequence, non-wrapping exhaustion behavior and `ck_net_iocp_tls_http_ingress_bind_request()`. The bridge reads the parser request from its owner, requires complete response-pending state and a matching active lease/connection, initializes caller-owned `ck_request_t` storage, stamps C-only provenance, preserves PENDING state, rejects outstanding BODY-borrow/pending-span/zero-token preconditions and duplicate binding, and refuses a nonempty body range that aliases reusable ingress staging.
- Added `ck_request_t.ingress_request_sequence` without changing descriptor v2, Java metadata or JNI arguments. Expanded managed TLS scenario 18 and added scenario 19; linked real request/error implementation into both ingress-consuming test targets (`iocp-network-shutdown` and `iocp-tls-transport`) in the UCRT64 and CLANG64 sanitizer build scripts.
- Updated canonical response, handoff, connection, JNI ABI, build, reference, state and handoff documents. `DOCUMENT_MAP.md` did not change because ownership/routing did not move.
- Task-start hosted workflow #1565 / ID `53285259181` succeeded on the baseline only; it does not test this change. Exact-head CI is pending. GitHub connector access cannot inspect local working-tree state or run local MSYS2/UCRT64 commands. No local test result is claimed, and compile/sanitizer logs were not altered.

## 2027-01-02 — Managed TLS request-bound response owner

- Built on source/test baseline c34fdd5ac53af4af7ba6967b1b4d21cd04bc2d20. The prior Scenario 19 CRLF/plaintext-readiness fix passed exact-head workflow #1570 / ID 53289884437 in UCRT64/OpenJDK 21 and CLANG64 ASan/UBSan.
- Added ck_net_iocp_tls_http_response_owner.[ch] as a caller-serialized component around the existing TLS transport/response transaction. Its fixed inline buffer is accounted against the ingress memory budget; it stores identity values only, not request/parser/ingress/transport pointers.
- The owner validates a RUNNING request and exact current response-pending ingress, snapshots the application identity tuple plus generation/sequence, finalizes HEAD only after method/identity validation, copies finalized response bytes, and combines request/response close intent. It retains the same source across WANT retries and keeps storage until the exact outbound fence is drained/released; only then does it call managed response_drained() once.
- Scenario 20 covers pipelined HEAD then GET TLS responses, wrong generation/sequence/zero-token rejection, HEAD representation length with no wire body, immutable snapshot, exact client-decrypted bytes, request Connection: close, shared memory-budget return and parser BUSY/cleared outputs during every response-progress wait. The owner returns CLOSE_REQUIRED and does not invoke graceful TLS close.
- Added the module to the product source set and UCRT64/CLANG64 iocp-tls-transport test linkage. Exported memory-budget reservation and synchronized transport last-error access. No second I/O/completion/worker/lock owner was added.
- Updated HTTP_RESPONSE_STATE.md, CONNECTION_OWNERSHIP.md, BUILD_SYSTEM.md, WORK_STATE.md and LAST_WORK_REPORT.md. DOCUMENT_MAP.md unchanged because canonical ownership/routing did not move.
- Exact-head CI for response-owner source/test/doc commits is pending. No local MSYS2/UCRT64 build/test was run.
- Remaining work includes production request registry/token issuance, worker/Servlet wiring, full status/error and cancellation regressions, and RFC 9112 §9.6 staged TCP close/read-drain before invoking graceful TLS local-close.


## 2027-01-02 — Fix response-owner compile errors found by exact-head CI

- Exact-head workflow #1576 / ID 53292664191 on HEAD `3cdf8cd2b0e2d9d7bf6c25764c21dd1a491db7ed` failed both UCRT64/OpenJDK 21 and CLANG64 ASan/UBSan at C compile time.
- UCRT64 reported an implicit declaration/undefined reference for `ck_net_tls_http_memory_release` in ingress shutdown. The memory-budget API had been exported/renamed to `ck_net_tls_http_memory_budget_release` for the response owner, but one shutdown call site still used the old static helper name.
- Both compilers also rejected the response-owner fence helper parameter type `ck_net_tls_http_response_owner_t`; the declared type is `ck_net_iocp_tls_http_response_owner_t`. Corrected the helper signature. No state-machine semantics or public response-owner behavior changed.
- While correcting status, removed a duplicated TLS transport paragraph from WORK_STATE and recorded the exact #1576 compile failure. Exact-head rerun is pending; no local MSYS2/UCRT64 test is claimed.

## 2027-01-02 — Fix response-owner scenario 20 binding order

- Exact-head workflow #1577 / ID 53293035214 compiled both UCRT64/OpenJDK 21 and CLANG64 ASan/UBSan profiles, then failed scenario 20 at tests/net/ck_iocp_tls_transport_test.c:2045.
- The test asserted ingress.request_bound immediately after the parser emitted MESSAGE_COMPLETE. The managed ingress contract sets response_pending at MESSAGE_COMPLETE, but request_bound is set only after a successful explicit ck_net_iocp_tls_http_ingress_bind_request() call.
- Corrected the scenario to assert response_pending && !request_bound, bind the current request, then assert request_bound. No production state-machine change was needed.
- Updated HTTP_RESPONSE_STATE.md, WORK_STATE.md and this log. Exact-head rerun is pending; no local MSYS2/UCRT64 test is claimed.

## 2027-01-02 — Retire request binding on terminal response drain

- Exact-head workflow #1578 / ID 53293609672 compiled on both UCRT64/OpenJDK 21 and CLANG64 ASan/UBSan, reached scenario 20, then failed the close-after-response assertion because ingress set `closing` and cleared `request_exposed` but retained `request_bound`.
- `request_bound` is the one-current-request binding gate. The keep-alive `response_drained()` branch already clears it before parser reset; the terminal close branch must also retire it when the current request stops being exposed. Added that reset before setting `closing`; parser terminality and no-reuse behavior are unchanged.
- Updated `HTTP_RESPONSE_STATE.md`, `WORK_STATE.md` and this log. Exact-head rerun pending; local MSYS2/UCRT64 was not run.


## 2027-01-02 — Correct response-owner memory reservation test lifetime

- Exact-head workflow #1579 / ID 53294316132 on HEAD `ac2cdb9c85e92c177b88abfa1e7fe8dfa5bb5b92` passed UCRT64 toolchain/environment setup and compilation, then failed scenario 20 at `tests/net/ck_iocp_tls_transport_test.c:2144`.
- The assertion expected only the ingress reservation while the response owner was still initialized in `CLOSE_REQUIRED`. The response-owner contract reserves its fixed inline serialization buffer for the full owner lifetime; response completion clears the serialized length but does not release the reservation. `ck_net_iocp_tls_http_response_owner_destroy()` is the release boundary.
- Corrected the regression to expect ingress + response-owner reservations before destroy and the ingress-only reservation after successful destroy. No production allocation/release behavior changed.
- Workflow #1579 failed in both UCRT64 and CLANG64; UCRT64 reached the assertion above. The exact CLANG64 first failing assertion is recorded from its job log before finalization. Corrected exact-head CI is pending. No local MSYS2/UCRT64 test is claimed.


## 2027-01-02 — Scenario 20 memory reservation lifetime and exact-head verification

- #1579 / ID `53294316132` tested terminal request-binding retirement and exposed a second assertion at line 2144. The response-owner reservation belongs to the owner lifetime, not serialized payload length; it is released only by successful destroy.
- Corrected scenario 20 to expect ingress + response-owner reservation before destroy and ingress-only after destroy. No production memory-release behavior was changed.
- Exact source/test HEAD `f03a5a0c0d818f1f4c7f6dba518c96cacdb613c5` passed workflow #1581 / ID `53294718029`: UCRT64/OpenJDK 21 and CLANG64 ASan/UBSan. Both logs contain scenario 19 and 20 success markers; UCRT64 Debug/Release builds passed.
- Git-tree recovery note: an intermediate tree assembly commit `e6061d03345ac88ccf5eba2f213fce376d211692` used a stale base tree and temporarily omitted files from the task-start HEAD. It was detected before treating its CI as evidence. Commit `f03a5a0c0d818f1f4c7f6dba518c96cacdb613c5` restores the complete `ac2cdb9` tree; comparison against that baseline shows only the intended test and document changes. Workflow #1580 on the intermediate commit is not evidence for the restored tree.

## 2027-01-02 — RFC 9112 staged TCP close research

- Read RFC 9112 §§9.6 and 9.8, RFC 8446 §6.1, Microsoft Winsock `shutdown`, `SIO_TCP_INFO`, `TCP_INFO_v0` and `closesocket` documentation, and pinned NGINX 1.30.4/Tomcat 11.0.25 source paths.
- Identified `TCP_INFO_v0.BytesInFlight` as a candidate ACK-evidence path after `shutdown(SD_SEND)`; documented the Windows 10 1703 / Server 2016 minimum support and the unresolved repository OS baseline. A peer EOF alone is insufficient because a client may half-close before it has received the response.
- Documented the required connection-layer send-shutdown gate, no-`SD_RECEIVE` rule, receive-side discard, ACK polling, IOCP retirement, test matrix, and unresolved drain resource policy in `HTTP_RESPONSE_STATE.md`, `CONNECTION_OWNERSHIP.md`, `REFERENCE_SOURCES.md` and `WORK_STATE.md`.
- No staged-close code was written because minimum Windows support/fallback and the total/idle deadlines, byte cap, concurrent-drain budget and unconfirmed-ACK fallback remain product decisions. NGINX/Tomcat defaults were not copied. Production listener admission remains disabled.


## 2027-01-02 — Verify TCP_INFO against the repository's Windows API target

- Both native build scripts pass `-D_WIN32_WINNT=0x0602`. Pinned MinGW-w64 `mstcpip.h` guards `SIO_TCP_INFO` and `TCP_INFO_v0` with `NTDDI_VERSION >= NTDDI_WIN10_RS2`; pinned `sdkddkver.h` maps the current pre-Windows-10 target to a lower `NTDDI_VERSION`. Direct use of these declarations therefore does not compile under the current target.
- Investigated the older `GetPerTcpConnectionEStats` alternative. It requires extended statistics to be enabled by `SetPerTcpConnectionEStats`, which Microsoft restricts to Administrators-group callers; the IPv4/IPv6 APIs are separate. It is not an appropriate default for an ordinary Ckarta server process.
- Updated the staged-close gate: explicitly decide whether to preserve the current Windows 8 API target or raise it to Windows 10 1703+, and define the fallback/UNCONFIRMED behavior before implementing ACK polling. No build target or runtime compatibility promise was changed.


## 2027-01-02 — Connection-owned TCP SEND half-close gate

- Added `ck_net_connection_t.send_shutdown` and `ck_net_connection_shutdown_send()`. The API enters the runtime submission gate, takes the existing connection lock, requires no active logical SEND, closes future SEND admission before calling Winsock `shutdown(SD_SEND)`, and leaves RECEIVE admission unchanged. A repeated transition returns `-ERROR_INVALID_STATE`; a concurrent active SEND returns `-ERROR_BUSY`; a later SEND returns `-WSAESHUTDOWN`. No new worker, socket, IOCP chain or lock was added.
- Extended `ck_iocp_connection_handler_test` to force partial WSASend chunks, prove half-close remains BUSY through partial completions, then verify exact response bytes followed by peer EOF and a subsequent RECEIVE after local SD_SEND. Existing completion-handler lifetime coverage remains in the same test.
- This is a connection-layer primitive only. It is not yet called by the TLS transport or response owner; TCP ACK evidence and the read-drain policy remain blocked on the Windows API target and bounded resource decisions.


## 2027-01-02 — Exact-head verification of connection SEND half-close

- Exact source/test HEAD `b5d2c3370a8c6de4c81426a4895ab2eb96c0c751` passed GitHub Actions workflow #1585 / ID `53296572648`.
- UCRT64/OpenJDK 21: environment verification, Build and test, Release build and cleanup all succeeded. Log markers include `CKARTA_IOCP_CONNECTION_COMPLETION_HANDLER_PIN_OK`, `CKARTA_IOCP_TLS_HTTP_REQUEST_SEQUENCE_EXHAUSTION_OK` and `CKARTA_IOCP_TLS_HTTP_RESPONSE_OWNER_PIPELINE_OK`.
- CLANG64/ASan+UBSan: native test job succeeded; log includes `CKARTA_IOCP_CONNECTION_COMPLETION_HANDLER_PIN_OK` and `CKARTA_CLANG64_ASAN_UBSAN_OK target=x86_64-w64-windows-gnu tests=25`.
- The test verifies the new partial-SEND half-close gate and post-half-close RECEIVE. It does not claim TLS staged close, peer ACK evidence, or production response-owner integration. Local MSYS2/UCRT64 testing remains NOT RUN.


## 2027-01-02 — Adopt SIO_TCP_INFO and add connection-owned TCP statistics query

- Product decision: use `SIO_TCP_INFO` / `TCP_INFO_v0`; drop the Windows 8/8.1 API baseline. Set both UCRT64 and CLANG64 compiler profiles to `_WIN32_WINNT=0x0A00` and `NTDDI_VERSION=0x0A000003`, matching MinGW-w64's `NTDDI_WIN10_RS2` header gate and Microsoft's Windows 10 version 1703 / Windows Server 2016 minimum.
- Added `ck_net_connection_query_tcp_info()`. It passes version 0 to synchronous `WSAIoctl(SIO_TCP_INFO)`, returns the full caller-owned structure, holds the runtime submission gate and existing connection lock across the call, rejects a closing/closed socket, validates the returned structure size, clears output on failure and preserves Winsock error values. It does not create another IOCP operation or completion owner.
- Extended `ck_iocp_connection_handler_test` to query a real accepted ESTABLISHED socket and reject a query after socket close, including output clearing. The new marker is `CKARTA_IOCP_CONNECTION_TCP_INFO_OK`.
- Updated `BUILD_SYSTEM.md`, `PROJECT_CONTRACTS.md`, `CONNECTION_OWNERSHIP.md`, `HTTP_RESPONSE_STATE.md`, `REFERENCE_SOURCES.md` and `WORK_STATE.md`. `DOCUMENT_MAP.md` is unchanged because canonical ownership and routes did not move.
- Bounded reference review: NGINX 1.30.4 `ngx_http_set_lingering_close()` / `ngx_http_lingering_close_handler()` and `ngx_ssl_shutdown()`; Tomcat 11.0.25 `Http11Processor.endRequest()`; NGINX advisories CVE-2026-137663 and CVE-2026-118899. Findings and Ckarta-specific regression implications are recorded in `REFERENCE_SOURCES.md`.
- Full staged read-drain is not implemented: total/idle deadlines, discarded-byte cap, simultaneous-drain budget and unconfirmed-ACK outcome still need explicit product policy. Keep `CLOSE_REQUIRED` disconnected from staged transport close; production listener admission remains disabled.
- Exact-head source/test CI: workflow #1587 / ID `53300573818`, HEAD `0b92fd5804be6361242c265f35c0dfd911634fe7`, completed successfully in both jobs. UCRT64/OpenJDK 21 passed environment verification, Debug build/test (including `CKARTA_IOCP_CONNECTION_TCP_INFO_OK`), Release build, PE mitigation/import-closure audits and cleanup. CLANG64/ASan/UBSan passed 25 executables (24 standalone native C plus one native JNI integration), including the TCP-info test marker.
- Local MSYS2/UCRT64 and local CLANG64 builds were NOT RUN; `log/compile.log` and `log/sanitizer.log` were not rewritten with current hosted results.


## 2027-01-02 — Refine staged TCP close/read-drain contract

- Re-read the current TLS transport, connection SEND/RECEIVE owners, response owner, connection headers and their current tests. The transport's `LOCAL_CLOSING` path still closes the SOCKET after local TLS SEND completion; its `want_read = 0` means it does not implement a continuing raw TCP discard phase. `CLOSE_REQUIRED` remains separate.
- Verified the official Microsoft Winsock `shutdown` contract and its documented graceful-disconnect sequence: `shutdown(SD_SEND)`, continue `WSARecv` until a successful zero-byte result, then `closesocket`. `SD_SEND` preserves receive and FIN follows acknowledgement of queued data; `SD_RECEIVE` can reset when receive-queue data exists or arrives later.
- Refined the optional ACK branch: after every response and TLS-alert SEND has retired and future SEND admission is closed, `TCP_INFO_v0.BytesInFlight == 0` is a candidate TCP-layer early-stop signal. It does not prove remote application consumption. Added the official `TCPSTATE` reference but did not adopt a state enum as an ACK predicate.
- Rechecked RFC 9112 §9.6 and §9.8. A TCP half-close before the response is complete cannot suppress a valid final response; after response completion, peer EOF is one allowed staged-close stop condition. TLS `close_notify` and TCP ACK are separate signals.
- Bounded source review: pinned NGINX 1.30.4 performs TLS shutdown before write-side shutdown and restores raw `ngx_recv` for its fixed-buffer lingering phase with an absolute deadline and per-read idle timeout. Pinned Tomcat 11.0.25 disables request-body swallowing for an error that already requires close; its `maxSwallowSize` is not TCP drain policy. NGINX advisories CVE-2026-137663 and CVE-2026-118899 inform buffer-lifetime and bounded-progress regressions but do not imply Ckarta exposure.
- Updated the canonical staged-close design in `HTTP_RESPONSE_STATE.md`, added its ownership cross-reference in `CONNECTION_OWNERSHIP.md`, and completed Windows/Nginx/Tomcat references in `REFERENCE_SOURCES.md`. Updated `WORK_STATE.md` and this handoff. `DOCUMENT_MAP.md` is unchanged because ownership/routing did not move.
- No source or test code changed: the timer/ACK-poll owner, absolute/idle deadlines, byte cap, concurrent-drain budget, and exhaustion fallback still require explicit policy and configuration ownership. No timeout or byte defaults were invented; `CLOSE_REQUIRED` remains disconnected. Production listener admission remains disabled.
- Task-start exact HEAD `74e72445c6d5401503b0f7d5abd943dc45264c6b` had hosted workflow #1589 / ID `53301188849` succeed in UCRT64/OpenJDK 21 and CLANG64 ASan/UBSan. This is evidence for task-start HEAD, not for the documentation commit created by this entry. No local MSYS2/UCRT64 test was run; manual compile/sanitizer logs were not rewritten.


## 2027-01-02 — Separate pre-response TCP EOF from TLS close-notify

- Re-read the TLS RECEIVE callback, transport pump, TLS engine EOF notification and the existing unexpected-transport-EOF test before advancing the staged-close implementation.
- Verified the current sequence: a zero-byte RECEIVE sets `transport_eof_pending`; the transport pump calls `ck_tls_session_notify_transport_eof()` once staged ciphertext is empty; the TLS engine closes the BIO write side with `BIO_shutdown_wr()`. The existing `unexpected_transport_eof_rejected()` regression expects a subsequent `SSL_read_ex()` to return `CK_TLS_ERROR` when TCP EOF arrives without TLS `close_notify`.
- RFC 9112 §9.3.2 warns that a client TCP half-close does not mean it no longer wants the response. The repository has no regression proving a complete HTTP request still receives its final response when the peer TCP send direction closes first. Also not established: incomplete request behavior after that FIN and pipelined data/FIN ordering. Do not claim these schedules are already handled.
- Persisted the newly discovered pre-response EOF gate and required positive/negative/pipeline regressions in `HTTP_RESPONSE_STATE.md`; added its callback/lease lifetime cross-reference in `CONNECTION_OWNERSHIP.md`; recorded the code/test provenance in `REFERENCE_SOURCES.md`; updated `WORK_STATE.md` and this handoff.
- No source or test code changed. The next code slice is blocked until TCP EOF is separated from TLS `close_notify` without weakening unexpected-truncation handling; the post-response drain policy (deadlines, byte cap, concurrency admission and unconfirmed-ACK fallback) remains independently unresolved. `DOCUMENT_MAP.md` is unchanged because canonical ownership/routing did not move.
- Task-start HEAD `0351f8867e34b2273eae1f0657d9e3e2a67b4b51` passed exact-head hosted workflow #1590 / ID `53304351591`; this evidence predates this documentation commit and does not verify it. No local MSYS2/UCRT64 or local CLANG64 build/test was run.


## 2027-01-02 — Defer peer TCP EOF until HTTP plaintext is consumed

- Changed ck_net_tls_transport_pump_locked() so TCP EOF is forwarded to the TLS BIO immediately only while the TLS transport remains in HANDSHAKING. If the handshake completes and state becomes OPEN, transport_eof_pending remains pending and keeps the existing plaintext event signalled.
- Changed ck_net_iocp_tls_transport_read_plaintext() to drain the TLS plaintext ring/pump before notifying the TLS BIO of EOF. It forwards EOF only when the ring is empty and the HTTP consumer requests more input; the existing unexpected-EOF TLS error path remains fail-closed. No TCP FIN is synthesized into TLS close_notify.
- Added managed loopback scenario 21: complete Connection: close request + a second pipelined request + client shutdown(SD_SEND). The test checks the exact response reaches the client and the later request is not exposed after close intent. Added scenario 22: incomplete headers + TCP FIN returns transport error with no request exposure or synthetic 408/413.
- Updated HTTP_RESPONSE_STATE.md, CONNECTION_OWNERSHIP.md, WORK_STATE.md, and REFERENCE_SOURCES.md to make the implemented timing/ownership boundary explicit. DOCUMENT_MAP.md is unchanged because canonical ownership and routing did not move.
- Post-response staged raw TCP drain remains a separate blocked slice: total/idle deadlines, byte cap, concurrent-drain budget, ACK timer ownership and unconfirmed-ACK fallback still require explicit policy. CLOSE_REQUIRED remains disconnected from fast-close; production listener admission remains disabled.
- Source/test commit 166ce5fba2ff5cb41ef159d3b4662513d999e0b6 triggered exact-head hosted workflow #1594 / ID 53306959096; the run was in progress when this entry was written. No local MSYS2/UCRT64 or CLANG64 build/test was run. The final documentation-aligned HEAD has its own CI gate.



## 2027-01-02 — Staged-drain owner and exact byte-cap implementation plan

- Re-read the managed ingress policy, event/deadline code, thread model, network shutdown coordinator and connection RECEIVE submission path to resolve which existing owners can be reused.
- Verified that ck_net_tls_http_ingress_init_managed_from_consumer() copies the caller-supplied ck_net_tls_http_ingress_policy_t by value. The single protocol consumer owns absolute GetTickCount64() phase deadlines and nearest-deadline waits outside all transport/connection locks. This is the best existing wait-owner pattern, but the current HTTP next_event_wait API is terminal after CLOSE_REQUIRED and must not be reused to parse raw drain bytes.
- Verified that ck_net_tls_http_memory_budget_t is a bytes reservation, not an active-drain count. ck_net_iocp_network_shutdown_t is a terminal teardown coordinator that stops admission and aborts/drains owners; it is not a live staged-close admission service. A separate process-wide active-drain budget is required if concurrent drains are bounded.
- Verified the exact receive limit: CK_NET_RECEIVE_BUFFER_SIZE is 16384U; ck_net_connection_post_receive() has no requested-length argument; its admitted path allocates the full buffer and sets operation->buffer_length to the full capacity. A strict byte cap must be enforced in the next WSABUF length on the existing single RECEIVE chain. Completion-only accounting would allow a final-buffer overshoot.
- Candidate wait model: retain the single protocol consumer as the deadline/event waiter, use GetTickCount64() and the nearest absolute/idle/(optional) ACK poll deadline, and add a separate drain progression path after CLOSE_REQUIRED. Do not add a per-connection timer thread or use the AcceptEx retry timer as a generic timer service. ACK polling remains optional.
- Open decisions before implementation: immutable drain-policy ranges/default source; canonical process-level active-drain budget owner/capacity; behavior when admission is exhausted before TLS close_notify; ACK polling inclusion and interval; terminal UNCONFIRMED outcome when a bound ends before ACK; and receive-length API shape. These decisions are required before connecting CLOSE_REQUIRED. No source/test code changed in this planning slice. Source/test workflow #1594 and documentation HEAD workflow #1595 both passed in UCRT64 and CLANG64 jobs. No local MSYS2/UCRT64 or CLANG64 test was run.


## 2027-01-02 — Add length-limited IOCP RECEIVE submission and skip documentation-only CI

- Added `ck_net_connection_post_receive_limited()`, validating a nonzero requested size no larger than 16,384 bytes before allocation and passing that exact capacity through the operation-owned buffer to `WSARecv`. The existing full-size API delegates to it, so operation, lock, runtime-admission, single RECEIVE-chain, result, callback and lease contracts are unchanged.
- Extended `iocp-connection-handler` loopback coverage for zero/oversized rejection and a four-byte peer payload. The test consumes only the first three bytes using submissions no larger than the remaining three-byte allowance, then receives the final byte with a one-byte request; it allows legitimate provider partial completions and checks each result's exact capacity. Marker: `CKARTA_IOCP_CONNECTION_RECEIVE_LENGTH_LIMIT_OK`.
- Added the documentation-only GitHub Actions rule to `WORKING_RULES` and its detailed owner, `EVIDENCE_AND_VERIFICATION.md`. Added matching push/PR `paths-ignore` filters for Markdown, `docs/`, root `WORKING_RULES`, the root security-review text and generated logs; manual dispatch remains available. The task-start documentation-only HEAD `8505c82a76a268e3e014c23186150c051203d061` unnecessarily triggered workflow #1596 / ID 53308107993. The filter's skipped-check implication for future branch protection is recorded in both CI/build documentation.
- Updated `BUILD_SYSTEM.md`, `CONNECTION_OWNERSHIP.md`, `HTTP_RESPONSE_STATE.md` and `WORK_STATE.md`; refreshed this handoff. `DOCUMENT_MAP.md` is unchanged because document ownership and routing did not move.
- Reused the existing RFC 9112 §9.6 and pinned NGINX 1.30.4/Tomcat 11.0.25 review. NGINX's TLS-shutdown/lingering-read sequence supports asynchronous transition plus bounded discard; Tomcat's `endRequest()` avoids swallowing input after an error requiring close. Neither project's timeout, byte or thread defaults are adopted. The recorded NGINX discard UAF and TLS read-loop advisories remain test inspiration only, not Ckarta exposure evidence.
- Exact verification of this new HEAD: PENDING at write time; the current commit changes source, tests and workflow, so the two hosted CI jobs are expected to run. No local MSYS2/UCRT64 or CLANG64 test was run; checked-in manual logs were read but not rewritten with hosted output.


## 2027-01-02 — Hosted CI completion and test corrections

- The first implementation commit `0a434ad253c7736bb54c0dc4ceb90045c93aa4ac` ran as workflow #1597 / ID `53311239794`. UCRT64 failed because the initial test version submitted a RECEIVE before reading the response and then attempted to submit another RECEIVE while `receive_active` was still set. The same run's CLANG64 compile failed under `-Werror` on `"LATE" + bounded_received` (`-Wstring-plus-int`).
- Commit `ce91fd87b5a6c6ba8f09e3482948213e8290d8d5` removed the premature RECEIVE submission. Workflow #1598 / ID `53311289753` passed UCRT64 Debug build/tests, Release build and cleanup, but CLANG64 still exposed the string-literal pointer-arithmetic warning.
- Commit `745aae03670a534edd4b58604ae1ec12605a4608` introduced the named `late_bytes[]` array and uses `late_bytes + bounded_received`. Exact-head workflow #1599 / ID `53311481754` then passed both jobs: UCRT64/OpenJDK 21 Debug build/tests, Release build and cleanup; CLANG64 ASan/UBSan all 25 native executables (24 standalone C tests plus one native JNI integration). Both logs contain `CKARTA_IOCP_CONNECTION_RECEIVE_LENGTH_LIMIT_OK`; CLANG64 also emitted `CKARTA_CLANG64_ASAN_UBSAN_OK`.
- No local MSYS2/UCRT64 or CLANG64 build/test was run. Hosted results apply to exact source/test HEAD `745aae03670a534edd4b58604ae1ec12605a4608`. The subsequent documentation-only state update is excluded by `paths-ignore` and does not change build inputs.


## 2027-01-02 — Approve bounded staged TCP drain policy

- Completed the staged-close policy review against the existing ingress deadlines, length-limited RECEIVE primitive, connection SEND half-close, TCP_INFO query and local TLS fast-close path.
- Approved a copied immutable drain policy with finite positive total/idle deadlines and raw-byte ceiling, plus a distinct process-wide active-drain count. Validation ranges are representability bounds, not guessed deployment defaults; the production bootstrap/configuration owner must choose defaults before listener admission.
- Total time begins after response-fence completion and drain admission and covers TLS alert, `SD_SEND` and discard. Idle time begins with the first raw RECEIVE and refreshes only on positive retired bytes. Exact byte cap is enforced at RECEIVE submission with no overshoot.
- Drain admission occurs before TLS shutdown. Full budget falls back to the existing TLS local graceful-close path without half-close and is recorded as `FAST_CLOSE_FALLBACK`. Slot release waits for terminal drain and IOCP operation/result/callback/lease retirement.
- Version 1 omits ACK polling and ACK-based early stop; `TCP_INFO_v0` is not a drain predicate. Peer EOF, byte cap, idle/total deadline and I/O error are the terminal paths; bound exhaustion is `UNCONFIRMED`.
- Rechecked pinned NGINX 1.30.4 `ngx_http_set_lingering_close()`, `ngx_http_lingering_close_handler()`, and `ngx_ssl_shutdown()`; Tomcat 11.0.25 `Http11Processor.endRequest()`, `Http11InputBuffer.endRequest()`, and identity/chunked filter `end()`. The former provides an implementation comparison for TLS shutdown, write-half-close and bounded raw discard; the latter confirms rejected-body swallowing is distinct from TCP drain. No defaults or event mechanisms copied. Existing NGINX advisory findings remain test inspiration, not exposure evidence.
- Documentation owners updated: `HTTP_RESPONSE_STATE.md` (protocol/policy), `CONNECTION_OWNERSHIP.md` (RECEIVE/budget/lease lifetime), `WORK_STATE.md` (current gate), and `LAST_WORK_REPORT.md` (handoff). `DOCUMENT_MAP.md` unchanged because ownership/routing did not move. No source/test files changed.
- Verification boundary: source/test parent HEAD `745aae03670a534edd4b58604ae1ec12605a4608` passed exact-head workflow #1599 / ID `53311481754`; the docs-only branch HEAD `6fc5d6de0aa97d7c4679c439e39f084cf1a8c24e` has no check runs by the path-filter rule. No local MSYS2/UCRT64 or CLANG64 tests were run. GitHub integration cannot inspect local working-tree state.


## 2027-01-02 — Add staged-drain policy validation and active admission budget

- Added `ck_net_tls_http_drain_policy_t` and `ck_net_tls_http_drain_policy_validate()` for finite positive total/idle deadlines and raw-byte cap, enforcing idle <= total and representability limits.
- Added `ck_net_tls_http_drain_budget_t` with a fixed process-wide active-drain capacity and Interlocked compare/exchange reserve/release. Destroy is BUSY while active slots remain; underflow and exhausted capacity are rejected.
- Added `test_staged_drain_policy_and_budget()` in the existing TLS/HTTP transport test executable. It covers valid/invalid policy, capacity exhaustion, BUSY destroy, release underflow, slot reuse and final destroy. It does not yet cover concurrent admission or ingress-owner integration.
- Updated `HTTP_RESPONSE_STATE.md`, `CONNECTION_OWNERSHIP.md`, `WORK_STATE.md` and this handoff. `DOCUMENT_MAP.md` remains unchanged; ownership routing is unchanged.
- Exact source/test commit `7fc59adac1a0d0507b2207612fc4f4cbb7e6f428` triggered workflow #1600 / ID `53313085288`. At documentation time, both UCRT64 Build and test and CLANG64 ASan/UBSan test stages were still running; result PENDING. Previous exact-head workflow #1599 passed. No local tests were run.


## 2027-01-02 — Exact-head CI passed for staged-drain policy primitives

- Source/test HEAD `7fc59adac1a0d0507b2207612fc4f4cbb7e6f428` passed exact-head GitHub Actions workflow #1600 / ID `53313085288`.
- UCRT64/OpenJDK 21 completed environment verification, Debug build/tests, Release build and generated-build cleanup. Its log contains `CKARTA_TLS_HTTP_DRAIN_POLICY_BUDGET_OK` and Debug/Release `CKARTA_BUILD_OK`.
- CLANG64 completed ASan/UBSan across all 25 instrumented native executables (24 standalone native C tests plus one native JNI integration); its log contains the new marker and `CKARTA_CLANG64_ASAN_UBSAN_OK target=x86_64-w64-windows-gnu tests=25`.
- The logs also contain the intentional injected Java task exception used by the JNI failure-to-503 regression, followed by `CKARTA_JNI_NATIVE_REJECTION_FAILED_RESOURCE_503_OK`; both jobs concluded SUCCESS. This is expected test output, not a CI failure.
- No local MSYS2/UCRT64 or CLANG64 tests were run. The hosted results apply to the exact source/test commit above; subsequent commits in this slice update documentation only.

## 2027-01-02 — Verify concurrent staged-drain admission capacity

- Added a Windows event-gated test with 16 already-created worker threads contending for a process-wide active-drain budget of four slots.
- The test requires exactly four successful Interlocked reservations, twelve capacity-exhaustion results, zero unexpected results, and an observed active count of four; the main test thread then releases all four slots and destroys the budget.
- Marker: `CKARTA_TLS_HTTP_DRAIN_BUDGET_CONCURRENT_ADMISSION_OK`. This covers concurrent reserve contention only; it does not claim ingress-owner lifetime integration or a working raw-drain state machine.
- Updated `CONNECTION_OWNERSHIP.md`, `HTTP_RESPONSE_STATE.md`, and `WORK_STATE.md`. `DOCUMENT_MAP.md` remains unchanged because canonical ownership did not move.
- The task-start branch HEAD was `eb291c2e99fe31c5432bd6dbbec198eec7cd0a53`; compare against policy-primitive source/test commit `7fc59adac1a0d0507b2207612fc4f4cbb7e6f428` showed eight documentation-only commits and no code changes. Previous exact-head workflow #1600 / run `53313085288` passed both UCRT64/OpenJDK 21 and CLANG64 ASan/UBSan jobs.
- New source/test verification is PENDING until the exact pushed HEAD completes hosted CI. No local MSYS2/UCRT64 or CLANG64 tests were run. The GitHub integration cannot inspect the user's local working tree.


## 2027-01-02 — Record the staged-drain transport event seam

- Source-traced `ck_net_iocp_tls_transport_completion()`, the TLS transport pump and event signalling, ingress `response_drained()`, managed `next_event_wait()`, and ingress shutdown.
- Verified that current `LOCAL_CLOSING` discards a successful already-pending RECEIVE without raw-byte accounting or RECEIVE rearm; the pump closes the SOCKET after local TLS shutdown and SEND/ciphertext retirement. Current code does not perform TCP send half-close plus raw discard.
- Verified that the existing plaintext/terminal event remains signalled during `LOCAL_CLOSING`, while ingress `response_drained(owner, 0)` sets `closing` and the current managed wait API rejects further calls. These are concrete reasons not to connect `CLOSE_REQUIRED` to the current fast-close or reuse its event as a drain wake.
- Persisted the implementation constraint and open event/wakeup design in `HTTP_RESPONSE_STATE.md` and `CONNECTION_OWNERSHIP.md`; added WORK_STATE §19. No source/runtime behavior or document ownership changed; `DOCUMENT_MAP.md` remains unchanged.
- Event choice remains OPEN until all existing event consumers are audited. The next design must define reset/acknowledgement and lost-wakeup behavior, how retired raw RECEIVE outcomes reach the single consumer, how limited re-submission is admitted, and how cancellation/result/callback/lease retirement precedes drain-slot release.
- Concurrent-admission source/test commit `f1f9a0402599017ae4261bbadec9eb99508e9998` is under hosted workflow #1601 / run `53314520078`; its result is still PENDING at this documentation update. This docs-only commit is excluded by the repository CI path filter and does not change the source/test inputs. No local tests were run.

## 2027-01-02 — Correct a TLS fence test TOCTOU race exposed by CLANG64 CI

- Hosted workflow #1601 / run `53314520078` on source commit `f1f9a0402599017ae4261bbadec9eb99508e9998` completed with UCRT64 SUCCESS and CLANG64 FAILURE.
- UCRT64 log contains `CKARTA_TLS_HTTP_DRAIN_BUDGET_CONCURRENT_ADMISSION_OK`; Debug tests, Release build and cleanup succeeded.
- CLANG64 log failed in the existing `test_tls_transport_write_fence()` at the assertion expecting `release_outbound_fence()` to return BUSY after a separate `outbound_fence_drained()` query returned false. The two calls lock independently; a successful SEND completion can happen between them, making release success valid. This is a test TOCTOU race, not an observed failure of the concurrent budget reserve operation.
- Updated the test to accept BUSY only if still pending at release, or success if SEND completion wins before release. It tracks whether the fence has already been released to prevent duplicate release. No production code changed.
- Updated `HTTP_RESPONSE_STATE.md`, `WORK_STATE.md`, and this log. The next exact-head CI result is pending. No local tests were run.

## 2027-01-02 — Corrected exact-head CI passed and drain mailbox design selected

- Exact source/test SHA `9c82e17b9049afdc7ac2df9cc94c81192f9506e8` passed GitHub Actions workflow #1602 / run `53315100814` (https://github.com/einekuhmachtmuh/Ckarta/actions/runs/53315100814).
- UCRT64/OpenJDK 21 passed environment verification, Debug build/tests, Release build and generated-build cleanup. The UCRT64 log contains `CKARTA_TLS_HTTP_DRAIN_BUDGET_CONCURRENT_ADMISSION_OK`, `CKARTA_BUILD_OK mode=debug` and `CKARTA_BUILD_OK mode=release`.
- CLANG64 ASan/UBSan passed all 25 instrumented native executables; its log contains both `CKARTA_TLS_HTTP_DRAIN_BUDGET_CONCURRENT_ADMISSION_OK` and `CKARTA_CLANG64_ASAN_UBSAN_OK target=x86_64-w64-windows-gnu tests=25`.
- The run includes the test-only fix for the fence query/release TOCTOU exposed in #1601. No production transport code changed in this slice.
- Completed the source/test consumer audit: ingress and TLS tests consume the manual-reset plaintext event; the response owner exposes the TLS write event for WANT/fence progress; non-TLS connection-consumer events are separate. Existing event contracts must remain unchanged.
- Selected and documented a separate transport-owned manual-reset drain event plus one-result mailbox. The callback publishes bytes/error/EOF/retirement tick under transport lock while callback-pinned; the single consumer takes the mailbox and resets the event under the same lock, preventing lost wakeups. Only after the result is taken may ingress rearm the existing single limited RECEIVE. Full lifecycle ordering is recorded in `HTTP_RESPONSE_STATE.md` and `CONNECTION_OWNERSHIP.md`.
- Updated `WORK_STATE.md` through §21 and replaced `LAST_WORK_REPORT.md`. `DOCUMENT_MAP.md` remains unchanged because canonical file ownership/routing did not change.
- CI applies to exact source/test SHA above. The current commit is documentation-only and changes no source/test input. No local MSYS2/UCRT64 or CLANG64 tests were run.


## 2027-01-02 — Refine staged-drain implementation gate after source race audit

- Re-read the current transport pump, RECEIVE completion callback, graceful-close and destroy code at branch HEAD 41a3d2e9f022d56b9c5b310ffe3bba038c0249d7.
- Found a concrete pre-half-close race: existing fast-close closes the socket after local TLS shutdown/SEND retirement, so it cannot be followed by shutdown(SD_SEND). Further, a RECEIVE retired in LOCAL_CLOSING is silently discarded after local shutdown but is staged as TLS ciphertext before local shutdown completes. A mailbox added only after half-close would therefore lose byte-cap accounting or violate opaque raw discard.
- Refined the staged path: reserve admission and enter a distinct staged-close mode before local TLS shutdown; keep the socket open; route every later RECEIVE completion, including the already-outstanding operation, to the raw mailbox; wait for close-notify SEND retirement; perform connection-owned shutdown(SD_SEND); then rearm the same limited RECEIVE only after the one-slot mailbox is taken/reset. Ingress owns byte/deadline policy; transport owns operation/mailbox/event lifetime.
- Clarified deadline semantics: the total deadline includes TLS close-notify and half-close; the idle deadline starts with the first RECEIVE submitted in raw-drain mode and refreshes only on positive retired bytes. A RECEIVE already pending at admission counts toward the byte cap.
- Updated HTTP_RESPONSE_STATE.md, CONNECTION_OWNERSHIP.md, WORK_STATE.md and this log. Replaced LAST_WORK_REPORT.md. DOCUMENT_MAP.md remains unchanged because canonical ownership/routing did not move.
- No source or test code changed. The documentation-only commit does not require GitHub Actions under the repository path-filter rule. No local tests were run; prior source/test SHA 9c82e17b9049afdc7ac2df9cc94c81192f9506e8 remains the latest exact-head CI-verified source baseline (workflow #1602 / run 53315100814).
