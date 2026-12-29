# Ckarta Connection Ownership — UCRT64

## Current boundary

The current UCRT64 product still has no production connection object, socket registry, integrated server listener, or HTTP socket reader/writer. A standalone IPv4 Winsock listener/AcceptEx lifecycle module now exists under c/net and is compiled/tested as an isolated slice; it is not yet wired into the process runtime or a production connection owner. The POSIX connection/registry sources and synchronous reader/output writer remain removed; they were not wrapped in a Windows compatibility API.

The remaining C request object (`ck_request_t`) is a process-local request descriptor and atomic request lifecycle. It is not a connection or SOCKET owner.

## Future Winsock connection owner

The future Windows transport must define a single explicit owner for:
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

A future IOCP receive handler will publish completed byte spans into the parser/input state. A future send handler will advance a response output cursor after each completed WSASend. Neither network continuation exists yet.

## Required integration tests

Loopback listener/AcceptEx, WSARecv/WSASend immediate and pending completion, partial transfers, peer close, cancellation-vs-success, close with pending I/O, late completion after generation reuse, exact-once resource release, and shutdown drain.


## Operation ownership contract

A pending operation is an independently live resource, not merely a callback attached to a connection. Its storage must remain valid until exactly one completion path retires it. The operation record owns:
- its unique OVERLAPPED/WSAOVERLAPPED storage;
- the WSABUF array and the buffer allocation/range referenced by the operation;
- operation kind and submission state;
- a strong reference to the listener or connection owner;
- the owner's generation/identity snapshot.

The owner maintains an outstanding-operation count. Reserve the operation and increment the count before calling AcceptEx, WSARecv, or WSASend. For an accepted overlapped submission, decrement only in the completion-retirement path. If submission fails synchronously with an error other than WSA_IO_PENDING, roll back the reservation and retire locally because no completion will arrive. Immediate success is still completed through the IOCP under the default notification mode; do not process it twice.

A connection owner serializes all calls that can race with closesocket. No thread may call closesocket concurrently with WSARecv/WSASend submission on the same SOCKET. Close changes the owner state first, rejects new submissions, and issues closesocket once. The SOCKET numeric value must never be used as a durable identity because Windows may reuse it immediately after close; use an owner token plus generation.

Do not free a connection, listener, operation, WSABUF array, or I/O buffer until all operations that reference it have been dequeued and retired. Generation validation prevents stale completions from mutating a reused logical connection; it does not make stale OVERLAPPED memory safe to free.

The first network slice should introduce the native Winsock runtime, listener ownership, socket-associated IOCP, and AcceptEx posting/retirement. WSARecv/WSASend and HTTP byte-stream integration remain subsequent slices.


## Implemented listener boundary

The standalone listener module owns the listening SOCKET and each pending AcceptEx operation until completion retirement. A successful accept is context-updated and associated with the network IOCP before its SOCKET is transferred to the caller. The caller then owns that accepted SOCKET and must close it through the runtime accounting API, after serializing against any socket calls and retiring any non-AcceptEx operations. Listener close is serialized with accept submission and completion-side context update; operations remain live until their completion is dequeued. The current runtime counters cover listener sockets and AcceptEx operations only; the test-only WSARecv probe is explicitly drained before close, and production WSARecv/WSASend accounting remains pending.
