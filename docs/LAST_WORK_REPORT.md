# Last work report

## Slice

Automatically retry deferred IOCP ACCEPT publication after transient notifier lock contention.

## Baseline and mandatory startup

- Followed the complete startup order in root `WORKING_RULES`: `WORK_PROMPT.txt`, `DOCUMENT_MAP.md`, `WORK_STATE.md`, live branch/HEAD/tree/branches/PRs/CI, then the IOCP, thread/concurrency, error, security, build and reference owners.
- Branch: `UCRT64-dev`. Pre-slice HEAD: `92efdd0d1e82860291ba9ecc5cb0d53e5bdf69e7`.
- Exact-head Windows x64 MSYS2 UCRT64 + OpenJDK 21 workflow [#1407 / ID 53061341263](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/53061341263) passed on the pre-slice HEAD. It predates this source/test commit and is not its verification.
- The branch had no open PR. Current source callers, test registration, build flags, and Windows CI were checked. The UCRT64 build uses `_WIN32_WINNT=0x0602`.

## Finding and implementation

The previous deferral contract retained one accepted registry handle per listener but depended on an external caller to invoke a public retry API. This left a component-level availability gap: lock contention could clear while the accepted socket remained unpublished indefinitely when no control-plane retry driver ran.

Each `ck_net_iocp_accept_dispatch_t` now owns one Windows Thread Pool Timer. A notifier `-ERROR_BUSY` retains the same generation handle and schedules one-shot retries beginning at 1 ms with exponential backoff capped at 64 ms. The retry callback takes a fresh, short runtime submission reservation for the nonblocking notifier; it never blocks on consumer or registry locks. On success, the notifier atomically transfers the registry lease and handle to the bounded consumer queue, and only then may the listener post another AcceptEx. A repeated busy result keeps the same handle and schedules the next delay. Capacity exhaustion and other nontransient errors are not reclassified as lock contention. The former public manual retry API was removed.

STOPPING is set under the dispatcher lock and disarms the timer. The code then calls `WaitForThreadpoolTimerCallbacks(timer, TRUE)` outside that lock, before closing the listener. Thus a callback already running must observe STOPPING and finish, while callbacks queued but not yet started are cancelled. No callback may rearm or post another AcceptEx after STOPPING. `wait_idle()` by itself is not a timer-quiescence guarantee. Destruction performs a defensive final disarm/wait before closing the timer and reclaiming its callback context. The dispatcher object address must remain stable from init until destroy; the injected notifier must not call `stop()` on its own dispatcher because that call waits for timer callbacks.

## Regression coverage

The `iocp-connection-consumer` regression no longer invokes manual retries.

- Consumer-lock contention: the timer repeatedly encounters the held queue lock, saturates at 64 ms, then transfers the exact retained generation handle once after release.
- Registry-lock contention: a test-only gate pauses after registry publication and immediately before the admitted registry try-lock. A helper acquires the registry lock; the timer preserves the handle while contended and automatically transfers that exact handle after release.
- STOPPING: the consumer lock remains held while the dispatcher disarms and quiesces the timer. Releasing the lock afterwards must not publish the retained handle; `retry_cleanup()` must retire its registry entry.
- Markers: `CKARTA_IOCP_ACCEPT_DEFERRED_PUBLISH_AUTO_RETRY_OK` and `CKARTA_IOCP_ACCEPT_DEFERRED_PUBLISH_SHUTDOWN_CLEANUP_OK`.

## Source and contract review

- Microsoft Learn: [CreateThreadpoolTimer](https://learn.microsoft.com/en-us/windows/win32/api/threadpoolapiset/nf-threadpoolapiset-createthreadpooltimer), [SetThreadpoolTimer](https://learn.microsoft.com/en-us/windows/win32/api/threadpoolapiset/nf-threadpoolapiset-setthreadpooltimer), [WaitForThreadpoolTimerCallbacks](https://learn.microsoft.com/en-us/windows/win32/api/threadpoolapiset/nf-threadpoolapiset-waitforthreadpooltimercallbacks), and [CloseThreadpoolTimer](https://learn.microsoft.com/en-us/windows/win32/api/threadpoolapiset/nf-threadpoolapiset-closethreadpooltimer). The documented callback-quiescence sequence is disarm, wait/cancel pending callbacks, then close; disarming alone is insufficient.
- Nginx 1.30.4, pinned commit `017cf98dcce217946572a896f0992370475e189f`: event-cycle timer handling and AcceptEx listener provenance/repost order were reviewed. Ckarta does not copy its event loop or repost-before-handler behavior.
- Apache Tomcat 11.0.25, pinned commit `cbe6e15ee81e2fc6232954292a80cca5d1e84009`: `Acceptor.handleExceptionWithDelay()` provides a blocking acceptor retry/backoff comparison; its blocking sleep and endpoint ownership are not adopted.
- The Nginx advisory index was checked on 2027-01-01. CVE entries are recorded as general regression prompts only, not evidence of equivalent Ckarta exposure. No Java/JNI code changed, so no OpenJDK/HotSpot source trace was applicable.

## Documentation

Updated canonical owners: `EVENT_BACKEND.md`, `THREAD_MODEL.md`, `CONCURRENCY_MODEL.md`, `ERROR_STATE_MATRIX.md`, `SECURITY_BASELINE.md`, `REFERENCE_SOURCES.md`, and `BUILD_SYSTEM.md`. Updated `WORK_STATE.md`, appended `WORK_LOG.md`, and replaced this report. `DOCUMENT_MAP.md` remains unchanged because canonical ownership and task routing did not move. `CANCELLATION_MODEL.md` remains unchanged because socket I/O cancellation semantics did not change.

## Verification and limitations

- Source/test commit: `9d14c9ae6844b12b149296739d7f0ebfe6fc2b19`.
- Exact-head Windows x64 MSYS2 UCRT64 + OpenJDK 21 workflow [#1408 / ID 53069761745](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/53069761745) completed successfully. Environment/JDK verification, Debug build/test, Release build, clean and post-job cleanup all passed. The decoded job log contains exactly one each of `CKARTA_IOCP_ACCEPT_DEFERRED_PUBLISH_AUTO_RETRY_OK` and `CKARTA_IOCP_ACCEPT_DEFERRED_PUBLISH_SHUTDOWN_CLEANUP_OK`, and exactly two `CKARTA_BUILD_OK` markers (Debug and Release).
- No local MSYS2 UCRT64 checkout/toolchain was available in this session; no local product build/test is claimed. The successful pre-slice #1407 result is not evidence for this source/test change.
- No sanitizer, fuzz, TSan, Servlet 6.1 TCK, clean-machine deployment or benchmark is claimed.
- Production `main()` still does not start the listener/router/consumer/TLS stack. The timer makes the standalone dispatcher self-scheduling; it does not complete production listener startup, HTTP/Servlet dispatch, or Java/JNI/JVM shutdown coordination.

## Next gate

Integrate the listener/router/consumer/TLS owners into one production process owner with partial-start rollback and coordinated network/JVM shutdown. Keep production HTTP request/Servlet identity binding and request dispatch as separate gates.