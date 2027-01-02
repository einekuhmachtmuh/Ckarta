# Ckarta JNI ABI 基線

本文件固定 JNI（Java Native Interface，Java 原生介面）邊界；完整成本研究見 docs/JNI_COST_MODEL.md，thread ownership 見 docs/THREAD_MODEL.md。

## 1. 定位

JNI ABI（應用程式二進位介面）是 C 資料平面與 Java Servlet 容器之間的最小邊界。第一階段禁止建立萬用 JNI API。

## 2. Invocation

正式產品由 C main() 啟動 JVM。

Oracle JNI Invocation API：
https://docs.oracle.com/en/java/javase/21/docs/specs/jni/invocation.html

主要 API：JNI_CreateJavaVM、DestroyJavaVM、AttachCurrentThread、DetachCurrentThread、GetEnv。

## 3. Descriptor 與生命週期

第一階段採 process-local request descriptor；Java 不直接接收 descriptor struct 或 native pointer。

固定欄位：
- `abi_version`：ABI 版本。
- `struct_size`：實際大小，用於版本／布局檢查。
- `feature_flags`：功能旗標。
- `ownership_flags`：owner／borrow 語意。
- `owner_token`：C owner 的邏輯識別。
- `lifetime_token`：native storage 有效期間的識別。
- `request_id`：request 邏輯識別。
- `metadata`／`metadata_length`：C-owned compact canonical request metadata view；目前由 method、target、protocol 三個 big-endian 32-bit length 加上 bytes 與一個 connection-close flag 組成，Java 一次取得 DirectByteBuffer 後以 slice view 存取，不逐欄建立 header object。
- `body`／`body_length`：C-owned native bytes；`body_length == 0` 時 `body` 可為 NULL；非零長度仍須 `body != NULL` 且 `body_length <= INT32_MAX`，以符合目前 DirectByteBuffer boundary。

descriptor 不是 wire protocol；atomic lifecycle state 不放入 descriptor，避免把同步實作細節固定成 ABI。

### 狀態機

`PENDING → RUNNING → COMPLETED|FAILED`；失敗由 `RUNNING → FAILING → FAILED` 發布。取消可由 `PENDING|RUNNING → CANCELLING`。一旦進入 `CANCELLING`，不得再被 `COMPLETED`、`FAILING` 或 `FAILED` 覆寫。`FAILING` 是 private publication state，不代表對外 terminal outcome。

C 實作用 atomic CAS 保證競爭 cancellation 不重複取得 terminal ownership；failure 則先 CAS 至 private `FAILING` publication state，再寫 error record，最後 release-store `FAILED`。

## 4. Canonical HTTP request handoff

目前 executable handoff 為：HTTP parser → `ck_request_init_http()` → canonical request descriptor → JNI `dispatchAsync()` → Java `NativeRequest` facade。`ck_request_init_http()` 只複製 method/target/protocol 的 bounded metadata，不複製 header object graph；body 仍由呼叫者保證在 Java borrow lifetime 內有效。

metadata wire view 格式固定為：`u32 method_length | u32 target_length | u32 protocol_length | method bytes | target bytes | protocol bytes | u8 connection_close_required`；u32 使用 network/big-endian order。三個 u32 共占 offset 0–11；method bytes 從 offset 12 開始，target/protocol 依前置 payload 長度遞增，close flag 位於 offset `12 + method_length + target_length + protocol_length`；總長度為 `13 + method_length + target_length + protocol_length`。Java 不取得 `ck_http_request_t` 或其 span pointer。

目前 handoff slice 的 Java runtime 只驗證 method=GET、protocol=HTTP/1.1、target 非空且沒有 `Connection: close`，並將 body/metadata 作 read-only DirectByteBuffer view。總長度驗證必須以讀取三個長度欄位前的原始 metadata remaining length 為基準；欄位讀取後的 remaining length 已扣除 12-byte length header。三個 payload slice 必須從 offset 12 起算，不得將最後的 close flag 誤算入 payload 起點。這是 canonical request handoff smoke contract，不是完整 `HttpServletRequest` 實作。

Managed TLS ingress-to-request provenance is now captured by the C-only `ck_request_t.connection_generation` and `ck_request_t.ingress_request_sequence` fields. `ck_net_iocp_tls_http_ingress_bind_request()` stamps both while constructing a request from the exact current managed parser request. Neither field belongs to `ck_request_descriptor_t`, descriptor version 2, the Java metadata wire view or JNI `dispatchAsync()` arguments. No JNI ABI or Java metadata layout change was made.

`tests/java/NativeRequestTest.java` 覆蓋上述 metadata layout、length validation、buffer slice 與 connection-close flag。

## 5. C struct → Java object

禁止把 C request struct（請求結構）逐欄映射為大量 Java fields、Strings 或 header objects。

初步核准模型：

C canonical request
→ opaque request handle
→ 一個 Java request facade（請求外觀）
→ 一次批次初始化
→ DirectByteBuffer data view（直接位元組緩衝區資料視圖）

OpenJDK 21 HotSpot 的 NewObjectA／NewObjectV 涉及 Java instance allocation、local JNI handle、參數整理與 constructor invocation；大量 Set/Get field 因此不是單純記憶體映射。

## 6. Buffer ownership

Java 使用 native buffer 時預設為 borrow-only（借用）；Java 不得 free。C 不得在 Java borrow 未結束前 recycle。

NewDirectByteBuffer 可提供 native memory view，但不決定 Ckarta ownership；native allocation lifetime 必須覆蓋所有 Java 使用時間。

每次 `NewDirectByteBuffer` 都必須先驗證 `jlong capacity` 非負且不超過 `INT32_MAX`，並證明非 NULL 的 `address` 指向至少 `capacity` bytes 的 live native allocation；`address` 即使在 zero-capacity 情況也必須非 NULL。必須檢查回傳的 `jobject` 及 pending exception，不能只檢查其中一項。

若 native code 需要檢查 Java 傳入的 direct `ByteBuffer`，JNI 能力依據是 `GetDirectBufferAddress` 與 `GetDirectBufferCapacity` 的實際結果：address 為 NULL 或 capacity 為 -1 時，視為 direct-buffer JNI access unavailable/invalid；其餘結果也必須符合預期 view base、capacity 與 owner 的 length/capacity，之後才可存取記憶體。`ByteBuffer.isDirect()` 或 adapter/wrapper 的 `hasMemoryAddress` flag 不是 JNI address capability 的替代證據。若 `hasMemoryAddress` 或其他 wrapper 報告與 JNI address/capacity 結果不一致，必須 fail closed，改走有界 copy path 或拒絕該 handoff；不得因 flag 為 true 就解參照未驗證 address，也不得使用未公開的 VM/internal address API 繞過檢查。

C native allocation 必須維持有效，直到 Java 對該 view 的所有同步與非同步觀察均已結束，且 owner 已取得明確的 completion/acknowledgement 並確認所有借用者靜止；Java reference 消失或 GC 發生本身不構成 native allocation 可回收的證明。

## 7. Thread rules

`JNIEnv*` 不得跨執行緒共享。C event-loop thread 不得執行 Servlet application code。

第一階段的可實測邊界包括：C worker attached submission、worker-group JNI bridge、central JNI bridge pool；其中 attached worker 只能執行 JNI control／submission，不得直接執行 Servlet application。

JNI bridge thread 必須具有自己的 attachment／detach 生命週期。需要保存的是 process-level `JavaVM*`，不是可跨 thread 傳遞的 `JNIEnv*`。

具體 thread topology 見 docs/THREAD_MODEL.md。

## 8. Exception

每次可能建立 pending Java exception 的 JNI operation 都必須依 JDK 版本規格在適當邊界檢查；不得無條件清除 pending exception，也不得把 Throwable 的私有實作細節變成 C ABI。

完整 exception taxonomy、translation、cleanup、security disclosure 與 async error contract 見 `docs/EXCEPTION_HANDLING_RESEARCH.md`。

## 9. Async

JNI 呼叫返回不等於 request 完成。Servlet AsyncContext 可以讓請求在 Java method return 後繼續存在。

### Current completion identity check

The current JNI smoke path publishes a value-only completion record containing `request_id`, `owner_token`, `lifetime_token`, `cycle_id`, `result` and `status`. C accepts a completion for a request only when the first four identity fields match the still-live descriptor; a mismatched tuple is dequeued and returns the unmatched/stale result without changing any request state. The current smoke implementation uses `cycle_id == 1`; this is not a general production cycle registry.

This proves correlation validation in the JNI smoke boundary only. It does not establish token allocation/reuse policy, owner pin/refcount semantics, a production network connection registry, Servlet request recycling, or the complete HTTP-to-Servlet async lifecycle. Tokens are value-only validation identities, not pointers or substitutes for native lifetime ownership.

## 10. ABI stability

正式 ABI 穩定前必須有：version、struct size、feature flags（功能旗標）、reserved fields（保留欄位）、ownership flags（所有權旗標）。

不得依賴 C struct 自然布局作為長期 ABI，除非另有明確相容性契約。

## 11. Forbidden

禁止：expose raw socket fd to Servlet application、expose C pool pointer、Java free native memory、C access private Java object internals、undocumented hidden global native state。A process-singleton JNI callback binding is permitted only as an explicit C-owned runtime resource with a documented lock, bind/unbind point and shutdown lifetime; it is not a Java-visible handle or general shared state.

## 12. JNI crossing 策略

優先：read buffer → parse → canonical descriptor → bounded semantic handoff → Java executor → Java processing → completion record。

semantic handoff 可由 attached submission 或受控 bridge queue 實作；實際 topology 必須由 benchmark 決定。

避免每個 header、body chunk 或 write operation 都跨 JNI。

## 13. 成本與 API 選擇

Call<Type>MethodA/V：粗粒度 request／stage dispatch。

NewObjectA/V：只建立必要薄 facade，不逐欄建立 mirror object（鏡像物件）。

Set/Get field：只作少量狀態。

String／array：優先 lazy materialization（延遲物件化）；不可假設所有 array access 都零拷貝。

### Network string encoding

`NewStringUTF` 接受以 NUL 結尾的 Modified UTF-8，不是任意 network byte sequence，也不是 standard UTF-8 的同義 API。JNI Modified UTF-8 以 `0xC0 0x80` 表示 U+0000；standard UTF-8 的 U+0000 是 `0x00`，而 `NewStringUTF` 會把它視為 C-string terminator。Modified UTF-8 對 supplementary characters 的表示也不同於 standard UTF-8 的四-byte sequence。因此不得把未轉換的 network UTF-8 bytes 直接傳給 `NewStringUTF`，也不得把 network bytes 中的 `0xC0 0x80` 當成合法 standard UTF-8。

只有在輸入已依 JNI Modified UTF-8 規則驗證、長度與終止符均由 C 明確控制時，才可呼叫 `NewStringUTF`。若 protocol 欄位定義為 standard UTF-8，必須先以明確 byte length 使用 standard UTF-8 decoder 解碼，並明確設定 malformed/unmappable input policy；需要拒絕非法序列時使用 strict/report 行為。其他 protocol encoding 必須依其自身規格解碼，不得一概假定為 UTF-8。對 request-target、header、token 或其他 protocol text，若該欄位規格禁止 NUL/control octets，必須拒絕；不得靜默 strip、截斷或改寫 NUL 來「修復」輸入。Binary payload 必須保留為 length-delimited byte buffer，不得先轉成 C string。

GetPrimitiveArrayCritical：只可作符合 JNI critical region 限制的短操作。

NewDirectByteBuffer／GetDirectBufferAddress：優先作大量 native bytes 視圖，但 ownership／lifetime 必須由 Ckarta 明確管理。JNI function 建立 view，不配置或釋放傳入的 C storage；刪除 JNI local reference 也不是 native storage 的 release。固定 OpenJDK 21.0.8 與 21.0.11 HotSpot tags 的 JNI-only DirectByteBuffer constructor 均將 Cleaner 與 attachment 設為 null，因此不能期待 GC 替 JNI 傳入的任意 native address 執行 free。C owner 必須 pin backing storage，直到所有 Java task/view borrower 完成或取消並退休；capacity 必須先驗證為非負且不超過 INT32_MAX。

Java-origin signed numeric arguments, DirectByteBuffer capacities, lengths and offsets must be validated before conversion or pointer arithmetic. Current request descriptor validation bounds metadata/body lengths to INT32_MAX before NewDirectByteBuffer receives jlong capacities. Local references created inside a loop must be deleted before the next iteration or bounded with PushLocalFrame/PopLocalFrame; native-method return cleanup is not a substitute for loop-scoped release.

## 14. 學術與 ownership 背景

Clarke、Potter、Noble 的 *Ownership Types for Flexible Alias Protection* 將 ownership 與 alias visibility／representation containment 形式化；Ckarta 只借用其 ownership 設計思想，correctness 仍由 C lifecycle、JNI specification 與測試決定。

來源：https://doi.org/10.1145/286936.286947

## 15. Error record boundary

`c/error/ck_error.[ch]` 已提供 process-local structured error record 與 layout/validation test。`ck_request_t` 目前已內含此 record；failure publication 使用 `RUNNING → FAILING` CAS，由唯一勝出者寫入 error，再以 release-store 發布 `FAILED`；讀者在 acquire-load 看到 `FAILED` 後才可取得 error record。`ck_request_error()` 回傳的指標是 borrowed view：request owner 必須在 writer 完成及 reader 使用期間維持 object lifetime；state atomic 不提供 memory pinning。`FAILING` 與其他非 FAILED 狀態一樣回傳 NULL。這個 transient window 有 test-only barrier regression；它不是 Java Throwable ABI，也不是 runtime-loadable module ABI。

完整 state matrix 見 `docs/ERROR_STATE_MATRIX.md`；Ckarta 實際函式流程見 `docs/CKARTA_FUNCTION_FLOW.md`。

## 16. Related cost and implementation research

JNI transition/objectification cost analysis is owned by `docs/JNI_COST_MODEL.md`; fixed-tag HotSpot source observations are owned by `docs/OPENJDK_21U_SOURCE_AUDIT.md`; attachment and thread topology are owned by `docs/THREAD_MODEL.md`. The repository has no executable benchmark or measured performance result; do not infer a faster JNI API or thread topology without a reproducible Ckarta workload benchmark.

## 17. Executor handoff slice

目前 executable path 使用 runtime-owned bounded native completion queue：Java executor thread 完成 request 後透過 `RegisterNatives` 綁定的 `publishCompletion(long requestId, long ownerToken, long lifetimeToken, long cycleId, long result, int status)` 發布 value-only record。Java 不接收 queue pointer 或其他 raw native address；callback 只接收經驗證的整數值，並由 C 端的 process-singleton runtime binding 解析 queue。Native callback 不保存 `JNIEnv*`、Java Throwable 或 Java object graph。

Java executor 必須使用有界工作佇列；native completion queue 另有獨立有界容量與 close-aware producer backpressure。只有已被 executor 接受的 task，其 executor worker 才可呼叫 `publishCompletion` 並在 queue 滿時等待 native consumer 釋放容量。若 executor 已停止或飽和而拒絕 submission，`dispatchAsync` 必須回傳 `DISPATCH_REJECTED`，不得在 JNI submission caller 同步呼叫 completion publisher；該 caller 由 native worker 將 request 轉成 RESOURCE/503。C event loop 本身不得因 queue backpressure 阻塞。

目前 executable slice 使用 Java ThreadPoolExecutor 的有界工作佇列。JNI `dispatchAsync` 內部回傳值為 0（task 已被 executor 接受）或 1（executor 停止／飽和而拒絕，且沒有 completion record）；未知結果與 pending JNI exception 由 native bridge 視為 bridge failure。C worker 將 rejection 以 `CK_ERROR_CATEGORY_RESOURCE`、`CK_ERROR_CODE_RESOURCE_EXHAUSTED`、HTTP 503 寫入 request error record。只有被接受的 task 由 Java executor thread 建立 NativeRequest 並執行 smoke workload，完成後才由 JNI publisher 將 value-only completion record 寫入 native bounded completion queue。

Java executor 必須使用有界容量；飽和時不得 fallback 到 C event-loop thread 執行 Servlet application。

目前已固定 Jakarta Servlet API dependency `jakarta.servlet:jakarta.servlet-api:6.1.0` 作為 application-facing API compile/test boundary；`CkartaServletAsyncContext` 是薄 adapter，不把 native connection、queue 或 token 暴露給 Servlet application。這不是 TCK compatibility claim。

## 18. Windows completion notification

The runtime-owned completion queue is a bounded software-completion queue. Its ring is protected by CRITICAL_SECTION; producer backpressure uses CONDITION_VARIABLE. Each successful publication posts one data packet with PostQueuedCompletionStatus to a dedicated IOCP. The single current consumer waits through GetQueuedCompletionStatusEx, then pops matching value-only records. Java receives no completion-queue address. A C-side SRWLOCK protects the singleton queue binding while native publishers enqueue. Shutdown calls Java `stop()` to close executor admission and request executor shutdown, closes the queue to wake blocked completion publishers, drains in-flight JNI submission callers, and calls Java `awaitStopped()` (`()Z`) to confirm executor-worker termination before DestroyJavaVM. If Java `start()` was entered but throws after partial initialization, the native bootstrap owner still calls `stop()`, closes the queue, drains publishers, and calls `awaitStopped()`; it must not infer that no executor exists from the JNI exception alone. A false result or JNI failure skips DestroyJavaVM and pins the VM, closed queue, callback binding, runtime synchronization objects, and borrowed class-path/configuration storage. The callback binding remains published while the closed queue rejects late callbacks; after successful DestroyJavaVM, the queue binding is removed. Storage is released only after the bootstrap thread is joined and the completion consumer has left its wait. If DestroyJavaVM fails, the closed queue, JVM module, runtime object, callback binding, synchronization objects, and borrowed class-path/configuration storage remain pinned; ck_runtime_destroy is a no-op while `vm != NULL`. The caller must retain the runtime and every borrowed object for process lifetime on this unrecoverable path. Likewise, if a bootstrap or JNI-submission worker cannot be joined, its worker record and all referenced runtime/request/body storage must remain alive; the smoke entry point uses static-duration config/runtime/request storage, while worker args are heap-owned and intentionally retained if join fails. This prefers bounded resource retention until process termination over a possible late-callback use-after-free. A pinned runtime must not be passed to ck_runtime_init again; init requires a zero-initialized, unused runtime and rejects an object whose sync_initialized flag remains set. A failed dispatch-worker join also sets shutdown_requested/shutdown_status so later submissions are refused. Under CKARTA_TEST_BUILD, a fake JNI Invocation API vtable injects DestroyJavaVM results: JNI_ERR must leave vm, callback binding and queue intact; JNI_OK unbinds and clears vm before cleanup. A separate invalid Win32 thread HANDLE drives ck_runtime_shutdown through WAIT_FAILED, asserting GetLastError persistence and retention of thread/runtime/queue state. These hooks are test-only and do not enter the product ABI.
An unknown completion status is a private ABI invariant violation: the C runtime records a diagnostic, requests controlled shutdown and returns CK_RUNTIME_COMPLETION_FATAL; it is never translated into an ordinary request-level HTTP 500. Recognized Java application exceptions and executor rejections retain their separate APPLICATION and RESOURCE mappings.

Data and close-control packets use separate completion keys. The wait API returns only the data-packet count; close-control is not a record. Closed/drained returns ERROR_OPERATION_ABORTED.

Java TerminalEvent ordinals are explicitly translated to native terminal-event enum values in ck_async_bridge.c; do not cast Java ordinals directly or rely on declaration order.

This software/JNI completion IOCP is not associated with a Winsock SOCKET and must not be described as the network backend. A separate socket-associated IOCP, IPv4 listener, tracked AcceptEx/WSARecv/WSASend owner, low-level worker pool, connection registry/consumer, shared multi-listener router, HTTP ingress/egress adapters, TLS ingress adapter and retryable process-level network shutdown coordinator now exist under `c/net`. Their loopback tests cover the assembled component graph, including cancellation/drain of registered TLS owners; they remain standalone and are not started by production `main()`. Java executor/JNI/JVM coordinated shutdown and production HTTP-to-Servlet dispatch remain pending.

## 19. 多請求 completion ownership

目前 completion record 已包含 request_id、owner_token、lifetime_token、cycle_id、terminal status；native queue 只保存 value-only record。這是 executable routing slice，不是 public plugin ABI。

Application request-level completion routing remains incomplete: before multiple request workers/Servlet requests are dispatched, define request-owner selection, request identity issue/reuse, duplicate/late completion arbitration, cancellation, terminal-winner notification, exactly-once owner teardown and coordinated drain. The socket-associated network router in `c/net` routes AcceptEx/RECEIVE/SEND I/O completions; it is not the application request-level completion-owner or Java native-winner notification path. Do not treat implementation of the socket completion router as completion of the request/Servlet lifecycle.

## 20. Container-internal native async capability

native connection registry 現提供固定容量 process-local ownership table。Java side 僅可透過 package-private `CkartaNativeAsyncBridge` 持有兩個 opaque `long` capability values：registry capability 與 generation-protected connection handle；Java 不能解參照、運算或轉型為 native pointer，也不屬 application-facing Servlet ABI。

JNI native methods：

- `nativeStartAsyncCycle(long,long,long,long,long,long): int`
- `nativeTryTerminal(long,long,long,long,long,long,int): int`

C side 先驗證 capability、request_id、owner_token、lifetime_token、cycle_id 與 event range，再進入 registry；registry lookup、identity validation 與 connection state transition 皆受明確 ownership 規則約束。

terminal return contract：0=CLAIMED；1=ALREADY_SAME；2=ALREADY_DIFFERENT；負值=bridge/identity/state error。0 代表本次呼叫取得 native terminal ownership，只有該呼叫可以推進對應的 Java local terminal transition。1 代表相同 terminal event 已由另一呼叫者取得 native ownership；2 代表不同 terminal event 已先取得 native ownership。兩者皆不得執行第二次 Java terminal sink/listener/response transition；Java core 會進入內部 `TERMINAL_PENDING` 並拒絕 task/listener admission 及 recycle，直到未來整合的 winner-notification path 提供且驗證確切勝出 event/result。這個 pending state 不會自行完成 terminal listener 或 response 對帳，相關 native-originated notification integration 仍未實作。負值表示 bridge/identity/state error。不得把重複的 tryTerminal 呼叫當成 winner notification。

這個 capability 目前是 container-internal testable boundary，不是 public plugin ABI；正式 container 注入與 lifecycle teardown 尚待實作。

## 21. Executor rejection integration regression

The Debug test suite now includes a native executable that starts the same Windows JVM through `ck_runtime_init()` and invokes a test-only Java helper to block the single executor worker and fill all remaining bounded queue slots. It then submits a real `ck_request_t` through `ck_runtime_dispatch_async_smoke()`, exercising JNI `CallStaticIntMethod(dispatchAsync)` and the native rejection mapping. The assertions require `CK_REQUEST_FAILED`, `CK_ERROR_CATEGORY_RESOURCE`, `CK_ERROR_CODE_RESOURCE_EXHAUSTED`, HTTP 503, client-visible flag, phase 1, matching request ID, and an empty native completion queue. The helper releases the blocked executor task before runtime shutdown. This validates the JNI/software-completion smoke rejection path; it does not establish production listener/HTTP dispatch integration.

## 22. JNI bootstrap method and task-Error contract

The C bridge resolves these exact Java entry points using GetStaticMethodID:

| Method | Required Java declaration | JNI descriptor |
|---|---|---|
| start | public static void start() | ()V |
| stop | public static void stop() | ()V |
| awaitStopped | public static boolean awaitStopped() | ()Z |
| dispatchAsync | public static int dispatchAsync(long,long,long,ByteBuffer,ByteBuffer) | (JJJLjava/nio/ByteBuffer;Ljava/nio/ByteBuffer;)I |

The registered publishCompletion(long,long,long,long,long,int) callback remains private static native int, descriptor (JJJJJI)I. CkartaRuntimeTest reflects all five declarations and checks visibility, modifiers, parameter types and return types; this protects the private JNI ABI from accidental Java visibility/signature drift.

An accepted executor task that throws RuntimeException publishes status -1 (APPLICATION). A task that throws Error publishes CK_RUNTIME_COMPLETION_STATUS_FATAL_JAVA_ERROR (INT32_MIN) and then rethrows the original Error; a publication failure is attached as suppressed where possible and must not replace that original fatal error. C recognizes the sentinel as a process/JVM fatal condition, requests controlled runtime shutdown and returns CK_RUNTIME_COMPLETION_FATAL; it does not write an ordinary request-level HTTP 500 error record. Other unknown completion statuses remain a distinct private-ABI invariant violation. This path reports the fatal event; it does not claim that the failed request has a normal terminal HTTP response.

The Java unit regression injects an AssertionError and verifies the exact fatal status reaches a fake publisher, the same Error object is rethrown, and a publisher failure cannot replace it. The C completion regression separately verifies the named fatal sentinel drives controlled shutdown while leaving the request RUNNING without an ordinary error record.

## 23. End-to-end Java task Error publication regression

The JNI integration executable now submits a test-only executor task whose work throws AssertionError. The helper invokes the already RegisterNatives-bound private native completion method through reflection; the task boundary must publish the fatal sentinel through the real JNI callback, then rethrow the Error. The native integration test waits on the real completion queue, routes the record to a RUNNING request with matching identity, and requires CK_RUNTIME_COMPLETION_FATAL, no ordinary error record, and the runtime shutdown request/status. The test then joins the bootstrap thread and confirms VM/queue/runtime cleanup completed even though shutdown returns the expected fatal status. This joins the Java exception classification and native fatal-status routing in one Windows JVM integration test.

The test exercises the actual private RegisterNatives callback, native queue delivery, fatal polling, controlled shutdown and runtime cleanup. Exact source/test workflow provenance is retained in `WORK_LOG.md`.
