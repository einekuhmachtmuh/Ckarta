# Ckarta implementation report — process-level IOCP network shutdown coordinator — 2026-12-31

## Branch and baseline

- Branch: `UCRT64-dev`.
- Starting HEAD: `4aa84fc056f111e67b8054dd78228bfcc4d5ed5d`.
- Latest previously verified source/test baseline: `096c829786a6f02ccf2bb1122b25db411e744d88`, Windows UCRT64 Actions run [#1298 / ID 52792536324](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/52792536324). That run verifies the standalone consumer-drain slice only, not the changes in this report.

## Implementation

- Added `c/net/ck_iocp_network_shutdown.[ch]` with init/run/error/destroy APIs. Initialization validates the borrowed object graph, requires `runtime.active_listeners == router.route_count`, verifies every dispatcher publishes to the supplied consumer, and snapshots the sealed router's registered listener/dispatcher routes.
- The retryable run first puts every AcceptEx dispatcher into STOPPING and closes every listening socket while runtime admission remains open. After all stop calls succeed, it closes runtime admission and waits for already-entered submitters; it then waits for ACCEPT completions and retries retained dispatcher cleanup, drains queued/active consumer state while IOCP workers remain alive, checks runtime operation/socket/connection counters, stops/joins workers, then destroys router, dispatchers, listener objects, consumer, registry and runtime in dependency order.
- Router/dispatcher errors fail closed. Checks occur before waiting for ACCEPT idle, so an unknown ACCEPT route is surfaced rather than leaving the coordinator in an endless busy loop; the coordinator does not guess a completion owner or release an unowned OVERLAPPED. Initialization also verifies every dispatcher publishes to the supplied consumer; unrelated runtime connection owners must be retired by their own owner before the global counter gate can pass.
- Corrected the worker-pool stop precondition. It still requires shutdown admission, zero submitters, operations, open SOCKETs and active connections, but no longer requires `active_listeners == 0`. The counter includes closed listener objects that must outlive their accept dispatchers; dispatchers in turn must outlive worker join. The runtime's final destroy check still requires listener count zero.
- Updated existing consumer/router/accept-dispatch/worker test teardown to preserve listener lifetime through dispatcher destruction and worker join. Added `tests/net/ck_iocp_network_shutdown_test.c`, which creates two listeners and two worker-routed AcceptEx dispatchers, queues two accepted leased connections, and drives coordinator teardown.
- Updated `scripts/build.sh` product source selection, test compilation and test invocation; updated the AcceptEx dispatcher API comment to require STOPPING/listener close before global runtime admission closes. Updated EVENT_BACKEND, CONNECTION_OWNERSHIP, THREAD_MODEL, STARTUP_STATE_MACHINE, BUILD_SYSTEM, WORKING_TREE, WORK_STATE, WORK_LOG and this report. No DOCUMENT_MAP change was needed; existing canonical documents own these responsibilities.

## Upstream source review

- Nginx 1.30.4 pinned `src/os/unix/ngx_process_cycle.c`: `ngx_master_process_cycle()`, `ngx_worker_process_cycle()`, and `ngx_worker_process_exit()`. Graceful stop is signalled before the worker finishes event/connection cleanup; process exit follows worker cleanup. POSIX signal and process APIs were not ported.
- Tomcat 11.0.25 pinned `java/org/apache/tomcat/util/net/AbstractEndpoint.java` and `NioEndpoint.java`: `AbstractEndpoint.stop()`, `NioEndpoint.stopInternal()`, and `NioEndpoint.unbind()`. Endpoint stop/stop-latch waiting and executor/resource release are staged; Java executor and selector internals are not applicable to this native IOCP implementation.
- Only staged stop, explicit quiescence and delayed owner reclamation informed the coordinator. No upstream source was copied.

## Verification status

- Source-level review completed for worker/listener/dispatcher/router/consumer/registry/runtime lifetime and teardown order.
- Exact-commit Windows UCRT64 Actions verification for the new source/test changes: PENDING at report creation. The workflow must be read back with matching `head_sha` and complete Debug tests, Release build, Clean and post-job cleanup before claiming CI success.
- No local MSYS2 UCRT64 build/test, native Windows run, sanitizer or fuzz run was performed by this editing environment. Previous run #1298 is not evidence for this new coordinator.
- Production `main()` remains unwired. Listener configuration/startup rollback, TLS, production request/response/Servlet dispatch, process signals, Java executor/JNI-attached-thread coordination and `DestroyJavaVM()` ordering remain outside this implementation slice.
