# Last Work Report — 2026-12-30

## 1. Repository and verification baseline

- Repository: einekuhmachtmuh/Ckarta
- Branch: UCRT64-dev
- Product target: Windows x64 / MSYS2 UCRT64 / Windows OpenJDK 21. Linux/main build and CI are not acceptance gates.
- Starting HEAD for this session: ddf567f2ae78c1e8750f6c341d52a4a073231cba.
- User-supplied real-machine log for this round reports PE import-closure checks, app-local OpenSSL DLL loading, Servlet async API/request checks, native request handling, Java startup/stop, CKARTA_SMOKE_OK, and CKARTA_BUILD_OK. Its scope line explicitly says production worker/runtime integration is pending. The local command and exact tested HEAD were not supplied; retain it as user-reported evidence, not independent reproduction.

## 2. Work completed

### Sequential receive-slot reuse

- Rechecked source/test commit afce6bc2297159dde3277c9e7efa2d7ed5ea327d.
- The same live connection retires the prior stale-generation receive result, posts another receive and checks a fresh one-byte payload, then posts another receive and checks graceful EOF.
- Windows UCRT64 Actions run #1184 (https://github.com/einekuhmachtmuh/Ckarta/actions/runs/52671063623) completed all workflow steps successfully.

### Concurrent close/submit regression

- Added test_connection_close_submit_race() in tests/net/ck_iocp_listener_test.c; source/test commit: e894d4f4cc593f661e4f52dbc74606c131168b85.
- Each of 16 loopback iterations accepts a fresh connection and releases four CRT threads from one manual-reset event: one calls ck_net_connection_post_receive(), one calls ck_net_connection_post_send(), and two call ck_net_connection_close().
- A submission must be accepted as PENDING/COMPLETED_IMMEDIATELY or rejected with -WSAESHUTDOWN. Each accepted operation must produce one completion and be retired once. The test checks close cancellation classification, successful send completion where close loses the race, rejection of later submissions, and zero outstanding operations/results before owner destruction.
- This tests the existing shared-lock serialization boundary; no production connection implementation was changed.

## 3. Windows verification

Windows UCRT64 Actions run #1189 (https://github.com/einekuhmachtmuh/Ckarta/actions/runs/52675728496) ran against exact source/test commit e894d4f4cc593f661e4f52dbc74606c131168b85 and completed with conclusion success:

- UCRT64 environment verification: success.
- Debug make test: success, including the new IOCP loopback race test.
- Release build: success.
- Clean generated build: success.
- JDK and checkout post-job cleanup: success.

The exact source/test revision for sequential receive-slot reuse passed run #1184. Run #1188 also completed successfully on the preceding documentation-only HEAD.

## 4. Scope and limits

- Changed source/test file: tests/net/ck_iocp_listener_test.c only.
- Updated canonical status, history, handoff and IOCP/connection-ownership documents in the follow-up documentation commit.
- The 16-iteration regression exercises concurrent receive/send submission against duplicate closes, but it is not an exhaustive proof of all possible scheduler interleavings.
- The network listener/connection remains a standalone test slice. There is still no production IOCP worker pool/sharding, multi-connection dispatcher, global network completion drain, HTTP receive/parser integration, response output cursor integration, or network shutdown integration with process/JVM shutdown.
- TLS implementation/handshake, Servlet routing/container integration and Servlet 6.1 TCK remain unimplemented. OpenSSL DLL staging is not TLS implementation evidence.
- This environment cannot run local MSYS2 UCRT64/Windows commands. The Windows Actions evidence above is the available independent build/test verification.

## 5. Next work

1. Extend the standalone owner tests for additional close-vs-success interleavings and multiple outstanding operation combinations; keep global drain as a separate lifecycle test.
2. Begin the planned HTTP ingress slice: consume connection-owned receive results into ck_http_input_t, preserve borrowed-span lifetime until acknowledgement, handle parser/framing errors and EOF, and test fragmented headers/body plus pipelined bytes. Do not expose a receive buffer after releasing its ck_net_io_result_t.
3. Integrate response serialization/output cursor with the connection-owned send chain and test partial sends, backpressure, response status and close semantics.
4. Only after the standalone transport/HTTP contracts are stable, add production IOCP workers, multi-connection dispatch, global drain and process/JVM shutdown integration.
5. Carry request/owner/lifetime identity through production HTTP-to-Servlet lifecycle, then implement TLS and Servlet routing/TCK under their canonical contracts.

The next session should begin with WORKING_RULES → docs/WORK_PROMPT.txt → docs/DOCUMENT_MAP.md → docs/WORK_STATE.md, then inspect live Git/CI before changing source.