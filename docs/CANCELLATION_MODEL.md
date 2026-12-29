# Ckarta Cancellation and Terminal Arbitration — UCRT64

## Current implementation

`ck_request_t` owns request-level atomic lifecycle and error publication. Its states are PENDING, RUNNING, CANCELLING, FAILING, COMPLETED and FAILED. Transitions use C11 atomics; error publication is completed before the FAILED state is published.

Java `CkartaAsyncContext` and `CkartaAsyncCycleBinding` implement Servlet async semantic prototypes. The Java native connection bridge remains a prototype only. The smoke executable now compiles a standalone Winsock listener/AcceptEx module, and a separate debug loopback test exercises it; neither is integrated into the Java bridge or production server runtime.

## Current cancellation boundary

A request terminal state does not imply that a future network operation has been canceled or retired. Similarly, a Java executor shutdown request is not by itself proof that all native publisher references are gone. Runtime shutdown stops Java execution/admission before closing the native completion queue, then waits for JVM destruction.

## Implemented Winsock I/O cancellation boundary

The standalone connection owner initiates cancellation by changing its state and calling closesocket under the same lock used for WSARecv/WSASend submission. It retains every operation and its buffer until IOCP dequeue. WSARecv/WSASend submission results distinguish immediate completion from WSA_IO_PENDING; the cancellation test now requires an explicitly pending receive before closing the socket. It then verifies the IOCP result is `ERROR_OPERATION_ABORTED`, that connection destruction remains busy until retirement and result release, and prints the raw completion status on mismatch. Do not use CancelIoEx as the default Winsock socket-cancellation mechanism.

The module still needs broader close-vs-success race tests, simultaneous receive/send cancellation, multi-connection peer-disconnect coverage, and global worker shutdown drain. A successful completion racing close must still converge on the same exactly-once retirement path.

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
