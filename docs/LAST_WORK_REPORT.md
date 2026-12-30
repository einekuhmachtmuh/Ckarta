# Last Work Report — 2026-12-30

## 1. Target and baseline

- Repository: `einekuhmachtmuh/Ckarta`, branch `UCRT64-dev`.
- Product contract: Windows x64 / MSYS2 UCRT64 / UCRT / Win32 / Winsock, Windows OpenJDK 21. Linux/main build and CI are not acceptance gates.
- Session starting HEAD: `ddf567f2ae78c1e8750f6c341d52a4a073231cba`.
- The user supplied a real-machine log reporting PE import-closure checks, app-local OpenSSL DLL loading, Servlet async API/request checks, native request handling, Java startup/stop, `CKARTA_SMOKE_OK` and `CKARTA_BUILD_OK`. Its scope line explicitly says production worker/runtime integration is pending. No exact local command or tested HEAD was supplied, so this remains user-reported evidence, separate from Actions verification.

## 2. Connection-owner regressions

- Sequential receive-slot reuse passed Windows UCRT64 run [#1184](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/52671063623): a live connection retired a prior receive result, received a fresh payload on a later WSARecv, and then reported graceful EOF on another WSARecv.
- Concurrent close/submit regression commit `e894d4f4cc593f661e4f52dbc74606c131168b85` passed full Windows UCRT64 run [#1189](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/52675728496). Sixteen loopback iterations race one receive submission, one send submission and two concurrent closes. Accepted operations are each retired once; post-close submits are rejected; operation/result/runtime counters return to zero. This is bounded schedule coverage, not exhaustive proof of all interleavings.

## 3. Standalone IOCP HTTP ingress adapter

- Added `c/net/ck_iocp_http_input.[ch]`. It accepts a retired receive result, validates it, copies transferred bytes into a bounded adapter-owned buffer, then releases the connection I/O result. A BODY span borrows the adapter buffer until acknowledgement; it does not retain the WSARecv allocation or connection result.
- Unconsumed pipelined bytes remain staged until `next_request`. A single trailing CR left by the chunked decoder is carried across receive results. Peer EOF, incomplete-request EOF, parser/framing errors and transport errors have distinct adapter outcomes.
- The loopback test covers a Content-Length body split over two receives, a pipelined GET retained after the first request completes, a fragmented request header, a chunked CRLF split between receive results, body acknowledgement/result release, and EOF in an incomplete request.
- Exact source/test/build HEAD `04155aa275531e6f0f0b4c7479e5e7450e24a577` passed Windows UCRT64 Actions [run #1197](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/52677104166): environment verification, Debug Build and test, Release build, Clean and all post-job cleanup.

## 4. Standalone IOCP HTTP response output adapter

- Added `c/net/ck_iocp_http_output.[ch]`. It accepts a finished `ck_http_response_t`, serializes headers and the staged body into bounded output storage, then submits them through `ck_net_connection_post_send()`.
- The connection owner copies send bytes into its operation-owned buffer and handles completion-driven partial-send continuation. The output adapter consumes the final SEND result exactly once, retains raw Win32 error/partial-completion metadata, and publishes SENT or FAILED. It snapshots `Connection: close` intent but never closes the socket itself.
- State transitions use Interlocked/CAS: IDLE → PREPARING → PREPARED → SUBMITTED → COMPLETING → SENT/FAILED. SUBMITTED is published before calling the connection submit API so an immediate IOCP completion may be consumed by another worker without observing a stale PREPARED state.
- The loopback test checks exact response bytes for a 201 response with Content-Length 5, `Connection: close`, and body `hello`; it receives the complete response, retires and releases the final SEND result, rejects duplicate submission, and closes the connection only after SENT.
- Exact final source/test/build HEAD `0d87fdcd9d38b3b7471a74b796aff42fc23fe4d8` passed complete Windows UCRT64 Actions [run #1204](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/52678482812): environment verification, Debug Build and test, Release build, Clean and JDK/checkout post-job cleanup.
- The egress loopback uses a small response; it does not force partial WSASend completion or exercise backpressure. The connection owner implements partial-send continuation, but deterministic partial-send/backpressure coverage remains a separate gate.

## 5. PE audit correction

- Initial ingress-adapter builds in Actions runs #1193/#1194 stopped during PE mitigation audit with `make Error 141`; native tests had not run. The root cause was an awk early-exit in `scripts/audit_pe_dependencies.sh` under `set -o pipefail`: the upstream `printf` received SIGPIPE while awk had already found `DllCharacteristics`. The awk expression now records the first match while reading all `objdump -p` output.
- The corrected PE audit and ingress bridge were verified by run #1197. The final output-adapter revision was verified by run #1204.

## 6. Remaining boundaries

- Both HTTP adapters are standalone/tested integration slices. The main executable does not start the listener or production IOCP workers; neither adapter is called by a production dispatcher or connection registry.
- Still pending: production listener/worker dispatch and multi-connection registry; request/owner/lifetime/cycle token propagation; response status mapping and Servlet response facade; deterministic partial-send/backpressure tests; close policy and global network completion drain; process/JVM shutdown integration; TLS handshake/certificate/SNI path; Servlet routing and Servlet 6.1 TCK; IPv6/dual-stack policy; fuzz/sanitizer and clean-machine deployment checks.
- The input adapter tests fragmented headers, Content-Length body, pipelining, chunked split-CR and incomplete EOF. The output adapter tests small-response wire serialization and final result lifecycle. These do not establish full RFC response semantics, arbitrary parser/error combinations, actual partial-send coverage, backpressure, production dispatch or exhaustive concurrency.
- This editing environment cannot run local MSYS2 UCRT64/Windows commands. The independent build/test evidence is the Windows Actions runs above.

## 7. Next work

1. Integrate the tested HTTP ingress/egress adapters with a production listener and IOCP worker dispatch, backed by a generation-protected connection registry.
2. Add deterministic partial-send/backpressure coverage and validate response status, close semantics and error mapping through the production dispatcher.
3. Add production worker shutdown, global operation drain and process/JVM shutdown ordering.
4. Carry request/owner/lifetime/cycle identity through the production HTTP-to-Servlet lifecycle.
5. Implement the OpenSSL TLS listener/handshake/data path, then Servlet routing/security and Servlet 6.1 TCK.
6. Continue close-vs-success interleaving tests and separate fuzz/sanitizer, clean-Windows-machine and reproducible benchmark gates.

Next session startup: `WORKING_RULES` → `docs/WORK_PROMPT.txt` → `docs/DOCUMENT_MAP.md` → `docs/WORK_STATE.md`, then inspect live Git/CI.
