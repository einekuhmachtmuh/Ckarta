# Last Work Report — 2026-12-30

## 1. 工作基準與本輪驗證

- Repository: `einekuhmachtmuh/Ckarta`
- Branch: `UCRT64-dev`
- 依根目錄 extensionless `WORKING_RULES` 指示，先讀 `docs/WORK_PROMPT.txt`、`DOCUMENT_MAP.md`、`WORK_STATE.md`，再檢查文件權責、JNI/runtime、IOCP、build、security 與 test 實作。
- 本分支的驗收平台是 Windows x64 / MSYS2 UCRT64 / OpenJDK 21。它目前仍是 JNI/software-completion smoke executable、transport-independent HTTP components，以及 standalone IPv4 Winsock/IOCP test slice；不是已完成的 production HTTP server。
- 本輪最後的程式／測試 revision 是 `04ead47b52be68610be323c17cc6fc3d4f5ec18e`；其 Windows UCRT64 Actions run [#1173](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/52670372748) 已完整成功。Environment verification、Debug Build and test、Release build、Clean、JDK/checkout post-job cleanup 均成功。
- OpenSSL 部署與 JNI teardown 基準 run [#1158](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/52668916781) 完整成功；live-owner stale-generation test 的 run [#1166](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/52669633647) 完整成功；multi-connection peer-reset test 的 run [#1171](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/52670102589) 完整成功。
- Run [#1179](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/52670560279) 亦已完整成功。從受測程式／測試 revision `04ead47b52be68610be323c17cc6fc3d4f5ec18e` 至該 HEAD 的 compare 僅列出文件變更，沒有 source、build script 或 test code 變更；因此 JNI mismatch regression 的完整驗證適用於目前保留的程式碼。後續文件修改仍以最新 Actions 狀態為準，不把尚未結束的 workflow 說成已通過。

## 2. 前次工作的覆核結果

### Peer reset 與 runtime lifetime

前次已完成的幾項修正經重新檢查，沒有發現仍待補做的等價項目：

- Peer-reset 測試不再只要求 Winsock error `WSAECONNRESET`。Windows IOCP 實際回報的 Win32 completion status 是 `ERROR_NETNAME_DELETED`（64）；connection owner 保留原始 completion status，不把 64 改寫成 10054。測試仍區分 remote reset、graceful EOF 及 local close cancellation。該回歸測試在 run [#1076](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/52661807794) 通過。
- Runtime storage lifetime、failed JVM destruction 後保留 VM/queue/callback binding、bootstrap shutdown join error 與 worker join admission shutdown 已於前次工作完成；run [#1115](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/52664812578) 通過完整 Windows UCRT64 workflow。

### 找到的缺口並已補上

雖然既有 shutdown join failure 已測試，但它不能代表其他兩個獨立 wait site 也被覆蓋。前次交接仍列出的 startup-failure bootstrap join 與 dispatch-worker join fault injection 確實尚未完成。本輪新增了 site-specific test seam 及對應測試，並在 run 1158 通過。

原先 fake `DestroyJavaVM` 的測試只驗證 Invocation API 返回 `JNI_ERR` 時 Ckarta 保留 VM/queue，沒有描述 JVM 部分拆解後，native publisher 仍可能存活的狀態。本輪把這項狀態納入 deterministic mock model，並分離成功與失敗 VM 測試；限制仍是 mock 無法重現 HotSpot 內部真正的部分 teardown 或 scheduler race。

## 3. JNI/runtime failure-path changes

- 在 `CKARTA_TEST_BUILD` 下新增 one-shot wait failure injection，分別指向 bootstrap-init join、dispatch-worker join、shutdown join；production ABI 不包含這些 test hooks。
- Bootstrap-init 測試以無效的 `JAVA_HOME` 子目錄使 JVM bootstrap 失敗，再在 bootstrap thread join site 注入 `WAIT_FAILED`。測試確認 thread、runtime 與 completion queue 保留，並先等待真實 thread 結束再做測試清理。
- Dispatch-worker 測試使 mock `AttachCurrentThread` 失敗，並在該 worker 的 join site 注入 `WAIT_FAILED`。test hook 複製 thread HANDLE，讓測試可等待實際 worker 結束；production failure path 仍保留 worker/runtime backing storage，不以測試清理方式改變產品策略。
- fake JVM lifecycle model 分別驗證成功及部分失敗：部分失敗會停止 admission、啟動 executor shutdown、釋放一項 mock resource，但仍留下 active native publisher；Ckarta 必須保留 VM pointer、queue 與 singleton callback binding。另一個獨立 mock VM 驗證 `JNI_OK` 的清理路徑。測試不會在部分拆解的 mock VM 上重試 DestroyJavaVM。
- Bootstrap-init join failure、dispatch-worker join failure 與 partial-JVM-teardown model 隨 run 1158 通過 Windows UCRT64。
- Live-owner stale-generation regression 隨 run 1166 通過；run 1171 也在包含此測試的 revision 上完整成功。它在 completion dequeue 後、retire 前暫時推進 live owner generation，要求 `ERROR_INVALID_DATA`、清除 receive slot，並釋放 result。
- Two-connection peer-reset regression 隨 run 1171 通過：兩個 accepted connections 都先持有 pending receive，兩端再分別 abortive-close；兩筆 IOCP completion 依各自 owner retire，outstanding operation 與 active connection count 歸零，兩個 owner 均能 destroy。
- JNI smoke completion identity 錯配測試新增 owner-token、lifetime-token、request-id、cycle-id 四種錯配；每項都要求 poll 回傳 unmatched `-3`、request 維持 RUNNING、runtime 不進入 shutdown。Run 1173 已完成並通過 Debug Build and test、Release build、Clean 及全部 post-job cleanup。

## 4. TLS/OpenSSL 規格覆核與正式化

### 原文件的缺漏

重新按 `WORKING_RULES` 指定順序讀取文件，無法從當時的規範可靠推出下列產品要求：TLS 預設啟用、TLS 是核心元件、OpenSSL 以外部 shared DLL 動態載入，以及 build 必須將兩個 DLL 複製至 executable 旁。因此這是文件上的真實缺漏，本輪已補入 canonical documents。

### 新的 normative contract

- TLS 是 C data plane 核心組件，不是 optional build feature。
- 產品預設配置必須啟用 TLS listener；預設 listener 缺少或無效的 certificate/key 時，configuration validation 或 startup 必須失敗，不得默默降級成 plaintext HTTP。
- 若提供 plaintext listener，必須是另外明確配置的 endpoint，不得繼承 TLS connection 的 secure attributes。
- UCRT64 選用 OpenSSL external shared DLLs，採 PE dynamic imports，不靜態連結 OpenSSL。
- TLS 的 SNI、有效 HTTP Host/authority、client-certificate authentication result 必須在授權前綁定至同一 request context。沒有實際 TLS negotiation，不得虛構 Servlet secure-transport attributes。

### build/deployment implementation

Repository 中沒有 `build.h`。DLL 複製是 build-time operation，應由既有唯一 build authority `scripts/build.sh` 實作，而不是新增或假定有一個 C header。

`scripts/build.sh` 現在：

1. 當 product/test source selection 包含 `c/tls/*.c` 時，以 `-Wl,-Bdynamic -lssl -lcrypto` 動態連結，並要求產生的 executable 直接匯入 `libssl-4-x64.dll`。
2. 檢查 executable 的 PE imports。只要直接匯入其中一個 OpenSSL DLL，或 TLS source 要求 OpenSSL，就必須同時部署以下兩個檔案：
   - `/ucrt64/bin/libcrypto-4-x64.dll`
   - `/ucrt64/bin/libssl-4-x64.dll`
3. 將兩個 DLL 複製至各該 executable 所在目錄，並以 byte comparison 確認 copy 未變更。即使 `libcrypto` 只由 `libssl` 傳遞匯入、未出現在 executable 的直接 import table，也會一起複製。
4. 在複製後由 recursive PE import audit 驗證 DLL dependency closure；不能以 developer 的 `/ucrt64/bin` PATH 作為產品 runtime fallback。
5. 同一 staging helper 適用 product 與 test executables。CI workflow 安裝 UCRT64 OpenSSL package。

### 真正執行過的部署測試

新增 `tests/build/openssl_import_probe.c`，以 `SSL_CTX_new(TLS_method())` 實際產生 `libssl` shared import。run 1158 log 明確顯示：

- `CKARTA_OPENSSL_DLL_STAGED` 將 `libcrypto-4-x64.dll` 及 `libssl-4-x64.dll` 從 `/ucrt64/bin` 複製到 `build/debug/tests`。
- PE audit 將 `libssl-4-x64.dll` 解析至 probe EXE 所在目錄；再將 `libcrypto-4-x64.dll` 解析至同一目錄，並檢查後續 imports。
- audit 最終報告 `CKARTA_PE_IMPORT_CLOSURE_OK roots=2`。
- child process 的 `PATH` 限定為 Windows `System32` 後，log 出現 `CKARTA_OPENSSL_APP_LOCAL_LOAD_OK ... path_scope=System32`；probe 成功退出。
- Debug Build and test、Release build、Clean 以及整個 run 1158 均成功。

這項 probe 驗證 dynamic import、DLL pair app-local copy、遞迴 PE closure 和 loader 可在沒有 UCRT64 PATH 時啟動。**它不是 TLS handshake 測試，也不表示產品 executable 已有 TLS。**

### 精確技術區分

PE 格式本身沒有規定 DLL 必須放在 EXE 旁。把 DLL 部署在 application directory 是 Ckarta 選擇的 application-local deployment policy，利用 Windows 對 unpackaged application 的 DLL search order：application directory 先於一般 PATH 搜尋。本專案的 PE dependency audit 與 PATH-restricted probe 已驗證這個政策。兩個 DLL 也不等於完整 OpenSSL runtime data：CA bundle、OpenSSL configuration、應用程式 certificate/private key 仍是分開的 runtime resources。

MSYS2 UCRT64 OpenSSL package metadata（本輪檢查版本 4.1.1-3）列出上述兩個 DLL，並聲明依賴 `mingw-w64-ucrt-x86_64-ca-certificates`。

## 5. 文件變更

本輪更新的 canonical documents：

- `docs/rules/PROJECT_CONTRACTS.md`：TLS core/default-on/no-silent-downgrade product contract。
- `docs/ARCHITECTURE.md`：在目標 C data-plane pipeline 中放入 TLS record/channel state machine。
- `docs/DESIGN_DECISIONS.md`：選定 UCRT64 OpenSSL shared DLL；TLS library 不再列為未決項目。
- `docs/CORE_CONFIGURATION_CANDIDATES.md`：將 TLS 配置標明為 core configuration，預設 TLS listener enabled。
- `docs/SECURITY_BASELINE.md`：default-on TLS、certificate/key fail-closed、SNI/Host/client-certificate binding 及不得虛構 secure attributes。
- `docs/BUILD_SYSTEM.md`：動態連結、DLL pair staging、PE audit 與 OpenSSL import probe 的具體規則。
- `docs/REFERENCE_SOURCES.md`：核實 MSYS2 package 與 Microsoft DLL search/security 文件及網址。
- `docs/DOCUMENT_MAP.md`：指定 TLS contract 與 OpenSSL build/deployment 的文件權責。
- `README.md`、`docs/WORKING_TREE.md`：明確區分「TLS 是核心預設產品契約」與「TLS implementation 尚未完成」。
- `docs/JNI_ABI.md`、`docs/REQUEST_HANDOFF.md`：記錄 JNI smoke completion identity tuple 的實際匹配規則，並區分 smoke validation 與 production network/Servlet lifecycle。
- `docs/CONNECTION_OWNERSHIP.md`：記錄 stale-generation completion 的 error/retire/lifetime semantics，以及已通過的雙 connection peer-reset regression。
- `docs/WORK_STATE.md`、`docs/WORK_LOG.md`、本報告：記錄缺漏、修正、測試與下一步。

未新增 `build.h`，也未改變 `WORKING_RULES` 的文件權責架構。

## 6. CI 歷史與目前測試結論

- Runs #1140–#1146 的中間提交曾因 `tests/jni/ck_runtime_completion_test.c` 的 unused variable `i` 違反 `-Werror` 而失敗。移除未使用變數後，run [#1147](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/52668349733) 成功。
- Run [#1151](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/52668444211) 已先驗證 JNI 新 fault-injection tests 與 OpenSSL conditional build helper。
- Run [#1153](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/52668813970) 驗證 OpenSSL import probe、app-local staging 與 PE closure。
- 最嚴格的完整驗證是 run [#1158](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/52668916781)，commit `14d81d77ce6f3993a262a7a124ef7e35a24feb0d`；所有 workflow steps 均成功。log 包含 DLL staging、PE resolution、System32-only load、JNI join failure diagnostics、`CKARTA_SMOKE_OK`、Debug `CKARTA_BUILD_OK` 及 Release `CKARTA_BUILD_OK`。
- Run [#1166](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/52669633647) 完整成功，驗證 stale-generation completion regression。
- Run [#1170](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/52670070555) 與 [#1171](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/52670102589) 完整成功；run 1171 的 revision 包含雙 connection peer reset、stale-generation test 及前述 JNI/OpenSSL changes。build script 的 Debug sequence 明確執行 `iocp-listener.exe`。
- Run [#1173](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/52670372748) 在包含四種 JNI completion identity mismatch assertions 的 code revision 上完成所有 workflow steps：environment verification、Debug Build and test、Release build、Clean、post-job cleanup 均成功。
- Run [#1179](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/52670560279) 亦完整成功。該 run 的 source/build/test revision 與 run 1173 相同，之後的修改為文件更新；因此程式碼與測試的完整驗證不受文件更新影響。最新文件提交會建立新的 Actions run，應另看其當前狀態。

## 7. 明確尚未完成／不可宣稱的部分

- 沒有 production TLS source、TLS record engine、handshake、certificate/key lifecycle、SNI host selection、client-certificate policy integration 或 TLS-to-HTTP byte-stream integration。default-on 是已正式化的目標產品契約，不是目前 smoke EXE 已提供 HTTPS 的事實。
- 沒有 production listener worker pool/sharding、multi-connection dispatch、global network completion drain，亦未把 request/owner/lifetime identity tokens 整合到 production completion handling。
- Winsock receive span 尚未接入 HTTP parser/input state；HTTP output cursor、pipelining、backpressure 與網路 response/close semantics 仍未整合。
- Servlet routing/security constraint enforcement、完整 Servlet container 與 Servlet 6.1 TCK 尚未完成。
- JNI fault injection 是 deterministic Win32/JNI boundary testing；不能證明每種 HotSpot partial teardown、hardware failure 或 scheduler race。
- OpenSSL probe 不是 TLS handshake/certificate validation 測試。CA bundle、OpenSSL config、應用程式 certificate/private key 的正式 deployment/configuration 尚待設計。
- 獨立 clean Windows machine deployment、完整 production PATH lockdown、fuzz/sanitizer profile 及 reproducible performance benchmark 仍是獨立驗收項目。

## 7A. 最新測試切片（等待 CI）

- 在 `tests/net/ck_iocp_listener_test.c` 的同一 connection loopback case 中，新增連續 receive-slot reuse：先 retire 前一筆（stale generation）completion，再 post 新 receive 並驗證新 payload 正常成功，接著再 post receive 並驗證 peer half-close 正常產生 EOF。
- 此變更位於 source/test commit `afce6bc2297159dde3277c9e7efa2d7ed5ea327d`。它是本報告最後更新時最新的程式／測試提交；Windows UCRT64 Actions 尚待完成，故尚不列為通過。
- 本測試不表示同方向多筆 WSARecv 可並行，也不表示所有 closesocket-vs-submit races 已覆蓋；其目標只是驗證 retire 後同一 live connection owner 可安全重複使用 receive slot。

## 8. 下一個工作順序

依 `WORK_STATE.md` 的 gates 繼續，不要跳過依賴順序：

1. 擴充 standalone connection-owner regression：repeated/multiple pending operations、更多 close-vs-success／concurrent close-submit schedules、exact-once retirement under concurrency。live-owner stale-generation rejection 與 two-connection peer-reset 已分別由 runs 1166、1171 驗證。
2. 將 connection-owner receive result 與 HTTP parser/input state、body view、response output cursor 整合；加入 framing、pipelining、backpressure、response status 與 close behavior 測試。
3. 實作 production IOCP worker pool/sharding 與 global network drain，整合 process/JVM shutdown。
4. 將既有 `request_id`／`owner_token`／`lifetime_token`／`cycle_id` identity tuple 串接到 production HTTP-to-Servlet async lifecycle，明確規定 token issuance/reuse、owner pin 與 storage lifetime。JNI smoke path 已有 value-only completion tuple validation；不能把它等同 production routing。
5. 按已決定的 OpenSSL shared-DLL contract 實作 TLS listener/handshake/data path、certificate/key loading、SNI/Host/client-certificate binding 與 TLS regression tests；預設配置必須啟用 TLS 且 fail closed。
6. 完成 Servlet routing/security constraints，再進行 Servlet 6.1 TCK。
7. 之後處理 fuzzing、sanitizer、clean-machine deployment 與 benchmark gates。

## 9. 已核實的外部參考

MSYS2 Packages, *Package: mingw-w64-ucrt-x86_64-openssl*, UCRT64 repository，版本 4.1.1-3；核對 DLL filenames 與 package dependency metadata：
https://packages.msys2.org/packages/mingw-w64-ucrt-x86_64-openssl?repo=ucrt64

Microsoft, *Dynamic-link library search order*；unpackaged app 的標準 safe search order 把 application directory 放在 PATH 之前：
https://learn.microsoft.com/en-us/windows/win32/dlls/dynamic-link-library-search-order

Microsoft, *Dynamic-Link Library Security*；說明 DLL search path poisoning / preloading risk 與安全載入建議：
https://learn.microsoft.com/en-us/windows/win32/dlls/dynamic-link-library-security

既有 Winsock/IOCP/JNI/Servlet 規格與 source references 持續由 `docs/REFERENCE_SOURCES.md` 維護。
