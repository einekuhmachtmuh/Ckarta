# Ckarta local TLS server-certificate validity check — 2026-12-31

## Branch and baseline

- Branch: `UCRT64-dev`.
- Starting HEAD before this slice: `10ecb78563fa544a0fb2a327b13f09367f82ed0a`.
- Implementation commit: `6b33dc8ad08a5db234efbd01822431981bc86794`.
- Future-fixture stabilization commit: `feeb20e7966828480d1a2eea830070461b86e8b9`.
- Corrected source/header commit: `1dcd4f36c2fe81eefe1f60bb5fa53d8f0b85d310`.
- Latest tested documentation commit: `3252f33a6d5a3e259af30e1d06ce08eb80139b9c`.
- No production listener/main/Servlet wiring was changed.

## Change

- `ck_tls_server_init()` validates the configured local leaf certificate's validity interval after certificate/key matching and before publishing the server context. It uses OpenSSL 4.1 `X509_check_certificate_times()` and includes the OpenSSL verification error code and description in the diagnostic.
- Added expired and not-yet-valid test certificates using the existing test private key. The future fixture starts in 2099 so it does not become valid shortly after this commit.
- Added regression assertions for both rejection paths and documented the behavior in the public `ck_tls_server_init()` header contract.
- Updated SECURITY_BASELINE §8, WORK_STATE §3/§5/§9/§13/§34/§36, WORKING_TREE, BUILD_SYSTEM, WORK_LOG and REFERENCE_SOURCES. DOCUMENT_MAP ownership/routing did not change.

## Verification

- Host OpenSSL 3.5.5 parsed the fixtures. `openssl verify` reported `certificate has expired` for the expired fixture and `certificate is not yet valid` for the 2099 fixture. This verifies fixture classifications, not the new OpenSSL 4 API call.
- `X509_check_certificate_times()` was introduced in OpenSSL 4.0. Host OpenSSL 3.5.5 cannot compile or execute this source path; the selected UCRT64 package baseline is 4.1.1.
- Pinned Nginx 1.30.4 `ngx_ssl_certificate()` / `ngx_http_ssl_merge_srv_conf()` and Tomcat 11.0.25 `OpenSSLContext.init()` / `addCertificate()` were inspected. They separate local server credential loading from client-certificate trust/verification and revocation setup; this review informed the boundary, not a claim of implementation equivalence.
- NGINX's official advisory index lists CVE-2026-132779 (TLS 1.3 early-data CPU use) and CVE-2026-120967 (SNI bypass with stream client-certificate validation); pinned Nginx 1.30.4 lies in both listed affected ranges. No Ckarta exposure is inferred because early data is disabled and client-certificate validation is not enabled. The resulting regression ideas are recorded in SECURITY_BASELINE §8 and REFERENCE_SOURCES. The F5 detail page for CVE-2026-120967 did not render; only the NGINX index and HTTPS configuration docs were relied on.
- Runs #1309–#1311 failed during Debug test-source compilation because the new `fprintf` diagnostic contained a raw newline, producing GCC's missing-terminating-quote error at `tests/tls/ck_tls_engine_test.c:177-178`. No TLS functional test, Release build or Clean ran in those jobs. The test literal was corrected in commit `1dcd4f36c2fe81eefe1f60bb5fa53d8f0b85d310`. The complete reconstructed compile argv, toolchain versions and stderr are preserved in WORK_LOG.
- Exact-commit Windows UCRT64 Actions run [#1312 / ID 52880096384](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/52880096384) passed with matching `head_sha`: UCRT64/JDK environment verification, Debug Build/test, Release build, Clean and every post-job cleanup step succeeded. The log contains `CKARTA_TLS_CERTIFICATE_VALIDATION_OK` and `CKARTA_TLS_ENGINE_TEST_OK`; TLS 1.2/1.3 round-trip, minimum protocol rejection, backpressure, ALPN rejection, malformed/truncated input, close_notify and abrupt EOF markers passed. Debug/Release PE import-closure and mitigation audits passed.
- Documentation commits `3d6f0908e31fb773b2cbc87ed3c4a9e38f2bdd3d`, `78721cee32e57df7e38a4660764ae22c9a756a98`, and `3252f33a6d5a3e259af30e1d06ce08eb80139b9c` passed exact-commit Windows UCRT64 Actions runs #1313, #1314 and #1315. All matched their `head_sha`; environment verification, Debug Build/test, Release build, Clean and post-job cleanup passed.
- This final citation-metadata/status-only documentation update will trigger a new exact-commit workflow. No source or test code changed after source acceptance run #1312.
- No local MSYS2 UCRT64 build/test, sanitizer, fuzz or production runtime test was run.

## Remaining blockers

This change checks only the configured server leaf's temporal validity. It does not validate peer trust chains, peer certificate time/revocation, DNS/IP SAN identity, SNI/HTTP Host binding, mTLS identity-to-principal mapping, or key-file ACL/renewal policy. The standalone BIO-pair engine still owns no SOCKET and is not integrated with Winsock/IOCP, listener configuration, production `main()`, HTTP dispatch or Servlet. SECURITY_BASELINE §8 remains PENDING/BLOCKED.

## Next step

1. Read back the exact-commit workflow triggered by this final documentation update; require matching `head_sha`, UCRT64 environment verification, Debug test, Release build, Clean and post-job success.
2. Continue with the IOCP-to-TLS transport adapter as the next bounded runtime slice, keeping authenticated identity/Servlet dispatch blocked until peer trust, revocation and identity-binding policy is implemented.
