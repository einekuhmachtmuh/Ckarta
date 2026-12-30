# Last Work Report — 2026-12-30

## Scope and verification baseline

Read the extensionless root WORKING_RULES first, then followed WORK_PROMPT, DOCUMENT_MAP, WORK_STATE, naming/Markdown rules and the owning documents for JNI, startup, thread model, IOCP connection ownership, cancellation and reference sources.

The product remains a Windows x64 / MSYS2 UCRT64 / OpenJDK 21 smoke executable with transport-independent HTTP components and standalone IPv4 Winsock/IOCP listener/connection slices. It is not yet a production HTTP server: network IOCP workers, connection registry/request identity integration, HTTP byte-stream input/output integration, TLS, Servlet mapping/security enforcement and production network shutdown drain remain unimplemented.

The latest source/test commit is `8fb5f7791ee1ee21f7859f4138c3ceaa0c38bcd0`. Windows UCRT64 Actions run #1115 (ID 52664812578) passed environment verification, Debug Build and test, Release build and Clean. The documentation-only handoff commit `6494185d950b49ace14b6981e012d1cb8c6cb93a` passed Windows UCRT64 Actions run [#1121](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/52665537254), including environment verification, Debug Build and test, Release build and Clean. The final documentation HEAD `4187296122e06be0660167b7b9cacd7d8b7956fe` also passed run [#1122](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/52666113094), with all workflow steps successful.

## Omissions found in the previous handoff

Two important implementation omissions were found by rereading source rather than relying on the previous report.

1. **JVM/runtime storage was not actually pinned on every failure path.** The previous code made `ck_runtime_destroy()` refuse to free its queue while `runtime->vm != NULL`, but `ck_runtime_init()`'s startup-failure rollback still unconditionally destroyed the completion queue, deleted the runtime lock and cleared the runtime. The main entry point also held runtime/config/request objects on the stack, so a no-op destroy could not keep backing memory alive after main returned. Some shutdown-error branches freed the borrowed `config.class_path` while runtime could remain pinned. The dispatch smoke worker also used a stack `ck_worker_args` record and could return after a failed join while the worker might still reference it.

2. **Remote abortive peer reset had not been distinguished from graceful EOF or local cancellation.** The IOCP test covered graceful FIN and local closesocket cancellation but not remote abortive close. The first regression over-constrained the expected status to the Winsock API-level `WSAECONNRESET`; the Windows IOCP completion surfaced a Win32 status instead.

## Implementations and verification

### JNI bootstrap and runtime storage lifetime

- `ck_runtime_init()` now confirms bootstrap-thread termination before cleanup. If the wait fails, it records the error, requests shutdown and preserves the runtime, queue, synchronization objects and thread handle. After a successful join, it only calls `ck_runtime_destroy()` if `runtime->vm == NULL`; a live JVM pins the runtime and queue.
- `main()` gives configuration, runtime and request objects static duration. All post-runtime failure exits use `cleanup_runtime_if_safe()`: runtime cleanup is attempted first, and the configuration/class-path allocation is freed only after runtime synchronization has actually been destroyed.
- `ck_runtime_dispatch_async_smoke()` now allocates its worker-argument record on the heap. If join fails, it deliberately retains that record and the caller must retain runtime/request/body storage until process termination. It also sets `shutdown_requested` and `shutdown_status` so later submissions are refused.
- `ck_runtime_init()` requires a zero-initialized, unused runtime and rejects an object whose `sync_initialized` state remains set. This prevents a later init from `memset`-overwriting storage retained after failed teardown.
- `ck_runtime_shutdown()` persists a bootstrap WaitForSingleObject failure in `shutdown_status`, emits a diagnostic and returns without releasing the thread handle or runtime storage.
- JVM destruction is now centralized in `ck_runtime_destroy_jvm()`. On `JNI_ERR`, the helper preserves `runtime->vm`, the queue, the singleton publisher binding and JVM-backed storage. Only `JNI_OK` clears the VM pointer, unbinds the queue and unloads the JVM module.
- Under `CKARTA_TEST_BUILD` only, the test uses a fake JNI Invocation API vtable whose `DestroyJavaVM` callback first returns `JNI_ERR`, then `JNI_OK`. It verifies the failure case leaves the VM and queue binding intact, a second queue cannot bind while the original remains bound, and the success case unbinds/clears the VM. These hooks are excluded from the product ABI.
- A second test supplies an invalid Win32 thread HANDLE to the real `ck_runtime_shutdown()` path. `WaitForSingleObject` returns `WAIT_FAILED`, `GetLastError` reports `ERROR_INVALID_HANDLE` (6), and the test confirms the error is persisted while the bootstrap handle, runtime and queue remain pinned.

**CI:**
- Run [#1098](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/52663138209), commit `f62fcd842b43b152a78131728307805f4484ac61`, passed pinned-runtime reinitialization rejection and worker-join admission shutdown.
- Run [#1104](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/52663459919), commit `2b27cfa35439952d48a9a1bc66d7777f03c0da0a`, passed shutdown join-error persistence.
- Run [#1105](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/52663495993), commit `0b424687d87ec66bf04ab37e1ce5997119133fdd`, passed final diagnostic-format revision.
- Run #1113 (ID 52664632513, commit `52e0e95ef522e484932d1f26e07921e4f23292d8`) passed both fault-path tests, Debug Build and test, Release build, Clean and PE audits.
- Run [#1115](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/52664812578), commit `8fb5f7791ee1ee21f7859f4138c3ceaa0c38bcd0`, passed the complete workflow. Its log includes the expected `CKARTA_SHUTDOWN_JOIN_ERROR wait=4294967295 os_error=6`, and reports Debug/Release build success, PE mitigation flags `00000160`, and import closure `roots=2`.

**Remaining limits of these tests:** the fake JNI vtable injects the Invocation API result at Ckarta's destroy boundary. It does not reproduce HotSpot internally failing after partially dismantling a live JVM. The invalid-handle test exercises the real `WAIT_FAILED` branch, but does not simulate a scheduler-induced or transient kernel wait failure. The separate bootstrap-init and dispatch-worker join-failure branches retain their own code paths and still merit dedicated fault-injection coverage. Do not treat deterministic branch tests as proof of every OS/JVM teardown race.

### Peer reset, EOF and local close cancellation

- Added a loopback test where the client sets `SO_LINGER={1,0}` and abortively closes while the server has a pending `WSARecv`.
- The required result is a failed receive with zero bytes, `cancelled_by_close == false`, and `peer_eof == false`. Graceful FIN remains a successful zero-byte receive with `peer_eof == true`. A local owner-initiated `closesocket` remains separately classified by `cancelled_by_close`.
- The first strict test expected `WSAECONNRESET` and failed. A diagnostic run observed raw IOCP completion status 64 (`ERROR_NETNAME_DELETED`). The final test accepts either Winsock `WSAECONNRESET` or the observed Win32 `ERROR_NETNAME_DELETED`, without translating or rewriting `ck_net_io_result_t.error`.
- Microsoft documents `WSAECONNRESET` as the Winsock semantic for a remote stream reset; `GetQueuedCompletionStatus` reports failed-I/O status through `GetLastError`, a Win32 status namespace. Microsoft lists `ERROR_NETNAME_DELETED` (64) with the message “The specified network name is no longer available.”（「指定的網路名稱已無法使用。」）This observed code is not claimed as a universal mapping from `WSAECONNRESET`.
- The reset/EOF/local-cancellation distinction passed Windows UCRT64 Actions run [#1076](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/52661807794), commit `7167ddd5410c6d35f998facffce210fc27bf44c7`.

### Previous security follow-up still verified

- Pointer-free JNI completion ABI, fatal handling of unknown private completion status, explicit HTTP/0.9 rejection, stack protector and PE mitigation audit passed run [#1059](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/52657364472).
- Same-connection normal concurrent receive/send and close-time double-completion retirement passed run [#1061](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/52657987940).
- Fatal completion test assertions for `shutdown_requested` and `shutdown_status` passed run [#1063](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/52658710347).
- Runs #1076, #1077, #1078, #1098, #1104, #1105, #1113 and #1115 passed their applicable Debug Build and test, Release build and Clean steps. Debug/release PE audits report `DllCharacteristics=0x0160` (HIGH_ENTROPY_VA, DYNAMIC_BASE and NX_COMPAT), and PE import closure reports `roots=2`.

The initial peer-reset runs #1065 and #1070 failed because the test assumed only `WSAECONNRESET`; #1070 supplied raw diagnostic status 64. The test was corrected from this observation and official API contracts, then passed in #1076. Those failures are not counted as passes.

## Canonical documents updated

- `docs/CANCELLATION_MODEL.md`, `docs/CONNECTION_OWNERSHIP.md`, `docs/EVENT_BACKEND.md`: record remote abortive reset vs graceful EOF vs local close cancellation, exact-once operation retirement, and the observed Win32 completion status.
- `docs/REFERENCE_SOURCES.md`: add Microsoft WSARecv, closesocket, GetQueuedCompletionStatus, WaitForSingleObject and system-error references. Winsock semantic errors and raw IOCP/Win32 completion statuses are kept distinct.
- `docs/JNI_ABI.md`, `docs/THREAD_MODEL.md`, `docs/STARTUP_STATE_MACHINE.md`, `docs/ENTRYPOINT_DESIGN.md`: specify process-lifetime retention of callback binding, closed queue, runtime, locks, JVM module, class-path/configuration, requests and worker args if JVM destruction or worker/bootstrap joining fails. A pinned runtime cannot be reinitialized. Test-only failure injection is documented. The software/JNI completion IOCP is distinguished from the standalone socket-associated network IOCP.
- `docs/WORK_STATE.md`, `docs/WORK_LOG.md` and this report: record omissions, corrective changes, CI evidence and remaining gates.

No duplicate root rule, specialist document or document owner was added; existing document ownership remained authoritative.

## Remaining gates

1. Add fault injection for the separate startup-failure bootstrap join and dispatch-worker join paths; the current invalid-handle case exercises `ck_runtime_shutdown()`, not those two call sites.
2. Add a failure test that models a partially dismantled JVM rather than returning `JNI_ERR` directly from a fake Invocation API vtable; retain the existing explicit limitation that a fake result cannot reproduce HotSpot internal state changes.
3. Expand IOCP close-vs-success coverage across repeated/multiple operations, peer-reset variants, stale-generation reuse, multi-connection peer disconnect and global shutdown drain.
4. Integrate request/owner/lifetime tokens into production network completion handling. The standalone owner currently validates runtime completion key and connection generation only.
5. Integrate Winsock receives/sends with HTTP input/parser and response output cursors; test framing, pipelining, backpressure, response status and close behavior.
6. Add production IOCP worker pool/sharding and process/JVM shutdown drain before claiming a complete network server.
7. TLS/SNI/Host/client-certificate binding, Servlet routing/security constraints and Servlet 6.1 TCK remain unimplemented.
8. Clang/LLVM ASan/UBSan profile, fuzzing, PowerShell isolated-PATH runtime probe, independent clean-machine launch and reproducible Windows benchmarks remain unverified.

## Verified external authority

Microsoft, *WSARecv function (winsock2.h)*:
https://learn.microsoft.com/en-us/windows/win32/api/winsock2/nf-winsock2-wsarecv

Microsoft, *closesocket function (winsock.h)*:
https://learn.microsoft.com/en-us/windows/win32/api/winsock/nf-winsock-closesocket

Microsoft, *GetQueuedCompletionStatus function (ioapiset.h)*:
https://learn.microsoft.com/en-us/windows/win32/api/ioapiset/nf-ioapiset-getqueuedcompletionstatus

Microsoft, *WaitForSingleObject function (synchapi.h)*:
https://learn.microsoft.com/en-us/windows/win32/api/synchapi/nf-synchapi-waitforsingleobject

Microsoft, *System Error Codes (0-499)*:
https://learn.microsoft.com/en-us/windows/win32/debug/system-error-codes--0-499-

Oracle, *Java Native Interface Specification*, Java SE 21:
https://docs.oracle.com/en/java/javase/21/docs/specs/jni/

Jakarta Servlet Team, *Jakarta Servlet Specification*, Version 6.1:
https://jakarta.ee/specifications/servlet/6.1/jakarta-servlet-spec-6.1.html