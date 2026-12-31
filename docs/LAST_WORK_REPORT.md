# Last Work Report

## Slice

Add an end-to-end regression for configured mTLS client-certificate verification depth using a leaf certificate and one intermediate CA. Correct the existing depth-test success-marker newline.

## Baseline and implementation

- Branch: `UCRT64-dev`
- Baseline HEAD: `c27f8b761edfc06bb7b2775771174bdca622a0b8`
- Source/test commit: `94d75484fe0ca2076c2968cc2581e6c565b37556`
- Added a separate test-only root CA, intermediate CA, client leaf chain and leaf private key under `tests/tls/fixtures/`.
- Added a TLS 1.3 memory-BIO handshake regression. The server trusts the root and receives the client leaf plus intermediate: explicit depth 0 must fail with `X509_V_ERR_CERT_CHAIN_TOO_LONG`; depth 1 must complete with `X509_V_OK`.
- Corrected the depth-test marker from a literal backslash-plus-`n` output to a C newline escape. The depth and CRL markers are now separate output lines.
- Updated the fixture README, `BUILD_SYSTEM.md`, `SECURITY_BASELINE.md`, `WORK_STATE.md` and `WORK_LOG.md`. `DOCUMENT_MAP.md` is unchanged because canonical ownership and document routing did not change.

## Verification

- Exact-head Windows x64 MSYS2 UCRT64/OpenSSL 4.1.1 + OpenJDK 21 Actions run #1367 / ID 52966821322 passed on the source/test commit `94d75484fe0ca2076c2968cc2581e6c565b37556`.
- All workflow stages passed: UCRT64/JDK 21 environment verification, Debug build/test, Release build, generated-build cleanup and post-job cleanup.
- The job log contains exactly one each of `CKARTA_TLS_CLIENT_CERT_VERIFY_DEPTH_OK`, `CKARTA_TLS_CLIENT_CERT_CHAIN_DEPTH_OK`, `CKARTA_TLS_CLIENT_CERT_CRL_CHECK_OK`, `CKARTA_TLS_ENGINE_TEST_OK`, Debug `CKARTA_BUILD_OK` and Release `CKARTA_BUILD_OK`. The fixed depth marker is on its own line.
- OpenSSL CLI 3.5.5 fixture preflight: depth 0 rejected the chain with error 22; depth 1 accepted it. A separate OpenSSL 3.5.5 memory-BIO handshake probe returned server-side verify result 22 and failure at depth 0, and completed both peers with verify result 0 at depth 1. These are independent OpenSSL probes, not substitutes for the Ckarta UCRT64 workflow.
- No local MSYS2 UCRT64 build/test, sanitizer, fuzz campaign or Servlet TCK is claimed. The tracked branch contains `log/compile.log`; no `log/debug.log` is present. The local checkout's uncommitted state cannot be observed through GitHub.

## Security and upstream review

- Nginx 1.30.4 pinned `ngx_http_ssl_module.c` declares `ssl_verify_depth` separately from `ssl_verify_client` and passes the setting to client-chain verification; `ngx_event_openssl.c` applies it with `SSL_CTX_set_verify_depth()`.
- Tomcat 11.0.25 pinned `SSLHostConfig.java` stores certificate-chain depth and its explicit-configured flag separately; `OpenSSLContext.java` passes the depth to `SSLContext.setVerify()`.
- The existing policy remains unchanged: unset depth preserves OpenSSL's effective default of 100; explicit depth is permitted only with required client authentication and stays in the 0–100 range. No upstream code was copied.
- No HTTP parser/framing or Java/JNI/JVM behavior changed. RFC 9112 review and OpenJDK/HotSpot tracing were not applicable. Nginx TLS advisory history remains a regression prompt only; no Ckarta exposure/equivalence is inferred.

## Limits and next work

- This test verifies path-depth enforcement in the standalone TLS engine only. It does not establish an application principal or production request identity.
- Production listener/startup ownership, SNI certificate/client-auth selection and HTTP authority binding, client/server reference-identity policy, certificate-to-principal mapping, OCSP, CRL refresh/reload, network/JVM shutdown integration, HTTP-to-Servlet dispatch and Servlet 6.1 TCK remain open gates.
- No open PR was found for `UCRT64-dev` during startup. `DOCUMENT_MAP.md` needs no update for this slice because ownership boundaries did not move.

## Next action

The verification-depth regression is complete. The next slice must be selected from the remaining production TLS integration gates after re-reading their canonical owners and current callers; do not infer production integration from this component-test success.
