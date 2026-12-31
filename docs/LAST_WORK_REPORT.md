# Last work report

## Slice

TLS 1.3 IP-ID certificate presentation when the ClientHello omits SNI on `UCRT64-dev`.

## Implementation

- Generalized the test client helper so an individual regression can omit the TLS `server_name` extension; existing TLS tests retain their `localhost` SNI behavior.
- Added IPv4 and IPv6 TLS 1.3 memory-BIO handshakes using the existing `ip-server-cert.pem` fixture and configured `tls_server_ip_address`.
- The server-side session metadata must contain no SNI name. The client then retrieves the actual presented leaf with `SSL_get1_peer_certificate()` and checks the configured IP-ID against that certificate via `X509_VERIFY_PARAM_set1_ip_asc()` and `X509_verify_cert()`.
- The test's temporary store trusts only the observed leaf and uses `X509_V_FLAG_PARTIAL_CHAIN`; it checks the presented leaf's SAN and intentionally does not establish issuer-chain trust. It reuses the existing test-only private key and adds no production runtime behavior.

## Reference review

RFC 9525 §7.4 specifies that SNI carries DNS names only, which is why an IP-ID connection may arrive without SNI. The pinned Nginx 1.30.4 `ngx_http_ssl_servername()` path leaves the default SSL context unchanged when no SNI name is present. The pinned Tomcat 11.0.25 `AbstractEndpoint.getSSLHostConfig(null)` resolves to its configured default SSL host. Ckarta currently has one configured SSL_CTX certificate and no SNI selection callback; copying either project's multi-host callback/map would exceed this slice. HTTP effective authority remains independent under RFC 9112 §§3.2.2–3.3. No Nginx/Tomcat code was copied.

## Verification

- New marker: `CKARTA_TLS_SERVER_IP_ID_NO_SNI_OK`, emitted only after the IPv4 and IPv6 presented-leaf SAN checks both pass.
- Exact-head Windows UCRT64 CI for the new source/test commit: PENDING.
- This environment has no local MSYS2 UCRT64 compiler/runtime; no local product build or Windows test is claimed.
- Prior baseline runs #1380 (IP-ID source/test parent) and #1381 (compile-log-only HEAD) passed, but neither includes the new no-SNI regression.

## Remaining boundaries

This is a standalone TLS engine memory-BIO test only. Issuer-chain trust, normal TLS-client reference-identity verification, production Winsock listener integration, multi-host SNI certificate selection, production no-SNI/default-certificate policy across listener configuration, client-certificate principal mapping, HTTP authority binding, OCSP/CRL refresh, and complete identity coverage remain separate gates.
