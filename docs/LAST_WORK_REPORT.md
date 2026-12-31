# Ckarta transactional configuration loading — 2026-12-31

## Scope

Implemented transactional loading for the existing C-owned startup configuration. A config file is now applied to a private staging copy and replaces the caller's current value only when the entire read/parse/handler/close sequence succeeds. No new public directive, TLS configuration, hot reload, runtime listener startup, network behavior, Java/JNI behavior or ABI was introduced.

## Mandatory startup and baseline

- Completed root WORKING_RULES MANDATORY STARTUP in order: WORKING_RULES, WORK_PROMPT, DOCUMENT_MAP, WORK_STATE, live UCRT64-dev branch/tree/branches/PRs/CI, canonical owners, RFC/security/lifetime applicability, and bounded reference-gap review.
- Baseline HEAD was 213d5f6462f6a5fcd3dfee7a8c4c963fe3be51bc; exact-head Windows UCRT64 Actions run [#1339 / ID 52920035369](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/52920035369) passed.
- New source/test commit: bd8f528392634b42c99d2ed4890d3fc98a16d08e.
- Exact-head Windows UCRT64 Actions run [#1340 / ID 52920978296](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/52920978296) was IN PROGRESS when this report was prepared. The new source/test slice is not yet reported as verified.

## Implementation

- c/config/ck_config.c: clone the existing core-owned config fields into a staging object; direct every registered handler to the staging object; check read and close errors; commit by replacing the caller's config only after full success; discard staging on any failure.
- c/config/ck_config.h: document the rollback guarantee and prohibit directive-handler external side effects.
- tests/config_load_test.c, tests/config/valid.conf, tests/config/late-invalid.conf: verify failed partial parse/unknown directive preserves the previous config, malformed syntax and open errors preserve it, successful load commits a changed value, and a later failed load does not damage a committed value.
- scripts/build.sh: run the consolidated configuration transaction regression.
- docs/STARTUP_CONFIGURATION_RESEARCH.md: record the actual staging/commit invariant and current limitations.

## Reference and contract review

Pinned Nginx 1.30.4 ngx_conf_parse() cleans up token/handler errors; ngx_init_cycle() constructs a separate cycle pool and module configuration, destroying the new pools on parse/init failure while leaving the old cycle un-replaced. Pinned Tomcat 11.0.25 Catalina.load() follows a server-lifecycle path, parses server.xml before calling Server.init(), and explicitly does not retry after load failure. Ckarta adopts only the prepare-then-commit invariant; no upstream implementation was copied.

RFC 9112 parser/framing, network I/O, socket ownership, and Java/JNI/JVM paths were not changed. The new staging allocation is freed on all error paths; the previous configuration is freed only after a successful commit. This is synchronous startup-time transaction behavior, not thread-safe publication or hot reload.

## Verification and limitations

The new test suite is wired into the Windows UCRT64 debug build. Its exact-head Actions result remained pending when this report was written; do not infer success from the prior baseline run. No local MSYS2/UCRT64 build or test was executed in this environment. The user's previous local test result predates this commit and does not verify this change.

The GitHub branch/tree and conditional ref update were checked. This environment has no access to the user's local Git checkout, so local uncommitted changes or git status cannot be reported.

## Documentation

Updated STARTUP_CONFIGURATION_RESEARCH, BUILD_SYSTEM, WORK_STATE, WORK_LOG and this handoff. DOCUMENT_MAP was not changed because existing canonical ownership and routing remain correct.
