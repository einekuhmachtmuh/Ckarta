# Ckarta Connection Ownership — UCRT64

## Current boundary

The current UCRT64 product source set includes a standalone IPv4 Winsock listener, reusable connection-owner/WSARecv/WSASend modules, a bounded generation-protected connection registry, a low-level IOCP worker pool, AcceptEx dispatcher, downstream connection consumer, and HTTP ingress/egress adapters. The registry is exercised by standalone accept-dispatch and consumer loopback tests, but none of these components is started by production `main()`. There is still no production request registry, response facade, or Servlet response path. The POSIX connection/registry sources and synchronous reader/output writer remain removed; they were not wrapped in a Windows compatibility API.

The remaining C request object (`ck_request_t`) is a process-local request descriptor and atomic request lifecycle. It is not a connection or SOCKET owner.

## Standalone Winsock connection owner

`ck_net_connection_t` is the current explicit owner for:
- Winsock SOCKET and its close authority;
- socket-to-IOCP association;
- every pending AcceptEx/WSARecv/WSASend operation;
- OVERLAPPED storage, operation kind and completion state;
- buffers and their lifetime through final completion;
- connection generation/identity plus immutable request/owner/lifetime identity snapshots on request-scoped SEND operations;
- cancellation and final resource retirement.

SOCKET is not a generic HANDLE or POSIX fd. Use Winsock APIs and WSAGetLastError for socket failures; use closesocket for socket close.

## Bounded connection registry

`ck_net_connection_registry_t` is a fixed-capacity lookup and lease owner, separate from the socket connection owner. Publication accepts only an initialized `ck_net_connection_t` bound to the registry's runtime and participates in runtime admission. Each handle contains a slot index and a process-wide monotonic 64-bit generation; the counter is never reset when a registry is destroyed. A stale handle therefore cannot resolve to a later connection that reuses the same slot. Generation exhaustion fails closed before signed wrap.

Acquire also enters runtime admission before it increments the slot's lease count. Once retirement begins, the entry rejects new leases with `ERROR_OPERATION_ABORTED`. Existing leases remain valid until released, including after runtime admission has closed. Retire changes ACTIVE to RETIRING and returns `ERROR_BUSY` while any lease remains; the caller retries after release. Exactly one successful retire transfers the connection pointer to its caller and frees the registry slot. Duplicate publication of the same connection is rejected.

A lease protects only the registry-borrowed connection object. It does not replace the connection owner's outstanding-operation or active-result counts and does not make pending OVERLAPPED storage safe to reclaim. After retire returns the pointer, the caller must close the socket, dequeue and retire all pending operations, release every result, and only then destroy the connection. Registry destruction requires every slot to be empty and external registry API callers to be quiescent; the runtime must outlive the registry.

The `iocp-connection-registry` unit test covers capacity exhaustion, duplicate publication, lease pinning, rejection after retirement starts, release and retry, stale-handle rejection after slot reuse, runtime-shutdown admission rejection, release/retirement during shutdown, and destruction of an empty registry. It is executed by the Debug UCRT64 build and passed exact-commit Actions run #1261 / ID `52758970815`. It is a registry contract test, not production dispatch or concurrent IOCP integration.

## HTTP components retained independently

The following source components are transport-independent and remain in the tree:
- HTTP/1.1 request parser;
- Content-Length and chunked framing;
- per-request input state;
- bounded request-body FIFO;
- response transaction and header serialization.

`ck_net_http_input_t` provides the standalone receive-to-input path: it copies bytes from a retired receive result into bounded per-reader storage, releases the network result, and returns body spans valid until acknowledgement. It preserves pipelined bytes and a split chunked CR.

`ck_net_http_output_t` accepts a FINISHED response and a RUNNING ck_request_t bound to the same connection generation. Before publishing SUBMITTED, it copies the request ID, owner token and lifetime token into the output; the connection owner copies that value-only tuple into the SEND operation, and retirement copies it into the result. The adapter consumes/releases a final SEND result only when both the connection generation and all three request identity values match. The request pointer is not retained by the operation. Interlocked/CAS publication still permits an immediate IOCP completion to observe initialized identity. Close-after-send remains caller intent. The adapter is standalone and is not yet called by a production IOCP worker; response status/facade mapping remains future work.

## Required integration tests

Loopback coverage includes listener/AcceptEx, immediate and pending WSARecv/WSASend, a 256 KiB send/continuation, graceful peer EOF, remote abortive reset, local close cancellation, simultaneous receive/send completion and close retirement, stale-generation rejection, exact-once resource release, two-connection peer resets, sequential receive-slot reuse, and concurrent close/submit. The sequential-reuse regression passed UCRT64 run 1184. The concurrent regression runs 16 loopback iterations with one receive submit, one send submit and two concurrent closes; accepted operations retire exactly once, post-close submissions are rejected, and counters return to zero. It passed full UCRT64 run 1189. The HTTP ingress bridge passed run 1197. HTTP egress response serialization and final result release passed run 1204; request/connection/request-token identity mismatch validation passed run #1253; deterministic logical SEND continuation over multiple real WSASend/IOCP completions passed run #1256. The continuation test uses a `CKARTA_TEST_BUILD`-only per-connection WSASend chunk limit. It does not simulate provider-level short completion for one submitted WSABUF, application-level queue backpressure, or production dispatch. These tests do not simulate freeing/reusing OVERLAPPED storage before completion retirement, exhaust all scheduler interleavings, or verify global network shutdown drain.


## Operation ownership contract

A pending operation is an independently live resource, not merely a callback attached to a connection. Its storage must remain valid until exactly one completion path retires it. The operation record owns:
- its unique OVERLAPPED/WSAOVERLAPPED storage;
- the WSABUF array and the buffer allocation/range referenced by the operation;
- operation kind and submission state;
- a strong reference to the listener or connection owner;
- the owner's generation/identity snapshot.

Connection generations are allocated from one process-wide Interlocked counter, not reset with each network runtime. Every retired `ck_net_io_result_t` carries the immutable generation copied from its operation record. This is the transport-owner identity passed beyond IOCP retirement; it is not a request ID or a substitute for the future request owner/lifetime tuple.

The HTTP ingress adapter must be initialized with its owning `ck_net_connection_t` and records that generation. It rejects a RECEIVE result with a different generation as `ERROR_INVALID_DATA` without consuming the move-only result; the caller can still deliver it to the correct adapter or release it. The HTTP egress adapter binds the prepared response to the submitted connection generation before publishing `SUBMITTED`; it rejects a SEND result with a different generation while retaining the submitted state and result ownership. The result generation is a value snapshot and does not keep the connection object alive; operation/result counters remain the lifetime mechanism.

The owner maintains an outstanding-operation count. Reserve the operation and increment the count before calling AcceptEx, WSARecv, or WSASend. For WSARecv/WSASend, a return value of zero means immediate completion; `SOCKET_ERROR` with `WSA_IO_PENDING` means a pending operation. Both are accepted submissions and remain counted until the IOCP completion is dequeued and retired. Other synchronous errors produce no completion and roll back the reservation locally. The API returns `CK_NET_SUBMISSION_COMPLETED_IMMEDIATELY` or `CK_NET_SUBMISSION_PENDING` to keep these cases distinguishable. Never free a successful submission inline.

A connection owner serializes all calls that can race with closesocket. No thread may call closesocket concurrently with WSARecv/WSASend submission on the same SOCKET. A test that intends to verify cancellation must assert that the operation was still pending before it closes the socket; a previously completed operation retains its original completion result. `ck_net_io_result_t.error` preserves the raw Win32 status dequeued from IOCP. `cancelled_by_close` is separately set only when the owner successfully closed its SOCKET and the completion status is `ERROR_OPERATION_ABORTED` or `ERROR_CONNECTION_ABORTED`; it must not erase the raw code or classify unrelated failures as cancellation. Close changes the owner state first, rejects new submissions, and issues closesocket once. The SOCKET numeric value must never be used as a durable identity because Windows may reuse it immediately after close; use an owner token plus generation.

Do not free a connection, listener, operation, WSABUF array, or I/O buffer until all operations that reference it have been dequeued and retired. Generation validation prevents stale completions from mutating a reused logical connection; it does not make stale OVERLAPPED memory safe to free. When a dequeued receive/send completion has a mismatched runtime completion key or owner generation, the current standalone owner converts the result to `ERROR_INVALID_DATA` and retires the already-completed operation exactly once: it clears the corresponding active slot, decrements outstanding-operation ownership, and keeps the operation/result storage alive until `ck_net_io_result_release()`. Consumers must not consume a receive buffer when `result.error != ERROR_SUCCESS`, even though the move-only result still carries its storage until release. The generation regression temporarily advances a still-live connection's generation before retirement; it does not simulate memory freed before completion. Request identity is now copied into explicitly request-associated SEND operations and returned as value-only result metadata. RECEIVE remains connection-scoped because one byte-stream completion can contain bytes for multiple pipelined requests. The HTTP output adapter rejects a request that is not RUNNING or is bound to another connection, and later rejects a SEND result whose request ID, owner token or lifetime token differs. This is adapter-level correlation only: there is still no production request registry, no cross-layer request-state publication path, and no Servlet routing integration.

The current slice implements the native Winsock runtime, listener ownership, socket-associated IOCP, AcceptEx posting/retirement, tracked WSARecv, serialized WSASend with partial-send continuation, and standalone HTTP input/output adapters. The input adapter passed UCRT64 run 1197; the output adapter passed UCRT64 run 1204. Production listener/worker dispatch integration, connection registry, response facade and global drain remain subsequent slices.


## Implemented listener boundary

The standalone listener owns the listening SOCKET and every pending AcceptEx operation until completion retirement. A successful accept is context-updated and associated with the network IOCP using the runtime pointer as completion key before its SOCKET is transferred to `ck_net_connection_init`. The connection owner serializes receive/send submission and closesocket under one lock. It permits one receive and one serialized send chain, owns a 16 KiB receive buffer and a copied send buffer capped at 1 MiB, and retains final results until explicit release. Its generation and outstanding-operation/result counters prevent stale completion publication and premature destruction. The loopback test drives WSARecv/WSASend through this owner rather than using an untracked WSARecv probe.


## Additional completed-before-close regression

A further 16-iteration loopback test dequeues one successful RECEIVE and one successful SEND completion before calling close, then retires both afterward. It verifies that close does not rewrite already-dequeued success results, that active operation/result references block destruction, and that final release permits exactly-once destruction. This complements the pending-operation cancellation test; it does not simulate freeing/reusing OVERLAPPED storage, exhaust all scheduler interleavings, or verify global network shutdown drain.


## HTTP adapter connection-affinity and request-scoped SEND regressions

The loopback test opens two simultaneous live connection owners and two independently initialized input adapters. A RECEIVE result from connection A is rejected by connection B's parser without releasing the move-only result, then accepted by A's parser. The egress path rejects a wrong-generation SEND result while retaining SUBMITTED and the result.

The request-scoped egress regression binds a RUNNING request to the connection generation, rejects a request that is still PENDING, and rejects a RUNNING request bound to a different generation before any send is posted. It then submits the matching request and mutates the retired SEND result's connection generation, request ID, owner token and lifetime token one at a time. Every mismatch must leave the output in SUBMITTED and retain the move-only result; restoring the expected tuple permits exactly-once result consumption/release. The regression emits CKARTA_HTTP_OUTPUT_REQUEST_IDENTITY_OK.

These tests establish the standalone adapter's request-to-SEND correlation. They do not provide a production request registry, hold a live request reference for asynchronous completion, publish request state from a production worker, exhaust all schedules, or implement Servlet response routing. The prior connection-affinity source commit 8d7239569de134a4cc4c70d50eccd3e3d83d3d3a passed run #1248. The request-scoped SEND source/test slice passed exact-commit Windows UCRT64 Actions run #1253 / ID 52747506201 at 8819eaa9a169ce0ca179e80db3ca5543feb5f4f6; the request identity regression marker appeared once.


## AcceptEx publication, registry lease queue, and downstream consumer

`c/net/ck_iocp_accept_dispatch.[ch]` is the standalone owner of one listener's accept-to-registry orchestration. It borrows an initialized listener, the same runtime's bounded registry, and a notifier callback. It posts at most one AcceptEx at a time. The operation remains owned by the listener until the worker dequeues it and `ck_net_accept_retire()` updates the accept context, associates the accepted SOCKET with the network IOCP, decrements pending-operation accounting, and transfers the SOCKET.

The dispatcher creates a heap-duration `ck_net_connection_t`, initializes it through the connection owner, and publishes it to the registry. The notifier receives only a value `ck_net_connection_handle_t` (slot + registry generation), never a raw connection pointer or SOCKET. `c/net/ck_iocp_connection_consumer.[ch]` is the concrete standalone downstream consumer. Its bounded ring stores `{handle, lease}`; it obtains the lease before accepting the notification, so a queued entry pins the connection object even after runtime admission is closed. The queue capacity is fixed to the registry capacity. Queue contention, a full queue, an occupied slot, or registry-lock contention rejects publication; the accept dispatcher then owns the cleanup/rejection path.

The consumer notifier runs within the dispatcher's existing runtime submission reservation. It uses `TryEnterCriticalSection` for the consumer queue and `ck_net_connection_registry_try_acquire_admitted()` for the registry. The latter deliberately does not re-enter runtime admission: `begin_shutdown()` may already have closed *new* admission while waiting for the notifier's existing reservation. This function is valid only for a caller that already holds that reservation; ordinary callers must use `ck_net_connection_registry_acquire()`. Registry handle generation and connection generation are separate identities. RECEIVE routing matches the retired result's connection-generation snapshot with `lease.connection->generation`, never with `handle.generation`.

After dequeue, the consumer transfers the lease into a per-slot context, initializes `ck_net_http_input_t` against the leased connection, and posts the first tracked WSARecv. Its IOCP fallback retires RECEIVE through the connection owner, then passes the move-only result to `ck_net_http_input_accept_receive()`, which copies data into bounded parser storage and releases the network result. The body span remains borrowed until `ack_body`; pipelined bytes remain staged until the next-request transition. The callback performs no JNI, Servlet, or application work.

Close marks the slot closing, signals input waiters, and closes the SOCKET through the connection owner. It returns `ERROR_BUSY` while a RECEIVE is outstanding, a waiter/body span remains, or connection operation/result references have not retired. The caller waits for the cancellation completion to be dequeued and retries; then the consumer releases its registry lease, retires the registry entry, and destroys the connection only after the independent operation/result counters are zero. `discard_next()` provides the corresponding close/release/retire path for queued entries not yet consumed during shutdown. Cleanup remains retryable; queue and slot objects are not reclaimed until externally quiescent.

The notifier is a nonblocking bounded enqueue and returns zero only after accepting both the value handle and its lease. The dispatcher invokes it inside a runtime submission-admission reservation. Therefore `ck_net_runtime_begin_shutdown()` cannot return while an already-admitted notification is still running. A deterministic loopback schedule gates the notifier, begins shutdown on another thread, and verifies the lease can still be acquired under the existing reservation and the queued connection remains drainable after shutdown.

The dispatcher retains its notifier-rejection cleanup and fallback for other operation kinds/foreign-listener ACCEPT completions. The standalone `ck_net_iocp_completion_router.[ch]` now owns the sealed multi-listener ACCEPT route table: each AcceptEx operation's recorded listener pointer selects its exact dispatcher; RECEIVE/SEND completions go to the shared connection consumer, with SEND results retired by its required fallback. All routes must be registered/sealed before posting AcceptEx or starting the worker pool. An unknown listener fails closed without guessing which dispatcher owns the OVERLAPPED. The two-listener test covers duplicate rejection, unsealed rollback, shared ACCEPT/RECEIVE/SEND routing, cancellation retirement and worker join before route destruction. This remains standalone: `main()` does not start the listeners, router, worker pool, or consumer; there is no global network drain, production request registry, response facade, or Servlet routing.


## Retryable downstream-consumer drain

`ck_net_iocp_connection_consumer_drain()` is a per-consumer cleanup primitive, not the process-wide network drain. Its precondition is that runtime admission has been closed by `ck_net_runtime_begin_shutdown()` and the admitted-submitter count is zero. It closes consumer publication/dequeue/waiter admission, wakes existing queue/input waiters, discards queued entries that have not posted WSARecv, and initiates close on all active slots. It is deliberately retryable and returns `ERROR_BUSY` while a RECEIVE completion, body-span acknowledgement, input waiter, operation, or result is still live. A caller must keep IOCP workers running, allow existing body borrowers to call `ack_body()`, and retry until the queue and every slot are empty.

The registry lease pins the connection object but does not retire OVERLAPPED operations. Closing a socket initiates cancellation; it is not the reclamation boundary. Only after the matching completion is dequeued and retired, move-only results are released, body spans are acknowledged and waiters return may the consumer release the lease, retire the registry slot, and destroy the connection. New external consumer API entrants must be stopped by the caller during drain; only already-blocked `wait_input()` calls and `ack_body()` calls for existing spans remain valid. Network workers are joined only after the broader runtime counters and all other owners are quiescent. This component does not implement listener/dispatcher/router/worker orchestration or process/JVM shutdown.

## Process-level network teardown owner

`ck_net_iocp_network_shutdown_t` is the single teardown owner for an initialized multi-listener stack. It borrows the runtime, worker pool, sealed router, consumer and registry, and snapshots every listener/dispatcher route. Initialization requires `runtime.active_listeners == router.route_count`; every active listener must be in the sealed router, and every dispatcher's publish callback/context must target this consumer. Other runtime connection owners not managed by the consumer must be retired by their owner before the coordinator can complete its runtime-wide counter checks. Once initialized, callers must not destroy or mutate those components independently. They must stop admitting new external consumer calls; pre-existing body borrowers may still acknowledge their spans while the coordinator returns `ERROR_BUSY`.

Teardown first marks every dispatcher STOPPING and closes every listening socket while runtime admission remains open. Only after every listener/dispatcher stop succeeds does it close runtime admission and wait for already-admitted submitters. This ordering lets an ACCEPT callback already publishing a successful accept observe STOPPING before a later `WSAESHUTDOWN` rejection, avoiding a false fatal-dispatch classification. It then retires all pending ACCEPT operations while workers still route completions. It then drains all consumer queue leases and active connection owners, including pending RECEIVE cancellation results and borrowed body spans. Only after operation, SOCKET and active-connection counters are zero does it stop/join workers. Destruction order is router → accept dispatchers → their borrowed listener objects → consumer → registry → runtime. This keeps each listener alive through dispatcher destruction and keeps callback contexts alive through worker join. Registry leases still protect only connection-object access; connection-owned OVERLAPPED/buffer/result counters remain the I/O reclamation authority.

Unknown ACCEPT routing or another recorded router/dispatcher error is a fail-closed terminal condition for the coordinator. It returns the error and retains remaining owners rather than freeing a completion whose exact owner cannot be established. The coordinator is not wired to production `main()` and does not coordinate Java executor/JVM shutdown.

## Standalone IOCP TLS ingress transport ownership

`ck_net_iocp_tls_transport_t` is a per-connection TLS ingress owner layered on, not substituted for, `ck_net_connection_t`. Its initialization acquires a registry lease and creates one `ck_tls_session_t`; it borrows the server context and registry. The registry lease pins the connection object, while the connection owner's operation/result counters independently pin OVERLAPPED storage and socket buffers. The transport must be destroyed before the registry entry can be retired.

The transport callback first retires a RECEIVE/SEND through `ck_net_connection_retire()`. It then serializes TLS state with the transport critical section, validates the result's connection generation, copies ciphertext into adapter-owned staging storage, and releases the move-only result. Partial SEND continuation remains owned by the connection owner and is not exposed as a final transport completion. The adapter submits at most one WSARecv and one WSASend chain per connection. It does not retain an IOCP result buffer after releasing its result.

The adapter owns a bounded 64 KiB plaintext ring and a manual-reset event. Plaintext is copied out by the caller; no pointer into the ring is borrowed. When the ring is full, further receives pause until the caller drains bytes. The adapter's single receive-sized ciphertext staging buffer retains any bytes the BIO has not accepted. Both buffers remain alive until terminal transport state and all callbacks/API users have quiesced.

The adapter lock is acquired before the connection lock when it submits or closes the SOCKET. The completion path calls `ck_net_connection_retire()`, which releases the connection lock before entering the adapter lock; it must not nest connection-lock → transport-lock. The adapter lock is never held across a wait or application/JNI/Servlet callback. A TLS `close_notify` is distinguished from raw TCP EOF; the reciprocal alert is sent before the adapter closes the socket. Unexpected EOF or TLS/transport errors fail closed and initiate cancellation, but pending completions still must retire before destruction.

Destroy requires no pending receive/send, active adapter callback, connection operation or result; the socket must already be closed and external API/event waiters excluded. It destroys the TLS session, releases its registry lease and frees its event/plaintext buffer. Only afterward may the caller retire the registry handle and destroy the connection. The standalone adapter is not yet routed by the shared completion router or production `main()`; it does not change the process-level shutdown coordinator's current owner set.
