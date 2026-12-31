# Ckarta local TLS server-certificate validity check — 2026-12-31

## Branch and baseline

- Branch: `UCRT64-dev`.
- Starting HEAD: `10ecb78563fa544a0fb2a327b13f09367f82ed0a`.
- Implementation commit: `6b33dc8ad08a5db234efbd01822431981bc86794`.
- Final source/fixture commit: `feeb20e7966828480d1a2eea830070461b86e8b9`.
- The source/fixture commit is the current code acceptance target. No production listener/main/Servlet wiring was changed.

## Change

- `ck_tls_server_init()` now validates the configured local leaf certificate's validity interval after certificate/key matching and before publishing the server context. It uses OpenSSL 4.1 `X509_check_certificate_times()` and includes the OpenSSL verification error code and description in the diagnostic.
- Added expired and not-yet-valid test certificates, both using the existing test private key. The future fixture starts in 2099 so it does not become valid shortly after this commit.
- Added regression assertions that both certificate states fail initialization. Updated the fixture README.
- Updated SECURITY_BASELINE §8, WORK_STATE §34/§36, WORK_LOG and REFERENCE_SOURCES with the precise implementation boundary and verification limits. DOCUMENT_MAP ownership/routing did not change.

## Verification

- Host OpenSSL 3.5.5 parsed the new fixtures. `openssl verify` reported `certificate has expired` for the expired fixture and `certificate is not yet valid` for the 2099 fixture.
- The new API `X509_check_certificate_times()` was introduced in OpenSSL 4.0. The host OpenSSL 3.5.5 cannot compile or execute this source path; the selected UCRT64 package baseline is OpenSSL 4.1.1.
- Pinned Nginx 1.30.4 `ngx_ssl_certificate()` / `ngx_http_ssl_merge_srv_conf()` and Tomcat 11.0.25 `OpenSSLContext.init()` / `addCertificate()` were inspected. They separate local server credential loading from client-certificate trust/verification and revocation setup; this review informed the boundary, not a claim of implementation equivalence.
- Exact source/fixture commit `feeb20e7966828480d1a2eea830070461b86e8b9` Windows UCRT64 Actions run [#1310 / ID 52879846201](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/52879846201) was **PENDING** when this report was written. Run #1309 targets the superseded fixture and is not the final acceptance gate.
- No local MSYS2 UCRT64 build/test, sanitizer, fuzz, or production runtime test was run.

## Remaining blockers

This change checks only the configured server leaf's temporal validity. It does not validate peer trust chains, peer certificate time/revocation, DNS/IP SAN identity, SNI/HTTP Host binding, mTLS identity-to-principal mapping, or key-file ACL/renewal policy. The standalone BIO-pair engine still owns no SOCKET and is not integrated with Winsock/IOCP, listener configuration, production `main()`, HTTP dispatch or Servlet. SECURITY_BASELINE §8 remains PENDING/BLOCKED.

## Next step

1. Read back run #1310 and require exact `head_sha`, UCRT64 environment verification, Debug TLS regression, Release build, Clean and post-job success.
2. Continue the remaining TLS trust/identity policy as a separate gated slice before enabling authenticated production request dispatch.
