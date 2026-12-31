# Last work report

## Slice

Optional local TLS server DNS-ID preflight on `UCRT64-dev`.

The startup directive `tls_server_dns_name` is optional. When configured, the local leaf certificate must match the supplied ASCII DNS name in its `subjectAltName:dNSName`. The check deliberately does not fall back to the subject CN. The configured value cannot be a wildcard or IP literal; certificate wildcards are evaluated by OpenSSL using complete-leftmost-label, one-label matching.

The implementation is a preflight of the one configured local leaf only. It does not establish issuer-chain trust, perform client-side reference-identity verification, select a certificate from SNI, validate an IP-ID, bind the result to HTTP Host/effective authority, or integrate TLS into the production listener.

## Implementation commits

- `6540a1783ee9c343993edc9da37a6809d04792f7` — add the directive, snapshot ownership, TLS wiring, tests and initial documentation.
- `f8cf8c374c5b36257d5562bcb9a5ba2f15bf2f20` — correct the test success marker's newline.
- `84da8d23cc6e3446fd858256f867d11c2f212e21` — replace deprecated `X509_check_host()` with the OpenSSL verification-parameter API required by the 4.1.1 warnings-as-errors toolchain.

## Verification

Exact-head UCRT64 CI passed.

Implementation commit `84da8d23cc6e3446fd858256f867d11c2f212e21` passed Windows x64 MSYS2 UCRT64 / OpenSSL 4.1.1 / OpenJDK 21 workflow [#1375](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/52976340603). Environment verification, Debug build/test, Release build and cleanup all passed. The workflow log contains one each of:

- `CKARTA_TLS_SERVER_DNS_NAME_PREFLIGHT_OK`
- `CKARTA_TLS_SERVER_DNS_NAME_CONFIG_OK`
- `CKARTA_TLS_ENGINE_TEST_OK`
- the existing client verification-depth, chain-depth and CRL markers

Debug and Release each emitted `CKARTA_BUILD_OK`.

A separate local OpenSSL 3.5.5 API probe compiled with deprecation warnings treated as errors and exercised SAN match/mismatch, CN-only rejection, full wildcard one-label match, multi-label wildcard rejection and partial wildcard rejection. This was not a local build of the Windows product.

## Files changed

Source/config/tests: `c/tls/ck_tls_policy.h`, `c/config/ck_config.[ch]`, `c/tls/ck_tls_engine.[ch]`, `c/core/main.c`, `tests/config_load_test.c`, `tests/tls/ck_tls_engine_test.c`, `scripts/build.sh`, `conf/ckarta.conf`, configuration regression fixtures and three public-certificate fixtures. The three new certificates reuse the existing test-only server key; no private-key fixture was added.

Canonical documentation: `SECURITY_BASELINE.md`, `STARTUP_CONFIGURATION_RESEARCH.md`, `DESIGN_DECISIONS.md`, `ARCHITECTURE.md`, `BUILD_SYSTEM.md`, `REFERENCE_SOURCES.md`, `CORE_CONFIGURATION_CANDIDATES.md`, `WORK_STATE.md`, and `WORK_LOG.md`. `DOCUMENT_MAP.md` remains unchanged because ownership was not reassigned.

## Remaining boundaries

Production listener startup, SNI certificate/client-auth policy selection, effective HTTP authority binding, complete configured-host coverage, IP-ID validation, client reference-identity policy, issuer-chain trust for the local certificate, CRL reload/OCSP, certificate-to-principal mapping and authorization remain separate gates. No sanitizer, fuzz campaign, Servlet 6.1 TCK, local UCRT64 run or production network integration is claimed.
