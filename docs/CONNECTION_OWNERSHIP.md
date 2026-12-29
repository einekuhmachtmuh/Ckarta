# Ckarta Connection Ownership — UCRT64

## Current boundary

The current UCRT64 build contains no production connection object, socket registry, listener or HTTP socket reader/writer. The POSIX connection/registry sources and synchronous reader/output writer have been removed from the product source tree; they were not wrapped in a Windows compatibility API.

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
