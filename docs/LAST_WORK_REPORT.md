# Last work report

## Slice

Research and record the next production listener/TLS virtual-host integration slice before changing production code. Keep Windows x64 MSYS2 UCRT64 as the only product profile.

## Baseline and mandatory startup

- Completed `WORKING_RULES` MANDATORY STARTUP in order: root rules, `WORK_PROMPT.txt`, `DOCUMENT_MAP.md`, `WORK_STATE.md`, live branch/HEAD/tree/branches/PR/CI, task-routed canonical owners, current source/test callers and applicable authoring/evidence rules.
- Branch: `UCRT64-dev`. Pre-slice HEAD: `a03ef2da56378475bf97950c4d99a49e11e14190`. No open PRs. The GitHub connector exposed the committed remote tree; local working-tree state was unavailable.
- Exact-head Windows workflow [#1439 / ID 53097488211](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/53097488211) passed both jobs. UCRT64 passed environment/JDK verification, Debug build/tests, Release build and clean. CLANG64 passed toolchain/runtime verification, both expected-failure sanitizer probes and all 24 instrumented executable tests.
- Read `log/sanitizer.log` before continuing. The checked-in manual MSYS2 CLANG64 run records Clang 23.1.7, compiler-rt/LLD 23.1.7-1, OpenSSL 4.1.1-2, Windows JDK 21.0.8, both expected-failure probes, 23 native C tests and the JNI executor-rejection integration executable. The intentional Java `AssertionError` is followed by native fatal-completion and cleanup markers. No local UCRT64 run is claimed.

## Source and lifecycle findings

- `main()` still prepares one global TLS `SSL_CTX`, starts the JNI smoke runtime, dispatches two synthetic requests and shuts down. It does not start a listener, network workers, production HTTP dispatch or a Servlet container.
- `ck_config_t` has no listener or virtual-host model; the configuration language supports single-line directives only and has no block syntax.
- Existing listener, dispatcher, router, consumer, TLS transport and network-shutdown components are separately tested. `ck_net_iocp_network_shutdown_init()` requires a complete running stack and is not a partial-startup rollback API.
- Bounded NGINX 1.30.4 / Tomcat 11.0.25 / OpenSSL 4.1 review and the NGINX CVE-2026-120967 fix are recorded in `REFERENCE_SOURCES.md`. The SNI-selected client-certificate verification policy must remain correct on both synchronous and asynchronous handshake paths.

## Documentation changes

- Added the listener/virtual-host configuration gate and first code-slice boundary to `STARTUP_CONFIGURATION_RESEARCH.md`; clarified side-effect-free parsing, separate TLS preparation, wildcard-bind identity coverage and RFC 9112 authority semantics.
- Added the process owner, partial-startup rollback, startup order, HTTP authority binding and shutdown sequence to `STARTUP_STATE_MACHINE.md`; explicitly recorded that Servlet container initialization/readiness is not implemented by the current JNI smoke runtime.
- Added SNI/default-host/client-auth/HTTP authority security acceptance requirements to `SECURITY_BASELINE.md`.
- Recorded exact pinned upstream/API sources and applicability limits in `REFERENCE_SOURCES.md`.
- Updated `BUILD_SYSTEM.md`, `WORK_STATE.md` and `WORK_LOG.md`.
- `DOCUMENT_MAP.md` remains unchanged: no canonical owner or task-routing boundary moved.

## Verification and limits

- At final repository status check, branch HEAD was `0b68de9a6e36b8fa5c12ffad794c0dbf638e591d`; workflow #1440 was in progress and #1441 was queued. Neither result is reported as passed here.

- No production C/Java source changed and no build/test was run for this documentation-only planning slice.
- The previous manual CLANG64 log and exact-head CI are evidence for the existing source/test baseline, not for any future production integration.
- No production listener, SNI selection, HTTP authority binding, Servlet dispatch, OCSP, CRL refresh, principal mapping or Servlet 6.1 TCK readiness is claimed.
- Modified documents were re-read after commit; relative links and cross-references were checked. No local UCRT64 execution is claimed.

## Next gate

1. Freeze the listener/virtual-host configuration grammar and immutable data model, including default-host/no-SNI behavior, host normalization, per-host client-auth policy and endpoint/resource limits.
2. Implement only the transactional configuration representation and validation tests; parser callbacks must not create sockets or other runtime side effects.
3. Build the immutable TLS context set and prove SNI selection, no-SNI IP SAN coverage, unknown-SNI rejection and per-host client-certificate verification on synchronous and asynchronous handshake paths.
4. Add a process/network owner with stage-aware partial-startup rollback before enabling production AcceptEx admission or HTTP-to-Servlet dispatch.
