# Ckarta 工作現況

本文件只描述 UCRT64-dev 的 current state、實作邊界、尚未驗證事項與下一個 gates；不取代 Git history。

## 1. Product baseline

- 唯一產品平台：Windows x64 / MSYS2 UCRT64（MinGW-w64 GCC + UCRT）。
- Native API：documented Win32/Winsock/IOCP；C baseline C11。
- JVM：Windows OpenJDK 21；Servlet target：Jakarta Servlet 6.1。
- TLS 是 C data plane 的核心組件，預設配置必須啟用 TLS listener；不得默默降級成 plaintext。OpenSSL 選定為 UCRT64 shared-DLL implementation。這是目標產品契約，不代表 TLS source/handshake 已實作。
- Linux/POSIX backend、pthread、epoll、eventfd、io_uring 與 Linux CI 不構成 acceptance requirements。
- Nginx reference 1.30.4：`017cf98dcce217946572a896f0992370475e189f`。
- Tomcat reference 11.0.25：`cbe6e15ee81e2fc6232954292a80cca5d1e84009`。

## 2. Build state

- 已新增唯一 build implementation：`scripts/build.sh debug|release|clean`。
- root Makefile 僅提供 `make test/debug/release/clean` thin aliases。
- Windows JDK JNI include path 使用 `include` + `include/win32`；不得使用 `include/linux`。
- Windows Actions workflow 使用 Windows 2022、MSYS2 UCRT64、Windows JDK 21，僅觸發 UCRT64-dev。
- Build target 是 JNI/software-completion smoke、transport-independent HTTP core，以及 standalone Winsock listener/connection、HTTP ingress/egress adapters 的 product compile + loopback tests；不是完整 Web server。
- `scripts/build.sh` 已有條件式 OpenSSL PE import 檢查與 app-local DLL staging：當 executable 匯入 OpenSSL 時，複製 `libcrypto-4-x64.dll` 與 `libssl-4-x64.dll` 至其旁；若選入 `c/tls/*.c` 卻未匯入 `libssl-4-x64.dll` 則 build fail；兩個 DLL 仍會一併部署。另有 `tests/build/openssl_import_probe.c` 以動態 `libssl` import 觸發該 staging 分支，並在 `PATH=System32` 下執行；此 probe 驗證部署，不代表產品 TLS 已實作。
- Windows UCRT64 workflow 安裝 `mingw-w64-ucrt-x86_64-openssl`；目前 no-TLS smoke build 不會因此宣稱使用 OpenSSL。
- Debug/release 會自動遞迴 audit `ckarta.exe` 與 Windows JDK 21 `jvm.dll` 的 static PE imports；build 使用 `-fstack-protector-strong` 並要求 PE ASLR/NX flags。Debug/release PE audit 均驗證 DllCharacteristics=`0x0160`（HIGH_ENTROPY_VA、DYNAMIC_BASE、NX_COMPAT）；run 1059/1061/1076/1077/1078 通過。Release 另有 isolated-PATH PowerShell runtime probe。

## 3. Implemented source slices

- JNI runtime 使用 `_beginthreadex`、Win32 thread handles、CRITICAL_SECTION/CONDITION_VARIABLE。Java completion callback 不再接收 native queue pointer；C 端以 process-singleton SRWLOCK binding 解析 bounded queue，且只有 DestroyJavaVM 成功後才 unbind。若 DestroyJavaVM 或 bootstrap-thread join 失敗，closed queue/JVM module/runtime lock/borrowed class-path storage 都保留；main 的 config/runtime/request storage 改為 static duration，不能再透過 stack return 或 config cleanup 失效。
- JVM 從 `JAVA_HOME\bin\server\jvm.dll` 透過 `LoadLibraryExW`／`GetProcAddress` 動態載入；`ck_runtime_t` 保存符合 JNI `JNICALL` signature 的 `ck_jni_create_java_vm_fn_t`，並在 module unload 前清空。避免 Linux JNI linker/rpath。
- Completion queue 是 64-record bounded ring；ring 用 CRITICAL_SECTION 保護，producer backpressure 使用 CONDITION_VARIABLE；獨立 IOCP 以不同 completion key 發布 data/close packets。
- `c/net/ck_iocp_worker.c` implements the low-level network IOCP worker pool and is compiled into the product source set. Its two-worker AcceptEx/shutdown loopback test is separate; `main()` does not start it and the production listener/HTTP dispatch path is not wired.
- 新增 standalone IPv4 Winsock listener、connection-owner、HTTP ingress 與 egress adapters：listener/connection 負責 WSAStartup/WSACleanup、socket-associated IOCP、AcceptEx、tracked WSARecv、serialized WSASend、generation、close cancellation 與 destruction guards；`ck_iocp_http_input` copy-and-releases retired RECEIVE results into bounded per-reader storage；`ck_iocp_http_output` serializes a finished response and submits it through the connection owner's copied-send chain. Both adapters have loopback tests, but neither is wired to production runtime/worker dispatch.
- Queue close packet 不會被計為 data record；wait API 只回報 data packet count。
- JNI `dispatchAsync` descriptor 與 Java method 的三個 long + 兩個 ByteBuffer 參數一致。
- HTTP parser、chunked framing、input/body FIFO、response transaction/header serialization 保留為 transport-independent components；standalone `ck_iocp_http_input` 與 `ck_iocp_http_output` 分別有 receive-input 與 response-send loopback bridge tests。Production listener/worker dispatch、HTTP response status/close policy與 Servlet response facade 尚未接通。
- HTTP parser security hardening 包含 field-value control/octet gate、exact-SP request-line parsing、ASCII URI-target validation、唯一 Host 與 IP-literal validation、嚴格 Content-Length/Transfer-Encoding list、CL+TE 拒絕、chunk-extension grammar、嚴格 chunk CRLF/trailer checks；input layer 保留 414/501 結果。Follow-up tests cover target form/method association, CONNECT port range, terminal chunked failure, `(NULL, 0)` body feeds, rejected-message reuse, and explicit HTTP/0.9 GET/HEAD request-line rejection (passed Windows UCRT64 runs 1059 and 1061).

## 4. Removed/retired Linux transport

已從產品 build/source tree 移除 POSIX socket wrapper/listener、epoll/eventfd/io_uring modules、synchronous connection reader/output writer、Linux connection/registry transport binding、舊 JNI connection-registry bridge，以及只測試上述 transport 的 native tests。保留獨立 HTTP parser/framing/body/response 演算法與 tests。

Java `CkartaNativeAsyncBridge` 目前仍是未接上 native transport 的 prototype，不會列入 build smoke tests，也不得宣稱 native connection bridge 已整合。

## 5. Test inventory (connection-owner cancellation fix verified in CI)

- Config valid/invalid；native error。
- Request lifecycle；request error/terminal races（Win32 threads）。
- Completion queue concurrent producer/capacity/blocked producer wakeup/close。
- HTTP parser/chunked/input/request-body/response serialization。
- 新增 HTTP parser security regressions：NUL/CTL/bare CR/LF/DEL、Host 缺失/重複/格式、request-line SP/HTAB/backslash/%-escape、CL 空值/逗號/overflow、TE list/duplicate chunked/non-final chunked/CL+TE、414/501 propagation、chunk extension 與 data/trailer CRLF。Follow-up tests cover request-target form/method association, terminal chunked failure reuse, `(NULL, 0)` body feeds for both Content-Length and chunked framing, and rejection of next-request reuse after malformed chunked framing.
- Winsock IOCP listener/connection loopback test：AcceptEx、accepted socket context/association、tracked WSARecv data、256 KiB WSASend transfer、graceful peer EOF、remote abortive peer reset、submit disposition (PENDING vs immediate success)、pending WSARecv cancellation、raw Win32 completion status and cancelled_by_close classification、operation/result busy guards、listener close with pending accept；same-connection receive+send completion and close retirement passed run 1061；peer reset/EOF/local cancellation passed run 1076；live-owner stale-generation rejection passed run 1166；two simultaneous connections with pending receives and peer resets passed run 1171；sequential receive-slot reuse passed run 1184；16 loopback iterations racing receive submit, send submit and two concurrent closes passed run 1189. The connection-owner tests do not establish exhaustive schedule coverage or production IOCP integration.
- IOCP HTTP ingress bridge loopback：retired RECEIVE result copy-and-release、body span ack lifetime、Content-Length fragmentation、pipelined request retention、fragmented headers、chunked CRLF split carry、incomplete-request EOF；Windows UCRT64 run 1197 passed.
- IOCP HTTP egress bridge loopback：finished response header/body serialization、owned WSASend submission、final SEND result consumption/release、Interlocked prepare/submit/complete states、caller-controlled close-after-send；Windows UCRT64 run 1204 passed. The test verifies exact small-response wire bytes; it does not force partial-send or backpressure conditions.
- Java AsyncContext、Servlet AsyncContext、ServletRequest async semantics。
- Java `NativeRequest` metadata layout/range validation and read-only buffer views。
- JNI/JVM smoke：Windows JDK 21 dynamic JVM load、兩筆 async dispatch、IOCP software completion、orderly stop。
- Low-level IOCP worker-pool loopback：兩個 worker dispatch AcceptEx completion、建立 accepted connection owners、驗證 shutdown 後拒絕新 receive/send submission，最後 close/destroy owners 並停止 workers；這是獨立 test harness，不等於 production server integration。
- JNI completion identity mismatch regression：分別注入錯誤 owner_token、lifetime_token、request_id、cycle_id；每筆都必須 dequeue 為 unmatched（-3），request 保持 RUNNING，且不觸發 runtime shutdown；後續正確 tuple 才可進行 terminal state transition。Windows UCRT64 run 1173 的 Debug Build and test、Release build、Clean 及 post-job cleanup 全部成功。
- 新增 bootstrap-init join failure 與 dispatch-worker join failure 的指定注入點；測試另外模型化 DestroyJavaVM 部分拆解後仍有 native publisher 存活的狀態，並以獨立成功 VM 測試 JNI_OK 清理路徑。這些測試已由 run 1158 通過。OpenSSL app-local deployment probe 亦在同一 run 成功：動態匯入 libssl、stage libssl/libcrypto pair、遞迴 PE audit，並以 child PATH 限定 System32 執行。

## 6. Explicitly pending

- Production listener/worker wiring and worker sharding/ownership policy, generation-protected connection registry, multi-connection HTTP dispatch, global network completion drain, and integration with process/JVM shutdown. The low-level worker-pool module and its two-worker loopback test exist, but are not connected to the production runtime.
- Broader closesocket-vs-success schedules across additional operation interleavings and the global network shutdown drain remain pending. Targeted concurrent submit-vs-duplicate-close coverage passed run 1189; sequential receive-slot reuse passed run 1184. Live-owner stale-generation and two-connection peer-reset regressions passed runs 1166 and 1171; one same-connection simultaneous receive/send cancellation case passed run 1061; peer-reset distinction passed run 1076.
- Standalone network connection owner validates completion key and connection generation, but request/owner/lifetime tokens are not yet integrated into network completions; production dispatch must validate cross-layer identities.
- Protocol upgrade and TLS are not implemented; their state/identity rules are recorded as preconditions in cancellation/security documents.
- IPv6/dual-stack listener policy; the current standalone AcceptEx slice is IPv4-only.
- Standalone IOCP HTTP ingress/egress adapters 已有 loopback tests，但 production listener/worker dispatch、HTTP response status mapping、response facade integration 與 close/drain policy 仍 pending。
- TLS、static/proxy、complete HTTP server、Servlet mapping/container、Servlet 6.1 TCK。
- PowerShell isolated-PATH smoke 與獨立 clean Windows machine launch 仍待驗證；static PE import-closure 與 DllCharacteristics mitigation audits 在 run 1059/1061/1076/1077/1078 的 debug/release builds 均成功。
- Fuzz/sanitizer、reproducible Windows benchmarks。

## 7. Verification status

GitHub Actions run 980（commit `1ba415f0e34b208f5f877f25902ae8dda5093d54`）已在 Windows Server 2022 / MSYS2 UCRT64 / Temurin JDK 21.0.13 完成所有 workflow steps：environment verification、debug build/tests、release build、clean。PE import-closure audit 在 debug 與 release 均通過；`Build and test` 中的 Winsock cancellation loopback 測試已通過。這是本輪修正的實際 Windows CI evidence。

最新 Windows UCRT64 run 1158（ID `52668916781`，source/build/test commit `14d81d77ce6f3993a262a7a124ef7e35a24feb0d`）在 Windows Server 2022 / MSYS2 UCRT64 / Temurin JDK 21.0.13 完成所有 workflow steps：environment verification、Debug Build and test、Release build、Clean、post-job cleanup 均成功。該 HEAD 包含 bootstrap-init join failure、dispatch-worker join failure、partial-JVM-teardown mock 及 OpenSSL dynamic import probe。probe 實際觸發 `libssl` import，將 `libssl-4-x64.dll` 與 `libcrypto-4-x64.dll` 複製到測試 EXE 旁，通過遞迴 PE import-closure audit，且在 child `PATH` 僅含 Windows `System32` 時成功啟動。這證明 app-local DLL deployment path 在該 UCRT64 runner 上可用；不代表產品 TLS listener/handshake 已實作。最終 branch HEAD `2ecd249e96a90d6e477004619552572c7a35d123` 相對受測 commit 僅有 README.md、REFERENCE_SOURCES.md、WORKING_TREE.md 三項文件變更（compare: 3 commits, 3 files），沒有 source/build/test 變更。

Windows UCRT64 run 1173（ID 52670372748，test commit 04ead47b52be68610be323c17cc6fc3d4f5ec18e）已完成所有 workflow steps：environment verification、Debug Build and test、Release build、Clean、JDK/checkout post-job cleanup 均成功。Debug test 中的四種 JNI completion identity mismatch assertions 因而已在 Windows 上實際執行並通過。

Windows UCRT64 run 1184（ID 52671063623，source/test commit afce6bc2297159dde3277c9e7efa2d7ed5ea327d）完成所有 workflow steps，驗證同一 live connection 在上一筆 receive completion retire 並釋放 result 後，可重新 post receive、接收新 payload，再次 post receive 並辨識 graceful EOF。

Windows UCRT64 run 1189（ID 52675728496，source/test commit e894d4f4cc593f661e4f52dbc74606c131168b85）完成所有 workflow steps：environment verification、Debug Build and test、Release build、Clean、JDK/checkout post-job cleanup 均成功。新增的 16 輪 loopback concurrency regression 在 Debug Build and test 中實際執行並通過。

Windows UCRT64 run 1197（ID 52677104166，tested HEAD `04155aa275531e6f0f0b4c7479e5e7450e24a577`）完整成功：UCRT64 environment verification、Debug Build and test、Release build、Clean、JDK/checkout post-job cleanup 全部通過。Debug log 包含 PE mitigation flags `00000160`、PE import closure `roots=2`、`CKARTA_SMOKE_OK` 與 `CKARTA_BUILD_OK`；此 HEAD 含 standalone IOCP HTTP input adapter 及 loopback regression。

Windows UCRT64 run 1204（ID `52678482812`，tested HEAD `0d87fdcd9d38b3b7471a74b796aff42fc23fe4d8`）完整成功：environment verification、Debug Build and test、Release build、Clean、JDK/checkout post-job cleanup 全部通過。該 HEAD 含 `ck_iocp_http_output`，其 loopback regression 驗證 response headers/body wire bytes、owned SEND completion result consumption/release 與 Interlocked state transitions。

Pre-fix runs 1193/1194 的 Debug build 在 PE mitigation audit 遇到 `make Error 141`。已確認 `set -o pipefail` 下 awk 讀到 DllCharacteristics 後提前 exit，令上游 printf 收到 SIGPIPE；audit 現改為讀完 objdump output 再結束。修正後 exact HEAD run 1197 全部 steps 成功。

使用者回報前一輪在本端實機上，MSYS2 UCRT64 + Windows JDK 21 的 smoke tests 已成功；未提供精確 HEAD、完整命令或 stdout，因此保留為 user-reported evidence，不作為本輪新增 connection-owner test 的驗證。GitHub Actions run 975（前一個 HEAD `02fd64401984bb244e3348e4f2e07f3b45bbdb74`）的 environment verification、debug build/tests、release build/PE import audit、clean 全部成功。

GitHub Actions 對該 baseline 的 run `52551936399` 在 `Verify UCRT64 environment` 失敗，原因是 MSYS2 shell 的 `PATH` 找不到裸命令 `javac`（`javac: command not found`）；Build and test/release steps 因前置步驟失敗而 skipped，並非 C compile/test 結果。已修正 workflow，改用 `JAVA_HOME` + `cygpath` 直接執行 `javac.exe` 與 `java.exe`。新 workflow run 仍須以實際結果確認修復。

本次新增 `scripts/audit_pe_dependencies.sh`，debug/release 會遞迴檢查 product EXE 與 JDK `jvm.dll` 的 static imports；前一個 HEAD 的 run 975 已在 Windows UCRT64 CI 通過該 audit。`scripts/verify-windows-runtime.ps1` 的 System32-only child PATH runtime smoke 尚未執行。

Run 976–979 的失敗原因與更正軌跡見上文及 `docs/WORK_LOG.md`。Run 980 已通過全部 Windows UCRT64 workflow steps；本次取消狀態修正有實際 Windows CI 證據。PowerShell isolated-PATH runtime probe 與獨立 clean Windows machine test 仍待執行。

GitHub Actions run 1059（ID `52657364472`，commit `1a1360875d18ffc39f495518e4f4a23e0b585415`）通過 environment verification、Debug Build and test、Release build、Clean；涵蓋 pointer-free JNI queue binding、fatal completion status test、HTTP/0.9 rejection tests、stack protector 及 PE mitigation audit。Run 1061（ID `52657987940`，commit `d8f3319b456c8b1447b58d4208c2778a659f93e0`）通過所有 steps，包含 simultaneous receive/send cancellation。Run 1063（ID `52658710347`，commit `138e4c67664f739c31bdbf06953f3a31d76a3c4c`）通過所有 steps，fatal-status test 斷言 runtime 設置 shutdown_requested=1 與 shutdown_status=-ERROR_INVALID_DATA。Run 1076（ID `52661807794`，commit `7167ddd5410c6d35f998facffce210fc27bf44c7`）通過 peer-reset 改正後的 Debug tests、Release build 與 Clean；Run 1077（ID `52661892439`，commit `481f26d9b5f9a21aaa1734b1049ee3b4cd105e23`）及 run 1078（ID `52661948688`，commit `3a33bcef4f05eb3a999681013055e8a8c241f4a5`）通過 runtime-storage lifetime 修正與所有 tests。所有 run 的 debug/release PE audit 均報告 flags=00000160，PE import closure roots=2。

GitHub Actions run 1076 (ID `52661807794`) passed the peer-reset regression. Runs 1077/1078 passed runtime storage-lifetime fixes. Run 1098 (ID `52663138209`, commit `f62fcd842b43b152a78131728307805f4484ac61`) passed pinned-runtime reinitialization rejection and worker-join admission shutdown. Run 1104 (ID `52663459919`, commit `2b27cfa35439952d48a9a1bc66d7777f03c0da0a`) passed bootstrap shutdown join-error persistence; run 1105 (ID `52663495993`, commit `0b424687d87ec66bf04ab37e1ce5997119133fdd`) passed the final diagnostic string revision. All runs completed environment verification, Debug Build and test, Release build and Clean. PE audits again reported flags=00000160 and import closure roots=2.

## 8. Winsock/IOCP audit outcome

- On 2026-12-30 the user supplied UCRT64 real-machine output containing CKARTA_PE_AUDIT_ROOT_OK, CKARTA_PE_IMPORT_CLOSURE_OK roots=2, app-local OpenSSL load, Servlet async API/request, native request, Java ready/stop, smoke and build success markers. The supplied scope explicitly says production worker/runtime integration is pending. The exact local command and tested HEAD were not supplied, so this remains user-reported evidence, distinct from Actions run 1189. Failure/join diagnostic markers in that log are not treated as unhandled failures because the same log proceeds through successful smoke/build markers.
- The current software/JNI completion queue is a bounded single-consumer notification channel. It is not socket-attached and its destroy routine requires external producer/consumer quiescence.
- Current runtime shutdown stops Java admission/executor work, closes the software completion queue, then destroys the JVM. The standalone listener/connection modules track AcceptEx and WSARecv/WSASend operations. A low-level network worker pool exists as a compiled source component with a standalone two-worker test, but it is not started by `main()` or integrated into production dispatch; no production network completion drain exists.
- The standalone network slice uses a separate socket-associated IOCP; the software/JNI completion port remains independent.
- Corrected the cancellation premise: Microsoft Winsock overlapped-I/O guidance recommends closing the socket rather than directly canceling socket I/O. closesocket initiates cancellation but does not wait for completion; OVERLAPPED records and buffers remain live until each completion is dequeued. Do not make CancelIoEx the default Winsock socket-cancellation path.
- AcceptEx requires a fresh unbound/unconnected accept socket, a stable output buffer, and runtime retrieval of its extension function pointer through WSAIoctl. The initial design uses zero initial receive bytes and applies SO_UPDATE_ACCEPT_CONTEXT before publishing an accepted socket.
- The standalone listener/AcceptEx slice passed Windows UCRT64 CI run 959. Pre-connection-owner baseline run 975 passed environment verification, debug build/tests, release build/PE audit, and clean. Runs 976–979 captured the cancellation-status mismatch and the stale final assertion. Run 980 passed the complete Windows UCRT64 workflow (environment verification, debug build/tests, release build/PE audit, and clean) for the corrected connection-cancellation test.

## 9. Next gates

1. Continue expanding standalone connection-owner tests for additional repeated/multiple-operation and closesocket-vs-success schedules, with exact-once retirement under concurrency. The targeted 16-iteration concurrent receive/send-submit versus duplicate-close regression passed run 1189; it is not exhaustive schedule coverage. Live-owner stale-generation rejection and two simultaneous peer-reset connections are verified by runs 1166 and 1171.
2. 將已測試的 standalone HTTP ingress/egress adapters 接入 production listener/IOCP worker dispatch 與 connection registry；驗證 production partial-send/backpressure、status/close mapping、response facade 與 request identity publication。
3. Integrate the existing low-level IOCP worker pool with production listener/connection ownership, then add worker sharding policy and a global network drain before integrating network shutdown with process/JVM shutdown.
4. Carry the existing request identity tuple (`request_id`, `owner_token`, `lifetime_token`, `cycle_id`) through the production HTTP-to-Servlet async path, with explicit token issuance/reuse and owner pin/lifetime rules. The JNI smoke path already publishes and matches this tuple; it is not yet connected to a production network request/Servlet lifecycle registry.
5. Implement the TLS listener/handshake/data path using the selected OpenSSL shared DLLs, default-on configuration, certificate/key loading, SNI/Host/client-certificate binding and TLS regression suite. The debug import probe verifies app-local DLL deployment; no production TLS engine is implemented.
6. Implement Servlet routing/security constraints and run the Servlet 6.1 TCK.
7. Add fuzzing, sanitizer profile, clean-machine deployment and reproducible Windows benchmarks as separate verification gates.

## 10. HTTP/1.1 parser hardening — core verified; integration follow-ups pending

- Scope is the transport-independent HTTP parser, chunked decoder, input result propagation, regression tests, and their canonical policy/security documentation. Existing HTTP_FRAMING_POLICY.md and SECURITY_BASELINE.md own these requirements; no duplicate document was added.
- Policy: reject CL+TE outright as Ckarta's stricter anti-smuggling choice; preserve RFC-compatible identical Content-Length duplicates; reject malformed framing and request controls; unsupported but correctly delimited transfer-coding returns a distinct 501 result; overlong request-target returns a distinct 414 result.
- Host parser accepts an empty value as a syntactic value where the request-target does not define an authority. Absolute-form target authority matching and path canonicalization/filesystem containment are not implemented by this parser and remain separate security gates.
- The input layer carries 414/501 enum outcomes, but actual HTTP response serialization and close behavior are not integrated into the production Winsock path.
- Core parser/chunked/input commit `9f2b4584b4aa68b449f287304dc5b08dac684ca7` passed Windows UCRT64 Actions run 986 (ID `52648898130`): environment verification, Build and test, Release build and Clean generated build all succeeded. Debug and release PE audits each reported `CKARTA_PE_IMPORT_CLOSURE_OK roots=2`; both builds reported `CKARTA_BUILD_OK`.
- Run 985 had failed because the chunked input test fixture omitted the now-required Host field; the fixture correction passed in run 986. Run 988 also passed all steps after temporary failure diagnostics were added; those diagnostics have since been removed.
- Follow-up commit `5031d10f96a879a185870e7186c9aea72e3b5412` passed Windows UCRT64 Actions run 1003 (ID `52650530588`): environment verification, Build and test, Release build and Clean generated build all passed. It covers null zero-length body feeds, terminal chunked decoder failures and borrowed-span lifetime documentation.
- Commit `b720d1d7cd4b8a900419d57ebb8eaa358271227c`, including the input reset guard, passed Windows UCRT64 Actions run 1011 (ID `52650943046`) with every step successful.
- Request-target form/method validation and tests passed Windows UCRT64 Actions run 1017 (ID `52651811710`) on commit `2a84f24584053540f5979cf252f526779419acb3`; all steps including Build and test, Release build and Clean generated build succeeded. A subsequent CONNECT port-range guard plus regression was added in commits `7e0e4c13c38cbffb08caffc8cbeaf9cb210b9699` and `22566efa8db23b80c07113a47d5da17848e1e1af`; run 1019 (ID `52651970888`) passed every Windows UCRT64 workflow step. Commits after that source/test revision update documentation only; exact current documentation HEAD verification is run 1023.
- The standalone adapter/run verifies receive-to-input buffer lifetime only; it does not verify production dispatch, HTTP response status serialization/connection-close behavior, or the response output cursor.


## 11. Security review follow-up — current implementation boundary

- R1/R2: request descriptor validation bounds metadata/body lengths to INT32_MAX and tokens/request IDs to INT64_MAX before JNI conversions. The previous queue pointer encoded as jlong was removed; Java now publishes only value fields and C resolves its private queue under SRWLOCK. Future Java-to-C entry points still require per-argument review.
- R3: direct inspection of every current c/jni C/H file found no GetObjectArrayElement loop and found DeleteLocalRef on all current runtime class/DirectByteBuffer paths. The attachment's ART-specific default 512-entry number is not applied to Windows OpenJDK 21. General loop-local-ref release rules are explicit in RUNTIME_ENGINEERING/JNI_ABI.
- R4: the current checked-call helper checks pending exceptions; ExceptionDescribe is debug-only and ExceptionClear occurs only after detection/translation. Per-callsite coverage remains a future review requirement.
- R5: FATAL category and controlled-shutdown distinction already existed in EXCEPTION_HANDLING_RESEARCH/ERROR_STATE_MATRIX. Unknown private JNI completion status previously became request-level INTERNAL/500; it now requests controlled shutdown and returns CK_RUNTIME_COMPLETION_FATAL. Run 1063 asserts the request remains RUNNING with no ordinary error and that shutdown_requested/shutdown_status are set. This does not claim arbitrary memory corruption can be detected.
- R6: current chunked decoder already enforces bounded extension syntax, exact CRLF for data/trailer termination, and terminal failure state; existing tests cover malformed extension/CRLF and decoder reuse. No duplicate parser was added.
- R7: parser only accepts HTTP/1.1; explicit GET/HEAD versionless HTTP/0.9 rejection tests passed run 1059 and 1061.
- R8: Servlet security constraint merging, URL-pattern rules, method omissions and uncovered-method behavior are pre-implementation requirements; no current Servlet security-constraint implementation was found in the current build scope.
- R9/R10: standalone connection owner retains operations/buffers and checks completion key/generation. Ordinary concurrent receive/send completion and one simultaneous receive/send cancellation/close retirement case passed run 1061. Graceful EOF, abortive peer reset and local close cancellation are distinct; the reset case passed run 1076 while preserving raw Win32 status 64. Broader close-vs-success races, peer disconnect, global drain and request/owner/lifetime token integration remain pending.
- R11/R12/R13: protocol upgrade and TLS are not implemented. New state-object/cancellation, SNI/Host/client-certificate co-binding, truthful secure-protocol attributes and no-SecurityManager isolation constraints were added to canonical lifecycle/security/project-contract documents.
- R14: UCRT64 build now requests stack protector plus PE HIGH_ENTROPY_VA/DYNAMIC_BASE/NX_COMPAT and checks corresponding DllCharacteristics bits. PIE/Full RELRO are ELF terms and are not claimed for PE. ASan/UBSan remain pending a separately verified Clang/LLVM build profile; not enabled or claimed in the GCC UCRT64 profile.

All source/test/build changes in the peer-reset, runtime-storage-lifetime and failure-injection follow-up passed Windows UCRT64 run 1115. Documentation-only handoff commit 6494185d950b49ace14b6981e012d1cb8c6cb93a passed run 1121 (ID 52665537254), and final documentation HEAD 4187296122e06be0660167b7b9cacd7d8b7956fe passed run 1122 (ID 52666113094); both completed environment verification, Debug Build and test, Release build and Clean. Sanitizer, PowerShell isolated-PATH, clean-machine runtime and production network integration remain unverified.

## 12. JNI bootstrap/runtime storage lifetime correction

- Review found an actual use-after-free path not covered by the previous handoff: after DestroyJavaVM failure, ck_runtime_destroy refused to free the completion queue, but ck_runtime_init startup-failure rollback still unconditionally destroyed the queue/lock and cleared runtime. In addition, main originally held runtime/config/request objects on the stack; even a no-op ck_runtime_destroy could not keep that backing storage alive after main returned. Some shutdown-failure branches also freed the borrowed config.class_path while runtime remained pinned.
- ck_runtime_init now confirms bootstrap-thread join before cleanup. A failed join records the error, requests shutdown and preserves the runtime/queue/lock/handle. After a successful join, it only calls ck_runtime_destroy when runtime->vm == NULL; a retained live VM prevents cleanup.
- main gives config/runtime/request data static duration. All post-runtime error exits use cleanup_runtime_if_safe: destroy runtime first, then free the config/class-path allocation only if runtime synchronization was actually destroyed. This prevents both stack-lifetime invalidation and premature config cleanup.
- ck_runtime_dispatch_async_smoke now allocates its worker record on the heap. If its join fails, it does not free the record and documents that the caller must retain runtime/request/body storage until process exit. This exceptional path intentionally leaks until process termination rather than risking worker UAF. Worker-join failure marks shutdown_requested/shutdown_status so the bootstrap thread stops admission and later submission attempts are rejected. ck_runtime_init requires a zero-initialized unused runtime and rejects a runtime whose sync_initialized flag remains set, preventing a caller from reinitializing or overwriting a pinned object.
- ck_runtime_shutdown now persists a failed bootstrap WaitForSingleObject status in shutdown_status, emits a diagnostic and preserves runtime/queue/handle storage; it does not signal teardown success on a failed join.
- tests/jni/ck_runtime_completion_test.c verifies that ck_runtime_destroy preserves runtime/queue while vm != NULL, rejects reinitializing the pinned runtime, and performs cleanup after the VM pointer is cleared. It now also uses a fake JNI Invocation API vtable to inject DestroyJavaVM JNI_ERR then JNI_OK, proving failed destroy retains vm/queue/callback binding and success unbinds/clears them. A separate invalid Win32 thread HANDLE drives the real ck_runtime_shutdown WAIT_FAILED path, asserting ERROR_INVALID_HANDLE persistence and retained runtime/queue/handle.
- Windows UCRT64 run 1077 (ID 52661892439) and run 1078 (ID 52661948688) passed runtime-storage lifetime changes. Run 1098 (ID 52663138209) passed pinned-runtime reinitialization rejection and worker-join admission shutdown. Run 1104 (ID 52663459919) passed shutdown join-error persistence; run 1105 (ID 52663495993) passed the final diagnostic format. New failure-injection tests passed run 1113 (ID 52664632513, commit 52e0e95ef522e484932d1f26e07921e4f23292d8) and final full workflow run 1115 (ID 52664812578, commit 8fb5f7791ee1ee21f7859f4138c3ceaa0c38bcd0). Run 1115 log shows the expected `CKARTA_SHUTDOWN_JOIN_ERROR wait=4294967295 os_error=6`; Debug Build and test, Release build, Clean and PE audits all passed. The fake JVM vtable test verifies JNI_ERR retention and JNI_OK release. These are deterministic injected API results; actual in-JVM failure caused by HotSpot internals and arbitrary scheduler/hardware failures remain outside the simulated cases. Documentation-only commit 6494185d950b49ace14b6981e012d1cb8c6cb93a passed run 1121 (ID 52665537254), and final documentation HEAD 4187296122e06be0660167b7b9cacd7d8b7956fe passed run 1122 (ID 52666113094); no source/test changes were made after the run-1115 tested source commit.

## 13. TLS product contract and follow-up implementation

- Product contract: TLS is a core C data-plane component and the default configuration must enable a TLS listener. A missing/invalid default certificate configuration must not silently downgrade to plaintext; any plaintext listener must be a separately explicit endpoint.
- OpenSSL is selected through the UCRT64 external shared DLLs, not static linkage. The current package file names are `/ucrt64/bin/libcrypto-4-x64.dll` and `/ucrt64/bin/libssl-4-x64.dll`; the build stages both beside each executable when its PE imports either OpenSSL DLL, or when a selected TLS source requires `libssl`. The build script requires a direct `libssl-4-x64.dll` import for any selected `c/tls/*.c` source and recursively audits the application-local DLL dependency closure.
- This branch still contains no TLS implementation, production listener, TLS handshake, certificate lifecycle, SNI/Host binding or TLS-to-HTTP stream integration. OpenSSL DLL staging is a build rule, not evidence of functional TLS. The dedicated dynamic-import probe and app-local loading/PE-closure verification passed Windows UCRT64 run 1158.
- The repository has no `build.h`. Runtime DLL copying belongs to the canonical build implementation `scripts/build.sh`, not a C header; `docs/BUILD_SYSTEM.md` owns the exact behavior.
- Additional JNI test coverage now injects failures at the separate bootstrap-init and dispatch-worker wait sites. The partial teardown mock records stopped admission, started executor shutdown, one released internal resource and a still-active native publisher after `JNI_ERR`; that runtime and callback binding remain pinned. A separate mock VM validates the successful `JNI_OK` path. This remains a deterministic model and cannot reproduce internal HotSpot teardown races.
- The bootstrap/dispatch join-failure tests, partial-JVM-teardown model and OpenSSL app-local import/load probe passed full Windows UCRT64 run 1158. The stale-generation and multi-connection peer-reset regressions passed runs 1166 and 1171. JNI completion tuple mismatch tests (wrong owner/lifetime/request/cycle identifiers) passed full Windows UCRT64 run 1173. Current branch HEAD is documentation-only beyond the tested source/test revision; its current documentation verification run is tracked separately.

## 14. IOCP worker-test link correction and concurrency-security review

- Previous HEAD `5f90480c2f4ccddda346a221d944a5836966f663` failed Windows UCRT64 Actions run 1208 while linking `iocp-worker`. The test called five public `ck_net_connection_*` APIs implemented in `c/net/ck_iocp_connection.c`. That file was already present in the product PRODUCT_SOURCES; the defect was that the test's separate compile_test source list omitted it. PE import-closure and OpenSSL app-local probes passed before the linker error; native tests did not run after the failure.
- Commit `9846f00b2c16d0bc11d6bd8c4d2e66811628871c` adds `c/net/ck_iocp_connection.c` to the test link inputs. No API, ABI, or implementation function changed. At the time this section was first recorded, Actions run 1209 was still in progress; its later complete success is recorded in section 15.
- Added concurrency-security rules to `docs/rules/RUNTIME_ENGINEERING.md` and `docs/THREAD_MODEL.md`, with evidence and exact URLs in `docs/REFERENCE_SOURCES.md` and a security cross-reference in this file.
- Reviewed Apache httpd CVE-2019-0217 (threaded `mod_auth_digest` identity race), Tomcat CVE-2024-50379/56337 (same-resource concurrent access and incomplete mitigation), and Tomcat CVE-2024-52317 (HTTP/2 request/response recycling mix-up). The repository's Tomcat 11.0.25 reference is newer than affected releases; Ckarta does not yet implement HTTP/2. No Ckarta exposure is inferred.
- Supporting peer-reviewed studies: Lu et al. (ASPLOS 2008), Qiu et al. (MSR 2022), and Llorente-Vazquez et al. (IEEE Access 2023). Their findings are not generalized beyond their study scopes.
- Production listener/HTTP/Servlet integration, connection registry, global network drain, and process/JVM shutdown ordering remain pending.

## 15. IOCP worker link correction verification

- Windows UCRT64 Actions run 1209 (ID `52682938648`, tested source HEAD `9846f00b2c16d0bc11d6bd8c4d2e66811628871c`) completed successfully: environment verification, Debug Build and test, Release build, Clean, and all post-job cleanup steps passed.
- The Debug log shows the full `make test` target completed with `CKARTA_BUILD_OK mode=debug`; the build script links `iocp-worker` and then executes `build/debug/tests/iocp-worker.exe` in that target. The same run completed the Release build and its PE audit with `CKARTA_BUILD_OK mode=release`.
- The fix therefore has Windows UCRT64 CI evidence for both linking and executing the worker test, not only compiler success. The run does not establish production listener/worker dispatch or global network drain.
- Documentation-only HEAD `102ba9eb8904efb63b1fd4ff47346befe2726278` triggered run 1210; its status is tracked separately and does not change the code/test revision verified by run 1209.

## 16. Build-failure scope clarification and documentation CI

- scripts/build.sh already listed c/net/ck_iocp_connection.c in the product PRODUCT_SOURCES array. The failure was confined to the separately enumerated compile_test iocp-worker inputs; adding the same translation unit there fixed the test executable's unresolved references.
- Documentation run 1210 (ID 52683508079, HEAD 102ba9eb8904efb63b1fd4ff47346befe2726278) completed successfully. Runs 1211 (ID 52683937966), 1212 (ID 52684001763) and 1213 (ID 52684114604) were queued/in progress at the last check; their conclusions remain unverified here.
- The source/build fix is verified by run 1209. Documentation-only commits do not substitute for source-level production integration or expand the worker test's coverage beyond its explicit two-worker loopback schedule.


## 17. Security follow-up: IOCP retirement ordering and Servlet callback ownership

- Audited the user-supplied checklist against the existing canonical contracts. IOCP OVERLAPPED/buffer lifetime, close cancellation and drain ordering; HTTP request framing and borrowed-span lifetime; C11 memory-order/multi-field invariants; JNI thread/reference/queue lifetime; and config/error cleanup were already addressed by specialist documents. No duplicate global rule or new specialist document was required.
- No concrete defect was confirmed in the current CkartaAsyncContext terminal-arbitration/recycle path during this scoped review: terminal state is claimed once, listener delivery is guarded once, and cycle bindings are invalidated after terminal processing. This is not a full Servlet 6.1 conformance review; production Context reuse and cross-layer request ownership remain integration gates.
- Confirmed a lock-boundary defect in CkartaServletInputStream: ReadListener callbacks were invoked while holding listenerLock. The implementation now snapshots the listener under that lock and invokes application code outside it using one serialized per-stream callback queue. Readiness/error-interest registration also occurs outside the lock because a source may notify synchronously.
- Fixed the competing-close check/use race in the same stream: an atomic close gate makes BodySource.close at-most-once. Tests cover lock availability during all three callbacks, non-overlap of data/error callbacks with a two-thread Executor, and two concurrent close callers.
- Added a Winsock loopback schedule that completes and dequeues both RECEIVE and SEND before closesocket, then retires the successful operations afterward. The test checks success status/data preservation and that operation/result ownership prevents early destruction.
- Added future response-header security requirements. The current serializer has no arbitrary application header setter, so no present response-splitting vulnerability is inferred. Any future header/reason-phrase API must validate RFC 9110 field syntax and reject CR/LF/NUL/control-octet injection before any bytes are sent, with wire-level tests. RFC 9112 §11.1 and RFC 9110 §§5.1/5.5 are linked from the canonical docs.
- Code commits: f4c848ce7b31ea062b7cc9fc45640b6825cf215b (IOCP schedule and callback lock fix) and cbf1cabe1f555c68a5c2e285320375938e908668 (callback serialization and atomic source close). Commit f4c848c passed Windows UCRT64 Actions run #1215 (ID 52686490833); commit cbf1cabe passed run #1216 (ID 52686730069), including environment verification, Debug Build and test, Release build, Clean and all post-job cleanup.
- No local MSYS2 UCRT64 or Windows execution is available in this editing environment. No local native compile, Java execution, Windows loopback, PE audit or PowerShell deployment test is claimed.
