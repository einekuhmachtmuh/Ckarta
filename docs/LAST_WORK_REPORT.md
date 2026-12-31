# Last Work Report

## Slice

Add opt-in `tls_client_verify_depth` for mTLS client-certificate path verification in the standalone OpenSSL TLS server-session engine and startup configuration.

## Baseline and commits

- Branch: `UCRT64-dev`
- Parent before source change: `e9d826941fd68c43cbb28b69689fb5874967d846`
- Implementation commit: `5d1ac77159f35fba9727864458e35371161715ae`
- Test assertion correction: `a88455ba6745a8f1b956b23a59e1c925775ee0e2` (restored an existing `assert` after review caught an overly broad test-edit transformation).
- OpenSSL default-depth test correction: `d174e5d51998c4cec7c1d8aec5d9df88d575ef31`
- Documentation alignment: `dfc2a9efc9437a97dc33a996e62dda224f8c2320`
- First exact-head UCRT64 run #1361 / ID 52963461783: failed in the TLS test because it expected the raw unset `SSL_CTX` parameter getter to return 100. The config/startup tests passed. This was a test-expectation error; the corrected test distinguishes raw sentinel `-1` from the effective verification-context default 100.
- Exact-head Windows UCRT64 run #1363 / ID 52964066907 passed the corrected source/test commit through environment verification, Debug build/test, Release build, generated-build cleanup and post-job cleanup.
- Documentation-aligned HEAD `9aea40d8ae2783df4b67b927700a365230856c33` passed exact-head Windows UCRT64 run #1364 / ID 52964200327 through the same stages.

## Implementation

- Added `tls_client_verify_depth` as a strict decimal integer in the range 0–100. It is valid only with `tls_client_auth "required"` and is opt-in; absence preserves the effective OpenSSL default depth of 100.
- Added `CK_TLS_CLIENT_VERIFY_DEPTH_MAX` in a shared TLS policy header. Extended configuration scalar value/presence state through deep clone, transactional commit/rollback, initialization and destruction.
- Passed both the value and presence flag from configuration through `main()` to `ck_tls_server_init_with_options()`. The TLS engine validates both fields, applies `X509_VERIFY_PARAM_set_depth()` only when explicitly configured, and reads explicit values back with `X509_VERIFY_PARAM_get_depth()`.
- OpenSSL's raw `SSL_CTX` parameter returns `-1` when depth is unset; `X509_STORE_CTX_init()` applies the OpenSSL default table, whose effective depth is 100. The corrected test checks both layers, and checks explicit 0/1 readback.
- `-T` reports the explicit depth setting and continues to redact the server private-key path. Added valid and negative configuration fixtures, transactional config coverage, and TLS option tests for unset/default semantics, explicit depths 0/1, invalid range and invalid mode/presence combinations.
- Updated `SECURITY_BASELINE.md`, `REFERENCE_SOURCES.md`, `BUILD_SYSTEM.md`, `ARCHITECTURE.md`, `DESIGN_DECISIONS.md`, `WORK_STATE.md`, `WORK_LOG.md`, `LAST_WORK_REPORT.md` and the sample config. No `DOCUMENT_MAP` change was required: existing canonical owners remain unchanged.

## Verification

- Source/test correction commit `d174e5d51998c4cec7c1d8aec5d9df88d575ef31`: exact-head Windows UCRT64 Actions run #1363 / ID 52964066907 passed environment verification, Debug build/test, Release build, generated-build cleanup and post-job cleanup.
- Final documentation-aligned HEAD `9aea40d8ae2783df4b67b927700a365230856c33`: exact-head Windows UCRT64 Actions run #1364 / ID 52964200327 passed the same stages.

## Security and upstream review

- Pinned Nginx 1.30.4 `ngx_http_ssl_module.c`: `ssl_verify_depth` is separate from `ssl_verify_client`, defaults to 1 and is passed into client-certificate path verification.
- Pinned Tomcat 11.0.25 `SSLHostConfig.java`: depth is stored separately from client-auth mode, defaults to 10 and tracks explicit configuration; `OpenSSLContext.java` passes it to `SSLContext.setVerify`.
- OpenSSL 4.1 documents effective default depth 100. OpenSSL 4.1.1 source confirms raw parameter unset sentinel `-1`, default table depth 100, and application of that table in `X509_STORE_CTX_init()`. Ckarta preserves the existing effective default and caps explicit values at 100; no upstream code was copied.
- NGINX TLS advisory history remains a regression prompt for keeping early data disabled and, before production SNI/mTLS integration, binding SNI, certificate/client-auth policy and effective HTTP authority. Ckarta now has standalone required client-certificate verification but no SNI-driven virtual-host selection or production listener policy; no advisory exposure/equivalence is inferred.
- No HTTP parser/framing or Java/JNI/JVM code changed. RFC 9112 review and OpenJDK/HotSpot source tracing were not applicable.

## Limits

- This configures the depth of mTLS client-certificate path verification in the standalone TLS engine; it does not establish a client application identity or authorization principal.
- CRL is opt-in and loaded only at context initialization; CRL reload/rotation and OCSP remain pending.
- Client reference-identity, server SAN/name, SNI certificate policy, HTTP authority binding, certificate-to-principal mapping and production listener/request-dispatch integration remain pending.
- Test certificates and keys under `tests/tls/fixtures/` are not deployment credentials.
- Remote GitHub content cannot reveal uncommitted changes in the user's local checkout.
