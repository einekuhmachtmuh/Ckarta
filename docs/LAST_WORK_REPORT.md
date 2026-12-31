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

- First exact-head Windows UCRT64 Actions run #1324 / ID 52899417505 failed while compiling the new handler test because `_beginthreadex` expects `unsigned int *`, not `DWORD *`; Release and Clean were skipped. The test declaration is corrected in the follow-up commit. Exact-head workflow for the corrected commit is pending; run #1323 is only baseline evidence.
- No local MSYS2 UCRT64 build or test was run in this editing environment. No sanitizer/fuzz run is claimed.
- Still out of scope: custom TLS transport ownership in the process-level network shutdown coordinator, production `main()` startup, HTTP/Servlet dispatch and peer authentication. Peer trust chain, certificate time/revocation, DNS/IP reference identity, SNI/Host binding and mTLS remain PENDING/BLOCKED.
- Upstream review: Nginx 1.30.4 pinned IOCP/event/AcceptEx sources and Tomcat 11.0.25 NioEndpoint/SocketWrapperBase lifecycle sources; references and applicability limits are in `docs/REFERENCE_SOURCES.md`.

## Next slice

Integrate custom per-connection TLS transports into the process-level shutdown owner's explicit owner set and retryable drain order without weakening the existing consumer-only validation; keep production startup and peer-identity gates separate.
