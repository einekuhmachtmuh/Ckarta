# Ckarta Cancellation and Terminal Arbitration — UCRT64

## Current implementation

`ck_request_t` owns request-level atomic lifecycle and error publication. Its states are PENDING, RUNNING, CANCELLING, FAILING, COMPLETED and FAILED. Transitions use C11 atomics; error publication is completed before the FAILED state is published.

Java `CkartaAsyncContext` and `CkartaAsyncCycleBinding` implement Servlet async semantic prototypes. The Java native connection bridge remains a prototype only. The smoke executable now compiles a standalone Winsock listener/AcceptEx module, and a separate debug loopback test exercises it; neither is integrated into the Java bridge or production server runtime.

## Current cancellation boundary

A request terminal state does not imply that a future network operation has been canceled or retired. Similarly, a Java executor shutdown request is not by itself proof that all native publisher references are gone. The JNI smoke shutdown closes Java admission, closes the completion queue to wake blocked publishers, drains JNI submission callers, and then requires an explicit Java executor-termination result before DestroyJavaVM. A missing/false termination result leaves the JVM, closed queue and callback binding pinned; shutdown must not report teardown success.

## Implemented Winsock I/O cancellation boundary

The standalone connection owner initiates cancellation by changing its state and calling closesocket under the same lock used for WSARecv/WSASend submission. It retains every operation and its buffer until IOCP dequeue. WSARecv/WSASend submission results distinguish immediate completion from WSA_IO_PENDING; the cancellation test requires an explicitly pending receive before closing the socket. The first diagnostic run then observed IOCP Win32 status 1236 (`ERROR_CONNECTION_ABORTED`), rather than 995 (`ERROR_OPERATION_ABORTED`); Microsoft defines 1236 as a connection aborted by the local system. The result now preserves this raw status and separately sets `cancelled_by_close` only when the owner successfully closed the socket and the raw status is 995 or 1236. The test checks both the classification and the retained status, and continues to require connection destruction to remain busy until retirement and result release. The regression distinguishes the raw IOCP status from the owner's `cancelled_by_close` classification and requires result/connection destruction to remain busy until retirement and release. Do not use CancelIoEx as the default Winsock socket-cancellation mechanism.

The loopback suite exercises one receive and one send outstanding concurrently on the same connection, both normal completion and close-time retirement. The close test requires the receive to be canceled and allows the send to either complete or be canceled, with exactly-once retirement and result-lifetime guards. A separate peer-reset test uses an abortive client close and requires a failed receive with zero bytes, `cancelled_by_close == false`, and `peer_eof == false`. Direct Winsock error semantics identify a remote stream reset as `WSAECONNRESET`; the current IOCP test runner instead observed raw `GetLastError` value `ERROR_NETNAME_DELETED` (64). The test accepts either representation without rewriting `ck_net_io_result_t.error`; the observed Win32 status is recorded as environment evidence, not asserted to be the only Windows provider result. This distinguishes remote abortive close from graceful zero-byte EOF and local `closesocket()` cancellation. The raw IOCP status is preserved; the test accepts the documented Winsock reset result or the provider status observed on the Windows runner without rewriting `ck_net_io_result_t.error`. A successful completion racing close must still converge on the same exactly-once retirement path.

## Required Windows tests

- request complete/cancel/fail races;
- Java AsyncContext complete/timeout/error/disconnect races;
- queue close racing with a blocked publisher;
- closesocket cancellation racing with successful WSARecv/WSASend completion;
- remote abortive close (`WSAECONNRESET` at Winsock API level or observed Win32 `ERROR_NETNAME_DELETED` at IOCP dequeue) distinct from graceful EOF and local close cancellation;
- socket close with operations still pending;
- late completion after generation reuse;
- upgrade success/failure/half-upgrade while old protocol operations are pending;
- JVM/queue shutdown with outstanding Java tasks;
- exact-once release of operation, buffer and socket resources.

No Linux socketpair, pthread, epoll or eventfd test is a UCRT64 acceptance gate.

## Protocol upgrade rule

A future protocol upgrade must allocate a distinct new protocol state object. Before publishing the new state, stop admission to the old state and cancel/retire every old-state pending I/O, timer, callback and reference. Failed or partial upgrades follow the same teardown rule; never retarget an old completion to a newly published state merely because the connection object is reused.

## Connection completion-handler cancellation and reclamation

A completion handler is installed only on an open connection with no outstanding operations/results and before the first transport I/O. It is immutable while installed. The router dispatches each RECEIVE/SEND to that handler and takes a callback-lifetime pin under the connection lock before releasing the lock and invoking native transport code. Closing the SOCKET may cause cancellation completions, but those completions still pass through the same handler and must be retired/released. Clearing the handler before the SOCKET has been closed, or while a callback, operation or result remains, returns `ERROR_BUSY`; the caller retries after the IOCP callback has returned and all operation/result ownership has drained. Connection destruction also rejects a nonempty handler slot or active callback pin. The dedicated `iocp-connection-handler` test blocks a real completion callback after dequeue, verifies handler clear and connection destroy remain busy, then releases the callback and verifies exact retirement and safe clear/destroy. This is a connection-object lifetime guarantee, not a global shutdown coordinator or proof of every possible thread schedule.


## Retryable process shutdown of IOCP TLS transports

A TLS transport detached from the consumer queue is an explicit process-level connection owner. The process must stop external protocol API entrants and register every such transport with `ck_net_iocp_network_shutdown_register_tls_transport()` before the first shutdown run. A transport that is not registered remains an external owner; global runtime counters must keep shutdown from stopping workers or destroying the runtime.

After all accept dispatchers have stopped and admitted ACCEPT publication has drained, the coordinator retries TLS abort initiation until `closesocket()` starts; later retries only drain the resulting completions. Closing the accepted SOCKET initiates cancellation but does not retire OVERLAPPED state. RECEIVE/SEND cancellation completions continue through the registered TLS handler while the IOCP workers remain alive. The coordinator returns `ERROR_BUSY` until operation/result references and both the transport callback count and connection dispatch pin have drained.

Only then may the coordinator detach the exact completion handler, destroy the TLS session, release the registry lease, retire the generation handle and destroy/free the connection. If registry retirement or connection destruction is still busy, the owner record retains the unresolved connection pointer and retries that phase without repeating earlier phases. TLS owner drain precedes the ordinary consumer drain. A failed non-busy teardown step is fail-closed and retains unresolved owners for diagnosis; it is not converted into apparent success.

## Per-connection TLS/HTTP deadline cancellation

The managed TLS/HTTP ingress owner treats phase timeout and a failed plaintext-event wait as per-connection terminal events. It invokes the embedded TLS transport abort path; it does not invoke the process-wide network shutdown coordinator for one connection. The abort closes the socket to initiate cancellation, but does not retire OVERLAPPED operations, results or callback pins. The protocol owner must stop new input, release any borrowed BODY/request storage under its API contract, and keep IOCP workers alive until transport destroy/unregister can complete. The coordinator's per-owner unregister gate serializes table removal against global run/register/destroy; owner storage remains live on BUSY or any teardown error and may be reclaimed only after successful unregister plus caller-owned event/API quiescence.
