# Ckarta Connection Ownership — UCRT64

## Current boundary

The current UCRT64 product has a standalone IPv4 Winsock listener, reusable connection-owner/WSARecv/WSASend modules, a bounded generation-protected connection registry, separately tested HTTP input/output adapters, and a low-level IOCP worker-pool module under `c/net`. The registry has a dedicated unit test but is not yet used by production accept/worker dispatch. The worker pool is compiled into the product source set and has a separate two-worker loopback test, but `main()` does not start it. These modules and tests are not wired into process runtime or production HTTP/Servlet dispatch. There is still no production request registry or Servlet response path. The POSIX connection/registry sources and synchronous reader/output writer remain removed; they were not wrapped in a Windows compatibility API.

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

## Future registry identity

If a bounded registry is reintroduced, handles must be opaque generation-protected values. Completion handlers must validate connection generation and request/owner/lifetime tokens before publishing state. Registry identity validation does not replace operation refcounting or OVERLAPPED/buffer lifetime.

## Bounded connection registry

`ck_net_connection_registry_t` is a fixed-capacity lookup and lease owner, separate from the socket connection owner. Publication accepts only an initialized `ck_net_connection_t` bound to the registry's runtime and participates in runtime admission. Each handle contains a slot index and a process-wide monotonic 64-bit generation; the counter is never reset when a registry is destroyed. A stale handle therefore cannot resolve to a later connection that reuses the same slot. Generation exhaustion fails closed before signed wrap.

Acquire also enters runtime admission before it increments the slot's lease count. Once retirement begins, the entry rejects new leases with `ERROR_OPERATION_ABORTED`. Existing leases remain valid until released, including after runtime admission has closed. Retire changes ACTIVE to RETIRING and returns `ERROR_BUSY` while any lease remains; the caller retries after release. Exactly one successful retire transfers the connection pointer to its caller and frees the registry slot. Duplicate publication of the same connection is rejected.

A lease protects only the registry-borrowed connection object. It does not replace the connection owner's outstanding-operation or active-result counts and does not make pending OVERLAPPED storage safe to reclaim. After retire returns the pointer, the caller must close the socket, dequeue and retire all pending operations, release every result, and only then destroy the connection. Registry destruction requires every slot to be empty and external registry API callers to be quiescent; the runtime must outlive the registry.

The `iocp-connection-registry` unit test covers capacity exhaustion, duplicate publication, lease pinning, rejection after retirement starts, release and retry, stale-handle rejection after slot reuse, runtime-shutdown admission rejection, release/retirement during shutdown, and destruction of an empty registry. It is a registry contract test, not production dispatch or concurrent IOCP integration.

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
