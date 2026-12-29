# Ckarta Cancellation and Terminal Arbitration — UCRT64

## Current implementation

`ck_request_t` owns request-level atomic lifecycle and error publication. Its states are PENDING, RUNNING, CANCELLING, FAILING, COMPLETED and FAILED. Transitions use C11 atomics; error publication is completed before the FAILED state is published.

Java `CkartaAsyncContext` and `CkartaAsyncCycleBinding` implement Servlet async semantic prototypes. The Java native connection bridge remains a prototype only. The smoke executable now compiles a standalone Winsock listener/AcceptEx module, and a separate debug loopback test exercises it; neither is integrated into the Java bridge or production server runtime.

## Current cancellation boundary

A request terminal state does not imply that a future network operation has been canceled or retired. Similarly, a Java executor shutdown request is not by itself proof that all native publisher references are gone. Runtime shutdown stops Java execution/admission before closing the native completion queue, then waits for JVM destruction.

## Future overlapped I/O cancellation

For each outstanding AcceptEx/WSARecv/WSASend, maintain stable operation storage and buffer ownership until its final completion is dequeued and processed. For Winsock socket I/O, initiate cancellation by closing the socket through its single owner; do not use CancelIoEx as the default cancellation mechanism. closesocket does not wait for pending operations to complete, and Microsoft warns that the socket's OVERLAPPED structures and buffers must remain alive until their completion notifications are processed. A close racing with normal completion may still produce a successful completion; normal and aborted completions must converge on one exact-once retirement path.

## Required Windows tests

- request complete/cancel/fail races;
- Java AsyncContext complete/timeout/error/disconnect races;
- queue close racing with a blocked publisher;
- closesocket cancellation racing with successful WSARecv/WSASend completion;
- socket close with operations still pending;
- late completion after generation reuse;
- JVM/queue shutdown with outstanding Java tasks;
- exact-once release of operation, buffer and socket resources.

No Linux socketpair, pthread, epoll or eventfd test is a UCRT64 acceptance gate.
