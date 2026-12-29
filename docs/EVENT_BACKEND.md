# Ckarta Native Windows Completion Backend

## 1. Product contract

UCRT64-dev targets Windows x64 only. The production event/I/O backend is Winsock overlapped I/O + I/O completion ports (IOCP). Linux epoll source and its tests are historical reference material, not a fallback, parity target, or acceptance gate.

IOCP is completion-oriented, not readiness-oriented. Ckarta MUST NOT model IOCP as epoll, emulate EPOLLIN/EPOLLOUT, or expose an fd-shaped API. The contract is based on operation submission and final completion.

## 2. Ownership topology

```
C main / runtime
  ↓
IOCP owner worker(s)
  ↓
completion dequeue (GetQueuedCompletionStatusEx)
  ↓
operation identity + connection generation validation
  ↓
connection state machine
  ↓
bounded HTTP progression
  ↓
Java Servlet semantic handoff
```

- A socket owner controls the SOCKET lifetime and submits operations.
- An IOCP instance owns completion delivery, not the socket or connection.
- Each outstanding I/O operation owns a stable OVERLAPPED object, operation kind, buffer lease, connection handle/generation, and owner lifetime token.
- Completion keys identify a stable owner/shard; they are not raw connection pointers.
- Completion records must validate generation and operation state before touching connection memory.
- No event-loop/IOCP worker may execute Servlet application code.

## 3. Native API choices

Use documented Winsock/Win32 APIs:
- WSAStartup / WSACleanup for process-level Winsock lifetime.
- WSASocketW and AcceptEx for overlapped socket creation/accept.
- WSARecv / WSASend for overlapped stream I/O.
- CreateIoCompletionPort to create and associate sockets with IOCP.
- GetQueuedCompletionStatusEx for batched completion dequeue.
- PostQueuedCompletionStatus for internal wakeups/control packets.
- CancelIoEx or documented socket shutdown/close cancellation semantics, with final completion retirement.
- closesocket for SOCKET; CloseHandle for IOCP and thread handles.

Use Microsoft-documented extension lookup (WSAIoctl with SIO_GET_EXTENSION_FUNCTION_POINTER) for AcceptEx and other Winsock extension functions. Do not assume a function pointer is available without successful lookup.

## 4. Completion operation state machine

Each operation has a distinct state machine:

```
PREPARED → SUBMITTED → COMPLETED → CONSUMED → RETIRED
```

Cancellation is a concurrent request, not proof that the operation has retired:

```
SUBMITTED → CANCEL_REQUESTED → COMPLETED(error or success) → CONSUMED → RETIRED
```

A cancellation request may race with successful completion. Ckarta MUST consume the terminal completion before releasing OVERLAPPED storage, buffers, connection pins, or operation identity. Do not free an operation merely because CancelIoEx or closesocket returned.

The operation record must distinguish operation type, submission result, final completion result and transferred byte count, cancellation requested vs completion observed, connection generation and owner lifetime, and buffer capacity/valid transferred range.

Immediate-success overlapped operations still follow the IOCP notification policy configured for the socket/operation. Avoid assuming synchronous return means no completion packet will arrive.

## 5. Batching and hot-path policy

Use GetQueuedCompletionStatusEx to dequeue batches. Process a bounded batch per worker turn so one busy shard cannot starve shutdown/control work. Reuse operation records and receive buffers where lifetime permits. Keep completion metadata compact and owner-local.

Do not post one wakeup for every completion if a bounded queue plus coalesced control packet can preserve the no-lost-wakeup invariant. Internal packets must be distinguishable from socket I/O completions without pointer guessing.

These are optimization objectives, not performance results. Measure batch size, completions per dequeue, transitions, allocations, cache misses where available, CPU, throughput, and p50/p95/p99 latency under identical Windows workloads before claiming improvements.

## 6. Error domains

Winsock calls report errors through WSAGetLastError where documented; Win32 APIs generally use GetLastError; CRT functions may use errno. These domains MUST NOT be conflated. Capture the correct error immediately after the failing API and map it to a stable Ckarta-owned result only at the boundary.

A successful completion with zero transferred bytes on a stream receive indicates orderly peer shutdown; other error/completion combinations must follow the specific API contract.

## 7. Shutdown and resource lifetime

Shutdown sequence must:
1. Stop accepting new work and new operation submissions.
2. Publish shutdown/control packets to wake blocked IOCP workers.
3. Request cancellation for outstanding operations according to the owning socket/handle contract.
4. Continue dequeuing and consuming all final completions.
5. Retire operation records and release buffer/connection pins.
6. Join worker threads.
7. Close sockets, IOCP handles, and Winsock process state in the correct ownership order.

Do not close or recycle a connection while any operation can still reference its buffers or owner state. Define behavior for late completions and stale generations.

## 8. Ckarta API boundary

The current epoll-oriented c/event/ck_event_loop API is not a valid Windows contract. Replace it with a completion-oriented API whose inputs/outputs describe operation submission, IOCP association, completion batches, and internal control packets. Do not preserve fd parameters, readiness interest masks, or timeout semantics unless a concrete Windows caller requires them.

The exact C API and operation structures must be designed alongside connection/socket ownership; avoid implementing a generic cross-platform abstraction before the concrete Windows lifetime model is complete.

## 9. Verification requirements

Windows tests must cover IOCP creation/socket association; overlapped accept/receive/send; partial transfers; immediate and pending completion paths; batched dequeue/fairness; cancellation racing with success; close with operations outstanding; stale generations/late completion; wakeup coalescing/lost wakeup; shutdown; and Winsock initialization/cleanup/error domains.

Linux epoll tests are not substitutes for these tests. Until a UCRT64 Windows runner exists, run tests in MSYS2 UCRT64 and record CI coverage as absent.
