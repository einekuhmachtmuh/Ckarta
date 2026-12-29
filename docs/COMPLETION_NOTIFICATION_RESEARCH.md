# Ckarta Windows Completion Delivery

UCRT64-dev targets Windows x64/UCRT only. This document distinguishes:
1. Software/JNI completion: Java executor results are published as bounded value-only records.
2. Socket I/O completion: future Winsock overlapped operations complete through a socket-attached IOCP.

Current source implements software/JNI completion and a separate standalone IPv4 Winsock listener/AcceptEx slice. The software completion port remains dedicated and is not associated with a Winsock SOCKET; the listener module creates its own socket-associated network IOCP. Neither path is yet integrated into a production server worker/runtime.

## Implemented queue

`c/completion/ck_completion_queue.[ch]` uses a fixed 64-record ring, CRITICAL_SECTION for ring state, CONDITION_VARIABLE for producer backpressure, a dedicated IOCP, one PostQueuedCompletionStatus data packet per successful push, and GetQueuedCompletionStatusEx for batched notification dequeue.

The queue supports one consumer. Data and close-control packets use different completion keys. Close is not a queue record. The wait API reports only data-packet count; closed and drained returns `-ERROR_OPERATION_ABORTED`. The IOCP packet is a wakeup/count notification, not a replacement for ring memory synchronization.

Queue records are value-only and must not retain JNIEnv, Java references, Throwable, stack pointers or borrowed short-lived memory.

## Shutdown
Stop Java/native admission, stop/join all publishers, close the queue to wake blocked producers, drain or explicitly discard pending records, join the consumer, then close the IOCP and destroy queue synchronization/storage. Destroy must not race with any producer or consumer.

## Future socket completion
Every AcceptEx/WSARecv/WSASend requires a stable operation record containing OVERLAPPED, operation kind, socket owner, connection handle/generation, buffer owner and range, cancellation/submission state and completion result. Operation and buffer storage remain alive until the final completion is dequeued and processed. For Winsock socket operations, closesocket initiates cancellation but does not prove operation retirement; retain OVERLAPPED and buffer storage until completion dequeue. The Winsock overlapped-I/O guidance recommends closing the socket rather than directly canceling an individual socket operation.

## Current boundary
Implemented as an isolated source/test slice: WSAStartup/WSACleanup ownership, IPv4 listener SOCKET, socket-associated IOCP, AcceptEx submission/completion retirement, SO_UPDATE_ACCEPT_CONTEXT and accepted-socket association. Not implemented: production connection owner, IOCP worker pool, production WSARecv/WSASend operation records/continuations, partial send/receive handling, HTTP network integration, JVM/process shutdown integration, or global network operation drain. The loopback test posts one raw WSARecv on the accepted socket only to verify its IOCP association. The previous epoll/eventfd/io_uring source and POSIX synchronous socket reader/writer were removed. Transport-independent parser/framing/body/response source remains.

Required tests: concurrent producers, capacity, blocked producer wakeup, close control key, Winsock AcceptEx association, receive/send partial completions, peer disconnect, closesocket-vs-success, close with pending I/O, stale generation, shutdown drain and exact-once release.


## First Winsock source slice

A standalone AcceptEx listener module is now present under c/net. It owns WSAStartup/WSACleanup, a dedicated socket-associated IOCP, listener SOCKET lifetime, AcceptEx operation allocation/submission, completion dequeue, SO_UPDATE_ACCEPT_CONTEXT, accepted-socket IOCP association, and exact-once accept-operation retirement. The initial implementation is IPv4-only and uses AcceptEx with zero initial receive bytes.

This does not yet provide a production listener/worker pool, connection owner, WSARecv/WSASend, HTTP transport, or network shutdown integration with the JVM runtime. The loopback test passed in GitHub Actions run 959 on Windows UCRT64, including an accepted-socket WSARecv completion through the network IOCP. Production connection and receive/send continuations remain unimplemented.
