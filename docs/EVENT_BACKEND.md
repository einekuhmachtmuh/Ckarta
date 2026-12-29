# Ckarta Windows Event and I/O Backend Contract

## Product target

UCRT64-dev targets Windows x64/UCRT. The eventual network I/O backend is Winsock overlapped I/O plus IOCP. IOCP is completion-oriented; do not emulate epoll readiness masks or expose POSIX fd-shaped APIs.

## Current implementation

`c/completion/ck_completion_queue.[ch]` creates a dedicated IOCP for JNI/software completion notifications:
- a 64-entry ring stores value-only records;
- CRITICAL_SECTION protects ring state and record publication;
- CONDITION_VARIABLE provides producer backpressure;
- each successful push posts one data packet using PostQueuedCompletionStatus;
- GetQueuedCompletionStatusEx dequeues a batch;
- data and close-control packets use distinct completion keys;
- close wakes blocked producers and is never counted as a data record.

This port is not attached to any Winsock SOCKET. It is not a socket/network IOCP backend.

## Future network backend

The future transport will use SOCKET, AcceptEx, WSARecv, WSASend and socket-associated IOCP. Each overlapped operation must own stable OVERLAPPED storage, its buffer, connection identity/generation and cancellation state until the final completion is consumed.

Cancellation is asynchronous. A successful CancelIoEx request is not the memory-reclamation boundary. Socket close, operation cancellation, completion dequeue and operation retirement are separate events.

## Required tests

WSAStartup/WSACleanup, listener/AcceptEx, accepted socket association, WSARecv/WSASend immediate and pending completions, partial transfers, peer disconnect, cancellation-vs-success, late completion/stale generation, close with pending I/O and final shutdown drain.

The former epoll/eventfd/io_uring and POSIX socket path has been removed from the product tree. Linux event tests are not substitutes for Windows tests.
