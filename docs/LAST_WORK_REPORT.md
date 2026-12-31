# Ckarta TLS fixture repair report — 2026-12-31

## Branch and baseline

- Branch: `UCRT64-dev`.
- Starting HEAD: `6061272ba58fe30dc7730172d753a4445ff33805`.
- New source/test fixture commit: `12375792b0bdd751e6cdf21ce4d75fa6271e21dc`.
- The live branch and tree were checked; no open pull requests were returned. The active workflow is Windows 2022 + MSYS2 UCRT64 + Windows JDK 21.

## Root cause

- The TLS initializer calls `SSL_CTX_use_certificate_chain_file()` before `SSL_CTX_use_PrivateKey_file()` and `SSL_CTX_check_private_key()`.
- The certificate fixture in commit `6061272` still failed X.509 ASN.1 parsing under OpenSSL 3.5.5. Therefore the test could fail during certificate loading before exercising the mismatched-key path.
- This is a test-fixture defect. OpenSSL DLL staging, PE import audit and test executable compilation were already past their respective stages in the preceding Windows run; those successes do not establish TLS functional correctness.

## Change

- Replaced only `tests/tls/fixtures/server-cert.pem`.
- The replacement is a parseable self-signed ECDSA P-256 localhost certificate with SAN `DNS:localhost`.
- Kept `server-key.pem`, `mismatch-key.pem`, `encrypted-key.pem`, the TLS engine and the test logic unchanged. The diagnostic improvement from commit `6061272` remains in place.
- The certificate public-key DER SHA-256 equals the unchanged server key's public-key DER SHA-256.

## Verification and limits

- Host OpenSSL 3.5.5 parsed the certificate successfully.
- A small C probe using `SSL_CTX_use_certificate_chain_file()`, `SSL_CTX_use_PrivateKey_file()` and `SSL_CTX_check_private_key()` accepted the matching pair and rejected the mismatched key with OpenSSL's `key values mismatch` error.
- These are host-side OpenSSL checks only; they are not a Windows/UCRT64 build or TLS component test.
- Windows UCRT64 Actions run [#1307 / ID 52875328423](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/52875328423), for exact source/test commit `12375792b0bdd751e6cdf21ce4d75fa6271e21dc`, was still in progress at report creation. No target-platform pass is claimed. The preceding #1304 and #1306 failures remain failed evidence.

## Next work

1. Read back the completed run #1307 and require matching `head_sha`, Debug test, Release build and Clean success before marking the fixture slice verified.
2. Then continue the TLS security implementation from SECURITY_BASELINE §8: define and implement the certificate validity, trust/revocation, reference-identity, SNI/Host and mTLS policy gates before any production authenticated TLS path is enabled.
3. Keep TLS listener/IOCP/`main()` integration separate; the current engine remains a standalone BIO-pair component.
