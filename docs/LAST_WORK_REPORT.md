# Last work report

## Slice

Connected the standalone IOCP TLS transport to listener-scoped multi-host TLS context sets. An accepted connection can create a TLS session pinned to its listener context set, and the selected virtual-host index is available only after a successful handshake. Production listener admission remains disabled.

## Baseline and startup

- Executed the applicable MANDATORY STARTUP sequence on `UCRT64-dev`: root rules, WORK_PROMPT, DOCUMENT_MAP, WORK_STATE, live branch/HEAD/tree/branches/open PRs/CI, task-routed canonical owners, sanitizer/compile logs, and relevant source/test/build/style/evidence rules.
- Pre-change HEAD: `0107d5a598137d13106ee7d0bb89032b9f0ac8a4`; no open PRs. The recursive Git tree was available and not truncated.
- Pre-change HEAD passed exact-head workflow #1454 / ID 53133201314; this is baseline evidence only.
- GitHub connector access exposed committed repository files, not a local working tree. No local MSYS2 UCRT64/CLANG64 execution is claimed.

## Source and test changes

- `c/tls/ck_tls_engine.h/.c`: added `ck_tls_session_get_virtual_host_index()`. It locks the session and rejects reads before successful handshake, for failed sessions, or for sessions not owned by a context set.
- `c/net/ck_iocp_tls_transport.h/.c`: retained the legacy single-`ck_tls_server_t` API and added listener-aware registry-handle and transferred-lease initializers. The new path calls `ck_tls_session_init_for_listener(context_set, listener_index, session)`; its session owner pin keeps the listener/vhost snapshot, callback arguments and all host contexts alive until SSL/BIO retirement. The caller must pass the listener index belonging to the AcceptEx dispatcher; the transport does not infer listener identity from the SOCKET.
- `tests/net/ck_iocp_tls_transport_test.c`: the real shared-router Winsock/IOCP loopback uses a three-host context set. It tests TLS 1.2 `localhost` SNI → index 1, TLS 1.3 absent SNI → default index 0 over IPv4 and IPv6, and TLS 1.3 `www.example.com` SNI → index 2. The client checks the actual presented leaf against DNS/IP SANs through leaf-only verification parameters, not a deprecated OpenSSL hostname helper. The test proves context-set destroy returns busy while the transport session pin exists and succeeds after teardown.
- UCRT64 and CLANG64 scripts link context-set/config sources into both `iocp-tls-transport` and `iocp-network-shutdown` targets because both compile the TLS transport source. The executable count does not increase.

## Research and contract decisions

- Bounded source review is recorded in `REFERENCE_SOURCES.md`: pinned NGINX 1.30.4 request-line/HTTP processing and SNI selected-policy handling, pinned Tomcat 11.0.25 endpoint lifecycle and `Http11Processor.prepareRequest()`, RFC 9112 §§3.2–3.3, and relevant NGINX advisory/fix history. These references inform regression design; they do not establish that Ckarta shares an upstream vulnerability.
- The authority contract remains RFC 9112 based: Host is required and validated for HTTP/1.1; absolute-form routing uses request-target authority and ignores Host for routing; CONNECT uses authority-form. Tomcat's separate request-target/Host comparison behavior is not treated as Ckarta's authority rule.
- The registry lease pins the accepted connection, while the TLS context-set owner pin independently pins the multi-host context/configuration through session destruction. The selected index is connection-level TLS routing metadata, not an authenticated application identity.
- No production `main()`, listener startup, HTTP authority comparison, request routing or stage-aware startup rollback was changed. Keep production listener admission blocked. Host/authority normalization and port semantics, request-lifetime pinning, process startup rollback, and host-bound session resumption remain pending.

## Verification

- #1455 / ID 53133981309: compile failure in both toolchains from reversed session initializer arguments.
- #1457 / ID 53134250824: link failure in both toolchains; the shutdown test target lacked context-set/config implementations for the shared TLS transport source.
- #1459 / ID 53134554919: source-list continuation had two backslashes, causing CLANG64 missing-source and UCRT64 linker-file errors.
- #1461 / ID 53134784170: both toolchains rejected deprecated `X509_check_host()` under `-Werror`.
- Test commit `619d316b48ac651277de5636ff505293fc7be76c` replaces that helper with `X509_VERIFY_PARAM_set1_host()` and `X509_verify_cert()` using a temporary leaf-only store. Exact-head workflow #1463 / ID 53135052567 is pending.
- Earlier documentation-only runs do not verify the latest source/test change. The checked-in `log/sanitizer.log` predates this slice. No local UCRT64/CLANG64 run, fuzz, TSan, Servlet 6.1 TCK or benchmark is claimed.

## Next gates

1. Define and implement HTTP effective-authority-to-selected-TLS-host comparison, including authority-source-specific rules, DNS/IP normalization and port semantics, before HTTP dispatch or Servlet security. Keep the parser's borrowed authority span within its input lifetime.
2. Integrate listeners, router, consumer, TLS transports and network shutdown under a process owner with explicit startup stages and reverse rollback. Production admission remains fail-closed until identity binding and rollback tests pass.
3. Keep resumption/tickets disabled until selected-host identity and verification policy are bound to resumed sessions.
4. Complete production request/Servlet identity and response dispatch, certificate-to-principal mapping, OCSP/CRL refresh and operational key policy; then complete fuzz/resource-exhaustion, Windows concurrency diagnostics, isolated-PATH/clean-machine deployment, Servlet 6.1 TCK and representative UCRT64 benchmarks.
