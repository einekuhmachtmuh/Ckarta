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

The runtime bootstrap thread creates the JVM through that function pointer, registers the native completion publisher, calls Java runtime start, and waits for shutdown request. Shutdown calls Java stop first so Java admission/executor workers stop before the native completion queue is closed. It then closes completion admission, destroys the JVM, clears/releases the JVM module and removes the DLL-directory cookie.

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

## Not implemented

Production IOCP worker pool/sharding, Winsock socket ownership, overlapped AcceptEx/WSARecv/WSASend operation objects, cancellation-vs-completion lifetime, and network worker fairness remain future implementation. The current smoke worker is a one-shot JNI submission thread, not the final server worker topology.
