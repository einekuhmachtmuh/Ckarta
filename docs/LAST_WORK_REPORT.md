# Last work report

## Slice

Optional local TLS server IP-ID preflight on `UCRT64-dev`.

The optional `tls_server_ip_address` directive configures one IPv4 or IPv6 reference address for the local server leaf. OpenSSL `X509_VERIFY_PARAM_set1_ip_asc()` checks the configured address against `subjectAltName:iPAddress`; the comparison is against the address value, not a DNS SAN, subject CN, DNS lookup or reverse-DNS result. When `tls_server_dns_name` and `tls_server_ip_address` are both configured, both must match the same leaf. The config snapshot owns the IP string and reports it in `-T` output; private-key path redaction remains unchanged.

This is only a preflight of the configured local leaf in the temporary `X509_STORE_CTX`. The temporary store contains only that leaf and uses `X509_V_FLAG_PARTIAL_CHAIN`; this does not establish issuer-chain trust, perform peer reference-identity verification, implement SNI/no-SNI certificate selection, or bind the certificate to HTTP authority. Production listener startup and complete identity coverage remain separate gates.

## Implementation

- Added `server_ip_address` to the TLS server options and `tls_server_ip_address` to the transactional startup configuration.
- Extended config clone, validation, dump, destroy, main directive dispatch and TLS options wiring.
- Added an IP SAN fixture for `127.0.0.1` and `::1`, using only the existing test-only server key; no new private-key fixture.
- Added IPv4/IPv6, mismatch, invalid literal, dual DNS/IP identity, duplicate config and failed-load rollback regressions. `scripts/build.sh` now checks IP-ID reporting in `main -T`.
- Updated SECURITY_BASELINE, STARTUP_CONFIGURATION_RESEARCH, ARCHITECTURE, DESIGN_DECISIONS, REFERENCE_SOURCES, BUILD_SYSTEM, WORK_STATE and WORK_LOG. DOCUMENT_MAP remains unchanged because ownership and document routing did not move.

## Reference review

RFC 9525 §§6.2, 6.4 and 7.4; OpenSSL 4.1 `X509_VERIFY_PARAM_set1_ip_asc(3)`; pinned Nginx 1.30.4 and Tomcat 11.0.25 source references already listed in `docs/REFERENCE_SOURCES.md`. The upstream review preserves the separation between certificate identity matching, SNI host selection and HTTP authority processing; no upstream code was copied. No Java/JNI/JVM behavior changed.

## Verification

- Test fixture inspection: OpenSSL parsed `ip-server-cert.pem`; SAN values are DNS `localhost`, IPv4 `127.0.0.1`, IPv6 `::1`; its EKU is TLS Web Server Authentication and OpenSSL reports SSL server purpose `Yes`.
- Product Debug/Release build and Windows UCRT64 regressions: PENDING exact-head Actions result. No local MSYS2 UCRT64 product build or execution is claimed.

## Remaining boundaries

Issuer-chain trust for the local certificate, peer reference-identity validation, no-SNI/default certificate presentation, multi-host SNI selection, HTTP authority binding, production listener/startup integration, OCSP/CRL refresh, certificate-to-principal mapping, authorization and complete server identity coverage remain separate gates.
