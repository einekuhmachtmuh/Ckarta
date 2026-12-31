# Last work report

## Slice

IPv4/IPv6-only Winsock/IOCP listener support and TLS 1.3 no-SNI IPv6 loopback coverage on UCRT64-dev.

## Implementation

- Added family-aware ck_net_listener_open_sockaddr() / ck_net_listener_get_local_sockaddr() APIs accepting exactly sized SOCKADDR_IN or SOCKADDR_IN6 values. Kept the older listener open/local-address calls as IPv4-only wrappers.
- Persisted the listener's address family and used it for both listening and AcceptEx sockets. Set IPV6_V6ONLY=1 before IPv6 bind; this slice adds separate IPv6-only operation, not dual-stack.
- Changed each AcceptEx local/remote address region and the operation-owned buffer to sizeof(SOCKADDR_STORAGE)+16. The buffer remains owned by the accept operation through completion retirement.
- Extended the shared-router TLS transport loopback with TLS 1.3/no-SNI over ::1, retaining TLS 1.2/localhost-SNI and TLS 1.3/no-SNI over IPv4 127.0.0.1. The IPv6 test checks truncated-address rejection, the explicit IPv6-only socket option, empty SNI metadata, the actual client-observed leaf's ::1 iPAddress SAN, application-data delivery, reciprocal close_notify, and ordered teardown before the new marker.
- No production main() startup, production listener configuration, HTTP authority parser, Servlet dispatch, Java/JNI code or certificate/private-key fixture changed. Host: localhost remains opaque test plaintext. The IP SAN check uses a temporary store containing only the observed leaf; it does not establish issuer-chain trust or general production peer identity.

## Reference and security review

- Microsoft AcceptEx documents the additional 16 bytes required for each local/remote address region; Ckarta now uses SOCKADDR_STORAGE plus that padding. Microsoft documents IPV6_V6ONLY; the listener explicitly pins it to 1.
- Reviewed pinned Nginx 1.30.4 ngx_sockaddr_t / ngx_event_accept() and Tomcat 11.0.25 NioEndpoint.bind()/accept as address-family/storage comparisons. No upstream source was copied; no OpenJDK trace was required because Java/JNI behavior is unchanged.
- Checked the Nginx security advisory index as of 2026-12-31. Request-body-discard and underscore-header advisories are outside this listener-only code path; the TLS 1.3 keepalive advisory remains a future regression prompt because this slice does not implement HTTP keepalive. No equivalent Ckarta vulnerability is claimed.

## Verification

- New marker: CKARTA_IOCP_TLS_TRANSPORT_IPV6_NO_SNI_IP_ID_OK.
- Exact source/test commit `ce79d565ea2c27a503b5026a50db95219487ee52` passed exact-head Windows x64 MSYS2 UCRT64 + OpenJDK 21 workflow [#1388 / ID 52996575009](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/52996575009): environment verification, Debug build/test, Release build, PE import-closure and mitigation audits, clean and post-job cleanup all succeeded. The log contains exactly one each of the IPv4 no-SNI marker, IPv6 no-SNI marker, loopback aggregate marker, TLS-engine IPv4/IPv6 memory-BIO marker and TLS engine marker; Debug and Release each emitted `CKARTA_BUILD_OK`. The negative-path Java task `AssertionError` was deliberately injected by the existing regression and its expected markers passed; the workflow conclusion is `success`.
- The editing environment has no local MSYS2 UCRT64 compiler/runtime, so no local product compile or Windows test is claimed.

## Remaining boundaries

The listener and TLS path remain standalone and are not started by production main(). The multi-listener completion-router test remains an IPv4 two-listener case; this slice adds a separate IPv6 TLS transport loopback, not dual-stack or production IPv6 configuration. Issuer-chain trust, general peer reference-identity authentication, SNI multi-host selection, mTLS principal mapping, HTTP authority binding, production listener startup, HTTP/Servlet dispatch, OCSP/CRL refresh, fuzzing, sanitizer coverage and Servlet 6.1 TCK remain separate gates.
