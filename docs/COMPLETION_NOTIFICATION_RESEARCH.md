# Ckarta Windows Completion Delivery

UCRT64-dev targets Windows x64/UCRT only. This document distinguishes:
1. Software/JNI completion: Java executor results are published as bounded value-only records.
2. Socket I/O completion: future Winsock overlapped operations complete through a socket-attached IOCP.

Current source implements software/JNI completion and a separate standalone IPv4 Winsock listener/AcceptEx plus connection-operation slice. The software completion port remains dedicated and is not associated with a Winsock SOCKET; the listener module creates its own socket-associated network IOCP. Network operations are tested separately and are not yet integrated into production server workers/runtime.

## Implemented queue

`c/completion/ck_completion_queue.[ch]` uses a fixed 64-record ring, CRITICAL_SECTION for ring state, CONDITION_VARIABLE for producer backpressure, a dedicated IOCP, one PostQueuedCompletionStatus data packet per successful push, and GetQueuedCompletionStatusEx for batched notification dequeue.

The queue supports one consumer. Data and close-control packets use different completion keys. Close is not a queue record. The wait API reports only data-packet count; closed and drained returns `-ERROR_OPERATION_ABORTED`. The IOCP packet is a wakeup/count notification, not a replacement for ring memory synchronization.

Queue records are value-only and must not retain JNIEnv, Java references, Throwable, stack pointers or borrowed short-lived memory.

## Shutdown
Stop Java/native admission, stop/join all publishers, close the queue to wake blocked producers, drain or explicitly discard pending records, join the consumer, then close the IOCP and destroy queue synchronization/storage. Destroy must not race with any producer or consumer.

## Winsock operation lifetime
The listener/connection modules use stable operation records containing OVERLAPPED, operation kind, socket owner, connection generation, buffer owner/range, submission state and completion result. Operation and buffer storage remain alive until final completion dequeue and retirement. closesocket initiates cancellation but does not prove retirement; records and buffers remain owned through dequeue and explicit result release. Winsock overlapped-I/O guidance recommends closing the socket rather than directly canceling an individual socket operation.

## Current boundary
Implemented as an isolated source/test slice: WSAStartup/WSACleanup ownership, IPv4 listener SOCKET, socket-associated IOCP, AcceptEx submission/retirement, SO_UPDATE_ACCEPT_CONTEXT, accepted-socket association, a tracked connection owner, bounded WSARecv records, serialized WSASend chains, partial-send continuation, closesocket cancellation, and operation/result lifetime accounting. Not implemented: production IOCP worker pool, HTTP network integration, JVM/process shutdown integration, or global network worker drain. The previous epoll/eventfd/io_uring source and POSIX synchronous socket reader/writer were removed. Transport-independent parser/framing/body/response source remains.

Required tests: concurrent producers, capacity, blocked producer wakeup, close control key, Winsock AcceptEx association, receive/send partial completions, peer disconnect, closesocket-vs-success, close with pending I/O, stale generation, shutdown drain and exact-once release.


## Standalone Winsock operation slice

The listener and connection modules now exercise AcceptEx, tracked WSARecv and WSASend through one network IOCP. A shared operation header identifies accept/receive/send completions; the runtime pointer is the stable socket completion key. The connection module owns the accepted SOCKET, one receive operation, one serialized send chain, stable OVERLAPPED/WSABUF/buffer storage, generation checking, close initiation, and result-release references.

The loopback test covers receive data, a 256 KiB send transfer, successful zero-byte peer EOF, closing a socket with a pending receive, and destruction guards. It does not guarantee an OS-level partial-send completion on every run, and it does not yet test many-connection concurrency, all simultaneous close/success races, a worker pool, or global shutdown drain. No HTTP transport or JVM/process runtime integration is claimed.
