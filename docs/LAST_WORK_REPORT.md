# Last work report

## Slice

Implemented standalone listener-scoped TLS ClientHello SNI selection over the prepared multi-host context set, including set-level session/configuration lifetime pinning and per-host verification-policy transfer. Production listener startup remains disabled.

## Baseline and startup

- Executed WORKING_RULES MANDATORY STARTUP in order: root rules, WORK_PROMPT, DOCUMENT_MAP, WORK_STATE, live branch/HEAD/tree/branches/PR/CI, task-routed canonical owners, sanitizer/compile logs, and relevant source/tests/build/style/evidence rules.
- Branch: `UCRT64-dev`; pre-change HEAD: `36dc0eceb403b383fa5cdf7de0b90c5b3396beab`. Recursive Git tree was read successfully (`truncated=false`); no open PRs.
- The supplied `log/git.log` contains the local branch/status/tree and whitespace diff. It records `core.filemode=false`; the 185-file working-tree diff collapses to only `log/git.log` under `--ignore-space-at-eol`, indicating the reported tracked-file modifications are line-ending/trailing-whitespace effects rather than content changes. The user confirms the local clone matches the remote. No local files were overwritten.
- Baseline HEAD passed exact-head workflow #1451 / ID 53127485369: UCRT64/OpenJDK 21 environment verification, Debug build/test, Release and clean; CLANG64 ASan/UBSan (24 native C + one JNI integration, tests=25). This is pre-change baseline evidence only.

## Source and test changes

- `c/tls/ck_tls_engine.h/.c`: added owner-aware session construction, retained original reservation separately from selected host, safe owner release after SSL/BIO retirement, and an explicit selected-host context switch. The selected SSL context's verification parameters, verify mode, non-NULL verify callback, depth and SSL options are applied on the connection.
- `c/tls/ck_tls_context_set.h/.c`: copied fixed-size listener/vhost routing records into set-owned immutable storage; allocated stable per-listener ClientHello callback arguments; installed the early callback on each host SSL_CTX; added exact listener-scoped SNI lookup and absent-SNI default selection; malformed/unknown supplied SNI is fatal. Set-level admission/retirement pins all contexts, route records and callback arguments; direct destroy/session construction through a set-owned server is rejected.
- `tests/tls/ck_tls_engine_test.c`: extended the existing TLS engine executable with no-SNI TLS 1.2 default, case-insensitive exact SNI lookup, per-host mTLS CA/CRL/depth, valid TLS 1.2/1.3 client certificates, one-byte fragmented TLS 1.3 input, revoked-certificate rejection, unknown-SNI fatal rejection, listener-scope isolation and set-destroy pin tests.
- `tests/tls/ck_tls_context_set_test.c`: asserts set-owned contexts cannot be directly destroyed or used to create a low-level session; the listener-scoped constructor is required.
- `scripts/build.sh` and `scripts/build-clang64-sanitizers.sh`: link `ck_tls_context_set.c` and `ck_config.c` into the existing tls-engine test executable. The executable count remains unchanged (24 native C plus one JNI integration).

## Research and documents

- Implemented RFC 6066 §3's SNI wire constraints and hostname representation. Ckarta's explicit policy is fatal rejection for unknown supplied SNI; only an absent extension selects the listener default.
- Applied OpenSSL 4.1's selected SSL_CTX verification-parameter, callback, depth, options, trust-store and acceptable-CA-list behavior. The callback parser uses the project's current ASCII DNS validator; it does not perform or fully validate IDNA/Punycode conversion.
- Bounded source review: NGINX 1.30.4's stream SNI selector explicitly transfers verify/callback/depth/options; Tomcat 11.0.25 lowercases SSL host names and separates endpoint bind/start/stop/destroy with bind cleanup. Full source links/evidence are in REFERENCE_SOURCES.md.
- Updated STARTUP_CONFIGURATION_RESEARCH.md, SECURITY_BASELINE.md, REFERENCE_SOURCES.md, BUILD_SYSTEM.md, WORK_STATE.md and WORK_LOG.md. DOCUMENT_MAP.md remains unchanged because the same canonical owners and task routing remain valid.

## Verification boundary and remaining gates

- Exact-head workflow for this new source/test commit is pending at this handoff; do not infer success from baseline workflow #1451.
- The checked-in manual `log/sanitizer.log` remains an older local CLANG64 run (23 native C plus one JNI executable), not evidence for the new SNI tests. No local MSYS2 UCRT64/CLANG64 run, fuzz campaign, TSan, Servlet 6.1 TCK or benchmark is claimed.
- Production `main()` still fails closed. Remaining work: create TLS sessions for accepted listener connections; bind the selected TLS host to HTTP `effective_authority`/`authority_source` before routing/Servlet security; complete stage-aware process/listener startup rollback; keep resumption disabled until host-bound session identity is designed.

