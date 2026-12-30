# Ckarta Concurrency Model — UCRT64

## Platform primitives

Product concurrency uses C11 atomics and documented Win32 primitives. pthread/winpthreads and POSIX event models are not product dependencies.

Current source:
- JNI runtime: `_beginthreadex`, HANDLE wait/close, CRITICAL_SECTION, CONDITION_VARIABLE.
- Software completion ring: CRITICAL_SECTION and CONDITION_VARIABLE.
- Software completion notification: dedicated IOCP using PostQueuedCompletionStatus/GetQueuedCompletionStatusEx.
- Request lifecycle: C11 atomics.

## Queue behavior

The completion queue is a fixed 64-record ring. The critical section protects record storage and count; IOCP packets provide notification/count signals, not the memory synchronization itself. One consumer is supported. Producers use condition-variable wait when the ring is full. Close wakes blocked producers and posts a distinct control packet.

## JNI boundary

JNIEnv is thread-local. A native worker attaches and detaches on the same thread. Java executor tasks publish value-only completion records; the native queue must not retain JNIEnv, Java object references, Throwable or borrowed short-lived pointers. Java stop/executor termination precedes queue closure and JVM destruction.

## Future network operations

Each AcceptEx/WSARecv/WSASend operation must own stable OVERLAPPED storage and buffer references until its final completion is dequeued and processed. CancelIoEx is not the operation retirement boundary. A closed SOCKET does not prove every operation record has retired.

## Verification

Current smoke tests cover queue producers/capacity/blocked wakeup/close and request lifecycle races. Standalone network tests now cover two-listener shared-IOCP ACCEPT routing and shared RECEIVE/SEND dispatch with two workers; this does not establish worker fairness under production load. Cancellation-vs-success, stale completion, close-with-I/O-pending interleavings beyond the existing bounded regressions, and the process-wide final shutdown drain remain pending.
