# Ckarta Cancellation and Terminal Arbitration — UCRT64

## Current implementation

`ck_request_t` owns request-level atomic lifecycle and error publication. Its states are PENDING, RUNNING, CANCELLING, FAILING, COMPLETED and FAILED. Transitions use C11 atomics; error publication is completed before the FAILED state is published.

Java `CkartaAsyncContext` and `CkartaAsyncCycleBinding` implement Servlet async semantic prototypes. The Java native connection bridge remains a prototype only; no native connection registry or Winsock transport is currently built into the smoke executable.

## Current cancellation boundary

A request terminal state does not imply that a future network operation has been canceled or retired. Similarly, a Java executor shutdown request is not by itself proof that all native publisher references are gone. Runtime shutdown stops Java execution/admission before closing the native completion queue, then waits for JVM destruction.

## Future overlapped I/O cancellation

For each outstanding AcceptEx/WSARecv/WSASend, maintain stable operation storage and buffer ownership until its final completion is dequeued and processed. CancelIoEx is an asynchronous cancellation request; success does not authorize freeing OVERLAPPED or buffers. Normal completion and cancellation completion must converge on one exact-once retirement path.

## Required Windows tests

- request complete/cancel/fail races;
- Java AsyncContext complete/timeout/error/disconnect races;
- queue close racing with a blocked publisher;
- WSARecv/WSASend cancellation racing with successful completion;
- socket close with operations still pending;
- late completion after generation reuse;
- JVM/queue shutdown with outstanding Java tasks;
- exact-once release of operation, buffer and socket resources.

No Linux socketpair, pthread, epoll or eventfd test is a UCRT64 acceptance gate.
