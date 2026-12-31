# Ckarta benchmark cleanup and TLS early-data regression — 2026-12-31

## Slice

Remove obsolete Linux-only benchmark artifacts from the UCRT64-only branch and add an explicit regression test for the existing TLS 1.3 early-data-off / no-resumption policy. The test hardens verification, not product behavior.

## Baseline and startup

- Repository: `einekuhmachtmuh/Ckarta`, branch `UCRT64-dev`.
- Baseline HEAD: `5a66c122c0056a5a2eca125392af9cd8b122e92e`.
- Exact-head Windows UCRT64 Actions run #1333 / ID `52915327906` passed on that baseline. It does not verify the current slice.
- Completed mandatory startup: `WORKING_RULES` and `MANDATORY STARTUP`, `docs/WORK_PROMPT.txt`, `docs/DOCUMENT_MAP.md`, `docs/WORK_STATE.md`, recent Git history, branch/tree/open-PR/current-head CI review, relevant build/security/reference docs, Markdown/naming policies and `log/compile.log`.
- No open PR was found. The GitHub connector exposes the committed branch tree, not a local uncommitted working tree; this report therefore describes the exact remote branch baseline only.

## Benchmark audit and cleanup

- `bench/jni/` contained the only substantive benchmark implementation. It required POSIX `pthread`, Linux JNI headers (`include/linux`), Linux shared-library lookup/rpath and `-ljvm`; it measured primitive `long` JNI calls rather than Ckarta's real request, IOCP, TLS or Servlet workload.
- The old harness was not in `scripts/build.sh`, product source sets, tests or current UCRT64 acceptance gates. Keeping it would misleadingly preserve an unsupported platform implementation.
- Removed four `bench/jni/` files and five `.gitkeep` files under empty HTTP/proxy/Servlet/static/TLS benchmark folders, eliminating the unused `bench/` tree.
- Retained `docs/THREAD_BENCHMARK_PLAN.md`, now explicitly identifying itself as the canonical UCRT64 plan and recording that no executable benchmark or result currently exists. No benchmark or performance claim is made.

## TLS regression

Added `test_tls_early_data_policy_disabled()` to `tests/tls/ck_tls_engine_test.c`. It asserts:

- `SSL_CTX_get_max_early_data() == 0` and `SSL_get_max_early_data() == 0`;
- TLS ticket count is zero and the session cache is `SSL_SESS_CACHE_OFF`;
- `SSL_OP_NO_COMPRESSION`, `SSL_OP_NO_RENEGOTIATION` and `SSL_OP_NO_TICKET` remain set.

The expected Debug marker is `CKARTA_TLS_EARLY_DATA_DISABLED_OK`. Product TLS source, listener startup, session semantics and runtime behavior are unchanged. This is a configuration regression, not a full external PSK/0-RTT interoperability test.

## Bounded upstream review and contracts

- OpenSSL 4.1 documents the context and per-SSL maximum early-data getters; the configured maximum controls the allowance.
- Pinned Nginx 1.30.4 defaults `ssl_early_data` to off and only calls `SSL_CTX_set_max_early_data()` on the explicit enabled path. Pinned Tomcat 11.0.25 `OpenSSLContext` was checked for TLS configuration: the inspected paths configure ticket behavior and client-certificate verification, with no early-data enabling call found.
- The decision is to keep early data disabled. Ckarta has no replay-safe admission, request-idempotency or resumption-lifecycle contract that would justify enabling it. No upstream code was copied.
- RFC 9112 framing, JNI ABI, IOCP ownership, production `main()`, SNI/certificate selection, effective HTTP Host/authority co-binding, peer certificate authentication, mTLS and Servlet dispatch remain unchanged/pending.
- DOCUMENT_MAP is unchanged: the existing security, build, reference, benchmark-plan and state/log owners remain appropriate.

## Files

- Test: `tests/tls/ck_tls_engine_test.c`.
- Documentation: `docs/SECURITY_BASELINE.md`, `docs/REFERENCE_SOURCES.md`, `docs/BUILD_SYSTEM.md`, `docs/THREAD_BENCHMARK_PLAN.md`, `docs/WORK_STATE.md`, `docs/WORK_LOG.md`, this report.
- Removed: `bench/jni/BenchmarkTarget.java`, `bench/jni/Makefile`, `bench/jni/README.md`, `bench/jni/jni_thread_benchmark.c`, and `bench/http/.gitkeep`, `bench/proxy/.gitkeep`, `bench/servlet/.gitkeep`, `bench/static/.gitkeep` and `bench/tls/.gitkeep`.

## Verification

- Baseline exact-head Windows UCRT64 run #1333 passed before this slice.
- The initial implementation commit's workflow is not accepted as final verification because a subsequent diff read-back found an over-escaped test-marker newline. That source formatting has been corrected in a follow-up commit; its exact-head Windows UCRT64 run is **PENDING**.
- No local MSYS2 UCRT64 build/test or Winsock run was performed in this editing environment. No sanitizer/fuzz result is claimed.
