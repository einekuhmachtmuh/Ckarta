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

## Future network backend

The future transport will use SOCKET, AcceptEx, WSARecv, WSASend and socket-associated IOCP. Each overlapped operation must own stable OVERLAPPED storage, its buffer, connection identity/generation and cancellation state until the final completion is consumed.

Cancellation is asynchronous. A successful CancelIoEx request is not the memory-reclamation boundary. Socket close, operation cancellation, completion dequeue and operation retirement are separate events.

## Required tests

WSAStartup/WSACleanup, listener/AcceptEx, accepted socket association, WSARecv/WSASend immediate and pending completions, partial transfers, peer disconnect, cancellation-vs-success, late completion/stale generation, close with pending I/O and final shutdown drain.

The former epoll/eventfd/io_uring and POSIX socket path has been removed from the product tree. Linux event tests are not substitutes for Windows tests.


## Operation and shutdown invariants established before network implementation

The software/JNI completion queue remains a separate channel from socket I/O completions. Do not treat its ring records or notification packets as network operation records.

The network backend will use a socket-associated IOCP and stable, per-submission operation records. Each record owns its OVERLAPPED storage and identifies operation kind, owning listener/connection, connection generation, buffer owner/range, submission state, and completion result. Increment the owner's outstanding-operation count before submission. A successful immediate return and WSA_IO_PENDING both represent an accepted overlapped operation under the default IOCP notification mode; do not retire it inline. A synchronous submission error other than WSA_IO_PENDING produces no completion packet and must be retired on the submission path. Do not enable FILE_SKIP_COMPLETION_PORT_ON_SUCCESS unless a separately tested completion contract is adopted.

AcceptEx will initially use a zero receive-data length so accept completion and initial WSARecv remain separate operations. Its function pointer is obtained with WSAIoctl(SIO_GET_EXTENSION_FUNCTION_POINTER). The accept socket must be newly created, unbound, and unconnected. After successful accept completion, apply SO_UPDATE_ACCEPT_CONTEXT before publishing the socket to the connection owner. Address buffer sizing and parsing must follow the documented AcceptEx contract.

Each stream connection has one owner that serializes socket API submission and close. At most one send chain may advance the stream at a time; partial WSASend completion advances the owned cursor and submits the remaining range. WSARecv completion publishes only the transferred byte span; zero-byte receive is treated as peer EOF. A connection generation protects against stale owner identity, but does not replace operation lifetime accounting.

Shutdown order for the future network backend: stop listener admission; close the listening socket; stop new connection I/O submissions; close each connection socket through its owner; continue dequeuing and retiring all resulting completions; wait until every operation and owner reference is retired; then stop and join IOCP workers; close the network completion port; finally call WSACleanup after all Winsock use has ended.

Winsock overlapped I/O cancellation policy is socket-specific: close the socket through its owner to initiate cancellation, then retain every OVERLAPPED record and referenced buffer until its completion is dequeued and retired. Do not use CancelIoEx as the default socket-cancellation mechanism. Microsoft documents closesocket cancellation and warns that pending operation resources cannot be released merely because closesocket returned; the Winsock overlapped-I/O guidance recommends closesocket rather than direct cancellation.

Official API contracts:
- https://learn.microsoft.com/en-us/windows/win32/api/mswsock/nf-mswsock-acceptex
- https://learn.microsoft.com/en-us/windows/win32/api/winsock2/nf-winsock2-wsarecv
- https://learn.microsoft.com/en-us/windows/win32/api/winsock2/nf-winsock2-wsasend
- https://learn.microsoft.com/en-us/windows/win32/fileio/createiocompletionport
- https://learn.microsoft.com/en-us/windows/win32/fileio/i-o-completion-ports
- https://learn.microsoft.com/en-us/windows/win32/api/winsock2/nf-winsock2-closesocket
- https://learn.microsoft.com/en-us/windows/win32/winsock/overlapped-i-o-and-event-objects-2
- https://learn.microsoft.com/en-us/windows/win32/api/winsock2/nf-winsock2-wsastartup
- https://learn.microsoft.com/en-us/windows/win32/api/winsock2/nf-winsock2-wsacleanup


## First Winsock accept slice

The source now includes a standalone Windows-native listener lifecycle module in c/net/ck_iocp_listener.[ch]. It owns a Winsock 2.2 startup reference, a network IOCP, an overlapped IPv4 listening socket, AcceptEx extension lookup, per-accept operation storage, and accepted-socket context/IOCP association.

The module:
- associates the listening SOCKET with its own IOCP and uses the listener address as the completion key;
- allocates a fresh overlapped accept SOCKET and stable OVERLAPPED/address buffer for each AcceptEx;
- posts AcceptEx with zero initial receive bytes;
- counts outstanding accept operations and open sockets before submission;
- treats synchronous non-pending submission failure as a local retirement, while successful immediate or pending submissions retire from IOCP completion;
- serializes listener close against accept submission and completion-side SO_UPDATE_ACCEPT_CONTEXT;
- discards an accept that completes after listener shutdown begins; otherwise it applies SO_UPDATE_ACCEPT_CONTEXT and associates the accepted SOCKET with the same IOCP before transferring ownership;
- refuses listener/runtime destruction while pending operations or owned sockets remain.

This is a standalone module and loopback test, not a production listener or worker pool. The smoke executable compiles the module, while the listener test exercises it separately. The test issues one raw WSARecv only to prove that an accepted socket is associated with the network IOCP; no production WSARecv/WSASend continuation or HTTP network path is present yet.

The current module is intentionally IPv4-only. Dual-stack/IPv6 policy is not established by this slice.
