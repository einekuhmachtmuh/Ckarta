# Last work report

## Slice completed

Prepared a transactional TLS context set for the bounded listener/virtual-host configuration. This slice does not implement SNI selection or production listener startup.

## Baseline and mandatory startup

- Completed WORKING_RULES MANDATORY STARTUP in order: root rules, WORK_PROMPT.txt, DOCUMENT_MAP.md, WORK_STATE.md, live branch/HEAD/tree/branches/PR/CI, task-routed canonical owners, log/sanitizer.log, current configuration/TLS/main/test/build source and applicable naming/Markdown/evidence rules.
- Branch: UCRT64-dev. Pre-slice HEAD: e35fbace1765e8bc2a8395249e9d344f491e4488. No open PRs. The GitHub connector exposed committed remote files only; local working-tree status was unavailable.
- Exact-head workflow #1446 / ID 53116109437 passed both Windows jobs. UCRT64/OpenJDK 21 passed environment/JDK verification, Debug build/test, Release build and clean. CLANG64 ASan/UBSan executed 24 standalone native C tests plus one JNI integration executable (tests=25), including tls-context-set. No local MSYS2 run is claimed.
- Documentation-only commit 6eecb816f9b29fc55235834171541b5c5503a01d then passed both jobs in workflow #1447 / ID 53116507779; no source/test files changed in that commit.

## Source changes

- c/config/ck_config.h and c/config/ck_config.c: exposed shared cross-field ck_config_validate() for the TLS preparation owner.
- c/tls/ck_tls_engine.h and c/tls/ck_tls_engine.c: added bounded multi-DNS-ID local leaf preflight; every configured DNS name is checked independently against SAN dNSName, while the existing single-name API remains compatible.
- c/tls/ck_tls_context_set.h/.c: added one SSL_CTX-backed server context per virtual host; each default host is checked against its listener endpoint's SAN iPAddress; per-host client-auth/CA/CRL/depth is prepared; partial initialization rolls back in reverse order; destroy returns busy and can be retried while a contained server has an active session.
- c/core/main.c: listener/vhost -t/-T now prepare/destroy the context set. Normal production invocation still fails closed after preparation and before JVM/Winsock/socket/listener startup.
- tests/tls/ck_tls_context_set_test.c, tests/config/*.conf, tests/config_load_test.c and scripts/build.sh: cover all-name SAN validation (the second name fails while the first matches), IPv4/IPv6 default IP SANs, per-host mTLS policy, reverse rollback, retryable destruction, -t/-T and key redaction, and production fail-closed behavior.
- scripts/build-clang64-sanitizers.sh: added tls-context-set to the instrumented test suite; the CLANG64 workflow now reports 24 standalone native C tests plus one JNI integration executable (tests=25).

## Research and documentation

- Pinned OpenSSL 4.1.1 source tag to commit e6d19b7ea82019f3b12f1dc6c291e4d7bda36e39. SSL_set_SSL_CTX() alone does not apply per-SSL verify mode/callback/depth; SSL_set_verify() with NULL does not clear an existing callback. The ClientHello callback runs before server-version selection and built-in SNI parsing. TLS 1.2 SNI is session-associated; TLS 1.3 uses handshake SNI.
- Recorded the source trace and next SNI design in REFERENCE_SOURCES.md and STARTUP_CONFIGURATION_RESEARCH.md. Updated STARTUP_STATE_MACHINE.md, SECURITY_BASELINE.md, CORE_CONFIGURATION_CANDIDATES.md, BUILD_SYSTEM.md, WORK_STATE.md and WORK_LOG.md.
- DOCUMENT_MAP.md remains unchanged because no canonical owner or task-routing responsibility changed.

## Remaining gates

1. Implement ClientHello SNI selection: strict bounded raw extension parsing, listener-scoped exact lookup, absent-SNI default, fatal unknown-SNI, and explicit per-SSL verify mode/callback/depth.
2. Add set-level active-session/configuration lifetime pinning. The current per-server session reservation is insufficient once an SSL_CTX can be switched to a different host.
3. Keep session resumption/tickets disabled until host-bound session policy is implemented; test TLS 1.2 and TLS 1.3.
4. Test two hosts with different client-auth policies on immediate and asynchronous handshake paths.
5. Only then implement production listener/process ownership, stage-aware partial-startup rollback, HTTP effective-authority binding and Servlet dispatch integration.

The production executable is not a production Web server. No SNI selection, HTTP authority binding, listener admission, Servlet TCK, fuzz/TSan campaign or benchmark is claimed.
