# Latest Work Report — 2027-01-02

## Scope and baseline

Investigated and corrected the failing managed TLS request-sequence exhaustion regression on UCRT64-dev.

Task-start HEAD: 514ba669db8903048a9cd58d7f9e56c702f5242a. Recursive tree: 292 entries, not truncated. Branch scan returned only UCRT64-dev; no PR targeted the branch. Current GitHub Actions workflow #1569 / ID 53287229923 failed in both UCRT64/OpenJDK 21 and CLANG64 ASan/UBSan at tests/net/ck_iocp_tls_transport_test.c:1889. The jobs had compiled and reached scenario 19; this was a runtime test assertion, not a compiler/linker error.

## Root cause and correction

The scenario 19 C string used double-escaped CRLF source (\\\\r\\\\n), which sends literal backslash/r/n characters rather than HTTP CRLF. Consequently the HTTP parser did not complete the request headers and never reached the UINT64_MAX sequence guard. The test also advanced the parser immediately after SSL_write(), without synchronizing on server-side TLS plaintext availability.

Changed the fixture to valid C \\r\\n escapes and used the existing wait_for_managed_tls_plaintext() helper to wait for the full request length in the decrypted TLS ring before calling next_event_wait(). Corrected the success marker newline. No production source behavior or request identity contract changed.

## Documentation

Updated HTTP_RESPONSE_STATE.md, BUILD_SYSTEM.md, WORK_STATE.md and appended WORK_LOG.md. DOCUMENT_MAP.md remains unchanged because canonical ownership/routing did not change.

## Verification and limits

- Source-level diagnosis: verified against the exact failing test source, ingress header-complete/authority/sequence event path and complete workflow #1569 job logs.
- Corrected source/doc commit: exact-head UCRT64/OpenJDK 21 and CLANG64 ASan/UBSan: PENDING.
- Local MSYS2/UCRT64 build/test: NOT RUN; the GitHub connector does not expose a local checkout or shell.
- Existing repository log/compile.log and log/sanitizer.log were read as historical/manual evidence but do not verify this correction. log/debug.log is absent. No log was modified with unobserved output.

## Next implementation slice

After the corrected exact-head CI passes, continue the already-planned caller-serialized request-bound TLS HTTP response owner in HTTP_RESPONSE_STATE.md and WORK_STATE.md: bind a RUNNING request by identity tuple, connection generation and ingress sequence; serialize into bounded immutable owner storage; drive WANT retries; retain storage through the matching outbound fence; release that exact fence; then call managed response_drained() exactly once. Keep production listener admission disabled and retain the unresolved RFC 9112 staged TCP close/read-drain gate.
