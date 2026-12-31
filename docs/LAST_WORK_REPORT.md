# Last work report

## Slice

TLS 1.3 no-SNI IP-ID certificate presentation through the standalone Winsock/IOCP TLS transport on `UCRT64-dev`.

## Implementation

- Parameterized the existing shared-router TLS transport loopback to retain its TLS 1.2 `localhost`-SNI path and add a TLS 1.3 path with no SNI extension.
- Reused `ip-server-cert.pem` and `server-key.pem`; the no-SNI case waits for the server to process application data through the IOCP adapter, confirms the server's negotiated SNI field is empty, retrieves the actual leaf presented to the client, and checks the IPv4 `127.0.0.1` IP SAN using `X509_VERIFY_PARAM_set1_ip_asc()` and `X509_verify_cert()`.
- The temporary verification store contains only the observed leaf and uses `X509_V_FLAG_PARTIAL_CHAIN`. This checks the leaf IP SAN and does not establish issuer-chain trust or verify a production client's reference identity.
- The original per-connection lease, completion callback pin, operation/result drain, socket close, registry retirement and worker/runtime teardown remain exercised. The new success marker is emitted only after cleanup completes.
- No production code, Win32/Winsock API, Java/JNI code or configuration changed. `Host: localhost` remains opaque test plaintext; no HTTP authority processing is exercised.

## Reference review

- Pinned Nginx 1.30.4 `ngx_http_ssl_servername()` leaves the initially selected/default context when no SNI name is present; its nonblocking handshake/event processing retains TLS state across retryable I/O.
- Pinned Tomcat 11.0.25 `SecureNioChannel.processSNI()/handshake()` separates SNI extraction from the TLS handshake state machine, and `AbstractEndpoint.getSSLHostConfig(null)` selects the configured default host. Ckarta currently has one SSL_CTX; its IOCP transport is not a virtual-host selector. No Nginx/Tomcat code was copied. No OpenJDK trace was required because Java/JNI/JVM behavior is unchanged.
- Reviewed Nginx `CVE-2026-120967` (non-default stream virtual-server client-auth validation) and `CVE-2025-23419` (TLS 1.3 session resumption across name-based hosts). Ckarta currently has no SNI host-context selection and disables session cache/tickets. These are future multi-host/mTLS design gates, not evidence of current exposure.

## Verification

- New marker: `CKARTA_IOCP_TLS_TRANSPORT_NO_SNI_IP_ID_OK`.
- Exact-head Windows x64 MSYS2 UCRT64 + OpenJDK 21 workflow [#1384 / ID 52993049490](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/52993049490), for commit `55f77390754dc2b2e37b8e1e808b72efefd83ed3`: **PASS**.
- The successful Debug test log contains `CKARTA_IOCP_TLS_TRANSPORT_NO_SNI_IP_ID_OK`, `CKARTA_IOCP_TLS_TRANSPORT_LOOPBACK_OK`, `CKARTA_TLS_SERVER_IP_ID_NO_SNI_OK` and `CKARTA_TLS_ENGINE_TEST_OK`. Debug and Release both emitted `CKARTA_BUILD_OK`; the release PE audit and final clean step also succeeded.
- This editing environment has no local MSYS2 UCRT64 compiler/runtime, so no local product compile or test is claimed. The Windows workflow is the verification evidence.

## Remaining boundaries

This covers one IPv4 loopback connection through the standalone TLS/IOCP component and one configured SSL_CTX. IPv6 no-SNI remains engine memory-BIO-only. Issuer-chain trust, production peer reference-identity authentication, SNI multi-host selection, mTLS principal mapping, HTTP authority binding, production listener startup, OCSP and CRL refresh remain separate gates.