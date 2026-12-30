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

`c/net/ck_iocp_worker.[ch]` implements a low-level worker pool for the separate socket-associated network IOCP. The `iocp-worker` loopback test starts two workers, dispatches AcceptEx completions, initializes accepted connection owners, checks that shutdown closes receive/send admission, then closes/destroys the owners before stopping the workers. The worker module is compiled into the product source set. Each worker's `runtime->active_workers` lifetime reference is reserved before `_beginthreadex`, rolled back if thread creation fails, and released at thread exit; a gated-start regression proves that runtime destruction remains blocked before the worker first reads the IOCP. This closes the worker-entry lifetime-accounting race, not production integration: `main()` does not start the pool and no production listener/HTTP dispatch is wired to it.

`c/net/ck_iocp_connection_registry.[ch]` supplies a bounded generation-handle lookup table and lease-based connection pinning. It is a dispatch/lifetime boundary, not an IOCP operation owner: the connection owner still retains each OVERLAPPED/buffer through completion retirement. It is now used by the standalone accept dispatcher and downstream consumer tests; neither is started by `main()`.

`c/net/ck_iocp_connection_consumer.[ch]` adds a bounded downstream queue and fixed per-registry-slot HTTP input contexts. The notifier acquires a registry lease before enqueueing `{handle, lease}` and transfers both atomically to the queue. It uses try-lock operations and performs no socket I/O, blocking wait, JNI, or application callback. It runs within the accept dispatcher's existing runtime submission reservation; `ck_net_connection_registry_try_acquire_admitted()` is valid only while that reservation is held and is not a general replacement for ordinary admission-gated acquire. Queue contention, capacity exhaustion, or an unavailable registry lock rejects the handle, allowing the dispatcher to retire and clean it.

After dequeue, the consumer initializes the connection-affine HTTP input adapter, posts the first tracked WSARecv, retires RECEIVE operations through the connection owner, then copies/releases the move-only result through `ck_net_http_input`. Body spans remain borrowed until acknowledgement. Completion routing compares the operation's connection generation with the leased connection's generation; registry handle generation and connection generation are independent identities. Close initiates socket cancellation and remains busy until the RECEIVE completion, body span, waiters, operation and result references have retired; the caller then retries registry lease release, retirement, and connection destruction. This is a standalone adapter, not production request or Servlet dispatch.

`ck_net_iocp_connection_consumer_drain()` is the consumer-level retryable drain primitive. It may run only after `ck_net_runtime_begin_shutdown()` has closed runtime admission and all active submitters have left. It permanently closes consumer publication/dequeue/waiter admission, signals the queue event and every active input event, discards queued-but-not-started leases, and calls the existing close path for each active slot. It returns `ERROR_BUSY` until pending RECEIVE cancellation completions have been retired, body spans have been acknowledged, input/queue waiters have returned, and connection operation/result references have drained. The caller retries it while IOCP workers remain running. Existing `wait_input()` calls blocked before shutdown are awakened; a new `wait_input()` is rejected. `ack_body()` remains available to release an already-borrowed body span. The caller must stop other new consumer API entrants during drain. This drains one consumer only: it does not stop listeners/dispatchers, stop/join workers, destroy the router/registry/runtime, recover an unknown ACCEPT route, or coordinate process/JVM shutdown. The `iocp-connection-consumer` regression covers an active pending RECEIVE plus an event-blocked waiter and a queued lease left for drain; it emits `CKARTA_IOCP_CONNECTION_CONSUMER_GLOBAL_DRAIN_OK` for the active-slot schedule. A separate body-span schedule verifies drain returns `ERROR_BUSY` while the HTTP body span is borrowed, rejects new queue/input waiters after shutdown, still permits `ack_body()`, then succeeds after acknowledgement; marker `CKARTA_IOCP_CONNECTION_CONSUMER_DRAIN_BODY_ACK_OK` records that path.

Exact-commit verification: the consumer-drain source/test SHA `096c829786a6f02ccf2bb1122b25db411e744d88` passed Windows UCRT64 Actions run [#1298 / ID 52792536324](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/52792536324), with both new drain markers appearing once and Debug Build/test, Release build, Clean and post-job cleanup successful. Earlier runs #1296 and #1297 failed on test client sockets being closed after `WSACleanup()`; the test teardown order was corrected before the passing commit. This verifies the component-level consumer schedules only, not a global network completion drain.

## Shared multi-listener completion router

`c/net/ck_iocp_completion_router.[ch]` provides one bounded, fixed-capacity route table for multiple IPv4 listeners that share the same network runtime, socket-associated IOCP, connection registry, and downstream connection consumer. Each registered route pairs the exact `ck_net_listener_t *` with its `ck_net_iocp_accept_dispatch_t *`; registration requires the dispatcher and listener to be initialized, the dispatcher to be READY with no pending ACCEPT or retained cleanup, and both to share the router's runtime/registry. Duplicate listener/dispatcher registration is rejected. Route registration and sealing use the runtime submission-admission gate so shutdown cannot pass while the table is being changed. The route table is immutable after `seal()`.

All listeners and dispatchers must be registered and the router sealed before the first AcceptEx is posted or any network worker starts. The worker pool then uses one callback: ACCEPT is routed by the listener pointer retained in the live `ck_net_accept_operation_t` to its owning accept dispatcher; RECEIVE and SEND completions are routed to the shared connection consumer, whose required SEND fallback retires and releases each final SEND result. The completion key remains a runtime identity check inside existing owners; it is not used as the listener selector. The router releases its table lock before invoking a dispatcher or consumer callback. It never waits for I/O, enters JNI, or executes Servlet/application code.

An ACCEPT completion whose recorded listener is absent from the sealed route table is an invariant violation. The router returns `ERROR_NOT_FOUND`, records the first router error, and deliberately does not guess an owner or free the OVERLAPPED. The operation and its owner must remain pinned until a process-level failure path can safely resolve the route-table violation; this standalone router does not implement that global recovery/drain. Destroying a sealed router requires every registered dispatcher to be STOPPING and idle, zero active callbacks, and external quiescence (the worker pool has been stopped and joined). An unsealed router can be destroyed only while every registered dispatcher remains READY and no ACCEPT has been posted, which permits rollback after partial route-table setup.

The `iocp-completion-router` Windows loopback test registers two independent IPv4 listeners to one runtime/registry/consumer, rejects duplicate registration, exercises safe unsealed rollback, seals the route table, and starts one two-worker pool. One client per listener completes ACCEPT and RECEIVE/HTTP parsing; both accepted connections then submit SEND operations whose completion results are retired by the consumer's shared SEND fallback. The test closes/cancels both connections, drains completions through the same router, stops/joins workers, and only then destroys router/dispatchers/registry/runtime. This is multi-listener routing coverage for the standalone adapter set, not production startup or a global shutdown coordinator. Exact source/test commit `749e053f2cd9a8725796111d6cc40923904c4655` passed Windows UCRT64 Actions run [#1292 / ID 52784701751](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/52784701751); both router markers appeared once and Debug tests, Release build, Clean and post-job cleanup succeeded.



Official Windows IOCP contracts:
- CreateIoCompletionPort: https://learn.microsoft.com/en-us/windows/win32/api/ioapiset/nf-ioapiset-createiocompletionport
- I/O completion ports overview: https://learn.microsoft.com/en-us/windows/win32/fileio/i-o-completion-ports
- GetQueuedCompletionStatus: https://learn.microsoft.com/en-us/windows/win32/api/ioapiset/nf-ioapiset-getqueuedcompletionstatus

## Standalone network backend slice

The standalone network slice now has a socket-associated IOCP, an IPv4 AcceptEx listener, and a reusable connection owner in `c/net/ck_iocp_connection.[ch]`. The software/JNI completion port remains separate. Every AcceptEx/WSARecv/WSASend operation retains stable OVERLAPPED and buffer storage until final completion retirement.

`c/net/ck_iocp_http_input.[ch]` is a standalone receive-to-parser bridge. It copies a retired WSARecv result into a bounded adapter buffer and immediately releases the move-only network result; body spans borrow adapter storage until acknowledgement, pipelined bytes remain staged until the next request, and a split chunked CR is carried across receives.

`c/net/ck_iocp_http_output.[ch]` is a standalone response-to-send bridge. It accepts a finished response and a RUNNING request bound to the target connection generation. It snapshots the request ID/owner/lifetime tuple into the output before publishing SUBMITTED; the connection owner copies that tuple into the SEND operation and completion result. The adapter consumes/releases the result only when connection generation and all request identity values match. It returns the Connection: close intent to its caller; it does not close the socket or dispatch production requests.

`c/net/ck_iocp_accept_dispatch.[ch]` connects one listener's AcceptEx completion to connection initialization, generation-protected registry publication and a value-only handle notifier. It posts at most one AcceptEx at a time. The notifier must be a nonblocking bounded enqueue, runs within runtime admission, and returns zero only after accepting the handle; this makes runtime shutdown wait for already-admitted handle publication. Notifier rejection or shutdown before notification causes registry retirement and connection cleanup. A deterministic loopback test holds the notifier while another thread begins shutdown and verifies the barrier. The standalone connection consumer is now one tested notifier/RECEIVE fallback, but both adapters remain outside production `main()`.

Cancellation is asynchronous. A successful CancelIoEx request is not the memory-reclamation boundary. Socket close, operation cancellation, completion dequeue and operation retirement are separate events.

The Microsoft `WSASend` contract reports the byte count for each overlapped operation through its completion indication; the `WSABUF.len` is the submitted range. Microsoft defines `SO_SNDBUF` as total per-socket buffer space reserved for sends and explicitly says it is unrelated to the TCP send window. Therefore socket buffer sizes are not a deterministic way to require a short completion for one overlapped send. The loopback test uses a test-build-only chunk limit to make repeated successful WSASend operations reproducible instead.

## Required tests

WSAStartup/WSACleanup, listener/AcceptEx, accepted socket association, WSARecv/WSASend immediate and pending completions, partial transfers, peer disconnect, cancellation-vs-success, late completion/stale generation, close with pending I/O and final shutdown drain. HTTP ingress loopback covers RECEIVE-result copy/release, fragmented request headers and Content-Length body, pipelined requests, chunked CRLF split carry, and incomplete-request EOF (run 1197). HTTP egress loopback covers response serialization, owned SEND submission, request/connection tuple capture and mismatch rejection, final result release and close-after-send intent. The request-ID/owner/lifetime mismatch cases passed exact-commit UCRT64 run #1253 / ID 52747506201. The deterministic multi-completion logical SEND continuation correction passed exact-commit run #1256 / ID 52754969873. The HTTP egress loopback uses a 60,000-byte response and a `CKARTA_TEST_BUILD`-only per-connection maximum WSASend chunk size of 4 KiB. The test control is protected by the connection lock and is absent from the product build and production connection layout. Each actual WSASend receives a real WSABUF of at most 4 KiB; actual Winsock/IOCP completions then drive the same production continuation and final-result code. The test requires multiple completions, verifies the first byte count against the submitted WSABUF length, checks the minimum continuation count, interleaves peer reads with IOCP retirement, validates the complete response, and retains the request-identity mismatch/release checks. This deterministically tests logical SEND continuation; it does not simulate a provider returning fewer bytes than the WSABUF length for one call, nor does it implement application-level queue backpressure or global shutdown drain. This deterministic regression passed exact-commit Windows UCRT64 Actions run #1256 / ID 52754969873; `CKARTA_HTTP_OUTPUT_SEND_CONTINUATION_OK` appeared once.

The former epoll/eventfd/io_uring and POSIX socket path has been removed from the product tree. Linux event tests are not substitutes for Windows tests.


## Operation and shutdown invariants established before network implementation

The software/JNI completion queue remains a separate channel from socket I/O completions. Do not treat its ring records or notification packets as network operation records.

The listener/connection modules use stable per-submission operation records. Each record owns its OVERLAPPED storage and identifies operation kind, owning listener/connection, connection generation, buffer owner/range, submission state, and completion result. Owner/runtime operation counts are incremented before submission. The submit API distinguishes `WSA_IO_PENDING` (return 0) from immediate success (return 1); both are accepted operations and remain alive until their IOCP completion is dequeued and retired. A synchronous error other than `WSA_IO_PENDING` returns a negative error, produces no completion packet, and is rolled back locally. FILE_SKIP_COMPLETION_PORT_ON_SUCCESS is not enabled.

The listener uses AcceptEx with zero initial receive-data length so accept completion and initial WSARecv remain separate operations. Its function pointer is obtained with WSAIoctl(SIO_GET_EXTENSION_FUNCTION_POINTER). Each accept socket is newly created, unbound, and unconnected. After successful accept completion, SO_UPDATE_ACCEPT_CONTEXT is applied before the accepted socket is associated with the IOCP and transferred to connection ownership.

The standalone connection owner serializes socket submission and close. It permits one outstanding WSARecv and one send chain per connection. Send data is copied into operation-owned storage (maximum 1 MiB); each partial WSASend completion advances the cursor and submits the remaining range after the previous completion is dequeued. Receive uses a 16 KiB owned buffer; its result exposes the transferred span, and successful zero-byte receive is peer EOF. A connection generation is checked at retirement, while operation/result counts independently protect object lifetime.


For a byte-stream socket, a successful receive with zero transferred bytes means graceful peer shutdown; a remote abortive reset is surfaced as `WSAECONNRESET`. These are not local cancellation. The owner sets `cancelled_by_close` only when its own socket has been closed and the completion status is `ERROR_OPERATION_ABORTED` or `ERROR_CONNECTION_ABORTED`.
Shutdown order for the future network backend: stop listener admission; close the listening socket; stop new connection I/O submissions; close each connection socket through its owner; continue dequeuing and retiring all resulting completions; wait until every operation and owner reference is retired; then stop and join IOCP workers; close the network completion port; finally call WSACleanup after all Winsock use has ended.

`GetQueuedCompletionStatus` reports failed-operation status through `GetLastError`; this is a Win32 status namespace. Do not assume it will be textually identical to a Winsock call's `WSAGetLastError` code for the same underlying transport event. Preserve the raw completion status and classify only using the documented operation context. In particular, the Winsock API documents `WSAECONNRESET` for a remote stream reset, while the current overlapped IOCP loopback surfaced `ERROR_NETNAME_DELETED` (64) from `GetLastError`; the regression accepts the documented Winsock code or this observed raw Win32 code, without rewriting either.

Winsock overlapped I/O cancellation policy is socket-specific: close the socket through its owner to initiate cancellation, then retain every OVERLAPPED record and referenced buffer until its completion is dequeued and retired. A test of cancellation must first prove that submission returned `CK_NET_SUBMISSION_PENDING`; an operation that returned `CK_NET_SUBMISSION_COMPLETED_IMMEDIATELY` has already completed and cannot subsequently be reclassified as aborted by closesocket. Keep the raw IOCP status in `result.error`. The current owner classifies a failed completion as `cancelled_by_close` only when its SOCKET was successfully closed and the raw status is `ERROR_OPERATION_ABORTED` (995) or `ERROR_CONNECTION_ABORTED` (1236); this is a lifecycle flag, not an error-code rewrite. The latter status was observed in Windows UCRT64 run 977 and its system message says the connection was aborted by the local system. Do not use CancelIoEx as the default socket-cancellation mechanism. `GetQueuedCompletionStatus` documents that a failed I/O packet is dequeued with `GetLastError` providing its status. Microsoft separately documents the Winsock close-cancellation contract and the Win32 status definitions.

Official API contracts:
- https://learn.microsoft.com/en-us/windows/win32/api/mswsock/nf-mswsock-acceptex
- https://learn.microsoft.com/en-us/windows/win32/api/winsock2/nf-winsock2-wsarecv
- https://learn.microsoft.com/en-us/windows/win32/api/winsock2/nf-winsock2-wsasend
- https://learn.microsoft.com/en-us/windows/win32/api/winsock2/nf-winsock2-getsockopt
- https://learn.microsoft.com/en-us/windows/win32/fileio/createiocompletionport
- https://learn.microsoft.com/en-us/windows/win32/fileio/i-o-completion-ports
- https://learn.microsoft.com/en-us/windows/win32/api/winsock2/nf-winsock2-closesocket
- https://learn.microsoft.com/en-us/windows/win32/winsock/overlapped-i-o-and-event-objects-2
- https://learn.microsoft.com/en-us/windows/win32/api/winsock2/nf-winsock2-wsastartup
- https://learn.microsoft.com/en-us/windows/win32/api/winsock2/nf-winsock2-wsacleanup


## Standalone Winsock listener and connection slice

`c/net/ck_iocp_listener.[ch]` owns the Winsock 2.2 reference, network IOCP, IPv4 listening SOCKET, AcceptEx extension lookup, accept operation storage, and accepted-socket context/IOCP association. Listening and accepted sockets use the runtime pointer as a stable completion key; the operation header carries the operation kind, so completion routing does not depend on the listener object's lifetime.

`c/net/ck_iocp_connection.[ch]` owns one accepted SOCKET and its connection generation. It permits one outstanding receive and one send chain, copies send data into a bounded owned buffer (maximum 1 MiB), retains receive storage until the caller releases its result, resumes partial sends after each dequeued completion, and closes the socket under the same connection lock used for submission. Runtime and connection counters block destruction while operations or un-released results remain.

The loopback test covers AcceptEx, accepted-socket IOCP association, tracked WSARecv data, a 256 KiB WSASend transfer with completion-driven continuation, graceful peer EOF (successful zero-byte receive), remote abortive close, closesocket cancellation of a receive first verified as pending, and simultaneous receive/send close retirement. The Winsock API identifies remote stream reset as `WSAECONNRESET`; the Windows runner's IOCP completion reported raw Win32 `ERROR_NETNAME_DELETED` (64), so the test accepts either without translating or overwriting `result.error`. `cancelled_by_close` classifies local-close statuses (995 or observed 1236) without rewriting raw status. Result/connection busy guards and pending AcceptEx shutdown are also covered. The peer-reset regression passed Windows UCRT64 run 1076 (commit `7167ddd5410c6d35f998facffce210fc27bf44c7`); the preceding diagnostic run 1070 observed raw status 64 (`ERROR_NETNAME_DELETED`). It emits the raw status and classification context if the assertion fails. The HTTP egress regression configures its test-only per-connection WSASend chunk limit before submission. The limit is read under the connection lock and applies to the next real WSABUF submission; each completion is validated against that submitted length rather than the full logical SEND remainder. The test proves that `ck_net_connection_retire()` advances the logical buffer and resubmits the remainder until exactly one final result is produced. The exact Windows runner result is recorded in WORK_STATE/WORK_LOG; this does not establish application-level queue backpressure.

Standalone HTTP ingress passed Windows UCRT64 run 1197; standalone HTTP egress passed run 1204 (tested HEAD `0d87fdcd9d38b3b7471a74b796aff42fc23fe4d8`). The accept-dispatch and downstream consumer loopbacks exercise listener → AcceptEx → registry handle plus pinned lease → bounded queue → WSARecv → HTTP input → body acknowledgement → cancellation retirement. The standalone shared router now adds multi-listener ACCEPT routing and shared RECEIVE/SEND dispatch; its exact source/test HEAD and Windows UCRT64 run are recorded in WORK_STATE after CI completes. None of these adapters is started by production `main()`. Production listener configuration/startup, request/response/Servlet dispatch, response facade/status mapping, global completion drain, and process/JVM shutdown integration remain pending. IPv6/dual-stack policy is also pending.


The loopback regression also races one WSARecv submission and one WSASend submission against two concurrent closes over 16 fresh connections. Each submission must either be accepted and retired exactly once or be rejected after close; no operation/result reference may remain when the owner is destroyed. This is bounded race coverage, not exhaustive scheduler proof or the future global network drain.


## Completed-before-close retirement regression

The IOCP listener loopback test adds 16 iterations in which one RECEIVE and one SEND both complete successfully and their completion packets are dequeued before the connection owner calls closesocket. The test deliberately delays operation retirement until after close, then checks that both original ERROR_SUCCESS results and their data remain intact, that the connection cannot be destroyed while operation/result references remain, and that destruction succeeds only after both results are released.

This targets the distinct ordering where I/O has completed and is already dequeued but the owner has not yet retired the operation. It complements pending-operation close/cancellation coverage; it does not simulate freeing or reusing OVERLAPPED storage, exhaust all scheduler interleavings, or implement production/global shutdown drain.


## Connection and request identity propagation

Connection generations are process-wide monotonic identities. Each retired RECEIVE/SEND result carries the generation snapshot stored in its operation record. The HTTP input reader binds to one connection generation and rejects a RECEIVE result from another connection without consuming it. RECEIVE operations intentionally carry no request tuple: a single receive may contain a partial request, several pipelined requests, or a boundary between requests.

A response is associated with one request at the egress boundary. ck_request_init_http_for_connection() captures a nonzero connection generation in the process-local ck_request_t; the existing request descriptor and JNI metadata wire format are unchanged. ck_net_http_output_submit() requires that request to be RUNNING and bound to the same connection generation, then snapshots request ID, owner token and lifetime token before publishing SUBMITTED. The connection operation owns a copy of this value-only identity; the final result carries the same values. The output adapter rejects a mismatch without state transition or result release. The request object itself is not retained by the I/O operation.

This is an adapter-level correlation boundary, not the production request registry or state publisher. Production worker dispatch, registry pinning/reclamation, response status mapping, global completion drain and Servlet routing remain pending. The request-scoped SEND tuple regression passed exact-commit Windows UCRT64 Actions run #1253 / ID 52747506201 at commit 8819eaa9a169ce0ca179e80db3ca5543feb5f4f6; the output request identity marker appeared once.


Additional Win32 synchronization contracts used by the downstream consumer:
- https://learn.microsoft.com/en-us/windows/win32/api/synchapi/nf-synchapi-tryentercriticalsection
- https://learn.microsoft.com/en-us/windows/win32/api/synchapi/nf-synchapi-createeventw
- https://learn.microsoft.com/en-us/windows/win32/api/synchapi/nf-synchapi-setevent
- https://learn.microsoft.com/en-us/windows/win32/api/synchapi/nf-synchapi-resetevent
- https://learn.microsoft.com/en-us/windows/win32/api/synchapi/nf-synchapi-waitforsingleobject
