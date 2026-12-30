# Ckarta 工作現況

本文件只描述 UCRT64-dev 的 current state、實作邊界、尚未驗證事項與下一個 gates；不取代 Git history。

## 1. Product baseline

- 唯一產品平台：Windows x64 / MSYS2 UCRT64（MinGW-w64 GCC + UCRT）。
- Native API：documented Win32/Winsock/IOCP；C baseline C11。
- JVM：Windows OpenJDK 21；Servlet target：Jakarta Servlet 6.1。
- Linux/POSIX backend、pthread、epoll、eventfd、io_uring 與 Linux CI 不構成 acceptance requirements。
- Nginx reference 1.30.4：`017cf98dcce217946572a896f0992370475e189f`。
- Tomcat reference 11.0.25：`cbe6e15ee81e2fc6232954292a80cca5d1e84009`。

## 2. Build state

- 已新增唯一 build implementation：`scripts/build.sh debug|release|clean`。
- root Makefile 僅提供 `make test/debug/release/clean` thin aliases。
- Windows JDK JNI include path 使用 `include` + `include/win32`；不得使用 `include/linux`。
- Windows Actions workflow 使用 Windows 2022、MSYS2 UCRT64、Windows JDK 21，僅觸發 UCRT64-dev。
- Build target 是 JNI/software-completion smoke + transport-independent HTTP core，不是完整 Web server。
- Debug/release 會自動遞迴 audit `ckarta.exe` 與 Windows JDK 21 `jvm.dll` 的 static PE imports；release 另有 isolated-PATH PowerShell runtime probe。

## 3. Implemented source slices

- JNI runtime 使用 `_beginthreadex`、Win32 thread handles、CRITICAL_SECTION/CONDITION_VARIABLE。
- JVM 從 `JAVA_HOME\bin\server\jvm.dll` 透過 `LoadLibraryExW`／`GetProcAddress` 動態載入；`ck_runtime_t` 保存符合 JNI `JNICALL` signature 的 `ck_jni_create_java_vm_fn_t`，並在 module unload 前清空。避免 Linux JNI linker/rpath。
- Completion queue 是 64-record bounded ring；ring 用 CRITICAL_SECTION 保護，producer backpressure 使用 CONDITION_VARIABLE；獨立 IOCP 以不同 completion key 發布 data/close packets。
- 新增 standalone IPv4 Winsock listener 與 connection-owner modules：WSAStartup/WSACleanup、socket-associated IOCP、AcceptEx、共用 operation-kind header、runtime completion key、tracked WSARecv、serialized WSASend chain/partial-send continuation、owned buffers、connection generation、closesocket cancellation、operation/result counters 與 destruction guards。尚未整合進 production runtime/worker pool。
- Queue close packet 不會被計為 data record；wait API 只回報 data packet count。
- JNI `dispatchAsync` descriptor 與 Java method 的三個 long + 兩個 ByteBuffer 參數一致。
- HTTP parser、chunked framing、input/body FIFO、response transaction/header serialization 保留為 transport-independent components。
- HTTP/1.1 parser hardening 已新增：field-value control/octet gate、exact-SP request-line parsing、ASCII URI-target validation、唯一 Host 與 IP-literal validation、嚴格 Content-Length/Transfer-Encoding list、CL+TE 拒絕、chunk-extension grammar、嚴格 chunk CRLF/trailer checks；input layer 保留 414/501 結果。後續 review 另補上 null zero-length body feed 的安全處理、chunked decoder 的 terminal failure state，以及只有 message_complete 才能進入 next request 的 input reset guard；最新 guard 的 exact-HEAD Windows CI 尚待完成。

## 4. Removed/retired Linux transport

已從產品 build/source tree 移除 POSIX socket wrapper/listener、epoll/eventfd/io_uring modules、synchronous connection reader/output writer、Linux connection/registry transport binding、舊 JNI connection-registry bridge，以及只測試上述 transport 的 native tests。保留獨立 HTTP parser/framing/body/response 演算法與 tests。

Java `CkartaNativeAsyncBridge` 目前仍是未接上 native transport 的 prototype，不會列入 build smoke tests，也不得宣稱 native connection bridge 已整合。

## 5. Test inventory (connection-owner cancellation fix verified in CI)

- Config valid/invalid；native error。
- Request lifecycle；request error/terminal races（Win32 threads）。
- Completion queue concurrent producer/capacity/blocked producer wakeup/close。
- HTTP parser/chunked/input/request-body/response serialization。
- 新增 HTTP parser security regressions：NUL/CTL/bare CR/LF/DEL、Host 缺失/重複/格式、request-line SP/HTAB/backslash/%-escape、CL 空值/逗號/overflow、TE list/duplicate chunked/non-final chunked/CL+TE、414/501 propagation、chunk extension 與 data/trailer CRLF。Follow-up tests cover request-target form/method association, terminal chunked failure reuse, `(NULL, 0)` body feeds for both Content-Length and chunked framing, and rejection of next-request reuse after malformed chunked framing.
- Winsock IOCP listener/connection loopback test：AcceptEx、accepted socket context/association、tracked WSARecv data、256 KiB WSASend transfer、peer EOF、submit disposition (`PENDING` vs immediate success)、pending WSARecv cancellation、raw Win32 completion status + `cancelled_by_close` classification、operation/result busy guards、listener close with pending accept；GitHub Actions run 980 passed environment verification、debug build/tests、release build 與 clean。
- Java AsyncContext、Servlet AsyncContext、ServletRequest async semantics。
- Java `NativeRequest` metadata layout/range validation and read-only buffer views。
- JNI/JVM smoke：Windows JDK 21 dynamic JVM load、兩筆 async dispatch、IOCP software completion、orderly stop。

## 6. Explicitly pending

- Production IOCP worker pool/sharding, multi-connection dispatch, global network completion drain, and integration with process/JVM shutdown.
- Broader closesocket-vs-success completion races, simultaneous receive/send cancellation, late completion/stale-generation tests, and global network shutdown drain.
- IPv6/dual-stack listener policy; the current standalone AcceptEx slice is IPv4-only.
- HTTP network input/output integration; the standalone connection owner exists but is not integrated with the HTTP state machines.
- TLS、static/proxy、complete HTTP server、Servlet mapping/container、Servlet 6.1 TCK。
- PowerShell isolated-PATH smoke 與獨立 clean Windows machine launch 仍待驗證；static PE import-closure audit 已由前一個 HEAD 的 Windows CI 執行成功。
- Fuzz/sanitizer、reproducible Windows benchmarks。

## 7. Verification status

GitHub Actions run 980（commit `1ba415f0e34b208f5f877f25902ae8dda5093d54`）已在 Windows Server 2022 / MSYS2 UCRT64 / Temurin JDK 21.0.13 完成所有 workflow steps：environment verification、debug build/tests、release build、clean。PE import-closure audit 在 debug 與 release 均通過；`Build and test` 中的 Winsock cancellation loopback 測試已通過。這是本輪修正的實際 Windows CI evidence。

使用者回報前一輪在本端實機上，MSYS2 UCRT64 + Windows JDK 21 的 smoke tests 已成功；未提供精確 HEAD、完整命令或 stdout，因此保留為 user-reported evidence，不作為本輪新增 connection-owner test 的驗證。GitHub Actions run 975（前一個 HEAD `02fd64401984bb244e3348e4f2e07f3b45bbdb74`）的 environment verification、debug build/tests、release build/PE import audit、clean 全部成功。

GitHub Actions 對該 baseline 的 run `52551936399` 在 `Verify UCRT64 environment` 失敗，原因是 MSYS2 shell 的 `PATH` 找不到裸命令 `javac`（`javac: command not found`）；Build and test/release steps 因前置步驟失敗而 skipped，並非 C compile/test 結果。已修正 workflow，改用 `JAVA_HOME` + `cygpath` 直接執行 `javac.exe` 與 `java.exe`。新 workflow run 仍須以實際結果確認修復。

本次新增 `scripts/audit_pe_dependencies.sh`，debug/release 會遞迴檢查 product EXE 與 JDK `jvm.dll` 的 static imports；前一個 HEAD 的 run 975 已在 Windows UCRT64 CI 通過該 audit。`scripts/verify-windows-runtime.ps1` 的 System32-only child PATH runtime smoke 尚未執行。

Run 976–979 的失敗原因與更正軌跡見上文及 `docs/WORK_LOG.md`。Run 980 已通過全部 Windows UCRT64 workflow steps；本次取消狀態修正有實際 Windows CI 證據。PowerShell isolated-PATH runtime probe 與獨立 clean Windows machine test 仍待執行。

## 8. Winsock/IOCP audit outcome

- The user reports that all smoke tests requested in the preceding session passed. The exact tested HEAD, commands, and raw outputs were not included in this handoff; preserve this as user-reported verification rather than independently reproduced evidence.
- The current software/JNI completion queue is a bounded single-consumer notification channel. It is not socket-attached and its destroy routine requires external producer/consumer quiescence.
- Current runtime shutdown stops Java admission/executor work, closes the software completion queue, then destroys the JVM. The standalone listener/connection modules track AcceptEx and WSARecv/WSASend operations, but there is no production network worker pool or global network completion drain yet.
- The standalone network slice uses a separate socket-associated IOCP; the software/JNI completion port remains independent.
- Corrected the cancellation premise: Microsoft Winsock overlapped-I/O guidance recommends closing the socket rather than directly canceling socket I/O. closesocket initiates cancellation but does not wait for completion; OVERLAPPED records and buffers remain live until each completion is dequeued. Do not make CancelIoEx the default Winsock socket-cancellation path.
- AcceptEx requires a fresh unbound/unconnected accept socket, a stable output buffer, and runtime retrieval of its extension function pointer through WSAIoctl. The initial design uses zero initial receive bytes and applies SO_UPDATE_ACCEPT_CONTEXT before publishing an accepted socket.
- The standalone listener/AcceptEx slice passed Windows UCRT64 CI run 959. Pre-connection-owner baseline run 975 passed environment verification, debug build/tests, release build/PE audit, and clean. Runs 976–979 captured the cancellation-status mismatch and the stale final assertion. Run 980 passed the complete Windows UCRT64 workflow (environment verification, debug build/tests, release build/PE audit, and clean) for the corrected connection-cancellation test.

## 9. Next gates

1. Expand standalone owner coverage for close-vs-success races, simultaneous receive/send, peer reset, multiple pending operations, stale-generation rejection, and exact-once retirement under concurrency.
2. Integrate completed receive spans with the existing HTTP parser/input state and response output cursor; add framing/pipelining/backpressure transport tests.
3. Add production IOCP workers/sharding and a global network drain, then integrate network shutdown with process/JVM shutdown.
4. TLS, Servlet routing/container, Servlet 6.1 TCK, fuzz/sanitizer, and reproducible Windows benchmarks remain later gates.

## 9. HTTP/1.1 parser hardening — core verification and follow-up pending

- Scope is the transport-independent HTTP parser, chunked decoder, input result propagation, regression tests, and their canonical policy/security documentation. Existing HTTP_FRAMING_POLICY.md and SECURITY_BASELINE.md own these requirements; no duplicate document was added.
- Policy: reject CL+TE outright as Ckarta's stricter anti-smuggling choice; preserve RFC-compatible identical Content-Length duplicates; reject malformed framing and request controls; unsupported but correctly delimited transfer-coding returns a distinct 501 result; overlong request-target returns a distinct 414 result.
- Host parser accepts an empty value as a syntactic value where the request-target does not define an authority. Absolute-form target authority matching and path canonicalization/filesystem containment are not implemented by this parser and remain separate security gates.
- The input layer carries 414/501 enum outcomes, but actual HTTP response serialization and close behavior are not integrated into the production Winsock path.
- Core parser/chunked/input commit `9f2b4584b4aa68b449f287304dc5b08dac684ca7` passed Windows UCRT64 Actions run 986 (ID `52648898130`): environment verification, Build and test, Release build and Clean generated build all succeeded. Debug and release PE audits each reported `CKARTA_PE_IMPORT_CLOSURE_OK roots=2`; both builds reported `CKARTA_BUILD_OK`.
- Run 985 had failed because the chunked input test fixture omitted the now-required Host field; the fixture correction passed in run 986. Run 988 also passed all steps after temporary failure diagnostics were added; those diagnostics have since been removed.
- Follow-up commit `5031d10f96a879a185870e7186c9aea72e3b5412` passed Windows UCRT64 Actions run 1003 (ID `52650530588`): environment verification, Build and test, Release build and Clean generated build all passed. It covers null zero-length body feeds, terminal chunked decoder failures and borrowed-span lifetime documentation.
- Commit `b720d1d7cd4b8a900419d57ebb8eaa358271227c`, including the input reset guard, passed Windows UCRT64 Actions run 1011 (ID `52650943046`) with every step successful.
- Request-target form/method validation and tests passed Windows UCRT64 Actions run 1017 (ID `52651811710`) on commit `2a84f24584053540f5979cf252f526779419acb3`; all steps including Build and test, Release build and Clean generated build succeeded. A subsequent CONNECT port-range guard plus regression was added in commits `7e0e4c13c38cbffb08caffc8cbeaf9cb210b9699` and `22566efa8db23b80c07113a47d5da17848e1e1af`; run 1019 (ID `52651970888`) passed every Windows UCRT64 workflow step. Commits after that source/test revision update documentation only; exact current documentation HEAD verification is run 1023.
- Neither the core run nor the follow-up changes verify production HTTP response status serialization/connection-close behavior, because Winsock is not yet wired to the HTTP state machines.
