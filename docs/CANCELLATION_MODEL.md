# Ckarta Cancellation and Terminal Arbitration — UCRT64

## Current implementation

`ck_request_t` owns request-level atomic lifecycle and error publication. Its states are PENDING, RUNNING, CANCELLING, FAILING, COMPLETED and FAILED. Transitions use C11 atomics; error publication is completed before the FAILED state is published.

Java `CkartaAsyncContext` and `CkartaAsyncCycleBinding` implement Servlet async semantic prototypes. The Java native connection bridge remains a prototype only. The smoke executable now compiles a standalone Winsock listener/AcceptEx module, and a separate debug loopback test exercises it; neither is integrated into the Java bridge or production server runtime.

## Current cancellation boundary

A request terminal state does not imply that a future network operation has been canceled or retired. Similarly, a Java executor shutdown request is not by itself proof that all native publisher references are gone. Runtime shutdown stops Java execution/admission before closing the native completion queue, then waits for JVM destruction.

## Implemented Winsock I/O cancellation boundary

The standalone connection owner initiates cancellation by changing its state and calling closesocket under the same lock used for WSARecv/WSASend submission. It retains every operation and its buffer until IOCP dequeue. WSARecv/WSASend submission results distinguish immediate completion from WSA_IO_PENDING; the cancellation test requires an explicitly pending receive before closing the socket. The first diagnostic run then observed IOCP Win32 status 1236 (`ERROR_CONNECTION_ABORTED`), rather than 995 (`ERROR_OPERATION_ABORTED`); Microsoft defines 1236 as a connection aborted by the local system. The result now preserves this raw status and separately sets `cancelled_by_close` only when the owner successfully closed the socket and the raw status is 995 or 1236. The test checks both the classification and the retained status, and continues to require connection destruction to remain busy until retirement and result release. The revised cancellation test passed Windows UCRT64 Actions run 980 (commit `1ba415f0e34b208f5f877f25902ae8dda5093d54`), as part of the successful environment verification, debug test, release build, and clean workflow. Do not use CancelIoEx as the default Winsock socket-cancellation mechanism.

The loopback suite now exercises one ordinary receive and one ordinary send outstanding concurrently on the same connection and validates both completions. This does not yet cover simultaneous receive/send cancellation. The module still needs broader close-vs-success race tests, simultaneous receive/send cancellation, multi-connection peer-disconnect coverage, and global worker shutdown drain. A successful completion racing close must still converge on the same exactly-once retirement path.

## Required Windows tests

- request complete/cancel/fail races;
- Java AsyncContext complete/timeout/error/disconnect races;
- queue close racing with a blocked publisher;
- closesocket cancellation racing with successful WSARecv/WSASend completion;
- socket close with operations still pending;
- late completion after generation reuse;
- upgrade success/failure/half-upgrade while old protocol operations are pending;
- JVM/queue shutdown with outstanding Java tasks;
- exact-once release of operation, buffer and socket resources.

No Linux socketpair, pthread, epoll or eventfd test is a UCRT64 acceptance gate.

## Protocol upgrade rule

A future protocol upgrade must allocate a distinct new protocol state object. Before publishing the new state, stop admission to the old state and cancel/retire every old-state pending I/O, timer, callback and reference. Failed or partial upgrades follow the same teardown rule; never retarget an old completion to a newly published state merely because the connection object is reused.
