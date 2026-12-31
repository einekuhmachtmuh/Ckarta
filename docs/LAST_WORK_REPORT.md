# Last Work Report

## Slice

Add opt-in required TLS client-certificate verification to the standalone OpenSSL server-session engine and its startup configuration.

## Baseline and commits

- Branch: `UCRT64-dev`
- Parent before slice: `70955964e4a8915fbcb1dbeb8164e67b3bb446f7`
- Code/test commit: `f4ff07c9a378d666876fe9c43fad076572089173`
- Exact-head Windows UCRT64 Actions run [#1351 / ID 52939185478](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/52939185478): success.

## Implementation

- Added `tls_client_auth "none"|"required"`; mode defaults to `none`.
- Added `tls_client_ca`, accepted only when mode is `required`. Required mode rejects an absent CA path; a CA path supplied under mode `none` is rejected.
- Extended transactional config ownership, clone, rollback and destroy for the client CA path and auth state. `-T` reports the mode and CA path but continues to redact the server private-key path.
- Added `ck_tls_server_init_with_options()`; existing `ck_tls_server_init()` remains a compatibility wrapper that selects no client auth.
- Required mode configures the trust store with `SSL_CTX_load_verify_locations()`, separately loads the acceptable issuer-name list with `SSL_load_client_CA_file()` / `SSL_CTX_set_client_CA_list()`, and enables `SSL_VERIFY_PEER | SSL_VERIFY_FAIL_IF_NO_PEER_CERT`.
- The TLS engine requires a peer certificate object and `SSL_get_verify_result() == X509_V_OK` before reporting handshake completion.
- Added test-only client CA, trusted identity and untrusted identity fixtures; added positive/negative handshake and config cross-field rollback tests. Build-generated product smoke config explicitly selects `none`.

## Verification

Exact-head Windows UCRT64/JDK 21 workflow #1351 passed:
- UCRT64/JDK 21 environment verification.
- Debug build and native/Java test suite.
- Release build.
- Generated build cleanup and post-job cleanup.

The job log contains exactly one each of:
- `CKARTA_TLS_CLIENT_CERT_AUTH_REQUIRED_OK`
- `CKARTA_CONFIG_LOAD_TRANSACTION_OK`
- `CKARTA_TLS_CONFIG_FAIL_CLOSED_OK`
- `CKARTA_TLS_CONFIGURATION_OK`
- `CKARTA_BUILD_OK mode=debug`
- `CKARTA_BUILD_OK mode=release`

The mTLS test exercises a trusted client cert (success), no client cert (rejected), and an untrusted client chain (rejected). Separate option tests reject required mode without a CA and a CA path when client auth is disabled. Local OpenSSL CLI validation also confirmed the fixture chain outcomes; this is supplementary to, not a replacement for, the Windows CI.

No local MSYS2 UCRT64 build was run in this environment. The exact-head Windows workflow is the source/test verification evidence.

## Security and upstream review

- Bounded review of Nginx 1.30.4 and Tomcat 11.0.25 distinguished verification mode, trust anchors, acceptable CA names and revocation inputs.
- OpenSSL 4.1 official API docs were checked for verification flags, trusted locations and acceptable CA name loading. Ckarta loads trust anchors separately from the client CA name list.
- No upstream source was copied.
- No HTTP parser/framing changes were made; RFC 9112 review was not applicable. No Java/JNI/JVM changes were made; no OpenJDK source trace was applicable.

## Explicit limits

- No CRL/OCSP revocation checking or explicit verification-depth policy.
- No client certificate to application-principal mapping or authorization.
- No client reference-identity, SNI certificate-policy or HTTP Host/authority binding.
- No production listener, request dispatch or production TLS transport integration. This slice configures and tests a standalone server-session engine only.
- Test PEM keys are test-only and must not be used for deployment.
- The remote repository does not reveal any uncommitted files or changes in the user's local checkout.
