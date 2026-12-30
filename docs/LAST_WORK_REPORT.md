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
- `scripts/build.sh` includes the adapter and `ck_http_input.c` in the product source list, and links the parser/chunked/input sources into the IOCP listener loopback test. This does not connect the adapter to a production listener or worker.

## 4. PE audit correction and exact Windows verification

- Initial adapter-integrated builds in Actions runs #1193/#1194 stopped during PE mitigation audit with `make Error 141`; the logs showed that no native test had yet run. The root cause was an awk early-exit in `scripts/audit_pe_dependencies.sh` under `set -o pipefail`: the upstream `printf` received SIGPIPE while awk had already found `DllCharacteristics`. The awk expression now records the first match and reads all of `objdump -p` output.
- Exact source/test/build HEAD `04155aa275531e6f0f0b4c7479e5e7450e24a577` passed complete Windows UCRT64 Actions [run #1197](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/52677104166): environment verification, Debug Build and test, Release build, Clean, JDK/checkout post-job cleanup.
- The run log confirms `CKARTA_PE_MITIGATIONS_OK flags=00000160`, `CKARTA_PE_IMPORT_CLOSURE_OK roots=2`, `CKARTA_SMOKE_OK`, and successful Debug and Release `CKARTA_BUILD_OK` markers. The IOCP bridge assertions execute from the Debug `iocp-listener` test binary.

## 5. Remaining boundaries

- The HTTP ingress adapter is a standalone/tested integration slice, not production network dispatch. The main executable does not start the listener or create production IOCP workers.
- Still pending: production listener/worker dispatch and multi-connection registry; response output cursor/WSASend integration, partial-send/backpressure and status/close mapping; global network completion drain and process/JVM shutdown integration; request/owner/lifetime/cycle token validation across production HTTP-to-Servlet lifecycle; TLS handshake/certificate/SNI path; Servlet routing and Servlet 6.1 TCK; IPv6/dual-stack policy; fuzz/sanitizer and clean-machine deployment checks.
- The adapter has tested Content-Length, chunked split-CR, pipelining, fragmented headers and incomplete EOF. This does not prove arbitrary receive scheduling, exhaustive parser/error combinations, production response behavior, or full RFC conformance.
- This editing environment cannot run local MSYS2 UCRT64/Windows commands. The independent build/test evidence is the Windows Actions run above.

## 6. Next work

1. Add the response output cursor/send adapter, preserving the connection owner's copied-send lifetime and partial-completion continuation; test short/partial send behavior, backpressure and response close semantics.
2. Connect the tested HTTP input adapter to a production listener/IOCP worker and connection registry. Carry request/owner/lifetime/cycle identity before publishing request state.
3. Add production worker shutdown, global operation drain and process/JVM shutdown ordering.
4. Implement the OpenSSL TLS listener/handshake/data path, then Servlet routing/security and Servlet 6.1 TCK.
5. Continue close-vs-success interleaving tests and separate fuzz/sanitizer, clean-Windows-machine and reproducible benchmark gates.

Next session startup: `WORKING_RULES` → `docs/WORK_PROMPT.txt` → `docs/DOCUMENT_MAP.md` → `docs/WORK_STATE.md`, then inspect live Git/CI.
