# Ckarta 工作現況

本文件只保存跨對話仍需要的「目前有效狀態、決策、限制、驗證閘門與分支狀態」。它不是 Git changelog，也不是各專題文件的第二權威來源。

歷史提交、commit message、PR、merge、CI chronology 與已 supersede 的中間狀態由 Git/GitHub 保存；需要追溯變更來源時直接查 Git provenance。本文件只在歷史資訊仍構成目前有效 invariant 時保留必要摘要。

本份 WORK_STATE 隨所在 branch 描述該 branch 的工程狀態；它不得覆蓋或代表 `main` 的 canonical state。目前本文件位於 active branch `UCRT64-dev`。branch/HEAD/source/CI 的當前事實仍須由 GitHub live state 驗證；HEAD SHA 不在本文件重複維護。

## 1. 工程基線

- 正式產品程序入口：C `main()`；Java `main()` 僅供測試／工具。
- JVM：OpenJDK 21；JNI 是主要進程內整合邊界。
- Servlet 目標：Jakarta Servlet 6.1；未通過 TCK 前不得宣稱相容。
- 唯一產品平台：Windows x64 / MSYS2 UCRT64；以 documented Win32/Winsock 為原生實作契約。
- IOCP 是正式 event/I/O completion backend；目前尚未實作。Linux epoll/io_uring/eventfd/pthread 程式碼僅供研究參考，不構成產品需求或 gate。
- 固定 Nginx reference：1.30.4，commit `017cf98dcce217946572a896f0992370475e189f`。
- 固定 Tomcat reference：11.0.25，commit `cbe6e15ee81e2fc6232954292a80cca5d1e84009`。
- Apache HTTP Server 2.4.68 僅作 external research baseline，不是目前 submodule。

## 1.1 UCRT64 與 build system 基線

- Windows target：MSYS2 UCRT64（x86_64 MinGW-w64 GCC + UCRT）；deployment baseline 暫定 Windows 10+ / Windows Server 2016+，若要支援更舊版本必須另立 UCRT/API/test matrix。
- `docs/BUILD_SYSTEM.md` 是 build entry point/profile、C macro compile-out、Java source generation、test isolation、UCRT64 toolchain、JNI link/load、runtime dependency audit 的 canonical owner。
- 目前 tree 尚無 `scripts/` 或 `scripts/build.sh`；root `Makefile` 仍是 Linux-only legacy build，不能作為 UCRT64 build entry point。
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
→ Win32/Winsock socket owner
→ overlapped accept/receive completion (IOCP)
→ generation-protected connection registry
→ bounded completion dispatch
→ HTTP/1.1 parser
→ Content-Length / chunked framing
→ keep-alive recycle
```

`c/platform/ck_socket.c` 是待重寫的 Linux/POSIX legacy source，不可作為 UCRT64 implementation。上層目前仍使用 `int socket_fd`、`ssize_t` 與 POSIX errno assumptions；Windows migration 必須整體處理 SOCKET representation、Winsock result/error、OVERLAPPED lifetime、cancel/close ordering 與 IOCP completion ownership，不得只改 typedef。

已有 connection reader、registry reader/output pin、bounded read/process budget，以及 pipeline preservation。

### Output

```
response transaction
→ HTTP final-response header serialization
→ bounded output writer
→ platform socket boundary
→ partial nonblocking send
→ IOCP send completion continuation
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

舊 Linux-only smoke path（僅供歷史參考，非產品需求）：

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

## 5. Linux io_uring 歷史研究（非產品需求）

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

Linux pthread/NPTL research is historical only. UCRT64 implementation must use native Windows synchronization and CRT-compatible thread lifecycle; no pthread/winpthreads product dependency. Worker role, ownership, lifetime, join, blocking boundary, and JNI attachment remain owned by docs/THREAD_MODEL.md.

io_uring 預期採 completion-oriented worker contract；同一 TCP connection 的 receive/send ordering 仍由 connection owner 序列化。

## 7. 驗證狀態原則

UCRT64 branch Windows CI is the relevant CI truth source. Linux/main Actions status is not a gate for this branch.

本文件只記錄 gate 類別，不保存歷史 run 清單：

- Linux epoll + loopback TCP：legacy Linux evidence only; not UCRT64 product verification.
- connection-owned reader/output writer：legacy Linux implementation evidence only; not UCRT64 verification.
- keep-alive/recycle：legacy Linux implementation evidence only; Windows lifecycle remains unimplemented.
- canonical request ABI v2：existing source-level contract; Windows JNI runtime verification remains pending.
- Linux eventfd completion notification：legacy Linux evidence only; UCRT64 requires native IOCP completion packets.
- transactional request body：legacy Linux unit/integration evidence only; Windows integration pending.
- io_uring probe: Linux-only research artifact; no UCRT64 product requirement.
- ServletInputStream / ReadListener minimum semantic adapter：Java source/test evidence exists; UCRT64 JNI/container integration pending.
- UCRT64 socket/IOCP backend：未實作；current socket/event/notification boundary is POSIX-only and must be replaced, not made source-compatible.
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

## 10. UCRT64 專案實作閘門

Linux/main branch、Linux CI、epoll、io_uring、eventfd、pthread/NPTL 皆不再構成 UCRT64-dev 的要求、相容性目標或實作前置條件。此分支是獨立 Windows x64/UCRT 專案。

1. Native build system：replace Linux-only Makefile assumptions with deterministic MSYS2 UCRT64 build entry point and debug/release/clean profiles. Use Windows JDK 21 JNI headers/library/loading rules; keep MSYS2 build tools out of runtime dependency closure.
2. Win32 synchronization/threading：remove pthread from product source and use native primitives (SRW locks, CONDITION_VARIABLE, events, _beginthreadex/HANDLE or a measured alternative). Preserve wait/wake, join, JNI attach/detach, failure cleanup, and shutdown invariants without retaining a POSIX facade.
3. Winsock ownership：replace int descriptors, ssize_t, and POSIX errno assumptions with a Windows-native SOCKET and result/error contract. Audit every caller, listener, registry, reader, writer, test, and close path as one coherent migration.
4. IOCP completion architecture：implement overlapped accept/receive/send and IOCP dequeue/batching. Every operation must own stable OVERLAPPED state, buffers, connection identity, and cancellation/retirement state until its final completion is consumed. Define completion key and operation identity separately.
5. Windows runtime integration：validate JVM DLL loading, architecture, transitive runtime dependencies, startup/shutdown, and clean-machine execution.
6. Windows CI：add a UCRT64 Windows runner for debug/release/clean, native unit/integration tests, Winsock loopback, IOCP, concurrency/lifecycle, and JNI bootstrap/shutdown. Until it exists, record CI coverage as missing; do not substitute Linux CI.
7. Release dependency closure：audit PE imports, delay imports, dynamic loads, UCRT/MinGW support DLLs, and JVM deployment dependencies. Test without MSYS2 installed or on PATH.
8. Product gates：continue HTTP/security/fuzz, Servlet routing/TCK, TLS, production request-body ownership, and reproducible Windows benchmarks under their canonical owners.

Aggressive Win32 optimization is a product requirement, not permission to make unverified speed claims. Prioritize native completion batching, low transition count, owner-local state, bounded queues, explicit lifetime/cancellation, and benchmarked allocation/locking reductions. Do not preserve Linux source for parity. Delete Linux-only code/tests after caller/dependency/reference review establishes no UCRT64 value; retain only reusable algorithms/contracts and clearly marked historical research.

## 11. Provenance policy

本文件不保存「某日修了什麼、哪個 PR、哪個 CI run 因什麼失敗」的逐條歷史。這些資訊由 Git commit/PR/Actions 保持可追溯性。

只有當歷史事件改變目前仍有效的 invariant 時，才在本文件保留一句現況摘要；完整原因與 diff 應回到相應 commit／專題權威文件。

## 12. 工作文件架構

- `WORKING_RULES` 是短篇純文字入口；原有 25 節完整規則保留於 `docs/rules/` 四份專責文件。
- 固定啟動程序在 `docs/WORK_PROMPT.txt`；文件 owner 與路由只由 `docs/DOCUMENT_MAP.md` 維護。
- 本狀態文件仍是唯一 current-state owner；`WORK_LOG.md` append-only，`LAST_WORK_REPORT.md` 每輪完整覆寫。
- GitHub Markdown／LaTeX 的撰寫規則由 `docs/MARKDOWN_LATEX_RULES.txt` 唯一維護；C／Java／JNI、測試及文件命名由 `docs/NAMING_CONVENTIONS.txt` 唯一維護。
