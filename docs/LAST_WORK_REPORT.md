# Ckarta implementation report — 2026-12-30

## Branch and implementation slice

- Branch: `UCRT64-dev`.
- Implemented a standalone shared multi-listener IOCP completion router in `c/net/ck_iocp_completion_router.[ch]`.
- Added `tests/net/ck_iocp_completion_router_test.c` and integrated it into the Debug test inventory and product source set in `scripts/build.sh`.
- Updated event backend, ownership, thread/concurrency model, build inventory, working tree, work state and work log documents.

## Router behavior

- A fixed-capacity route table maps each exact `ck_net_listener_t *` to its `ck_net_iocp_accept_dispatch_t *`. Registration requires all objects to share the same runtime and registry, and each dispatcher to be READY/idle. Duplicate route registration is rejected.
- Route mutation and sealing occur inside runtime submission admission. Every listener route must be registered and the table sealed before any AcceptEx is posted or the shared worker pool starts.
- One network worker callback routes ACCEPT using the listener pointer retained by its live AcceptEx operation. RECEIVE/SEND completions go to the shared connection consumer; its configured SEND fallback must retire/release final SEND results. The router does not use the shared runtime completion key as a listener selector and releases its route lock before calling downstream owners.
- An ACCEPT whose recorded listener is not in the sealed table returns `ERROR_NOT_FOUND`, records the first router error and leaves the operation pinned rather than guessing an owner or freeing a possibly live OVERLAPPED.
- An unsealed route table can be rolled back only while registered dispatchers remain READY/idle. A sealed router can be destroyed only after every dispatcher is STOPPING/idle, active callbacks are zero and external worker/API callers are quiescent.

## Loopback coverage

The new test creates two distinct IPv4 listeners on one runtime/IOCP, one shared registry and one shared HTTP input consumer. It registers both ACCEPT owners, rejects duplicate routes, tests unsealed rollback and sealed-table immutability, then starts one two-worker pool. One client per listener exercises ACCEPT routing and RECEIVE/HTTP parsing. Both connections submit SEND operations; the shared consumer's SEND fallback retires and releases the results. The test then closes/cancels both receives, drains completions through the router, stops and joins workers, and destroys the route table/dispatchers/consumer/registry/runtime in ownership order. Markers expected from this test are `CKARTA_IOCP_COMPLETION_ROUTER_MULTI_LISTENER_OK` and `CKARTA_IOCP_COMPLETION_ROUTER_SEND_FALLBACK_OK`.

## Upstream review

- Nginx 1.30.4 pinned commit `017cf98dcce217946572a896f0992370475e189f`: `src/event/ngx_event_accept.c` attaches the selected listening configuration to each accepted connection and closes/frees it on per-connection allocation/setup failures; `src/event/ngx_event.c` checks connection capacity against configured listening sockets and initializes every listener; `src/os/unix/ngx_process_cycle.c` manages worker stop/reap and listening-socket closure. POSIX event/worker mechanisms were not ported.
- Tomcat 11.0.25 pinned commit `cbe6e15ee81e2fc6232954292a80cca5d1e84009`: `NioEndpoint.setSocketOptions` creates/registers per-socket wrapper state before poller handoff and closes on setup failure; `startInternal/stopInternal/unbind` own acceptor/poller/server-socket lifecycle; `SocketProcessorBase.run` serializes per-socket event processing and skips closed sockets. The selector architecture is not substituted for IOCP.
- No upstream implementation code was copied. The concrete ownership and lifecycle findings are recorded in `WORK_STATE.md` and `EVENT_BACKEND.md`.

## Verification boundary

- Exact source/test commit `749e053f2cd9a8725796111d6cc40923904c4655` passed Windows UCRT64 Actions [#1292 / ID 52784701751](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/52784701751); the run's `head_sha` matches the commit and current branch HEAD. Environment verification, Debug Build and test, Release build, Clean, and all post-job cleanup steps succeeded. Both router markers appeared exactly once; the consumer, accept-dispatch and worker-lifetime markers also appeared exactly once. Debug and Release PE import-closure and mitigation audits passed.
- No local Windows/MSYS2 UCRT64 execution was performed in this editing environment.
- This is standalone multi-listener routing coverage, not production server startup. `main()` still does not start the router/listeners/workers. Listener configuration/TLS, production request/Servlet dispatch, worker sharding/fairness under load, global network completion drain and process/JVM shutdown coordination remain pending.
