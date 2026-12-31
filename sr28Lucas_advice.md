# Ckarta（`UCRT64-dev` 分支）Swarm 交叉驗證與深度審計報告

- **檢視目標**：`https://github.com/einekuhmachtmuh/Ckarta/tree/UCRT64-dev`
- **基準 Commit**：`5096d78`（`Update compile.log`，前一個程式碼驗證節點為 `95da3e3`）
- **驗證方式**：分三個獨立面向（1. HTTP／回應／設定／錯誤模組與 ASan+UBSan 實測；2. Winsock IOCP 並發與 OpenSSL TLS 安全；3. JNI 生命週期、軟體完成佇列、Java Servlet 適配器與建置／CI 安全）進行交叉複核與深度挖洞。

---

## 1. 專案總覽與目前邊界

| 類別 | 檔案範圍 | 約略行數 | 現況說明 |
| :--- | :--- | ---: | :--- |
| **C 產品程式碼** | `c/**/*.[ch]` | 14,221 | 涵蓋設定檔、HTTP 解析/Chunked/回應、OpenSSL TLS、Winsock IOCP、JNI Runtime、軟體完成佇列 |
| **Java 產品程式碼** | `java/**/*.java` | 2,160 | `CkartaRuntime`、`NativeRequest` 與 Servlet Async 語意適配器；`container`、`session`、`web` 仍僅有 `.gitkeep` |
| **測試程式碼** | `tests/**/*` | 10,144 | 24 個原生 C 測試與 6 個 Java 測試，含錯誤注入、生命週期競態與本機迴路測試 |
| **設計與規則文件** | `docs/**/*` | 9,152 | 規範細緻，明確界定元件驗證與正式整合之區隔 |

**核心邊界**：所有 `c/net/*` 與 TLS 傳輸元件皆**尚未接上 `c/core/main.c`**。目前 `ckarta.exe` 僅執行兩筆寫死請求（`GET /handoff-one`、`GET /handoff-two`）的 JNI 啟動煙霧測試，TLS `SSL_CTX` 僅於啟動期做設定預檢，未開啟監聽埠。

---

## 2. 第一輪結論的 Swarm 交叉複核表

下表針對初版檢查的 11 項關鍵結論逐一以 `file:line`、文件與實測重新判定：

| # | 初版結論 | 複核結果 | 精確證據與修正說明 |
| :-: | :--- | :---: | :--- |
| 1 | `Transfer-Encoding: chunked` 寫死 `connection_close_required = 0` 而遺失 `Connection: close` | **已確認（非預期 Bug）** | `c/http/ck_http_parser.c:534-535` 寫死 `= 0`；`docs/HTTP_FRAMING_POLICY.md` 無此捨棄政策；`tests/http/ck_http_parser_test.c:146-174` 未測 chunked + close 組合；ASan/UBSan 實測重現。 |
| 2 | `valid_host()` 未檢查埠號範圍且非 HTTP/1.1 回 400 | **已確認** | `c/http/ck_http_parser.c:260-263, 282-284` 僅驗數字字元，實測 `example.test:999999999` 與 `[::1]:` 皆通過；`parse_request_line()`（`:138-139`）對非 `HTTP/1.1` 一律映射為 400。 |
| 3 | `ck_config_load_file()` 堆疊占用約 40 KB | **已確認** | `gcc -Wstack-usage=4096` 在 `-O0` 與 `-O2` 皆實測為 **41,312 bytes**（`c/config/ck_config.c:708, 759-760`）。 |
| 4 | 7 個可攜式 C 測試在嚴格警告 + ASan/UBSan 全數通過 | **已確認** | `http-parser`、`http-chunked`、`http-input`、`http-request-body`、`http-response`、`config-load`、`error` 皆 0 Warning 且通過。 |
| 5 | `ck_iocp_completion_router` 在 `sealed` 後熱路徑仍反覆加全域鎖 | **已確認** | `c/net/ck_iocp_completion_router.c:196-205` 每次 completion 必鎖 `router->lock`，Accept 路徑（`:226-235`）再鎖第二次。`seal()` 後路由表不可變，改原子 Release/Acquire 即可完全免鎖讀取。 |
| 6 | `ck_iocp_tls_transport` 持鎖呼叫 I/O（鎖階風險）且 64 次 pump 上限有停滯風險 | **部分確認（修正）** | **無死結／鎖階反轉**：`ck_net_connection_dispatch_completion`（`c/net/ck_iocp_connection.c:260`）呼叫 `handler()` 前已釋放 `connection->lock`，鎖階嚴格為 `transport->lock -> connection->lock`。但**持鎖呼叫 Winsock 擴大競爭**與 **64 次上限靜默退出（`:7, 91-335`）之停滯風險已確認**。 |
| 7 | `ck_iocp_connection_registry` `publish()` 在全域鎖下 $O(N)$ 線性掃描 | **已確認** | `c/net/ck_iocp_connection_registry.c:152-191` 為查重無法提早中斷，必掃滿 `registry->capacity`。 |
| 8 | `main.c` 僅執行 2 筆寫死請求煙霧測試 | **已確認** | `c/core/main.c:199-202, 271, 362-392, 419`，未引入任何 `c/net/*`。 |
| 9 | `CkartaRuntime` 單執行緒／佇列 16、`container`/`session`/`web` 為空、`dispatch` 未實作 | **已確認** | `CkartaRuntime.java:17, 70-76`；`CkartaServletAsyncContext.java:63-81`。 |
| 10 | `log/compile.log` 頻繁進版控且含本機路徑 | **已確認** | 連續 6 筆 `Update compile.log` commit；檔內 60 行含 `/e/coding`；`.gitignore` 僅忽略 `/build/`。 |
| 11 | `ck_jni_runtime` DLL 強化與 `SRWLOCK`、`ck_completion_queue` 合併喚醒健全 | **部分確認（新發現缺口）** | `AddDllDirectory` + `LoadLibraryExW` 與 `SRWLOCK` 設計正確，無 JNI LocalRef 洩漏；但 `ck_completion_queue_destroy` 未等待 `waiting_producers`、`close()` 失敗會卡死等待端，且 `load_jvm` 堆疊達 192 KiB（詳見第 3 節）。 |

---

## 3. Swarm 深度審計新發現的問題（依嚴重度分級）

### 高嚴重度（High）

1. **HTTP 回應允許 `204` / `304` 攜帶非空 Body 與 `Content-Length`（RFC 9112 §6.3 脫同步風險）**
   - **位置**：`c/output/ck_http_response.c:6-9, 93-122, 136-152, 169-180`
   - **機制**：`ck_http_response_valid_status()` 接受所有 `200..599`，未對 `204 No Content` 與 `304 Not Modified` 禁止寫入 Body 或省略 `Content-Length`。實測設定狀態 `204` 並寫入 5 bytes 後，會序列化出 `HTTP/1.1 204 \r\nContent-Length: 5\r\n\r\n`。在 Keep-Alive 連線上送出此類回應將引發 HTTP 回應邊界錯位。
   - **修補方向**：針對 `204`/`304`（及未來 `HEAD` 請求）在 `write_body()` 拒絕非零寫入，並在 `serialize_headers()` 對 `204` 省略 `Content-Length`。

2. **`consumer->lock` 競爭時會直接丟棄已建立的新連線（Spurious Accept Drop）**
   - **位置**：`c/net/ck_iocp_connection_consumer.c:145-148`、`c/net/ck_iocp_accept_dispatch.c:337-350`
   - **機制**：`ck_net_iocp_connection_consumer_publish()` 使用 `TryEnterCriticalSection(&consumer->lock)`，只要遇上鎖競爭就回傳 `-ERROR_BUSY`；呼叫端 `ck_net_accept_dispatch_publish_socket()` 將任何非零回傳視為致命拒絕並立即關閉剛 `AcceptEx` 成功的有效連線。由於應用端執行緒在 `accept_next`、`next_input`、`WSARecv` 系統呼叫與每次接收的 $O(N)$ 掃描期間都持有 `consumer->lock`，高併發下會頻繁誤殺正常連線。
   - **修補方向**：將待接收佇列與活躍連線表拆鎖（或改用無鎖／短臨界區佇列），避免 `publish()` 因讀取路徑持鎖而回傳 `-ERROR_BUSY`。

3. **`ck_completion_queue_destroy()` 未等待 `waiting_producers` 排空（契約違規即 UAF/UB）**
   - **位置**：`c/completion/ck_completion_queue.c:103-106, 301-333`
   - **機制**：`push_wait()` 維護 `queue->waiting_producers` 計數，但 `destroy()` 只等待 `active_waiters == 0`（`:311-320`），未等待 `waiting_producers == 0` 就直接 `CloseHandle`、`DeleteCriticalSection` 並 `memset` 清零。若任一呼叫端未於外部先 join 所有被 `WakeAllConditionVariable` 喚醒的生產者，甦醒中的生產者會存取已銷毀的鎖。
   - **修補方向**：在 `destroy()` 內同步等待 `waiting_producers == 0`（搭配條件變數通知）作為縱深防禦。

4. **`ck_completion_queue_close()` 投遞 `CLOSE_KEY` 失敗時會永久卡死消費者與關機流程**
   - **位置**：`c/completion/ck_completion_queue.c:266-282`
   - **機制**：函式先設 `queue->closed = 1` 並喚醒生產者，再呼叫 `PostQueuedCompletionStatus(..., CLOSE_KEY, NULL)`。若該次投遞失敗，函式回傳錯誤，但 `closed` 已為 `1`（阻擋後續 `push`）且 `close_notification_posted` 仍為 `0`；原本阻塞在 `GetQueuedCompletionStatusEx(..., INFINITE)` 的消費者與等待 `waiters_drained` 的 `destroy()` 將永久死結（除非呼叫端重試 `close()`）。
   - **修補方向**：投遞失敗時回滾或提供明確重試語意，並在 `destroy()` 迴圈重試投遞 `CLOSE_KEY` 直到成功或確認無等待者。

5. **`ck_native_publish_completion()` 持有 `SRWLOCK` 共享鎖進入阻塞等待**
   - **位置**：`c/jni/ck_jni_runtime.c:328-336, 574-592`
   - **機制**：`AcquireSRWLockShared(&native_completion_lock)` 跨越會阻塞於 `SleepConditionVariableCS` 的 `ck_completion_queue_push_wait()`。現行關機順序仰賴 `ck_completion_queue_close()` 必須先成功，否則 `ck_native_completion_queue_unbind()` 的 `AcquireSRWLockExclusive` 會無限期阻塞。

---

### 中嚴重度（Medium）

6. **`CkartaServletInputStream.read(ByteBuffer)` 錯誤修改 `limit` 而非推進 `position`**
   - **位置**：`java/org/ckarta/servlet/CkartaServletInputStream.java:251-282`（關鍵行 `:280`）
   - **機制**：收到 `BodySource.DATA` 時執行 `buffer.limit(initialPosition + bytesRead)` 而非 `buffer.position(initialPosition + bytesRead)`。這違反 `ReadableByteChannel` 與 Jakarta Servlet 6.1 `ServletInputStream.read(ByteBuffer)` 契約，不僅讓 `position` 原地踏步，還會永久縮減呼叫端緩衝區的 `limit`。

7. **`ck_net_iocp_tls_transport_destroy()` 局部失敗後不可重試，會卡死資源回收**
   - **位置**：`c/net/ck_iocp_tls_transport.c:723-741`
   - **機制**：依序呼叫 `clear_completion_handler`（`:723`）→ `ck_tls_session_destroy`（`:730`）→ `registry_release`（`:736`），但未記錄各步驟完成狀態。若後兩步任一失敗，重試 `destroy()` 時會在 `:723` 因 handler 已被清除而永久回傳 `-ERROR_INVALID_DATA`，導致 lease、session、event 與緩衝區無法釋放。

8. **`ck_net_iocp_completion_router_destroy()` 在鎖外檢查 `active_callbacks` 的競態視窗**
   - **位置**：`c/net/ck_iocp_completion_router.c:294-339` 對照 `:189-205`
   - **機制**：`destroy()` 於鎖外檢查 `active_callbacks == 0`（`:294`），隨後才加鎖設 `initialized = 0`（`:334`）並立即 `free(router->routes)`（`:337`）。若外部執行緒排空不完全，遲來的回呼可能在此視窗內讀到已釋放的 `routes`。應在加鎖設 `initialized = 0` 後再二次檢查 `active_callbacks == 0`。

9. **`ck_iocp_connection_consumer` 每次明文接收皆在全域鎖下進行 $O(N)$ 掃描與記憶體複製／釋放**
   - **位置**：`c/net/ck_iocp_connection_consumer.c:30-49, 416-452`
   - **機制**：每次 RECEIVE 完成都持 `consumer->lock` 線性掃描整個 `consumer->capacity`，並在鎖內執行 `ck_net_http_input_accept_receive`（`memcpy` + `free`），直接放大高嚴重度第 2 項的 `-ERROR_BUSY` 丟連線問題。

10. **`ck_config_set_tls_server_ip_address()` 未驗證 IP 格式**
    - **位置**：`c/config/ck_config.c:287-325, 465-480`
    - **機制**：僅檢查非空與 `strlen <= 45`，實測 `"not-an-ip!!"` 可通過設定載入（直到 OpenSSL `X509_VERIFY_PARAM_set1_ip_asc` 階段才失敗）。

11. **Chunked Trailer 位元組上限有 +1 Off-by-One 誤差**
    - **位置**：`c/http/ck_http_chunked.c:323-342`
    - **機制**：上限檢查每次迴圈只執行一次，當 `trailer_bytes == 16383` 遇到 `\r\n` 時會連加兩次至 `16385`（超過 `CK_HTTP_CHUNKED_MAX_TRAILER_BYTES = 16384`），已實測重現。

12. **`tests/config_load_test.c` 存在假陽性回歸測試**
    - **位置**：`tests/config_load_test.c:315, 334-337`
    - **機制**：第 315 行已呼叫 `ck_config_destroy(&incomplete_config)` 將 `class_path` 設為 `NULL`，第 334 行又拿它測試 `tls-server-ip-address-duplicate.conf`。該測試只是因為 `ck_config_load_file()` 在 `:724` 提前回報 `"configuration is not initialized"` 而通過，根本沒開啟或解析該 fixture。

13. **TLS 靜態 CRL 過期斷線風險、Wildcard SAN 放行與 TLS 1.2 密碼套件未釘選**
    - **位置**：`c/tls/ck_tls_engine.c:250-254, 313-347, 456-470`
    - **機制**：CRL 僅於 `SSL_CTX` 初始化時一次性載入，過期後將導致 mTLS 全面 fail-closed；伺服器身分預檢未設 `X509_CHECK_FLAG_NO_WILDCARDS`；未呼叫 `SSL_CTX_set_cipher_list()` 限制 TLS 1.2 弱套件（完全依賴發行版 OpenSSL 預設值）。

14. **Servlet Async 逾時與監聽器實作缺口**
    - **位置**：`java/org/ckarta/servlet/CkartaServletAsyncContext.java:29, 34, 104-126, 150-154, 200-226`
    - **機制**：`setTimeout()` 接受任意負值且全專案無任何計時排程器觸發 `core.timeout()`；`createListener()` 對任意類別呼叫 `setAccessible(true)`；`CLIENT_DISCONNECT` 與 `SHUTDOWN` 在 `fireListener()` 中靜默忽略。

15. **`ck_runtime_load_jvm()` 單函式堆疊占用 192 KiB 且未正規化 `JAVA_HOME`**
    - **位置**：`c/jni/ck_jni_runtime.c:161-190`
    - **機制**：配置三個 `wchar_t[32768]`（合計 196,608 bytes）於啟動執行緒堆疊，且未去除 `JAVA_HOME` 尾端反斜線或檢查是否為絕對路徑。

16. **CI 供應鏈固定度與 PE 審計盲區**
    - **位置**：`.github/workflows/build-smoke.yml:19-37`、`scripts/audit_pe_dependencies.sh:97-110, 139-144`
    - **機制**：GitHub Actions 使用可變版本標籤（`@v4`、`@v2`）、缺少最小權限 `permissions:` 宣告、`update: true` 導致建置不可重現，且 CI 未執行 `scripts/verify-windows-runtime.ps1`；PE 審計將 OpenSSL DLL 視為未遞迴檢查的葉節點，且未檢查 `GUARD_CF`。

---

### 低嚴重度（Low）與程式碼衛生項目

- **`NativeRequest.java:108-114, 124-130`**：`connectionCloseRequired()` 與 `metadataSlice()` 使用絕對索引 `0`-based offset，忽略呼叫端傳入 `ByteBuffer` 的非零 `metadata.position()`。
- **`c/jni/ck_jni_runtime.c:647-736, 489, 521`**：每次派發都重複呼叫 `FindClass` / `GetStaticMethodID`（應於啟動時快取 GlobalRef 與 `jmethodID`）；`option_string[4096]` 限制 classpath 長度，且 `ignoreUnrecognized = JNI_TRUE` 會靜默忽略錯誤 JVM 參數。
- **`c/http/ck_http_parser.c:15-32, 321-351`**：`span_equal_ci()` 使用受 locale 影響的 `tolower()`；`CONNECT` 允許埠號 `0`；absolute-form 允許僅有 `scheme:`（如 `GET a: HTTP/1.1`）。
- **`c/config/ck_config.c:930-953, 755-773`**：`ck_config_dump()` 輸出字串未跳脫引號／換行；設定檔最後一行無換行符時若含內嵌 `\0` 會靜默截斷。
- **`c/net/ck_iocp_listener.c:414-438, 542-596` & `ck_iocp_connection.c:99-103`**：`listener->lock` 跨 `AcceptEx`/`setsockopt`/`closesocket` 系統呼叫持有；連線 generation 遞增未像 Registry 採 CAS 預先阻擋 `INT64_MAX` 溢位。
- **`c/http/ck_http_request_body.c:41-50, 195-204`**：`eof`/`error` 後零長度寫入仍回成功，`is_finished()` 未包含 `error` 狀態。

---

## 4. 經交叉驗證的工程亮點

- **HTTP 反走私基礎紮實**：嚴格拒絕 `CL+TE`、重複或非末位 `chunked`、chunked 參數、衝突或溢位 `Content-Length`、obs-fold、裸 CR/LF/NUL/CTL 與 HTTP/0.9；解析器與 chunked 解碼器均強制終端失敗語意。
- **零 JNI 參考洩漏與健全的原子狀態機**：`ck_jni_runtime.c` 每條路徑皆正確 `DeleteLocalRef` 並包裹 `ExceptionCheck`/`ExceptionClear`；`ck_request.c` 的 `RUNNING -> FAILING -> FAILED` 採 `acq_rel`/`acquire` CAS 發布錯誤；`ck_worker_args.ownership_state` 在 join 失敗時安全交接所有權。
- **嚴格的執行期與建置強化**：全專案以 `-std=c11 -Wall -Wextra -Wpedantic -Werror -fstack-protector-strong` 編譯並啟用 `HIGH_ENTROPY_VA`、`DYNAMIC_BASE`、`NX_COMPAT`；`jakarta.servlet-api-6.1.0.jar` 釘選 SHA-256；`jvm.dll` 採 `AddDllDirectory` + `LoadLibraryExW` 安全載入。
- **嚴謹的 TLS 與 IOCP 所有權設計**：強制 TLS 1.2+、停用壓縮／重協商／Ticket／0-RTT、雙重檢查 mTLS 憑證與驗證結果、正確的 BIO-pair 銷毀順序，以及 `connection->lock` 在回呼前釋放的乾淨鎖階。

---

## 5. 驗證限制（未涵蓋範圍）

- 本次交叉驗證於 Linux 沙盒執行，**未實際編譯或執行 Windows / MSYS2 UCRT64 Winsock/IOCP/JNI 二進位檔**（Windows 執行期驗證依據為 repo 內的 `log/compile.log` 與 `docs/WORK_STATE.md` 紀錄）。
- 尚未對 `ck_http_parser` / `ck_http_chunked` 執行 libFuzzer 模糊測試，也未對 `ck_http_request_body` 執行 TSan（ThreadSanitizer）並發壓測。
- `/ucrt64/bin/libcrypto-4-x64.dll` 與 `libssl-4-x64.dll` 二進位檔本體不在原始碼庫中，無法檢驗其內部相依與緩解旗標。

---

## 6. 建議優先修復清單

| 優先級 | 項目 | 目標檔案 |
| :---: | :--- | :--- |
| **P0** | 修復 `Transfer-Encoding: chunked` 遺失 `Connection: close` | `c/http/ck_http_parser.c:535` |
| **P0** | 禁止 `204` / `304` 回應寫入 Body 與輸出 `Content-Length` | `c/output/ck_http_response.c` |
| **P0** | 修復 `CkartaServletInputStream.read(ByteBuffer)` 改推進 `position` | `java/org/ckarta/servlet/CkartaServletInputStream.java:280` |
| **P0** | 移除 `consumer_publish()` 因 `TryEnterCriticalSection` 競爭誤殺新連線的設計 | `c/net/ck_iocp_connection_consumer.c:145` |
| **P1** | 修補 `ck_completion_queue` 的 `waiting_producers` 銷毀等待與 `close()` 失敗卡死 | `c/completion/ck_completion_queue.c:266-333` |
| **P1** | 移除 `ck_iocp_completion_router` `sealed` 後熱路徑鎖與 `destroy()` 競態視窗 | `c/net/ck_iocp_completion_router.c:196-339` |
| **P1** | 讓 `ck_net_iocp_tls_transport_destroy()` 可安全重試，並處理 64 次 pump 上限 | `c/net/ck_iocp_tls_transport.c:91, 723-741` |
| **P1** | 修正 `tests/config_load_test.c:334` 假陽性測試與 `valid_host()`／IP 驗證／trailer +1 誤差 | `tests/config_load_test.c`、`ck_config.c`、`ck_http_parser.c`、`ck_http_chunked.c` |
| **P2** | 清理 `log/compile.log` 版控、釘選 GitHub Actions SHA 與最小 `permissions:`、補上可攜式模組 Linux ASan/UBSan CI Job | `.github/workflows/build-smoke.yml`、`.gitignore` |
