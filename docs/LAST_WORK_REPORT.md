# Ckarta rule-integration report — C network security requirements — 2026-12-31

## Branch and baseline

- Branch: `UCRT64-dev`.
- Starting HEAD: `6d01f99da5faddc19b4db59429e87a0ed3ef7994`.
- Re-read root `WORKING_RULES`, `docs/WORK_PROMPT.txt`, `docs/DOCUMENT_MAP.md`, `docs/WORK_STATE.md`, and the owning security, C-language, thread-model and evidence documents.

## Assessment and ownership

- Root `WORKING_RULES` remains the concise session entry point; these five requests are lasting domain-specific security/C-language requirements, so no root workflow rule was duplicated there.
- `docs/SECURITY_BASELINE.md` owns format-string, semantic protocol validation, composite protocol state, shared-state check/use security, and TLS peer-certificate verification requirements.
- `docs/rules/PROJECT_CONTRACTS.md` owns C11/UCRT signal-handler language/runtime semantics.
- Existing detailed check/use and interleaving guidance remains owned by `docs/THREAD_MODEL.md` §71; SECURITY_BASELINE cross-references it rather than copying the checklist.
- `docs/REFERENCE_SOURCES.md` records the academic paper and official ISO C11 draft, UCRT and OpenSSL sources. `docs/DOCUMENT_MAP.md` reflects the updated owner and task routes.

## Rules added

1. Network-reachable printf-style/logging format arguments must be source-level literals (or literal-expanding macros); `%n` is prohibited by default. CWE-134 is identified.
2. Decoded protocol messages must pass cross-field and state-dependent semantic validation independently of structural length/overflow checks. CWE-20 is identified only as a broad category with MITRE's mapping-disposition warning.
3. Composite protocols must define/test explicit combined state transitions. The Beurdouche et al. 2015 IEEE S&P paper directly supports the TLS case; extending the rule to SCTP/HTTP/2 is labelled Ckarta policy.
4. Cross-thread connection/session/configuration state and counters require synchronization across the whole check/use transition; C/CRT signal handlers are limited to a `volatile sig_atomic_t` notification assignment and return. CWE-362, CWE-367 and CWE-479 are identified.
5. TLS peer authentication must check trust chain, validity time, revocation, expected DNS/IP identity, verification result and required credential presence; handshake completion or SNI alone is not proof. Status is PENDING, and production identity-bearing/secure-transport paths are BLOCKED. CWE-295 and CWE-296–299 are identified.

## Verification and limits

- Documentation edits only. No source files were changed, and no code audit or test was performed to establish implementation compliance with these new rules.
- Source metadata and official URLs were checked before citation. The peer-reviewed conference paper is the 2015 IEEE Symposium on Security and Privacy paper, DOI 10.1109/SP.2015.39.
- Windows UCRT64 run #1304 for the previous TLS engine commit failed in Debug Build and test at `tests/tls/ck_tls_engine_test.c:165` because the mismatched-key diagnostic assertion did not match the emitted (unlogged) diagnostic. The actual diagnostic and root cause remain UNKNOWN; Release/Clean were skipped. This is recorded in WORK_STATE §34 and must not be described as a passing TLS test.

## Next verification work

1. Audit all network-reachable format-string call sites and wrapper dataflow; ensure `%n` is absent or explicitly reviewed.
2. Audit cross-thread connection/session/configuration/counter check-use sites against THREAD_MODEL §71, and enumerate any C/CRT signal handler or Win32 console-control callback.
3. Review each implemented parser/decoder and protocol transition path for cross-field and composite-state semantic gaps; add negative regression tests for invalid combined sequences.
4. Implement certificate trust/validity/revocation/reference-identity verification before enabling TLS authenticated routes; add absent, expired, untrusted-chain, revoked, hostname-mismatch and optional/required client-certificate tests.
5. Independently inspect the failure diagnostic in TLS test run #1304 and correct the assertion or implementation according to the actual error; then rerun exact-commit Windows UCRT64 Debug/Release/Clean gates.
