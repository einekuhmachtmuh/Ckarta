# Last Work Report

## Slice

Reject a local TLS server certificate that is not valid for the TLS server purpose.

## Baseline and implementation

- Branch: `UCRT64-dev`
- Baseline HEAD: `568863e51f513c047d94ce2c9654649e5e12b724`
- Added an explicit local-leaf check after certificate/key matching: `X509_check_purpose(..., X509_PURPOSE_SSL_SERVER, 0)` must return 1 before the server context is accepted.
- Added a negative TLS-engine regression that supplies the test-only client-auth-only certificate/key as local server credentials and requires initialization to fail with the server-purpose diagnostic. The existing server fixture remains the positive case.
- Added `CKARTA_TLS_SERVER_CERT_PURPOSE_OK` and updated the fixture README, `BUILD_SYSTEM.md`, `SECURITY_BASELINE.md`, `REFERENCE_SOURCES.md`, `WORK_STATE.md` and `WORK_LOG.md`. `DOCUMENT_MAP.md` is unchanged because canonical ownership and document routing did not change.

## Semantics and limits

- OpenSSL's `X509_check_purpose()` checks the leaf's `keyUsage`, `extendedKeyUsage` and `basicConstraints` against `X509_PURPOSE_SSL_SERVER`. It does not establish SAN/hostname validity, local chain trust, revocation, SNI selection, HTTP authority binding or client-certificate principal mapping.
- OpenSSL CLI 3.5.5 fixture preflight reports the client fixture as SSL-client-purpose Yes / SSL-server-purpose No, and the current server fixture as SSL-server-purpose Yes. This preflight verifies the test fixture semantics, not Ckarta's Windows UCRT64 product executable.
- Pinned Nginx 1.30.4 and Tomcat 11.0.25 reviews distinguish local certificate loading from client-certificate verification setup. No upstream code was copied.
- No HTTP or Java/JNI/JVM code changed; RFC 9112 review and OpenJDK/HotSpot tracing were not applicable.

## Verification

- Source/test commit `f185c6f3cba9ac92b0d78a2d6318271a6eb1d151` passed exact-head Windows x64 MSYS2 UCRT64/OpenSSL 4.1.1 + OpenJDK 21 Actions run [#1370 / ID 52970101032](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/52970101032). UCRT64/JDK environment verification, Debug build/test, Release build, generated-build cleanup and post-job cleanup all passed.
- The complete job log contains exactly one each of `CKARTA_TLS_SERVER_CERT_PURPOSE_OK`, `CKARTA_TLS_CLIENT_CERT_VERIFY_DEPTH_OK`, `CKARTA_TLS_CLIENT_CERT_CHAIN_DEPTH_OK`, `CKARTA_TLS_CLIENT_CERT_CRL_CHECK_OK`, `CKARTA_TLS_ENGINE_TEST_OK`, Debug `CKARTA_BUILD_OK` and Release `CKARTA_BUILD_OK`.
- The preceding HEAD `568863e51f513c047d94ce2c9654649e5e12b724` also passed workflow #1369 / ID 52968987353; that was the verified baseline, not the verification for this slice.
- No local MSYS2 UCRT64 user-machine build/test, sanitizer, fuzz campaign or Servlet TCK is claimed. The #1370 result verifies the standalone TLS engine and smoke build/test scope only.

## Next action

The exact-head source/test workflow is complete and recorded in `WORK_STATE.md` and `WORK_LOG.md`. Select the next production TLS integration gate only after re-reading its canonical owner and current callers; this component test does not imply production listener or request-identity integration.
