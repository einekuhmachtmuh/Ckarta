# Last Work Report — 2026-12-30

## Scope and verification baseline

Read the extensionless root WORKING_RULES first, then followed WORK_PROMPT, DOCUMENT_MAP, WORK_STATE, naming/Markdown rules and the owning documents for JNI, startup, thread model, IOCP connection ownership, cancellation, and reference sources.

The product remains a Windows x64 / MSYS2 UCRT64 / OpenJDK 21 smoke executable with transport-independent HTTP components and standalone IPv4 Winsock/IOCP listener/connection slices. It is not yet a production HTTP server: network IOCP workers, connection registry/request identity integration, HTTP byte-stream input/output integration, TLS, Servlet mapping/security enforcement and production network shutdown drain remain unimplemented.

The last source/test commit in this work slice is `3a33bcef4f05eb3a999681013055e8a8c241f4a5`. Windows UCRT64 Actions run #1078 (ID 52661948688) passed environment verification, Debug Build and test, Release build and Clean. The exact tested source commit is distinct from the newer documentation-only branch HEAD `e42d44dfa94f5df442bad64bca2b481f76e4a1c2`; the latest documentation HEAD has its own workflow run in progress at report preparation time.

## Omissions found in the previous handoff

Two implementation omissions were found by rereading the source rather than relying on the prior report.

1. **JVM/runtime storage was not actually pinned on every failure path.** The previous code correctly made `ck_runtime_destroy()` refuse to free its queue while `runtime->vm != NULL`, but `ck_runtime_init()`'s startup-failure rollback still unconditionally destroyed the completion queue, deleted the runtime lock and cleared the runtime. The main entry point also held runtime/config/request state on the stack, so a no-op destroy could not keep the backing memory alive after main returned. Some shutdown-error branches freed the borrowed `config.class_path` while the runtime could still be pinned. The dispatch smoke worker also used a stack `ck_worker_args` record and would return after a failed join while the worker might still reference it.

2. **Remote abortive peer reset had not been distinguished from graceful EOF or local cancellation.** The IOCP test previously covered graceful FIN and local closesocket cancellation, but not a remote abortive close. The first regression over-constrained the expected status to the Winsock API-level `WSAECONNRESET`; Windows IOCP actually returned Win32 status 64 in the test runner.

## Implementations and test results

### JNI bootstrap and runtime lifetime

- `ck_runtime_init()` now confirms bootstrap-thread termination before cleanup. If the wait fails, it records the OS error, requests shutdown and preserves the runtime, queue, synchronization objects and thread handle. After a successful join, it only calls `ck_runtime_destroy()` if `runtime->vm == NULL`; a still-live JVM pins the runtime and queue.
- `main()` now gives the configuration, runtime and request objects static duration. All post-runtime failure exits use `cleanup_runtime_if_safe()`: runtime cleanup is attempted first, and the configuration/class-path allocation is freed only after runtime synchronization has actually been destroyed.
- `ck_runtime_dispatch_async_smoke()` now allocates its worker-argument record on the heap. If join fails, it deliberately retains that record and documents that the caller must retain the runtime, request objects and borrowed body buffers until process termination.
- `tests/jni/ck_runtime_completion_test.c` verifies the destruction guard: a non-NULL VM pointer prevents runtime/queue cleanup; after clearing the VM pointer, cleanup succeeds.
- This is a real safety correction to the previous handoff. However, the guard test uses a sentinel non-NULL VM pointer; it does not simulate an actual failing `DestroyJavaVM()` call or a failed Windows thread wait. Those rare failure paths still need injectable fault tests.

**CI:** Run [#1077](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/52661892439), commit `481f26d9b5f9a21aaa1734b1049ee3b4cd105e23`, passed all Windows UCRT64 steps for the first runtime-storage correction. Run [#1078](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/52661948688), commit `3a33bcef4f05eb3a999681013055e8a8c241f4a5`, passed all steps after all main shutdown-error exits were routed through the safe cleanup helper.

### Peer reset, EOF and local close cancellation

- Added a loopback test where the client sets `SO_LINGER={1,0}` and abortively closes while the server has a pending `WSARecv`.
- The required result is a failed receive with zero bytes, `cancelled_by_close == false`, and `peer_eof == false`. Graceful FIN remains a successful zero-byte receive with `peer_eof == true`. A local owner-initiated `closesocket` remains separately classified by `cancelled_by_close`.
- The first strict test expected `WSAECONNRESET` and failed. A diagnostic run observed raw IOCP completion status 64 (`ERROR_NETNAME_DELETED`). The final test accepts either Winsock `WSAECONNRESET` or the observed Win32 `ERROR_NETNAME_DELETED`, without translating or rewriting `ck_net_io_result_t.error`.
- The raw status is important: Microsoft documents `WSAECONNRESET` as the Winsock semantic for a remote stream reset, but `GetQueuedCompletionStatus` reports failed-I/O status through `GetLastError`, which is the Win32 status namespace. Microsoft lists `ERROR_NETNAME_DELETED` (64) as “The specified network name is no longer available.” This observed code is not claimed to be a universal mapping from `WSAECONNRESET`.
- The reset/EOF/local-cancellation distinction passed Windows UCRT64 Actions run [#1076](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/52661807794), commit `7167ddd5410c6d35f998facffce210fc27bf44c7`.

### Previously completed security follow-up still verified

- Pointer-free JNI completion ABI, fatal handling of unknown private completion status, explicit HTTP/0.9 rejection, stack protector and PE mitigation audit passed run [#1059](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/52657364472).
- Same-connection normal concurrent receive/send and close-time double-completion retirement passed run [#1061](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/52657987940).
- Fatal completion test assertions for `shutdown_requested` and `shutdown_status` passed run [#1063](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/52658710347).
- Runs #1076, #1077 and #1078 also passed Debug Build and test, Release build and Clean. Debug/release PE audits report `DllCharacteristics=0x0160` (HIGH_ENTROPY_VA, DYNAMIC_BASE and NX_COMPAT), and PE import closure reports `roots=2`.

The initial peer-reset runs #1065 and #1070 failed because the test assumed only `WSAECONNRESET`; #1070 supplied the raw diagnostic status 64. The test was corrected based on that observation and the official API boundaries, then passed in #1076. The failure was not hidden or counted as a passing run.

## Canonical documents updated

- `docs/CANCELLATION_MODEL.md`, `docs/CONNECTION_OWNERSHIP.md`, `docs/EVENT_BACKEND.md`: record remote abortive reset vs graceful EOF vs local close cancellation, exact-once operation retirement, and the observed Win32 completion status.
- `docs/REFERENCE_SOURCES.md`: add Microsoft WSARecv, closesocket, GetQueuedCompletionStatus and system-error references. Winsock semantic errors and raw IOCP/Win32 completion statuses are kept distinct.
- `docs/JNI_ABI.md`, `docs/THREAD_MODEL.md`, `docs/STARTUP_STATE_MACHINE.md`, `docs/ENTRYPOINT_DESIGN.md`: specify process-lifetime retention of the callback binding, closed queue, runtime, locks, JVM module, class-path/configuration, requests and worker args if JVM destruction or worker/bootstrap joining fails. Also clarify that the software/JNI completion IOCP is separate from the standalone socket-associated network IOCP.
- `docs/WORK_STATE.md`, `docs/WORK_LOG.md` and this report: record the discovered omission, the corrective changes, evidence and pending gates.

No duplicate root rule, specialist document or document owner was added; existing document ownership remained authoritative.

## Remaining gates

1. Add fault-injection seams/tests for actual `DestroyJavaVM()` failure, bootstrap-thread join failure and dispatch-worker join failure. Current CI verifies the guard and normal teardown, not those injected failure cases.
2. Expand IOCP close-vs-success coverage across repeated/multiple operations, peer-reset variants, stale-generation reuse, multi-connection peer disconnect and global shutdown drain.
3. Integrate request/owner/lifetime tokens into production network completion handling. The standalone owner currently validates runtime completion key and connection generation only.
4. Integrate Winsock receives/sends with HTTP input/parser and response output cursors; test framing, pipelining, backpressure, response status and close behavior.
5. Add production IOCP worker pool/sharding and process/JVM shutdown drain before claiming a complete network server.
6. TLS/SNI/Host/client-certificate binding, Servlet routing/security constraints and Servlet 6.1 TCK remain unimplemented.
7. Clang/LLVM ASan/UBSan profile, fuzzing, PowerShell isolated-PATH runtime probe, independent clean-machine launch and reproducible Windows benchmarks remain unverified.

## Verified external authority

Microsoft, *WSARecv function (winsock2.h)*:
https://learn.microsoft.com/en-us/windows/win32/api/winsock2/nf-winsock2-wsarecv

Microsoft, *closesocket function (winsock.h)*:
https://learn.microsoft.com/en-us/windows/win32/api/winsock/nf-winsock-closesocket

Microsoft, *GetQueuedCompletionStatus function (ioapiset.h)*:
https://learn.microsoft.com/en-us/windows/win32/api/ioapiset/nf-ioapiset-getqueuedcompletionstatus

Microsoft, *System Error Codes (0-499)*:
https://learn.microsoft.com/en-us/windows/win32/debug/system-error-codes--0-499-

Oracle, *Java Native Interface Specification*, Java SE 21:
https://docs.oracle.com/en/java/javase/21/docs/specs/jni/

Jakarta Servlet Team, *Jakarta Servlet Specification*, Version 6.1:
https://jakarta.ee/specifications/servlet/6.1/jakarta-servlet-spec-6.1.html