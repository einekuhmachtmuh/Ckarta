# Last Work Report

## Slice

Add end-to-end regression coverage for the configured mTLS client-certificate verification depth, using a client certificate chain with one intermediate CA. Also correct the existing TLS depth test's success-marker newline.

## Baseline

- Branch: `UCRT64-dev`
- Baseline HEAD: `c27f8b761edfc06bb7b2775771174bdca622a0b8`
- Baseline exact-head Windows UCRT64 workflow: #1366 / ID 52965853219, success (UCRT64/JDK 21 environment verification, Debug build/test, Release build, clean and post-job cleanup).
- No open PR was found for `UCRT64-dev`. GitHub exposes the remote branch state only; the user's local working-tree contents cannot be inspected from this session.

## Changes

- Added test-only root CA, intermediate CA, client leaf chain and leaf private key under `tests/tls/fixtures/`.
- Added a TLS 1.3 memory-BIO handshake test which sends the leaf plus one intermediate. Configured depth 0 must fail with `X509_V_ERR_CERT_CHAIN_TOO_LONG`; depth 1 must succeed with `X509_V_OK`.
- Fixed the `CKARTA_TLS_CLIENT_CERT_VERIFY_DEPTH_OK` output marker to use a real C newline escape, preventing its text from being merged with the following CRL marker.
- Updated the fixture README, `BUILD_SYSTEM.md`, `SECURITY_BASELINE.md`, `WORK_STATE.md` and `WORK_LOG.md`. `DOCUMENT_MAP.md` is unchanged because the existing canonical owners and routing are unchanged.

## Security and upstream review

- Nginx 1.30.4 pinned `ngx_http_ssl_module.c` declares `ssl_verify_depth` separately from `ssl_verify_client` and passes the setting to the client-chain verification setup; `ngx_event_openssl.c` applies the depth with `SSL_CTX_set_verify_depth()`.
- Tomcat 11.0.25 pinned `SSLHostConfig.java` stores the certificate-chain depth and explicit-configured flag separately; `OpenSSLContext.java` passes it to `SSLContext.setVerify()`.
- The implementation policy is unchanged: no explicit depth setting preserves OpenSSL's default; explicit depth remains restricted to required client authentication and 0–100 intermediate CA certificates. No upstream code was copied.
- No HTTP parser/framing or Java/JNI/JVM behavior changed. RFC 9112 review and OpenJDK/HotSpot tracing were not applicable. The existing Nginx TLS advisory review remains a security regression prompt only; no Ckarta exposure or equivalence is inferred.

## Verification

- OpenSSL CLI 3.5.5 fixture preflight: the generated test chain failed at depth 0 with `error 22` (certificate chain too long) and succeeded at depth 1. This checks fixture topology only; it is not a Ckarta engine or product-platform test.
- Exact-head Windows UCRT64 workflow for the new source/test commit: PENDING.
- No local MSYS2 UCRT64 build/test, sanitizer, fuzz campaign, or Servlet TCK is claimed.

## Next action

Check the exact-head UCRT64 workflow for the source/test commit. If it fails, preserve the full job log, identify the first failing stage and correct the actual cause before marking this slice verified.
