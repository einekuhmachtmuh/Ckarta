# Last work report

## Slice

Implemented standalone listener-scoped TLS ClientHello SNI selection over the prepared multi-host context set, including set-level session/configuration lifetime pinning and per-host verification-policy transfer. Production listener startup remains disabled.

## Baseline and startup

- Executed WORKING_RULES MANDATORY STARTUP in order: root rules, WORK_PROMPT, DOCUMENT_MAP, WORK_STATE, live branch/HEAD/tree/branches/PR/CI, task-routed canonical owners, sanitizer/compile logs, and relevant source/tests/build/style/evidence rules.
- Branch: `UCRT64-dev`; pre-change HEAD: `36dc0eceb403b383fa5cdf7de0b90c5b3396beab`. Recursive Git tree was read successfully (`truncated=false`); no open PRs.
- The supplied `log/git.log` records the local branch/status/tree and whitespace diff. It records `core.filemode=false`; the 185-file working-tree diff collapses to only `log/git.log` under `--ignore-space-at-eol`, indicating the reported tracked-file modifications are line-ending/trailing-whitespace effects rather than substantive content changes. The user confirms the local clone matches the remote. No local files were overwritten.
- Pre-slice HEAD passed workflow #1451 / ID 53127485369; this is baseline evidence only.

## Source and test changes

- `c/tls/ck_tls_engine.h/.c`: added owner-aware session construction, retained the original server reservation separately from the selected host, released the set owner only after SSL/BIO retirement, and added explicit selected-host context switching. After SSL_CTX selection the connection receives the selected verification parameters, verify mode, stable non-NULL verify callback, depth and SSL options.
- `c/tls/ck_tls_context_set.h/.c`: copied fixed-size listener/vhost routing records into set-owned storage; allocated stable per-listener ClientHello callback arguments; installed the early callback on every host SSL_CTX; added exact listener-scoped SNI lookup and absent-SNI default selection; malformed/unknown supplied SNI is fatal. Set-level admission/retirement pins all contexts, route records and callback arguments; direct destroy/session construction through a set-owned server is rejected.
- `tests/tls/ck_tls_engine_test.c`: extended the existing TLS engine executable with no-SNI TLS 1.2 default, case-insensitive exact SNI lookup, per-host mTLS CA/CRL/depth, valid TLS 1.2/1.3 client certificates, one-byte fragmented TLS 1.3 input, revoked-certificate rejection, unknown-SNI fatal rejection, listener-scope isolation and set-pin/destroy tests.
- `tests/tls/ck_tls_context_set_test.c`: asserts set-owned contexts cannot be directly destroyed or used to create a low-level session; the listener-scoped constructor is required.
- `scripts/build.sh` and `scripts/build-clang64-sanitizers.sh`: link `ck_tls_context_set.c` and `ck_config.c` into the existing tls-engine test executable. The executable count remains 24 native C plus one JNI integration.

## Research and documents

- Implemented RFC 6066 §3 SNI wire constraints and hostname representation. Ckarta explicitly rejects supplied unknown SNI with a fatal alert; only an absent extension selects the listener default.
- Applied OpenSSL 4.1 selected SSL_CTX verification-parameter, callback, depth, options, trust-store and acceptable-CA-list behavior. The parser uses the existing ASCII DNS validator; it does not perform or fully validate IDNA/Punycode conversion.
- Bounded reference review: NGINX 1.30.4's stream SNI selector explicitly transfers verify/callback/depth/options; Tomcat 11.0.25 lowercases SSL host names and separates endpoint bind/start/stop/destroy with bind cleanup. Evidence and source paths are recorded in `REFERENCE_SOURCES.md`.
- Updated STARTUP_CONFIGURATION_RESEARCH.md, SECURITY_BASELINE.md, REFERENCE_SOURCES.md, BUILD_SYSTEM.md, WORK_STATE.md and WORK_LOG.md. DOCUMENT_MAP.md remains unchanged because canonical owners and task routing did not change.

## Verification

- Exact-head source/test commit `69e51360405532a0f83b55a979caec81c830e7e3` passed workflow #1452 / ID 53128778803.
- UCRT64/OpenJDK 21 job passed environment verification, Debug build/test, Release build, clean and post-job cleanup. Its log includes `CKARTA_TLS_SNI_SELECTION_POLICY_OK`, `CKARTA_TLS_ENGINE_TEST_OK`, `CKARTA_TLS_CONTEXT_SET_TEST_OK` and two `CKARTA_BUILD_OK` markers.
- CLANG64 job passed environment/toolchain verification, ASan/UBSan and post-job cleanup. It executed 24 standalone native C tests plus one JNI integration executable (tests=25), including the new SNI test; its log includes `CKARTA_CLANG64_ASAN_UBSAN_OK`.
- The checked-in manual `log/sanitizer.log` remains an older local CLANG64 run (23 native C plus one JNI executable), not evidence for this new slice. No local MSYS2 UCRT64/CLANG64 run, fuzz campaign, TSan, Servlet 6.1 TCK or benchmark is claimed.

## Remaining gates

1. Create TLS sessions for accepted listener connections and bind the selected TLS host identity to HTTP `effective_authority`/`authority_source` before request routing and Servlet security.
2. Complete stage-aware production listener/process startup and reverse rollback; keep production listener admission blocked until the TLS-host/HTTP-authority binding is tested.
3. Keep session resumption/tickets disabled until a host-bound resumed-session identity/policy is designed and tested.
4. Complete OCSP/CRL refresh policy, certificate-to-principal mapping, key-file ACL/renewal, production HTTP dispatch, Servlet 6.1 TCK, fuzz/resource-exhaustion, Windows concurrency diagnostics, isolated-PATH/clean-machine deployment and reproducible UCRT64 benchmarks.
