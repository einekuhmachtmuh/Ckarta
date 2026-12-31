# Last work report

## Slice

Mixed IPv4/IPv6-only shared-router IOCP loopback coverage on `UCRT64-dev`.

## Implementation

- Changed only `tests/net/ck_iocp_completion_router_test.c` and canonical documentation. The shared-router regression now opens one AF_INET listener at `127.0.0.1` and one AF_INET6 listener at `::1`, using `ck_net_listener_open_sockaddr()` and `ck_net_listener_get_local_sockaddr()`.
- The test checks the IPv6 listener's `IPV6_V6ONLY` value is 1, creates each client with its destination address family and exact address length, and checks both parsed HTTP request targets. Both listeners still share one runtime/IOCP, registry, consumer, sealed router and two-worker pool.
- Shutdown stops/closes each accept dispatcher/listener before closing runtime submission admission. Pending AcceptEx completions are allowed to retire with workers alive; workers are joined before destroying the router/dispatchers.
- The new `CKARTA_IOCP_COMPLETION_ROUTER_MIXED_IPV4_IPV6_OK` marker is printed after the complete teardown path succeeds. Existing duplicate registration, unsealed rollback, SEND fallback, completion retirement and owner-order cleanup remain in the test.

## Scope and contract

- This is standalone Windows component coverage, not production listener startup. `main()` still does not create production listeners, and no listen-address/port configuration was introduced.
- AF_INET6 remains explicitly IPv6-only; this is not a dual-stack change.
- No parser/framing, HTTP authority, TLS policy, Servlet, Java/JNI/JVM or public ABI behavior changed.
- Request target assertions validate the two connections' parsing, but do not prove production request dispatch or Servlet routing.

## Reference and security review

- Microsoft: `WSASocketW` supports AF_INET and AF_INET6; `getsockname()` returns the actual sockaddr length; `IPV6_V6ONLY` controls IPv6-only socket behavior; the previously implemented AcceptEx `+16` address padding contract remains unchanged.
- Pinned Nginx 1.30.4: `src/event/ngx_event_acceptex.c:ngx_event_post_acceptex()` creates accepted sockets using the listener sockaddr family and retains the listening object through completion for handler dispatch.
- Pinned Tomcat 11.0.25: `Acceptor.run()` uses its endpoint's `serverSocketAccept()`, configures the accepted socket or destroys it on stop/pause races; `NioEndpoint.serverSocketAccept()` accepts from the bound endpoint channel.
- Nginx's official advisory index was checked on 2027-01-01. Request-body-discard UAF, TLS 1.3 keepalive and HTTP header parsing/buffer advisories do not exercise this listener-family routing test; they remain future threat-model/test prompts for their respective integration paths. No equivalent Ckarta issue is asserted.
- RFC 9112 semantics and HTTP framing are unchanged. Java/JNI/JVM paths are untouched, so an OpenJDK/HotSpot trace was not applicable.

## Verification

- Pre-slice HEAD `0031367188da84db0b01175ea61172ca5764ed2a` passed exact-head UCRT64 workflow [#1390 / ID 52998994176](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/52998994176): UCRT64/JDK verification, Debug build/test, Release build, PE audits, cleanup and post-job cleanup all succeeded. This verifies the baseline before this new test change only.
- Source/test commit `95da3e3bb083abb2202cc6b3cbbc4ee82f82f6ce` passed exact-head Windows x64 MSYS2 UCRT64 + OpenJDK 21 workflow [#1391 / ID 53001220817](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/53001220817). Environment verification, Debug build/test, Release build, PE import-closure and mitigation audits, clean, and post-job cleanup all succeeded. The job log contains exactly one mixed-family marker, one legacy multi-listener marker and one SEND-fallback marker; Debug and Release each emitted `CKARTA_BUILD_OK`.
- No local MSYS2 UCRT64/Windows Winsock build or loopback test was run in this editing environment; the acceptance evidence above is the exact-head GitHub Actions run.

## Remaining boundaries

Production listener configuration/startup, global network+JVM owner integration, production HTTP-to-Servlet dispatch, response mapping/close policy, TLS identity/SNI/authority policy, OCSP/CRL reload, fuzzing, sanitizer coverage, Servlet 6.1 TCK, clean-machine deployment and reproducible performance benchmarks remain separate gates.
