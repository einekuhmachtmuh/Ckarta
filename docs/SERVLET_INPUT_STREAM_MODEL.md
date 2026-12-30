# Ckarta ServletInputStream / ReadListener Bridge Model — UCRT64

This document defines the Servlet 6.1 observable contract and the boundary for a future Windows-native request-body source. It does not claim production native integration or TCK compatibility.

## 1. Authority

Jakarta Servlet 6.1 specification/API is normative for Servlet behavior. Tomcat 11.0.25 and Nginx 1.30.4 are implementation references only.

Ckarta's only product platform is Windows x64/UCRT64. A future network source will be driven by Winsock overlapped receive completions and IOCP. IOCP completion is not itself a Servlet ReadListener callback; Java/container state owns callback sequencing.

## 2. Intended bridge

```
future WSARecv operation
→ socket-attached IOCP completion
→ connection-owned request-body source
→ ServletInputStream bridge
→ Servlet application / ReadListener
```

C IOCP workers must not execute Servlet application code. SOCKET, OVERLAPPED, completion keys and connection ownership must not be exposed to Servlet applications.

## 3. Body source contract

A production body source must distinguish:
- DATA: a bounded span can be consumed;
- WOULD_BLOCK: no data is currently available;
- EOF: request body is complete;
- ERROR: terminal read failure;
- CANCELLED/CLOSED: owner lifecycle has terminated or resource is no longer usable.

Source memory must remain valid for the complete duration of every Java read/callback that borrows it. A backpressured span must not be partially acknowledged and replayed.

## 4. Servlet semantics

In blocking mode, read methods may wait for data, EOF or error. In non-blocking mode, reads are permitted only when the ServletInputStream readiness contract allows them. A listener must be registered only in a legal async/upgrade context, callbacks must be serialized for a single listener, and onAllDataRead/onError must be once-only terminal notifications.

The native completion source provides byte spans and terminal results; it does not decide Servlet callback order or observable Servlet state.

## 5. Backpressure

A bounded native body FIFO can provide transport-to-application backpressure. If it cannot accept the next complete parser span, retain the pending span and retry after consumer progress. Do not re-feed bytes already accepted by the parser.

Servlet isReady()==false must represent application-visible source readiness, not merely Java executor queue saturation. These are different resource states.

## 6. Current implementation boundary

The current tree retains HTTP parser, chunked decoder, input state and bounded request-body FIFO. The old POSIX socket reader and epoll readiness continuation have been removed. There is no WSARecv/IOCP network source or production ServletInputStream-to-native-body binding yet.

Required future tests: fragmented WSARecv input, body FIFO saturation, partial consumption, EOF/error/cancellation, listener serialization, callback ordering, owner lifetime and shutdown races.

## 7. References

Jakarta Servlet 6.1:
https://jakarta.ee/specifications/servlet/6.1/
https://jakarta.ee/specifications/servlet/6.1/apidocs/jakarta.servlet/jakarta/servlet/servletinputstream

Nginx 1.30.4 and Tomcat 11.0.25 implementation references are pinned in docs/REFERENCE_SOURCES.md.


## 8. Callback synchronization and close requirements

- Use a per-stream serialized callback queue even when the supplied Executor can run tasks concurrently. Callbacks for one ReadListener must not overlap.
- Never invoke onDataAvailable, onAllDataRead or onError while holding listenerLock, a source lock, a connection/owner lock, or the callback-queue lock. Update state and snapshot the listener under the relevant lock, then release the lock before calling application code.
- Register source readiness/error interests outside listenerLock. A BodySource may synchronously notify that readiness or a terminal error is already observable during registration.
- Preserve callback ordering across readiness and terminal events. A late readiness notification must not schedule a data callback after a terminal error has been published.
- Stream close/cancellation is idempotent. Concurrent callers must share one retirement owner; BodySource.close is invoked at most once. Keep source and borrowed-span storage alive until every in-progress read/callback has stopped using it.
- Tests must check lock availability from another thread during each callback, inject a terminal error while onDataAvailable is blocked on a multi-thread Executor, and race close calls while asserting exactly-once BodySource.close.

The standalone Java tests now exercise callback lock availability, serialized callbacks, stable terminal errors, and exactly-once source close. Their Windows UCRT64 evidence is recorded in WORK_STATE.md. They do not prove a production native body-source binding or Servlet 6.1 TCK compatibility.


## 9. BodySource close/read lifetime boundary

The stream's closed flag prevents new application reads after close begins, but that check alone cannot synchronize a read that already passed the check with source reclamation. BodySource is therefore responsible for the final storage-lifetime boundary:

- Every BodySource method that can touch source state (read, readiness/error-interest registration, isReady and isFinished) must be safe when called concurrently with close.
- close atomically prevents new source operations, signals cancellation to any blocking read, and waits for all in-flight source method calls (read, readiness query and interest registration) to leave before releasing storage referenced by those calls.
- Cancellation and reclamation are separate events. A close request may wake a blocking read, but it must not release the read's backing memory until that read has returned.
- Source callbacks must not be invoked while holding a source lock. A readiness/error registration may notify synchronously, so it must obey the same lock/callback boundary.
- The stream calls BodySource.close at most once. A source implementation must still enforce its own atomic check/use and in-flight-call lifetime rules; the stream's close flag is not a substitute.

A deterministic Java regression now blocks inside BodySource.read, starts close on another thread, verifies that cancellation is requested while backing storage remains live, then releases the read and verifies storage reclamation completes afterward. This validates the adapter/source contract with a model source, not a production JNI/native source, which remains unimplemented.


## 10. Callback failure diagnostics

- Do not silently swallow a Throwable from `onDataAvailable`, `onAllDataRead` or `onError`. Preserve the original Throwable, cause chain and stack in a server-side diagnostic reporter.
- Tag diagnostics with the callback/source phase. When the production request binding exists, include `request_id`, `owner_token`, `lifetime_token` and `cycle_id`; never expose internal identity or exception details to the client.
- The input stream's four-argument constructor accepts an identity-aware reporter. Its legacy three-argument constructor marks identity as unbound in the server log; the production network/Servlet integration must supply the correlated reporter.
- A reporter failure must not erase the original callback failure: log both through the fallback logger.
- Regression tests verify that a ReadListener `onError` exception reaches the injected reporter unchanged. The same server-side observability rule applies to `onDataAvailable`, `onAllDataRead` and BodySource failures.


## 11. Readiness publication and thread-local read permits

The readiness permit belongs to the thread that observed readiness. A permit must not be a stream-wide boolean: another thread must not inherit permission to perform a non-blocking read merely because a different thread's `isReady()` returned true. The implementation stores the permit in a `ThreadLocal`, consumes it after a successful data read, and clears it at callback exit.

Before querying BodySource readiness, publish `waitingForData`. If the first readiness observation is false, observe once more; a readiness notification racing either observation can then see the published wait state. When a non-blocking read returns WOULD_BLOCK, publish the wait state and recheck readiness before returning the non-ready error. A read also rechecks the already-published terminal BodySource error before consuming a previously granted thread-local permit, so a stale permit cannot authorize a read after terminal failure. This closes the check-then-sleep gap for the level-triggered BodySource contract; it does not make an edge-triggered source safe unless that source itself guarantees no lost notifications.

All BodySource readiness/finished queries and interest registration occur outside `listenerLock`. Regression coverage verifies that a readiness permit cannot be used from another thread and that the owning thread can consume the available byte.

Every queued callback carries its own rejection-retirement action. If the Executor rejects the next dispatch, the rejected item and every queued follower are removed under `callbackQueueLock`; after releasing the lock, each item's retirement action restores its coalescing state. Data callback rejection also republishes `waitingForData`, allowing a later level-triggered readiness notification to schedule another attempt. The queue returns to idle and the original rejection is reported through the diagnostic reporter. A rejection of the initial synchronous submission is still propagated to its caller after queue retirement; rejection encountered while advancing an already-running asynchronous dispatcher is reported rather than thrown from the executor worker.

A deterministic regression holds the initial data dispatcher, queues all-data and error notifications behind it, then rejects the next executor submission. It verifies that both queued notification flags are restored, the queue is emptied and returned to idle, and the original rejection reaches diagnostics. This retires queued state; it does not promise callback delivery when the configured Executor continues to reject all submissions, and the production native BodySource/request failure integration remains pending.
