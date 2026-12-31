# Last work report

## Slice

Bounded deferral and retry for transient IOCP accept-notifier lock contention on UCRT64-dev.

## Baseline and mandatory startup

- Followed the complete startup order in root WORKING_RULES: WORK_PROMPT.txt, DOCUMENT_MAP.md, WORK_STATE.md, live branch/HEAD/tree/branches/PRs/CI, then task-specific canonical owners.
- Branch: UCRT64-dev. Parent baseline HEAD: 184987c244f887ab312b5178432284429e61229d.
- Exact-head Windows x64 MSYS2 UCRT64 + OpenJDK 21 workflow #1399 / ID 53013458031 passed on the parent baseline (https://github.com/einekuhmachtmuh/Ckarta/actions/runs/53013458031). It predates this source/test slice and is not its verification.
- No open PR was found for the branch. The live repository tree, branch list, source callers and relevant CI history were checked.

## Finding and implementation

The consumer notifier is deliberately nonblocking. It can return -ERROR_BUSY from either the consumer queue TryEnterCriticalSection() or the registry's admitted try-acquire. The accept dispatcher previously treated this transient lock contention like a permanent publication failure, retiring the accepted handle and closing the connection.

The dispatcher now retains the accepted registry handle as its sole owner when the notifier returns -ERROR_BUSY. The state is bounded to one deferred handle per listener. While pending, no further AcceptEx is posted for that listener. The consumer does not own a lease until a later successful notifier call acquires the registry lease and enqueues {handle, lease}.

Added ck_net_iocp_accept_dispatch_retry_publish(). It only runs for a RUNNING dispatcher with no other ACCEPT/retry callback active, uses its own short runtime submission reservation around the notifier, and never waits while holding runtime admission. Repeated -ERROR_BUSY keeps the exact handle pending. On success, ownership transfers to the consumer and the next AcceptEx may be posted. Nontransient errors retain the existing cleanup path.

After STOPPING and callback quiescence, ck_net_iocp_accept_dispatch_retry_cleanup() can retire a deferred handle that was never transferred. wait_idle() is only a callback/operation-quiescence signal; it does not mean there is no deferred handle.

## Regression coverage

Added tests in tests/net/ck_iocp_connection_consumer_test.c:

- A helper thread holds the consumer lock; the initial notifier and an explicit retry both return busy without losing the pending handle or posting another AcceptEx. Releasing the lock allows exactly one successful queue transfer.
- A second schedule holds the registry lock while the consumer lock is available, forcing the admitted registry try-acquire to return busy; it verifies the same deferred/retry/one-time-transfer behavior.
- A shutdown schedule stops the dispatcher with a deferred handle, closes runtime admission, waits for idle, then verifies retryable cleanup retires the untransferred registry connection.

Markers are CKARTA_IOCP_ACCEPT_DEFERRED_PUBLISH_RETRY_OK and CKARTA_IOCP_ACCEPT_DEFERRED_PUBLISH_SHUTDOWN_CLEANUP_OK.

## Source and contract review

- Microsoft Learn TryEnterCriticalSection: immediate nonblocking behavior; a contended critical section is reported without waiting. https://learn.microsoft.com/en-us/windows/win32/api/synchapi/nf-synchapi-tryentercriticalsection
- Nginx 1.30.4, pinned commit 017cf98dcce217946572a896f0992370475e189f, src/event/ngx_event_acceptex.c: listener ownership/provenance is retained across AcceptEx; its repost-before-handler order is not copied. https://github.com/nginx/nginx/blob/017cf98dcce217946572a896f0992370475e189f/src/event/ngx_event_acceptex.c
- Apache Tomcat 11.0.25, pinned commit cbe6e15ee81e2fc6232954292a80cca5d1e84009, Acceptor.run(): stop/pause after accept destroys the accepted socket rather than handing it onward. This is an endpoint-owned blocking accept comparison, not the same IOCP design. https://github.com/apache/tomcat/blob/cbe6e15ee81e2fc6232954292a80cca5d1e84009/java/org/apache/tomcat/util/net/Acceptor.java
- No Nginx/Tomcat code was copied. There were no Java/JNI changes, so OpenJDK/HotSpot tracing was not applicable.

## Documentation

Updated canonical owners: THREAD_MODEL.md, CONCURRENCY_MODEL.md, EVENT_BACKEND.md, ERROR_STATE_MATRIX.md, BUILD_SYSTEM.md, and REFERENCE_SOURCES.md. Updated WORK_STATE.md, appended WORK_LOG.md, and replaced this report. DOCUMENT_MAP.md remains unchanged because no document ownership, structure or task routing changed. CANCELLATION_MODEL.md remains unchanged because this slice does not alter I/O cancellation semantics.

## Verification and limitations

- Corrected source/test commit: `00975a5bd66ef28b1ac71e27784bbaa1aa08199c`.
- Exact-head Windows x64 MSYS2 UCRT64 + OpenJDK 21 workflow [#1404 / ID 53015825761](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/53015825761) completed successfully. Environment/JDK verification, Debug build/test, Release build and clean succeeded.
- The workflow log contains both exact regression markers: `CKARTA_IOCP_ACCEPT_DEFERRED_PUBLISH_RETRY_OK` and `CKARTA_IOCP_ACCEPT_DEFERRED_PUBLISH_SHUTDOWN_CLEANUP_OK`. It also contains one Debug and one Release `CKARTA_BUILD_OK`.
- The first registry-lock test schedule failed #1402, and its docs-only replay failed #1403, because the test held `registry.lock` before `registry_publish()`; this blocked the earlier publish operation rather than the consumer try-lock. The test was corrected with a `CKARTA_TEST_BUILD`-only event gate immediately before the registry try-lock and after `registry_publish()`. The corrected exact-head run #1404 passed. The product build omits this test gate.
- No local MSYS2 UCRT64 checkout/toolchain was available. No local product build/test, sanitizer run, fuzz campaign, TSan run, Servlet TCK or benchmark is claimed.
- The retry API is explicit, not self-scheduling. Production process/control-plane integration must still trigger retries when the consumer/registry becomes available. `main()` still does not start the network stack, so this is a component-level availability fix, not production network readiness.

## Next gate

Integrate a bounded retry driver into the eventual process/network owner. The driver must retry each dispatcher's deferred publication without holding consumer/registry locks, stop scheduling after STOPPING, and preserve the existing stop → runtime admission close → wait-idle → retry-cleanup → consumer/worker/registry teardown order. Queue-capacity exhaustion remains a separate capacity policy. Production listener startup, TLS ownership integration, HTTP request dispatch, connection reuse/close policy, Servlet routing and TCK remain separate gates.
