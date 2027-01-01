# Ckarta Concurrency Model — UCRT64

## Platform and execution roles

Product concurrency uses C11 atomics and documented Win32 primitives. pthread/winpthreads and POSIX event models are not product dependencies.

The executable JNI smoke path has a dedicated JVM bootstrap thread, native submission workers, a bounded Java executor and one software-completion consumer. The separate network subsystem has IOCP workers that advance native socket/TLS state and retire I/O; they never execute Servlet/application code.

## Independent completion domains

Ckarta currently has two distinct IOCP roles:

- **Software/JNI completion IOCP:** not associated with a Winsock socket. It wakes the single consumer for value-only records in a bounded ring.
- **Network IOCP:** associated with Winsock sockets and tracked AcceptEx/WSARecv/WSASend operations. Each operation retains its OVERLAPPED and buffers until completion retirement.

Do not conflate their queues, completion keys, operation lifetimes or shutdown owners.

## Shared-state rules

Every mutable object has one explicit owner or a documented synchronization boundary. Multi-field identity/lifecycle decisions must validate the relevant tuple as one logical transition. Establish pins before releasing locks; do not hold infrastructure locks while waiting for I/O, entering JNI, running Servlet code or calling application callbacks. A generation check does not make freed storage safe.

The software queue, network operation lifetime, connection registry, callback dispatch pin and request lifetime are separate references. Releasing one is not permission to reclaim another. Accepted asynchronous work must have one retirement path; synchronous submission failure must roll back any reservation locally.

For IOCP ACCEPT publication, `-ERROR_BUSY` from the bounded consumer notifier is transient lock contention. The accept dispatcher retains at most one not-yet-published generation handle per listener and pauses that listener's next AcceptEx while a per-dispatcher one-shot Windows Thread Pool Timer retries at 1 ms, then exponentially backs off to a 64 ms cap. Each callback uses a fresh short runtime submission reservation and never waits for consumer/registry locks. `stop()` disarms the timer and waits for queued/running callbacks before listener close; STOPPING prevents a callback from rearming or posting another ACCEPT. See `THREAD_MODEL.md` and `EVENT_BACKEND.md` for the owner and teardown contract.

## Current verification boundary

Windows tests cover the software completion queue, JNI executor rejection/shutdown, request lifecycle races, standalone listener/connection/worker behavior, shared two-listener routing, HTTP adapters, TLS ingress and retryable network-stack drain. These are finite component-level schedules; they do not prove exhaustive scheduler coverage, worker fairness under production load or integration with production `main()`/Servlet dispatch.

## Canonical detail

- Thread roles, JNI attachment, locks and shutdown ordering: [`THREAD_MODEL.md`](THREAD_MODEL.md).
- SOCKET/OVERLAPPED/result and callback ownership: [`CONNECTION_OWNERSHIP.md`](CONNECTION_OWNERSHIP.md).
- IOCP submission/completion/router/drain contract: [`EVENT_BACKEND.md`](EVENT_BACKEND.md).
- Cancellation and retry semantics: [`CANCELLATION_MODEL.md`](CANCELLATION_MODEL.md).
- Terminal/error ownership: [`ERROR_STATE_MATRIX.md`](ERROR_STATE_MATRIX.md).

This document is the high-level concurrency map; the detailed invariants remain in those owners.
