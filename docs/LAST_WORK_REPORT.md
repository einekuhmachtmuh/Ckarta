# Ckarta per-connection IOCP completion routing — 2026-12-31

## Branch and implementation

- Branch: `UCRT64-dev`.
- Starting HEAD: `c1e7073ddf78d52164e25c4f39ccdf4981996828`.
- Added `ck_net_connection_set_completion_handler()`, `clear_completion_handler()` and `dispatch_completion()`; callbacks are pinned under the connection lock and invoked after releasing it. Handler removal is rejected until the SOCKET is closed, even if no I/O reference remains.
- Connection destruction now rejects an installed handler or active callback pin. The router dispatches RECEIVE/SEND to the per-connection handler when installed, otherwise to the existing shared consumer.
- The TLS ingress adapter installs its handler before posting its first WSARecv and removes it before session teardown.
- Reworked `tests/net/ck_iocp_tls_transport_test.c` so AcceptEx is owned by the accept dispatcher and all subsequent TLS I/O is routed through the sealed shared router and two-worker pool. The test requires the consumer fallback not to receive that connection's completions.
- Added `tests/net/ck_iocp_connection_handler_test.c`, which gates a real dequeued WSARecv callback and verifies clear/destroy remain busy until callback return and result retirement.
- Updated canonical connection, event, thread, cancellation, TLS security, build, working-tree and reference-source documentation, including the closed-SOCKET requirement for handler removal. A follow-up consistency pass also removed stale pre-router descriptions from EVENT_BACKEND and SECURITY_BASELINE. `DOCUMENT_MAP.md` routing did not change.

## Starting baseline evidence

- Exact-head Windows UCRT64 Actions run [#1323 / ID 52897213746](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/52897213746) passed for the starting commit `c1e7073ddf78d52164e25c4f39ccdf4981996828`: UCRT64/JDK verification, Debug Build/test, Release build, Clean and post-job cleanup.
- Starting `log/compile.log` was read and includes the earlier direct-callback TLS ingress marker, multi-listener router markers, TLS engine markers, Debug/Release build markers and PE import-closure/mitigation audit. It does not validate this new slice.
- `log/debug.log` is absent from the tracked tree.

## Verification status

- Run #1324 / ID 52899417505 on `d6bb5f3d32d73e1f4f6267e49c292b8d063b2cc8` failed compiling the new handler test: MSYS2 UCRT64 `<process.h>` expects `unsigned int *` for `_beginthreadex` argument 6, but the test declared `DWORD thread_id`. Release build and Clean were skipped.
- Intermediate run #1325 / ID 52899637136 on `5ab8d66f335484b09d085fed52dc81a6b560be73` failed for the same issue because that intermediate commit did not yet include the thread-id correction.
- Corrected source commit `71cfc6967bab00f1e9d61280f058c64954409a99` passed exact-head Windows UCRT64 run [#1326 / ID 52899731823](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/52899731823): UCRT64/JDK verification, Debug Build/test, Release build, Clean and post-job cleanup all succeeded. The log contains exactly one each of `CKARTA_IOCP_CONNECTION_COMPLETION_HANDLER_PIN_OK`, `CKARTA_IOCP_TLS_TRANSPORT_LOOPBACK_OK`, `CKARTA_IOCP_COMPLETION_ROUTER_MULTI_LISTENER_OK` and `CKARTA_IOCP_COMPLETION_ROUTER_SEND_FALLBACK_OK`; Debug and Release build markers each appear once, along with PE import-closure and mitigation audit markers.
- Documentation consistency commit `5baa7210a9b02798028c8ed0ddaf1b45a686c3f4` passed exact-head run [#1327 / ID 52899922155](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/52899922155). Final canonical teardown wording commit `06ee58199ea03e2b8966fd19596a8815d5c1c96c` passed exact-head run [#1328 / ID 52900185402](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/52900185402): environment verification, Debug Build/test, Release build, Clean and post-job cleanup all succeeded. The final run log also contains each of the four IOCP markers exactly once and both Debug/Release build markers exactly once.
- No local MSYS2 UCRT64 build/test, sanitizer or fuzz run was performed in this editing environment. Starting `log/compile.log` contains prior local test evidence only, not evidence for this slice; `log/debug.log` is absent from the tracked tree.
- Still out of scope: custom TLS transport ownership in the process-level network shutdown coordinator, production `main()` startup, HTTP/Servlet dispatch and peer authentication. Peer trust chain, certificate time/revocation, DNS/IP reference identity, SNI/Host binding and mTLS remain PENDING/BLOCKED.
- Upstream review: Nginx 1.30.4 pinned IOCP/event/AcceptEx sources and Tomcat 11.0.25 NioEndpoint/SocketWrapperBase lifecycle sources; references and applicability limits are in `docs/REFERENCE_SOURCES.md`.

## Next slice

Integrate custom per-connection TLS transports into the process-level shutdown owner's explicit owner set and retryable drain order without weakening the existing consumer-only validation; keep production startup and peer-identity gates separate.
