# Ckarta Connection Ownership — UCRT64

## Current boundary

The current UCRT64 product has a standalone IPv4 Winsock listener, reusable connection-owner/WSARecv/WSASend modules, separately tested HTTP input/output adapters, and a low-level IOCP worker-pool module under `c/net`. The worker pool is compiled into the product source set and has a separate two-worker loopback test, but `main()` does not start it. These modules and tests are not wired into process runtime or production HTTP/Servlet dispatch. There is still no production connection registry or Servlet response path. The POSIX connection/registry sources and synchronous reader/output writer remain removed; they were not wrapped in a Windows compatibility API.

The remaining C request object (`ck_request_t`) is a process-local request descriptor and atomic request lifecycle. It is not a connection or SOCKET owner.

## Standalone Winsock connection owner

`ck_net_connection_t` is the current explicit owner for:
- Winsock SOCKET and its close authority;
- socket-to-IOCP association;
- every pending AcceptEx/WSARecv/WSASend operation;
- OVERLAPPED storage, operation kind and completion state;
- buffers and their lifetime through final completion;
- connection generation/identity and request references;
- cancellation and final resource retirement.

SOCKET is not a generic HANDLE or POSIX fd. Use Winsock APIs and WSAGetLastError for socket failures; use closesocket for socket close.

## Future registry identity

If a bounded registry is reintroduced, handles must be opaque generation-protected values. Completion handlers must validate connection generation and request/owner/lifetime tokens before publishing state. Registry identity validation does not replace operation refcounting or OVERLAPPED/buffer lifetime.

## HTTP components retained independently

The following source components are transport-independent and remain in the tree:
- HTTP/1.1 request parser;
- Content-Length and chunked framing;
- per-request input state;
- bounded request-body FIFO;
- response transaction and header serialization.

`ck_net_http_input_t` provides the standalone receive-to-input path: it copies bytes from a retired receive result into bounded per-reader storage, releases the network result, and returns body spans valid until acknowledgement. It preserves pipelined bytes and a split chunked CR.

`ck_net_http_output_t` accepts a FINISHED response transaction, serializes headers/body, submits through the connection owner's copied-send chain, and consumes/releases the final SEND result once. Its Interlocked/CAS state publication permits a completion consumer to observe SUBMITTED even if IOCP reports an immediate completion before the submit call returns. It records close-after-send intent but leaves closesocket to its caller. Both adapters are standalone and are not yet called by a production IOCP worker; response status/facade mapping remains future work.

## Required integration tests

Loopback coverage includes listener/AcceptEx, immediate and pending WSARecv/WSASend, a 256 KiB send/continuation, graceful peer EOF, remote abortive reset, local close cancellation, simultaneous receive/send completion and close retirement, stale-generation rejection, exact-once resource release, two-connection peer resets, sequential receive-slot reuse, and concurrent close/submit. The sequential-reuse regression passed UCRT64 run 1184. The concurrent regression runs 16 loopback iterations with one receive submit, one send submit and two concurrent closes; accepted operations retire exactly once, post-close submissions are rejected, and counters return to zero. It passed full UCRT64 run 1189. The HTTP ingress bridge passed run 1197; the HTTP egress bridge passed run 1204 and verifies serialized 201/Content-Length/Connection-close bytes plus final SEND result release. It does not force partial-send/backpressure or exercise production dispatch. These tests do not simulate freeing/reusing OVERLAPPED storage before completion retirement, exhaust all scheduler interleavings, or verify global network shutdown drain.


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

Do not free a connection, listener, operation, WSABUF array, or I/O buffer until all operations that reference it have been dequeued and retired. Generation validation prevents stale completions from mutating a reused logical connection; it does not make stale OVERLAPPED memory safe to free. When a dequeued receive/send completion has a mismatched runtime completion key or owner generation, the current standalone owner converts the result to `ERROR_INVALID_DATA` and retires the already-completed operation exactly once: it clears the corresponding active slot, decrements outstanding-operation ownership, and keeps the operation/result storage alive until `ck_net_io_result_release()`. Consumers must not consume a receive buffer when `result.error != ERROR_SUCCESS`, even though the move-only result still carries its storage until release. The regression temporarily advances a still-live connection's generation before retirement; it does not simulate memory freed before completion or prove production request-level owner/lifetime-token integration. The JNI smoke path separately carries and checks the request identity tuple; its production HTTP/Servlet routing integration remains a separate gate. The current standalone connection module validates the runtime completion key and connection generation and retains operation/buffer storage through completion retirement. It is not yet integrated with the request-level owner/lifetime token registry; production dispatch must validate those cross-layer identities before publishing request state.

The current slice implements the native Winsock runtime, listener ownership, socket-associated IOCP, AcceptEx posting/retirement, tracked WSARecv, serialized WSASend with partial-send continuation, and standalone HTTP input/output adapters. The input adapter passed UCRT64 run 1197; the output adapter passed UCRT64 run 1204. Production listener/worker dispatch integration, connection registry, response facade and global drain remain subsequent slices.


## Implemented listener boundary

The standalone listener owns the listening SOCKET and every pending AcceptEx operation until completion retirement. A successful accept is context-updated and associated with the network IOCP using the runtime pointer as completion key before its SOCKET is transferred to `ck_net_connection_init`. The connection owner serializes receive/send submission and closesocket under one lock. It permits one receive and one serialized send chain, owns a 16 KiB receive buffer and a copied send buffer capped at 1 MiB, and retains final results until explicit release. Its generation and outstanding-operation/result counters prevent stale completion publication and premature destruction. The loopback test drives WSARecv/WSASend through this owner rather than using an untracked WSARecv probe.


## Additional completed-before-close regression

A further 16-iteration loopback test dequeues one successful RECEIVE and one successful SEND completion before calling close, then retires both afterward. It verifies that close does not rewrite already-dequeued success results, that active operation/result references block destruction, and that final release permits exactly-once destruction. This complements the pending-operation cancellation test; it does not simulate freeing/reusing OVERLAPPED storage, exhaust all scheduler interleavings, or verify global network shutdown drain.


## HTTP adapter connection-affinity regression

The loopback test now has two simultaneous live connection owners and two independently initialized input adapters. It retires a RECEIVE result from connection A, attempts to give that result to connection B's parser, verifies `-ERROR_INVALID_DATA` and that the result remains owned, then delivers the same result to connection A's parser. The egress test mutates a retired SEND result's generation to a different value, verifies that the output remains `SUBMITTED` and the result remains unreleased, restores the correct generation, and then accepts the completion normally. These tests verify adapter-level connection affinity; they do not implement a production registry or propagate request/owner/lifetime tokens into a Servlet request.


The connection-generation adapter-affinity regressions passed exact commit 8d7239569de134a4cc4c70d50eccd3e3d83d3d3a in Windows UCRT64 Actions run #1248 / ID 52741047657. Both identity markers appeared once; Debug tests, Release build, Clean and post-job cleanup passed.
