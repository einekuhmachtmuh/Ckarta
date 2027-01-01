# Last work report

## Slice

Fix the IOCP deferred-ACCEPT automatic-retry regression race and callback idle accounting.

## Baseline and mandatory startup

- Followed the required startup order: repository `WORKING_RULES`, `docs/WORK_PROMPT.txt`, `docs/DOCUMENT_MAP.md`, `docs/WORK_STATE.md`, live branch/HEAD/tree/branches/PRs/CI, then the IOCP, thread/concurrency, error, build, and reference owners.
- Branch: `UCRT64-dev`. Pre-fix HEAD: `9eba01a6b5022f2954491815d6c84d5e52cc5e8d`.
- Pre-fix exact-head workflow #1409 passed. This did not disprove the user-reported failure because the test race depends on scheduling.
- No open PR was found. There is no local repository checkout or local UCRT64 toolchain in this session; repository contents and Git state were read from the live remote branch.

## Failure analysis

The reported assertion was `!dispatch.pending_publish` at the first automatic-retry success phase in `tests/net/ck_iocp_connection_consumer_test.c`.

`ck_net_iocp_connection_consumer_publish()` inserts `{handle, lease}`, increments the consumer queue count and signals `queued_event` while still in the notifier. The timer callback does not clear `dispatch.pending_publish` until the notifier returns and the retry callback reacquires `dispatch.lock`. Therefore `ck_net_iocp_connection_consumer_wait_queued()` can return before the dispatcher has committed the successful transfer. The test immediately dequeued the handle and inspected `pending_publish`, confusing queue availability with dispatcher callback completion. The second registry-lock contention phase had the same ordering.

The preceding JNI fatal-task, unknown completion-status and invalid-handle join diagnostics are expected fault-injection output from `ck_runtime_completion_test.c`: the test deliberately publishes fatal Java status, unknown status 7, supplies an invalid thread HANDLE, and injects wait failures at bootstrap/dispatch join sites. Its assertions verify those fatal and resource-pinning outcomes. They are not the failure that aborts this run.

There was also a related callback-lifetime gap: the retry callback decremented `active_accept_callbacks` and updated `idle_event` before `ck_net_accept_dispatch_post_next()` returned. This could expose an idle interval before the retry callback's next-AcceptEx post attempt had completed. The normal ACCEPT completion path already keeps its callback reservation through `post_next()`.

## Changes

- `ck_net_accept_dispatch_retry_publish()` now keeps `active_accept_callbacks` reserved while it calls `ck_net_accept_dispatch_post_next()`. It decrements the count and updates `idle_event` only after that call returns. This keeps `wait_idle()` from reporting idle in the gap between notifier enqueue and the next AcceptEx submission attempt.
- Added `ck_net_consumer_wait_auto_publish_complete()`. After `wait_queued()`, both success phases wait for the dispatcher to be RUNNING, `pending_publish` and `publish_retry_in_progress` to be clear, retry backoff to be zero, the next AcceptEx to be pending, and the active callback count to be zero before dequeuing and checking state.
- Clarified the public header contracts: `wait_queued()` signals queue availability only; `wait_idle()` waits for the current AcceptEx and active ACCEPT/retry callbacks, including the retry callback's next-AcceptEx post attempt, but it does not quiesce an already queued timer callback that has not started. Use `stop()` for timer-callback quiescence.

## Upstream and contract review

- Nginx 1.30.4 pinned commit `017cf98dcce217946572a896f0992370475e189f`: `src/event/ngx_event_acceptex.c` posts the next AcceptEx before invoking the listener handler; `src/event/ngx_event.c` owns its event/timer polling architecture. This is a different event-loop boundary and does not define Ckarta's consumer-queue/dispatcher-state commit ordering.
- Tomcat 11.0.25 pinned commit `cbe6e15ee81e2fc6232954292a80cca5d1e84009`: `Acceptor.run()` retries exceptions from blocking endpoint accept via `handleExceptionWithDelay()` and resets delay after successful accept. This does not model Ckarta's asynchronous notifier handoff. No upstream code was copied.
- No HTTP bytes, parsing, framing or RFC 9112 behavior changed. No Java/JNI implementation changed, so an OpenJDK/HotSpot trace was not applicable. The existing security/advisory review remains general regression context; no Ckarta exposure is inferred.

## Verification

- Corrected source/test commit: `38efd31d6fd8a64d380e880f5761066cde9f8f92`.
- Exact-head Windows x64 MSYS2 UCRT64 + OpenJDK 21 workflow [#1410 / ID 53071451646](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/53071451646) passed environment/JDK verification, Debug build/test, Release build, clean and post-job cleanup.
- The decoded job log contains exactly one each of `CKARTA_IOCP_ACCEPT_DEFERRED_PUBLISH_AUTO_RETRY_OK`, `CKARTA_IOCP_ACCEPT_DEFERRED_PUBLISH_SHUTDOWN_CLEANUP_OK`, and `CKARTA_IOCP_CONNECTION_CONSUMER_GLOBAL_DRAIN_OK`, plus exactly two `CKARTA_BUILD_OK` markers (Debug and Release).
- The tracked `log/compile.log` on the pre-fix branch was stale and contains the former manual-retry marker; it does not reproduce the user-supplied failing run. The complete local failing command/output and toolchain version were not provided. No local MSYS2 UCRT64 build/test is claimed.
- No sanitizer, fuzz, TSan, Servlet 6.1 TCK, clean-machine deployment or benchmark is claimed.

## Documentation

Updated `EVENT_BACKEND.md`, `THREAD_MODEL.md`, `BUILD_SYSTEM.md`, the public accept-dispatch/consumer header comments, `WORK_STATE.md`, appended `WORK_LOG.md`, and replaced this report. `DOCUMENT_MAP.md` remains unchanged because document ownership and task routing did not move. `ERROR_STATE_MATRIX.md` and `CANCELLATION_MODEL.md` were not changed because no error taxonomy or I/O cancellation contract changed.

## Next gate

Continue with production process-owner integration: listener/router/consumer/TLS startup and partial-failure rollback, followed by coordinated network/JVM shutdown. Production HTTP/Servlet dispatch remains separate.