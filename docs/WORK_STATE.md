# Ckarta 工作現況

本文件只保存跨對話仍需要的「目前有效狀態、決策、限制、驗證閘門與分支狀態」。它不是 Git changelog，也不是各專題文件的第二權威來源。

歷史提交、commit message、PR、merge、CI chronology 與已 supersede 的中間狀態由 Git/GitHub 保存；需要追溯變更來源時直接查 Git provenance。本文件只在歷史資訊仍構成目前有效 invariant 時保留必要摘要。

本份 WORK_STATE 隨所在 branch 描述該 branch 的工程狀態；它不得覆蓋或代表 `main` 的 canonical state。目前本文件位於 active branch `UCRT64-dev`。branch/HEAD/source/CI 的當前事實仍須由 GitHub live state 驗證；HEAD SHA 不在本文件重複維護。

## 1. 工程基線

- 正式產品程序入口：C `main()`；Java `main()` 僅供測試／工具。
- JVM：OpenJDK 21；JNI 是主要進程內整合邊界。
- Servlet 目標：Jakarta Servlet 6.1；未通過 TCK 前不得宣稱相容。
- Linux reference backend：epoll baseline 已有 executable listener/connection integration。
- Windows：IOCP 為正式候選 backend；尚未實作。
- 固定 Nginx reference：1.30.4，commit `017cf98dcce217946572a896f0992370475e189f`。
- 固定 Tomcat reference：11.0.25，commit `cbe6e15ee81e2fc6232954292a80cca5d1e84009`。
- Apache HTTP Server 2.4.68 僅作 external research baseline，不是目前 submodule。

## 1.1 UCRT64 與 build system 基線

- Windows target：MSYS2 UCRT64（x86_64 MinGW-w64 GCC + UCRT）；deployment baseline 暫定 Windows 10+ / Windows Server 2016+，若要支援更舊版本必須另立 UCRT/API/test matrix。
- `docs/BUILD_SYSTEM.md` 是 build entry point/profile、C macro compile-out、Java source generation、test isolation、UCRT64 toolchain、JNI link/load、runtime dependency audit 的 canonical owner。
- 目前 tree 尚無 `scripts/` 或 `scripts/build.sh`；root `Makefile` 仍為 Linux-oriented implementation。Build-system specification 不代表 script 已實作。
- MSYS2/UCRT64 GCC、Windows JDK 21 JNI headers/link/load、Win32 socket/IOCP backend、native Windows synchronization 與 runtime DLL dependency closure 均尚未完成 UCRT64 executable verification。
- MSYS2 shell/utilities 僅允許 build-time 使用；release product 禁止依賴 `msys-2.0.dll`、Cygwin runtime 或 MSYS2 PATH。UCRT、MinGW support DLL 與 JDK/JVM dependency 必須分別盤點。
- Debug metrics/test code 的 release compile-out 是硬性 build contract：C 透過 preprocessor macros；Java 透過 build-time source generation/source selection；release 不編譯 test sources/classes。

## 2. 架構責任

```
C main/control
→ C worker + platform event backend
→ connection ownership
→ HTTP parser/framing
→ bounded semantic handoff
→ Java Servlet executor/container
```

C 負責 socket、event backend、HTTP framing、connection lifecycle、native buffering、output I/O 與 platform integration。

Java 負責 Servlet semantics、web application lifecycle、application execution、session、class loading/deployment 與 application-facing request/response API。

C event-loop thread 不得執行 Servlet application code。

## 3. 已建立並有可執行驗證的 native path

### Network/input

```
loopback TCP
→ platform socket boundary
→ accept4(SOCK_NONBLOCK|SOCK_CLOEXEC)
→ generation-protected connection registry
→ epoll readiness
→ bounded recv
→ HTTP/1.1 parser
→ Content-Length / chunked framing
→ keep-alive recycle
```

`c/platform/ck_socket.c` 現在集中 Linux/POSIX listener、accept、recv、send、close platform calls；HTTP reader、output writer 與 TCP listener 不再直接包含 socket system headers 或直接呼叫 socket API。這是 platform isolation 的增量落實，不代表 Windows socket backend 已完成；目前上層 connection／registry／HTTP API 仍使用 Linux `int socket_fd` representation，後續必須進行完整 socket-handle contract migration，而不是半套型別更名。

已有 connection reader、registry reader/output pin、bounded read/process budget，以及 pipeline preservation。

### Output

```
response transaction
→ HTTP final-response header serialization
→ bounded output writer
→ platform socket boundary
→ partial nonblocking send
→ EPOLLOUT continuation
→ output drain
→ HTTP connection recycle
```

`FINISHED`、`DRAINED`、connection recycle 與 terminal close 是不同 lifecycle boundary。

### Request handoff

目前 canonical request ABI 是 version 2：

```
HTTP parser
→ ck_request_init_http()
→ compact metadata + body views
→ JNI dispatchAsync()
→ Java NativeRequest
```

metadata 為 request-owned bounded storage；body 若非零長度仍受 native owner lifetime 約束。

### Error/cancellation/correlation

native error record、request terminal publication、connection registry generation、owner/lifetime token、async cycle identity 與 exactly-once terminal arbitration 已形成基礎 contract；正式 Servlet AsyncContext ↔ production connection cancellation 尚未完成。

### Completion notification

Linux executable smoke path 已完成：

```
Java bounded executor
→ registered JNI publisher
→ runtime-owned bounded completion queue
→ eventfd notification
→ platform event backend wait
→ drain notification
→ completion queue routing
```

notification backend 已透過 `ck_event_loop` abstraction 使用；C main 不直接操作 Linux `epoll` API。這仍是單一 executable integration，不是正式多 worker／跨平台最終 backend。

## 4. 目前 request-body 與 Servlet input 狀態

目前 HTTP input 已增加 transactional pending-body acknowledgement：

```
feed
→ parser/input state
→ pending body
→ body consumer
→ ack_body()
→ publish consumed/message completion
```

這避免 consumer 暫時拒絕 body 時重新 feed 同一 bytes 而重播 parser state。

目前已有 64 KiB bounded SPSC body FIFO，並已接入 connection-owned HTTP reader 的 native smoke path：

```
C producer
→ connection-owned bounded FIFO
→ future consumer
```

body FIFO write 現在採 all-or-nothing contract：當可用空間不足以容納整個 pending body span 時回傳 `CK_HTTP_REQUEST_BODY_WRITE_WOULD_BLOCK` 且不前移 `head`、不寫入部分資料。HTTP reader 因而可以在 sink backpressure 時保留同一 pending span，待 consumer 騰出完整空間後再成功 acknowledge，而不重播 body prefix。

這仍是 native bounded consumer primitive／smoke integration。

目前已建立 Java `ServletInputStream` minimum semantic adapter：

```
container-owned BodySource
→ CkartaServletInputStream
→ ServletInputStream / ReadListener API
```

其 canonical bridge contract 已記錄於 `docs/SERVLET_INPUT_STREAM_MODEL.md`，並以 Jakarta Servlet 6.1 specification/API 為 normative authority、Tomcat 11.0.25 為 implementation reference、Nginx 1.30.4 為 native buffering/backpressure reference。

adapter 已涵蓋 blocking/non-blocking read、`isFinished()`、`isReady()`、`setReadListener()`、initial/subsequent `onDataAvailable()`、`onAllDataRead()`、`onError()`、EOF、non-blocking illegal-read checks，以及 Servlet 6.1 `read(ByteBuffer)` 的 position/limit observable semantics。

目前 adapter 尚未接入 production native request-body owner，也尚未與 `CkartaServletRequestAdapter` 的正式 `getInputStream()` request surface、AsyncContext ↔ connection cancellation、native readiness notification 與 owner pin/lifetime extension 完成整合。因此不得宣稱 Servlet non-blocking request-body implementation 已完成。

## 5. Linux io_uring 狀態

io_uring 已被正式納入 Linux platform backend research，但沒有取代 epoll。

目前已持久化：

- `docs/IO_URING_BACKEND_RESEARCH.md`
- `c/event/ck_io_uring_probe.[ch]`
- `tests/event/ck_io_uring_probe_test.c`

設計原則：

- 不使用 liburing。
- 只在 Linux platform backend 使用 `<linux/io_uring.h>` UAPI 與 documented `io_uring_setup/enter/register`。
- 不硬編碼 syscall number。
- runtime probe 實際檢查 ring availability、features 與 opcode support。
- kernel／container／seccomp 不允許時回退 epoll。
- io_uring backend 不改變 HTTP、connection、JNI、ownership、cancellation semantics。
- initial backend 不依賴 SQPOLL、IOPOLL、ZCRX。
- preferred modern target：Linux 6.12+；5.7+ 可作較低相容基線，但必須 runtime probe。
- epoll 不因 io_uring 研究而刪除。
- `ck_io_uring_probe.c` 的 Linux `syscall()` 宣告條件已與 C11/Werror build contract 對齊。

### Kernel capability summary

```
5.1   io_uring core
5.5   IORING_OP_ACCEPT
5.6   IORING_OP_RECV / SEND
5.7   IORING_FEAT_FAST_POLL
5.13  multishot poll
5.19  multishot accept / provided-buffer ring
6.0   multishot recv / SEND_ZC
6.10  recv/send bundle
6.12  incremental provided-buffer-ring capability
6.15  ZCRX / io_uring EPOLL_WAIT
```

kernel version 只是 deployment hint，不是 capability proof。

目前 kernel.org 長期維護線包括 6.18、6.12、6.6、6.1、5.15、5.10；6.18/6.12 的 projected EOL 為 2028-12。

## 6. Thread / event model

目前不預先定案最終 A/B/C JNI topology。

候選仍包括：

- C worker long-lived JNI attachment；
- worker-group bridge；
- central bridge pool。

真正定案需使用 canonical request workload benchmark。

event backend 的 ownership 是 single-owner；registry lock 不得包住 socket I/O。

Linux pthread/NPTL 研究已持久化於 `docs/PTHREAD_COMPATIBILITY_RESEARCH.md`。pthread/POSIX thread API 是 platform/OS contract，不是 ISO C11 facility；`-pthread` 是 build contract，不代表所有 C source 都必須直接使用 pthread API。worker role、ownership、lifetime、join/detach、blocking boundary 與 JNI attachment 仍由 `docs/THREAD_MODEL.md` 定義。

io_uring 預期採 completion-oriented worker contract；同一 TCP connection 的 receive/send ordering 仍由 connection owner 序列化。

## 7. 驗證狀態原則

GitHub Actions 是最新 CI truth source。

本文件只記錄 gate 類別，不保存歷史 run 清單：

- Linux epoll + loopback TCP：已驗證。
- connection-owned reader/output writer：已驗證至先前 executable slice；本次 platform/socket boundary repair 須由最新 HEAD CI 重新驗證。
- keep-alive/recycle：已驗證至目前 executable slice；本次 platform/socket boundary repair 須由最新 HEAD CI 重新驗證。
- canonical request ABI v2：已驗證至目前 executable smoke slice；本次 HEAD 仍需完整 CI。
- Linux eventfd + completion notification + event-backend wait：已實作於 executable smoke path，需最新 HEAD CI 完整通過後才升級為 verified gate。
- transactional request body：已實作並有 native unit/integration coverage，需最新 HEAD CI 完整通過後才升級為 verified gate。
- io_uring probe：已實作並有 direct probe test，需最新 HEAD CI 完整通過後才升級為 verified gate。
- ServletInputStream / ReadListener minimum semantic adapter：已實作並加入既有 Java Servlet API test gate，需最新 HEAD CI 完整通過後才升級為 verified gate。
- platform socket boundary：Linux/POSIX calls 已集中於 `c/platform/ck_socket.c`；connection close 的直接 POSIX `close()` leak 已修正，但 socket handle representation 與 socket error contract 尚未完成跨平台化。
- production native body source integration：未完成。
- production multi-worker completion notification：未完成。
- AsyncContext ↔ connection cancellation：未完成。
- Servlet 6.1 TCK：未完成。
- ASan/UBSan/fuzz：未完成。
- production benchmark：未完成。

## 8. Active branch registry

目前工作分支為 `UCRT64-dev`，由 `main` 的 UCRT64 portability preflight 結果 `abca5c2c31478e223aa246a3579d380a996029ed` 建立；目前尚無對應 open PR。此分支保留前置研究與文件修正，供後續 UCRT64 工作使用。除本分支外，其餘既有分支均視為 historical/provenance branches，不作目前工作基線：

```
codex/bootstrap-jdk21-audit
codex/cgi-interface-research
codex/cgi-nonblocking-completion
codex/completion-contract
codex/completion-routing-impl
codex/core-config-module-research
codex/jni-ownership-abi
codex/multi-request-completion
codex/nonblocking-completion
codex/nonblocking-completion-v2
codex/platform-apache-completion
codex/repo-audit-20260909
codex/rules-cgi-module
codex/servlet-critique-executor-slice
codex/startup-config-loader
codex/web-server-theory-servlet-analysis
codex/win32-research-notification
UCRT64-dev (active)
```

這些 branch 的詳細歷史由各 branch commit graph／closed PR 保存；main 不以其 historical WORK_STATE 覆蓋目前狀態。

## 9. 權威文件入口

- 新工作啟動與交接順序：repository root `WORKING_RULES` → `docs/WORK_PROMPT.txt` → `docs/DOCUMENT_MAP.md` → 本文件。
- 全部專題文件的唯一 owner、權威邊界與任務路由：`docs/DOCUMENT_MAP.md`。
- Build entry point、build profiles、C/Java release compile-out、UCRT64 toolchain 與 runtime dependency policy：`docs/BUILD_SYSTEM.md`。
- 跨專題工程細則：`docs/rules/DOCUMENT_CONTROL.md`、`PROJECT_CONTRACTS.md`、`RUNTIME_ENGINEERING.md`、`EVIDENCE_AND_VERIFICATION.md`。
- overall architecture：`docs/ARCHITECTURE.md`；Ckarta 自有 function flow：`docs/CKARTA_FUNCTION_FLOW.md`；各 subsystem contract 依 DOCUMENT_MAP 選讀。
- 最新工作交接：`docs/LAST_WORK_REPORT.md`；歷史：`docs/WORK_LOG.md`。歷史內容不得覆蓋目前 source/test/CI 證據。

## 10. 下一個工程閘門

UCRT64-dev is intentionally separate from main: main's commit `06ac80ad9ca6291670c189ecb336faafdbad6e4c` reverted the UCRT64 preflight from main, while this branch preserves that work. Do not merge that rollback into this branch as routine synchronization. Recheck live Git refs and CI at each new session.

1. **Linux baseline — BLOCKED until verified.** The latest `main` HEAD's GitHub Actions `build-smoke` job must complete successfully with `make test` before source/build implementation proceeds. At the latest review it was still queued; this is not a pass. Re-query the exact current `main` HEAD and its run before proceeding.
2. **Build entry point.** Implement `scripts/build.sh debug|release|clean` and the deterministic Java source-generation/source-selection path in `docs/BUILD_SYSTEM.md`. Preserve Linux `make test` coverage and provide isolated debug/release outputs, manifests, and safe clean behavior.
3. **Complete socket portability rescan and migration.** Inspect all C source, headers, callers, tests, and build inputs. Then migrate the complete Ckarta-owned socket contract in one coherent slice: handle type/invalid value, I/O result and error normalization, listener, connection, registry, HTTP reader, output writer, event registration lifetime, and Linux integration tests. Do not stop at a typedef-only change.
4. **Thread/synchronization boundary.** Before compiling shared code for Windows, introduce the narrow Ckarta-owned mutex/condition/thread contracts required by the existing connection registry, completion queue, and JNI runtime. Retain pthread/NPTL implementations on Linux and provide documented Win32 implementations; preserve wait/broadcast, wake-up, join, JNI attach/detach, failure cleanup, and shutdown semantics.
5. **Windows I/O backend.** After the socket and thread contracts are stable, implement documented Winsock overlapped operations and IOCP completion handling. Preserve operation, `OVERLAPPED`, buffer, connection identity, and owner lifetimes through final completion/cancellation; do not emulate epoll readiness or treat IOCP as eventfd.
6. **Windows JDK/JNI.** Verify JDK 21 architecture, JNI headers, GNU linker compatibility or an explicit dynamic-loading design, trusted JVM DLL loading, transitive dependencies, and JVM lifetime with executable tests.
7. **Windows CI.** Add a UCRT64 Windows CI gate for debug/release/clean, native tests, loopback networking, IOCP, concurrency/lifecycle, and JNI bootstrap/shutdown. Record exact compiler/JDK/OS versions.
8. **Runtime independence.** Audit PE imports, delay imports, and dynamic loads. Test the release product on clean Windows without MSYS2 installed or on PATH; separately account for UCRT, MinGW support DLLs, and the explicitly declared JVM deployment dependency.
9. **Production request-body integration.** Only after the platform boundary is stable, connect `CkartaServletInputStream.BodySource` to the production native request-body owner and complete AsyncContext/connection terminal and cancellation lifetime tests.
10. **Linux io_uring.** Prototype the optional completion backend only after the Windows portability work is no longer blocking shared socket/connection contracts. Keep epoll as the baseline, use documented UAPI/direct syscalls, and compare identical workloads before changing defaults.
11. **Remaining product gates.** Continue Servlet routing/TCK, sanitizer/fuzz, TLS, security, and end-to-end benchmark work under their canonical owners. Never promote a smoke slice to a compatibility claim.

The Linux socket/event/thread sources remain useful as the executable reference backend and for regression testing. Do not delete them merely because a native Windows implementation is added; remove or replace a Linux source file only after a dependency/caller review proves it has no remaining Linux backend, shared-contract, test, or reference value.


## 11. Provenance policy

本文件不保存「某日修了什麼、哪個 PR、哪個 CI run 因什麼失敗」的逐條歷史。這些資訊由 Git commit/PR/Actions 保持可追溯性。

只有當歷史事件改變目前仍有效的 invariant 時，才在本文件保留一句現況摘要；完整原因與 diff 應回到相應 commit／專題權威文件。

## 12. 工作文件架構

- `WORKING_RULES` 是短篇純文字入口；原有 25 節完整規則保留於 `docs/rules/` 四份專責文件。
- 固定啟動程序在 `docs/WORK_PROMPT.txt`；文件 owner 與路由只由 `docs/DOCUMENT_MAP.md` 維護。
- 本狀態文件仍是唯一 current-state owner；`WORK_LOG.md` append-only，`LAST_WORK_REPORT.md` 每輪完整覆寫。
- GitHub Markdown／LaTeX 的撰寫規則由 `docs/MARKDOWN_LATEX_RULES.txt` 唯一維護；C／Java／JNI、測試及文件命名由 `docs/NAMING_CONVENTIONS.txt` 唯一維護。
