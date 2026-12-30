# Ckarta Thread and JNI Runtime Model — UCRT64

## Platform boundary

Ckarta's only product target is Windows x64/MSYS2 UCRT64. Product code does not depend on pthread/winpthreads or POSIX thread semantics.

## Current runtime implementation

`c/jni/ck_jni_runtime.[ch]` uses:
- `_beginthreadex` for CRT-compatible native threads;
- Win32 thread HANDLE wait/close for join/lifetime;
- `CRITICAL_SECTION` to protect runtime state;
- `CONDITION_VARIABLE` for bootstrap/shutdown coordination;
- Windows JDK `jvm.dll` loaded using `AddDllDirectory`, `LoadLibraryExW` and `GetProcAddress`.
- Each `ck_runtime_t` owns a typed `ck_jni_create_java_vm_fn_t` resolved from its loaded module. The pointer is valid only while that module remains loaded and is cleared before module release.

The runtime bootstrap thread creates the JVM through that function pointer, registers the native completion publisher, calls Java runtime start, and waits for shutdown request. Shutdown calls Java stop first so Java admission/executor workers stop before the native completion queue is closed. It then closes completion admission and attempts DestroyJavaVM. The JVM module, singleton callback binding, closed queue, runtime synchronization objects and caller-owned class-path/config storage are released only after successful JVM destruction and confirmed bootstrap-thread join. On DestroyJavaVM or join failure, retain all still-referenced storage until process termination; never clear the runtime or free a borrowed class path to make rollback appear complete. The pinned ck_runtime_t is not reusable: ck_runtime_init requires a zero-initialized unused object and rejects one whose sync_initialized flag remains set. A dispatch-worker join failure also marks shutdown_requested so later submissions are refused.

Each native worker that calls `AttachCurrentThread` detaches on that same worker before exit. `JNIEnv*` is thread-local and must not be cached or passed between threads. `DestroyJavaVM` is called only after the submitting native worker has joined and Java stop has completed.

## Current synchronization primitives

- Runtime state: CRITICAL_SECTION + CONDITION_VARIABLE.
- Completion ring: CRITICAL_SECTION + CONDITION_VARIABLE.
- Completion notification: dedicated IOCP used only for software/JNI records.
- Request state: C11 atomic state transitions.
- Native worker creation: _beginthreadex.

The completion queue is single-consumer. It uses a bounded fixed-size ring; producers wait when full and wake when a consumer pops a record. Queue close wakes blocked producers. Data and close control packets use separate completion keys.

## Required invariants

1. Every mutable object has one explicit owner or a documented lock protecting shared access.
2. Do not hold a registry/runtime lock while waiting for I/O, invoking JNI, or executing Servlet application code.
3. No Servlet application code runs on an IOCP worker.
4. Stop Java admission/executor workers before closing a native completion publisher.
5. No queue/VM/runtime object is destroyed while a producer/worker can still reference it.
6. Do not use TerminateThread for normal shutdown.
7. Do not assume SRWLOCK is recursive; it is not a drop-in replacement for recursive pthread mutex behavior.
8. Failed DestroyJavaVM/bootstrap-worker join pins the runtime and borrowed caller storage; cleanup must fail closed rather than reclaiming it. A pinned runtime cannot be reinitialized. The UCRT64 test suite injects JNI_ERR/JNI_OK through a fake DestroyJavaVM vtable and drives the real WaitForSingleObject(WAIT_FAILED) branch with an invalid thread handle; this verifies queue binding retention and shutdown_status persistence, but not scheduler-induced or hardware failure races.

## Network completion boundary

The standalone listener/connection modules now own Winsock sockets and tracked AcceptEx/WSARecv/WSASend operations, but they do not create IOCP workers. Their loopback tests dequeue completions on the test thread. Socket submission and closesocket are serialized by listener/connection locks; operation storage and unreleased result references prevent premature teardown. The existing JNI smoke worker remains a one-shot submission thread, not the final server worker topology.

Production IOCP worker pool/sharding, worker fairness, multi-connection dispatch, and integration with process/JVM shutdown remain unimplemented.


## Future network worker shutdown contract

The software/JNI completion consumer and future network IOCP workers have separate responsibilities. IOCP workers may advance native socket state and retire operation records; they must not execute Servlet application code.

The network worker pool remains alive while listener/connection sockets are closed and their outstanding AcceptEx/WSARecv/WSASend completions are drained. Worker stop packets are posted only after the global outstanding-operation count reaches zero and no new submissions are possible. Join every worker before closing the network IOCP or calling WSACleanup. The process must not rely on thread exit to cancel socket I/O: Winsock documents that I/O initiated by a thread can be canceled when that thread exits, so workers must outlive the operations they submit.


## Standalone listener/connection loopback slice

The standalone listener/connection modules do not start IOCP workers. Their test thread dequeues AcceptEx/WSARecv/WSASend completions and retires them explicitly. Listener and connection locks serialize socket submission against closesocket and context update. Listener/connection objects must remain alive until pending operations and unreleased result references reach zero.
