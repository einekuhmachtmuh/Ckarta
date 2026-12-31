# Last Work Report

## Slice

Add opt-in `tls_client_verify_depth` for mTLS client-certificate path verification in the standalone OpenSSL TLS server-session engine and startup configuration.

## Baseline

- Branch: `UCRT64-dev`
- Parent: `e9d826941fd68c43cbb28b69689fb5874967d846`
- Parent exact-head Windows UCRT64 Actions run #1359 / ID 52949252308 passed before the source change. It does not verify this slice.
- Exact-head Actions for this implementation: pending.

## Implementation

- Added `tls_client_verify_depth` as a strict decimal integer in the range 0–100. It is valid only with `tls_client_auth "required"` and is an explicit opt-in; absence preserves OpenSSL's current default depth of 100.
- Added `CK_TLS_CLIENT_VERIFY_DEPTH_MAX` in a shared TLS policy header. Extended configuration scalar value/presence state through deep clone, transactional commit/rollback, initialization and destruction.
- Passed both the value and presence flag from configuration through `main()` to `ck_tls_server_init_with_options()`. The TLS engine validates both fields, applies `X509_VERIFY_PARAM_set_depth()` to the `SSL_CTX` verification parameters, and reads the configured value back to confirm it was retained.
- `-T` reports the explicit depth setting and continues to redact the server private-key path. Added valid and negative configuration fixtures, transactional config coverage, and TLS option tests for default depth 100, explicit depths 0/1, invalid range and invalid mode/presence combinations.
- Updated TLS security baseline, reference-source inventory, build/test inventory, architecture boundary, current work state, work log and handoff. No DOCUMENT_MAP change was required: existing TLS/security, build and current-state owners remain canonical.

## Verification

- Pending exact-head Windows UCRT64 Actions for this source/test change.
- No local MSYS2 UCRT64 compiler/build/test was run in this environment.
- Parent run #1359 and prior run #1355 are baseline evidence only, not verification for this slice.

## Security and upstream review

- Pinned Nginx 1.30.4 `ngx_http_ssl_module.c`: `ssl_verify_depth` is separate from `ssl_verify_client`, defaults to 1 and is passed into client-certificate path verification.
- Pinned Tomcat 11.0.25 `SSLHostConfig.java`: depth is stored separately from client-auth mode, defaults to 10 and tracks explicit configuration; `OpenSSLContext.java` passes it to `SSLContext.setVerify`.
- OpenSSL 4.1 `X509_VERIFY_PARAM_set_depth()` documents the number of intermediate CA certificates and OpenSSL's default of 100 when the setter is not called. Ckarta preserves this existing default and caps explicit values at 100; no upstream code was copied.
- No HTTP parser/framing or Java/JNI/JVM code changed. RFC 9112 review and OpenJDK/HotSpot source tracing were not applicable.

## Limits

- This configures the depth of mTLS client-certificate path verification in the standalone TLS engine; it does not establish a client application identity or authorization principal.
- CRL is opt-in and loaded only at context initialization; CRL reload/rotation and OCSP remain pending.
- Client reference-identity, server SAN/name, SNI certificate policy, HTTP authority binding, certificate-to-principal mapping and production listener/request-dispatch integration remain pending.
- Test certificates and keys under `tests/tls/fixtures/` are not deployment credentials.
- Remote GitHub content cannot reveal uncommitted changes in the user's local checkout.
