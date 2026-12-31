# Ckarta Thread and JNI Runtime Model — UCRT64

## Platform boundary

Ckarta's only product target is Windows x64/MSYS2 UCRT64. Product code does not depend on pthread/winpthreads or POSIX thread semantics.

## Current runtime implementation

`c/jni/ck_jni_runtime.[ch]` uses:
- `_beginthreadex` for CRT-compatible native threads;
- Win32 thread HANDLE wait/close for join/lifetime;
- `CRITICAL_SECTION` to protect runtime state;
- `CONDITION_VARIABLE` for bootstrap/shutdown coordination;
- Windows JDK `jvm.dll` loaded using `AddDllDirectory`, `LoadLibraryExW` and `GetProcAddress`.
- Each `ck_runtime_t` owns a typed `ck_jni_create_java_vm_fn_t` resolved from its loaded module. The pointer is valid only while that module remains loaded and is cleared before module release.

The runtime bootstrap thread creates the JVM through that function pointer, registers the native completion publisher, calls Java runtime start, and waits for shutdown request. Shutdown closes native dispatch admission and requests Java executor shutdown. If the Java `start()` entry point was entered but throws after partial initialization, the bootstrap thread still calls `stop()` to close any executor it may have installed. It then closes the native completion queue before waiting for in-flight JNI submission callers; queue close wakes accepted executor publishers blocked on bounded-ring backpressure. After native submitters leave, the bootstrap thread calls `awaitStopped()` whenever `start()` was entered; only a positive result permits DestroyJavaVM. The callback binding remains available while the closed queue rejects late publishers and is removed only after DestroyJavaVM returns `JNI_OK`. If stop/termination cannot be confirmed or DestroyJavaVM fails, the VM, singleton callback binding, closed queue, runtime synchronization objects and caller-owned class-path/config storage remain pinned. These smoke-runtime rules do not yet constitute production network-worker shutdown integration.

JNI smoke dispatch reserves `active_dispatch_workers` under the runtime lock before allocating/creating the worker. Failed allocation or thread creation rolls the reservation back. A worker releases the reservation only after its final runtime access and wakes the bootstrap thread. If the caller's wait fails, an atomic ownership handoff keeps the worker argument alive and gives exactly one side responsibility for freeing it. Runtime destruction refuses while the active count is non-zero. The pinned `ck_runtime_t` is not reusable: `ck_runtime_init` requires a zero-initialized unused object and rejects one whose `sync_initialized` flag remains set.

Bootstrap HANDLE ownership is exclusive. `ck_runtime_shutdown` sets `shutdown_joining` under the runtime lock before waiting/closing. A concurrent caller returns `ERROR_BUSY` rather than waiting on a HANDLE another caller may close; after the current owner completes or reports a wait failure, a later call can observe the stored result or retry the retained handle. These changes cover the JNI smoke submission worker and bootstrap thread only; the separate production IOCP worker-pool drain remains pending.

Runtime publication is also serialized by `runtime->lock`: the bootstrap thread publishes `vm` before it publishes `bootstrap_done`; `ck_runtime_init` copies `bootstrap_done` while still holding the lock; and dispatch admission snapshots `vm` while reserving `active_dispatch_workers`. The worker uses only that captured `JavaVM *` and releases its active reference after its final VM/runtime access. Shutdown-status first-error updates outside an existing critical section use a lock-taking helper; readers take the same lock. No shared runtime status field may be reread after releasing the lock when a local snapshot is sufficient.

Each native worker that calls `AttachCurrentThread` detaches on that same worker before exit. `JNIEnv*` is thread-local and must not be cached or passed between threads. `DestroyJavaVM` is called only after the submitting native worker has joined and Java stop has completed.

## Current synchronization primitives

- Runtime state: CRITICAL_SECTION + CONDITION_VARIABLE.
- Completion ring: CRITICAL_SECTION + CONDITION_VARIABLE.
- Completion notification: dedicated IOCP used only for software/JNI records.
- Request state: C11 atomic state transitions.
- Native worker creation: _beginthreadex.
- Network IOCP workers reserve `runtime->active_workers` before `_beginthreadex`; synchronous creation failure rolls back its reservation, and each created worker releases it only after its final runtime access.

The separate socket-associated network IOCP worker pool reserves one `runtime->active_workers` reference before each `_beginthreadex` call while the runtime submission reservation is active. A synchronous thread-creation failure rolls that reference back; a created worker releases it only at thread exit, after its final runtime access. This closes the interval in which a worker exists but has not yet executed its entry point: `ck_net_runtime_destroy()` must continue to see the reservation and refuse to close the IOCP. If pool startup partially fails, already-created workers remain owned by the pool and must still be stopped and joined after admission closes and I/O is drained. A `CKARTA_TEST_BUILD`-only start gate holds a worker before its first IOCP read to verify this ordering; the gate is absent from product builds.

The completion queue is single-consumer. It uses a bounded fixed-size ring; producers wait when full and wake when a consumer pops a record or closes the queue. The ring count is authoritative: wait returns the currently queued record count, not the number of IOCP packets dequeued. A caller that consumes only part of a batch can wait again and immediately receive the remaining count. The IOCP carries a coalesced data wakeup and a separate close-control packet, avoiding an unbounded backlog of per-record wakeups. Queue destruction marks the queue as destroying and waits for an IOCP waiter already registered inside the wait function; if close notification cannot be posted while a waiter remains, destruction fails closed and retains the queue. The owner must stop and join every publisher and externally exclude new queue API entrants before calling destroy; the internal waiter count does not make concurrent object reclamation safe for a caller that has not yet acquired the queue lock.

## Required invariants

1. Every mutable object has one explicit owner or a documented lock protecting shared access.
2. Do not hold a registry/runtime lock while waiting for I/O, invoking JNI, or executing Servlet application code.
3. No Servlet application code runs on an IOCP worker.
4. Close Java admission before closing the native completion queue; use queue close to release blocked publishers, then confirm executor termination before DestroyJavaVM.
5. No queue/VM/runtime object is destroyed while a producer/worker can still reference it.
6. Do not use TerminateThread for normal shutdown.
7. Do not assume SRWLOCK is recursive; it is not a drop-in replacement for recursive pthread mutex behavior.
8. Failed DestroyJavaVM/bootstrap-worker join pins the runtime and borrowed caller storage; cleanup must fail closed rather than reclaiming it. A pinned runtime cannot be reinitialized. The UCRT64 test suite injects JNI_ERR/JNI_OK through a fake DestroyJavaVM vtable and drives the real WaitForSingleObject(WAIT_FAILED) branch with an invalid thread handle. The JNI dispatch-worker test additionally holds AttachCurrentThread open across an injected join failure and verifies that runtime destruction leaves the queue and synchronization state intact until the worker's final runtime access has retired. These finite schedules do not prove every scheduler or hardware-failure interleaving.

## Network completion boundary

The standalone listener/connection modules own Winsock sockets and tracked AcceptEx/WSARecv/WSASend operations. The separate network worker pool executes completion callbacks; standalone loopback tests connect it to the accept dispatcher and downstream connection consumer. Socket submission and closesocket are serialized by listener/connection locks; operation storage and unreleased result references prevent premature teardown. The existing JNI smoke worker remains a one-shot submission thread, not the final server worker topology.

The low-level worker implementation in `c/net/ck_iocp_worker.[ch]` exists and is compiled into the product source set. The standalone `iocp-completion-router` loopback now starts one two-worker pool for two listeners; the router sends ACCEPT to the dispatcher selected by the operation's listener owner and sends RECEIVE/SEND to the shared consumer. `main()` still does not start the pool, router or listeners. Production startup/configuration, worker sharding/fairness under production load, production request/Servlet dispatch, global completion drain, and process/JVM coordination remain pending.

The bounded connection registry provides generation-checked lookup leases. Ordinary acquire participates in runtime admission; retirement first rejects new leases, then returns `ERROR_BUSY` until existing leases release before transferring the connection pointer to the retirement owner. Existing leases may release after admission closes. The registry lease count protects borrowed connection-object access only; socket operations/results still use the connection owner's independent lifetime counters. The accept dispatcher publishes a value-only registry handle. The downstream consumer notifier immediately obtains a lease under the dispatcher's already-held runtime submission reservation and enqueues `{handle, lease}`; `ck_net_connection_registry_try_acquire_admitted()` is nonblocking and must never be called without that outer reservation. Registry-handle generation is distinct from the connection-generation snapshot carried by RECEIVE completions.


## Future network worker shutdown contract

The software/JNI completion consumer and future network IOCP workers have separate responsibilities. IOCP workers may advance native socket state and retire operation records; they must not execute Servlet application code.

The network worker pool remains alive while listener/connection sockets are closed and their outstanding AcceptEx/WSARecv/WSASend completions are drained. Worker stop packets are posted only after the global outstanding-operation count reaches zero and no new submissions are possible. Join every worker before closing the network IOCP or calling WSACleanup. The process must not rely on thread exit to cancel socket I/O: Winsock documents that I/O initiated by a thread can be canceled when that thread exits, so workers must outlive the operations they submit.


## Standalone listener/connection loopback slice

The standalone listener/connection modules do not start IOCP workers. Their listener/connection loopback test dequeues AcceptEx/WSARecv/WSASend completions on the test thread and retires them explicitly; the separate `iocp-worker` test exercises the worker pool. Listener and connection locks serialize socket submission against closesocket and context update. Listener/connection objects must remain alive until pending operations and unreleased result references reach zero.

## Concurrency-security review rules

These rules apply to native workers, completion handlers, JNI callbacks, Java executors, request/response objects, and any future multiplexed protocol. Evidence and version boundaries are recorded in `docs/REFERENCE_SOURCES.md`.

1. **Define one owner and one state invariant.** For every security-sensitive value, record its owner, readers, writers, synchronization, publication point, and reclamation condition. If authorization or lifecycle correctness depends on several fields (for example, user identity plus request ID, owner token, generation, or terminal state), update and validate the tuple as one logical transition. Separate atomic fields do not make a multi-field transaction atomic.
2. **Keep request identity isolated.** Mutable authentication, tenant, session, parser, response, and error state belongs to an explicit request/connection/stream context. Do not keep it in worker-global mutable storage. A thread-local may be used only when its value is reset on every success and error exit before the worker is reused. A completion must validate the relevant owner/generation/request/lifetime identity before publishing state; a numeric SOCKET value or recycled address is not a durable identity.
3. **Make check/use share a synchronization boundary.** If a security decision depends on a mutable resource (including file path, canonical path, case-folded path, resource metadata, or authorization mapping), normalize its identity once under the target platform's rules and protect the check and subsequent use as one transaction or use an OS primitive with equivalent atomic semantics. A path check followed by an independently resolved/opened path is a TOCTOU boundary. A per-resource lock registry must safely publish one lock for each canonical resource identity and retain it until all readers and writers release it.
4. **Do not recycle while any consumer can still run.** Request, response, stream, connection, callback context, operation record, and backing buffer must remain valid until every in-flight processor, callback, asynchronous completion, and result reference has quiesced. Define the exact retirement owner and make terminal transition/recycle exactly once. Generation checks reject stale logical completions; they do not make freed OVERLAPPED or buffer memory safe.
5. **Do not execute untrusted application work under infrastructure locks.** Do not hold registry/runtime/connection/resource locks while blocking, invoking JNI, running Servlet/application callbacks, or waiting for another worker. Establish the ownership/reference needed before releasing the lock; publish results after callback completion using an explicit state transition. Define a global lock order if more than one lock is needed.
6. **Review failures as first-class schedules.** Apply the same lifetime and identity rules to synchronous submit failure, immediate completion, pending completion, duplicate callback, timeout, cancellation, peer disconnect, exception, retry rejection, shutdown, and partial initialization. Every accepted operation must have one retirement path; a failed submit that produced no completion must roll back its reservation locally.
7. **Test small, meaningful interleavings.** Use Win32 events/barriers or controlled test hooks to order the critical state checks, publication, close/cancel, completion, reference release, and reuse operations. Cover both sides of each linearization point and multi-field invariants. A finite schedule test is evidence for those schedules only, not an exhaustive proof. Do not respond to every race by adding a lock; first identify the violated invariant and choose ownership, serialization, atomic state transition, or locking that actually establishes it.

Current safeguards are limited to existing slices: the standalone connection owner serializes submit/close and validates completion key/generation while retaining operation/result storage; the JNI smoke path validates the owner/lifetime/request/cycle tuple; the accept dispatcher and downstream consumer test value-handle/lease publication, registry cleanup on rejection, RECEIVE-to-HTTP input, cancellation retirement, and the runtime-admission shutdown barrier. The notifier remains a bounded nonblocking enqueue and must not invoke JNI or Servlet code. Production `main()` startup, global network drain, request-registry/token propagation, and Servlet dispatch remain pending.


## Java AsyncContext admission and native arbitration boundary

`CkartaAsyncContext` reserves `terminalAttemptInProgress` under `lifecycleLock` before invoking the native terminal bridge. The bridge call itself remains outside the lock; while it is in progress, `start()`, `addListener()` and a second terminal attempt are rejected. On `CLAIMED`, the winner changes the local state under the same lock, then executes sink/listener callbacks outside the lock. This prevents task/listener admission in the gap between native ownership claim and Java publication without holding a Java lifecycle lock across JNI.

Native results `ALREADY_SAME` and `ALREADY_DIFFERENT` move the Java context to `TERMINAL_PENDING`. This is intentionally fail-closed: no second terminal sink/listener/response publication, no new task/listener admission and no recycle. The pending state is not a completed terminal outcome. The current bridge does not yet carry the winning event's full result to a native-originated Java notification path; that integration is required before this state can be reconciled and recycled.


## AcceptEx handle publication and shutdown barrier

The standalone accept dispatcher owns one listener's accept orchestration, not the listener/socket or registry themselves. It maintains at most one pending AcceptEx, retires the completion before publishing an accepted connection, and hands downstream only a generation-checked value handle. The consumer must acquire a registry lease before using the connection. The registry lease is separate from the connection owner's OVERLAPPED/result references.

The notifier callback is a bounded nonblocking enqueue. The dispatcher obtains a runtime submission reservation immediately before invoking it and releases that reservation only after the callback returns. Thus a concurrent `ck_net_runtime_begin_shutdown()` may close admission but cannot return while an already-admitted handle publication is still in progress. If shutdown closes admission before the notification reservation, the dispatcher retires the new registry entry and cleans the connection. This does not guarantee that a queued handle is consumed automatically; the future network shutdown coordinator must drain or retire every handle accepted before the admission barrier closed.

The worker callback must not invoke JNI, Servlet or application code. When multiple listeners share the network IOCP, the single worker callback is `ck_net_iocp_completion_router_completion`: ACCEPT is selected by `ck_net_accept_operation_t.listener`, while RECEIVE/SEND go to one shared connection consumer. The route table is bounded and sealed before any AcceptEx or worker starts; registration/sealing are protected by runtime submission admission. The router lock is released before callback invocation, and its destroy path requires a sealed route with every dispatcher STOPPING/idle, or an unsealed route with every dispatcher still READY, plus external API/worker quiescence. A missing ACCEPT route is fatal and left pinned rather than misrouted or freed. The test proves two-listener routing, not a process-level global drain.

## Downstream connection-consumer ownership and lock order

The standalone `ck_net_iocp_connection_consumer` owns a bounded handle/lease ring and one HTTP input adapter/event per registry slot. It moves the lease—not a naked pointer—into the slot before posting WSARecv. The RECEIVE callback first retires the operation through the connection owner, releases that owner's operation lock, and only then takes the consumer lock to find the entry by the connection-generation snapshot. The HTTP input adapter copies the result and releases its move-only result; it does not retain OVERLAPPED or socket buffers. A body span stays valid until its explicit acknowledgement.

The internal lock order is consumer lock → connection lock (submission/close) or consumer lock → registry lock (admitted acquire/lease release/retire). The completion path does not hold the connection lock while acquiring the consumer lock; there is no reverse connection-lock → consumer-lock nesting. No consumer or registry lock is held while waiting on a Win32 event. The notifier uses try-lock rather than waiting while holding the dispatcher's runtime submission reservation. Event HANDLEs remain alive until the corresponding waiter count is zero and external API/worker callers are quiescent.

`begin_shutdown()` closes new runtime admission but waits for an already admitted notifier. That notifier can still take the lease through `try_acquire_admitted`, then release its reservation; the queue's lease remains valid after admission closes.

The component-level `ck_net_iocp_connection_consumer_drain()` is available after `begin_shutdown()` returns and `active_submitters` is zero. It closes consumer admission, signals the queue and active input events, discards unconsumed queue leases, and closes active slots. It is nonblocking and retryable: `ERROR_BUSY` means a pending operation/completion, body-span acknowledgement, or waiter still owns state. Existing `wait_input()` calls wake and retire their waiter count; existing body borrowers may still call `ack_body()`. Keep the IOCP worker pool alive while retrying so cancellation packets can be dequeued and results released. The caller must stop new consumer API entrants and must still wait for the process-wide runtime operation/socket/connection counters before worker stop/join. This primitive does not stop listener dispatchers, drain other owners, or coordinate JVM shutdown.

The `iocp-connection-consumer` regression now forces the pending-RECEIVE/waiter schedule and leaves a queued lease for the same drain API. This verifies the consumer component only; global completion drain, production startup/control-plane wiring, worker sharding, request registry, and Servlet/JVM coordination remain pending.

## Process-level IOCP shutdown coordinator

The standalone `ck_net_iocp_network_shutdown_t` serializes the process-level teardown sequence for an already-running sealed-router stack. It requires the process to exclude new external consumer API entrants and initialization requires `runtime.active_listeners == router.route_count` plus every dispatcher's publish callback/context targeting the supplied consumer; any other runtime connection owner must be retired before global counter checks can pass; existing `wait_input()` calls are woken by consumer drain, and existing body borrowers may call `ack_body()` until their spans are retired. The coordinator first marks every listener dispatcher STOPPING and closes all listening sockets while runtime admission is still open. It then closes global runtime admission, waiting for submitters already inside publication/submission paths to leave; after that it waits for ACCEPT cancellation completions and retries retained dispatcher cleanup. Only then does it retry consumer drain while workers continue dequeuing and retiring RECEIVE completions. It verifies runtime operation/socket/connection counts before worker stop.

The worker pool may stop while closed listener objects remain counted in `active_listeners`. Each dispatcher borrows its listener until dispatcher destruction, and dispatcher destruction must follow worker join. Therefore worker stop checks zero submitters, operations, open SOCKETs and active connections, but does not require listener objects to have been destroyed. The coordinator joins workers, destroys the router, destroys dispatchers, destroys their listener objects, then destroys consumer, registry and runtime. `ck_net_runtime_destroy()` remains the final authority requiring all listener objects and workers to be gone.

The coordinator is a tested network-stack teardown primitive, not process/JVM shutdown integration. Production `main()` still does not start this stack; Java executor stop, JNI-attached thread retirement and `DestroyJavaVM()` remain separately ordered by the JNI runtime.

## IOCP TLS ingress callback serialization

The standalone TLS ingress adapter has one critical section per connection because more than one network IOCP worker can dequeue completions for that connection. The completion callback retires the operation through the connection owner first; that call releases the connection lock before the callback takes the TLS transport lock. Submission and close use transport-lock → connection-lock ordering. No path may nest connection-lock → transport-lock. The TLS engine serializes its own OpenSSL calls; the adapter lock additionally serializes its state flags, bounded ciphertext staging and plaintext ring.

The callback only advances TLS protocol state, copies bytes between owner-controlled buffers and the bounded plaintext queue, and retires I/O. It does not invoke HTTP application, JNI or Servlet code and does not wait while holding the transport lock. The event HANDLE and adapter remain alive until all callbacks, API entrants and event waiters have quiesced. See `docs/CONNECTION_OWNERSHIP.md` for lease, buffer and teardown requirements. This component-level callback is not yet installed in the shared multi-listener router or production worker topology.
