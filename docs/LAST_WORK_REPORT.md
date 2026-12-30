# Ckarta implementation report — 2026-12-30

## Branch and exact verification

- Branch: `UCRT64-dev`.
- Exact source/test commit: `9bd59bef18436c8fa3640de9dda10288327ffbd3`.
- Windows UCRT64 Actions run [#1290 / ID 52778467058](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/52778467058) tested exactly that `head_sha`.
- Environment verification, Debug Build and test, Release build, Clean generated build and every post-job cleanup step succeeded.
- New test markers `CKARTA_IOCP_CONNECTION_CONSUMER_HTTP_INGRESS_CANCEL_OK` and `CKARTA_IOCP_CONNECTION_CONSUMER_ADMITTED_LEASE_SHUTDOWN_OK` each appeared exactly once. Existing registry, worker-lifetime and all three accept-dispatch markers also appeared exactly once. Debug and Release `CKARTA_BUILD_OK`, PE import-closure audits, PE mitigation flags `00000160`, and the debug OpenSSL app-local load probe succeeded.
- No local MSYS2 UCRT64, MinGW, Winsock or IOCP execution was performed in this editing environment. This is Windows Actions evidence, not a local run.

## Implemented slice

- Added `c/net/ck_iocp_connection_consumer.[ch]`: a bounded fixed-capacity ring carrying `{ck_net_connection_handle_t, ck_net_connection_lease_t}`, with one per-registry-slot HTTP input context and Win32 event. A successful enqueue transfers the lease with the handle; no raw connection pointer or SOCKET crosses the queue.
- Added `ck_net_connection_registry_try_acquire_admitted()`. It is a nonblocking registry-lock attempt for a caller that already holds the accept dispatcher's runtime submission reservation. It does not re-enter runtime admission. This is necessary because `begin_shutdown()` may close new admission while waiting for the notifier's existing reservation. Ordinary code must continue to use `ck_net_connection_registry_acquire()`.
- The consumer dequeues a lease, initializes the per-connection HTTP input adapter, posts the first tracked WSARecv, routes RECEIVE completions through connection retirement and HTTP result copy/release, exposes body acknowledgement and next-request advancement, and supports retryable close/cancellation cleanup plus discard of queued-but-unconsumed connections.
- Completion matching uses the connection generation captured by the operation and checked against the leased connection. Registry-handle generation is independent and is not substituted for connection generation.
- Added `tests/net/ck_iocp_connection_consumer_test.c` and the Debug build target. Windows loopback coverage includes POST Content-Length body delivery/acknowledgement, parser advancement, pending RECEIVE cancellation with close retry, and an event-gated notifier race in which runtime admission closes while the already-admitted notifier still obtains and enqueues its lease.
- Updated the canonical build source/test inventory and network ownership, event backend, thread model, working-tree, work-state and work-log documents.

## CI failure history and corrections

- Intermediate per-file commits produced failed Actions runs #1283–#1289; these are not counted as passing evidence.
- Run #1289 found an unused local in `ck_net_iocp_connection_consumer_discard_next()` under the repository's `-Werror` build. The variable was removed before the tested commit.
- Run #1290 is the exact-commit successful verification listed above. It is the only pass claimed for this consumer source/test slice.

## Upstream-reference review

- Nginx 1.30.4 commit `017cf98dcce217946572a896f0992370475e189f`: `src/event/ngx_event_accept.c` and `src/http/ngx_http_request.c`. The inspected accept/request paths reinforce per-connection state ownership and cleanup when initialization or input processing cannot continue.
- Tomcat 11.0.25 commit `cbe6e15ee81e2fc6232954292a80cca5d1e84009`: `NioEndpoint.java`, `SocketProcessorBase.java`, and `Http11Processor.java`. The inspected paths reinforce serialized socket lifecycle processing, closed-state checks, and retaining incomplete HTTP request input.
- These are implementation references, not normative HTTP/Win32 authority; no upstream code was copied. HTTP framing remains governed by RFC 9112 and the existing Ckarta parser/security policy.

## Remaining implementation boundary

This remains a standalone tested IOCP consumer, not a production network server. `main()` does not start the listener, accept dispatcher, worker pool or consumer. Multi-listener routing, listener configuration/control plane, request identity registry, response/SEND integration from this consumer, Servlet execution, global network completion drain, process/JVM shutdown integration, production TLS data path, timeouts, fuzzing/sanitizers, and clean-machine deployment remain pending. The consumer's explicit close/discard APIs are building blocks; they do not constitute an automatic global drain coordinator.
