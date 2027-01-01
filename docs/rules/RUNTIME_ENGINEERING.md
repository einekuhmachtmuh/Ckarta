RUNTIME ENGINEERING INVARIANTS

Purpose: Detailed mandatory rules split from the former WORKING_RULES. This file is subordinate to the quick entry at repository root; it preserves the complete topic rules. The section numbers are retained for traceability.

## 8. C 記憶體、ownership 與生命週期

新增或修改任何變數、欄位、狀態、counter、pointer/reference、handle、buffer reference 或其他可變資料前，必須檢查：

- scope
- owner
- initialization
- lifetime
- valid range
- mutability
- cross-thread publication
- invalidation
- cleanup responsibility

並沿所有成功、錯誤、取消、timeout、disconnect、shutdown 路徑確認不存在未初始化使用、use-after-free、double free、leak、dangling reference、stale state 或 owner lifetime 超界。

若生命週期或作用不清楚，不得先新增資料再靠後續補救；必須先重新設計 ownership/scope。

每個 native allocation 必須能指出 owner、length、capacity、valid lifetime、release rule。pool 不得擁有 Java heap object。

Native buffer 若由 Java 透過 DirectByteBuffer 觀察，C MUST 保證 buffer 在所有 Java 觀察期間仍有效；Java 不得保存已銷毀 native storage 的 reference。

request-scoped temporary data MAY 使用 C arena/pool，前提是所有配置均屬於同一個 bounded owner/lifetime，且 reset 前所有 callbacks、asynchronous completions 與 borrowed references 均已 quiesce。這是條件式配置策略，不是建立 process-wide independent pool 的要求。Production request owner/borrow boundary 尚未完成或未有 benchmark 證明收益前，維持明確 owner、bounded allocation 與 UCRT/CRT allocator。任何 pool 必須定義 capacity、overflow-safe size/alignment、OOM 行為、cleanup、thread-confinement 與 reset/destroy precondition；pending IOCP OVERLAPPED/operation buffer、connection-owned storage 或 Java-borrowed DirectByteBuffer 不得放入會提早 reset 的 request pool。大型資料不得因方便而無限制複製進 Java heap。

zero-copy 是條件式最佳化，不是 correctness guarantee。TLS、compression、Java-generated content 或其他資料轉換可能需要額外 CPU processing／copy。

在適用平台上，無內容轉換的靜態檔案路徑可以研究並使用 `sendfile` 或等價 zero-copy primitive；是否使用必須由安全性、TLS、compression、資料生命週期與可測 benchmark 決定，不得把該最佳化當成端到端零拷貝保證。

## 9. C concurrency 與 memory model

預設 concurrency model 為 worker ownership + event loop；Java Servlet execution 使用 executor／thread pool。優先資料 ownership、sharding、immutable state 與單向 handoff，不因「無鎖」名稱就預設採用複雜 lock-free data structure。

每一個 shared mutable object 必須能明確指出：

- writer/reader
- owner
- synchronization mechanism
- publication rule
- lifetime
- teardown synchronization

C11 `volatile` 不得被當成 thread synchronization primitive。需要跨 thread synchronization 時，必須使用適當的 mutex/condition/atomic/other synchronization primitive。

C11 atomic 的 memory ordering 必須有語義上的理由；`relaxed`、`acquire`、`release`、`acq_rel`、`seq_cst` 不得只因「看起來快」而選擇。atomic object lifetime 必須覆蓋所有可能 access。

Shared mutable state that contributes to one authorization, request-identity, protocol, or lifecycle decision MUST be treated as one invariant. Independent atomics on separate fields do not make a multi-field state transition atomic; specify the linearization point and use a lock, a single atomic state encoding, or ownership/serialization that actually protects the invariant.

Mutable request, authentication, tenant, session, response, and error context MUST remain scoped to an explicit request/connection/stream owner. Do not store it in worker-global state. If a thread-local is used, clear it on every success and failure exit before returning the worker to the pool.

For resource check/use sequences, define the normalized resource identity under the target filesystem/platform rules and protect the check and use with one synchronization boundary or an equivalent atomic OS operation. A path/canonicalization check followed by a separately resolved operation is a TOCTOU risk. A per-resource lock registry must safely publish one lock per identity and keep it alive until all users release it.

Adding a lock is not by itself a correctness proof. Review operation ordering, lock ordering, callback reentrancy, publication, cancellation, and reclamation together.
不得在 shared mutable state 上依賴 data race。任何 synchronization change 都必須重新檢查 publication、reclamation、shutdown 與 error paths。

若採用 lock-free/non-blocking algorithm，除語意正確外，還必須證明 memory reclamation、linearizability（或該演算法適用的 correctness property）、contention profile 與可重現 benchmark benefit。

## 10. 函式、型態、callback 與 ABI 契約

任何新增或引用 C/Java 函式時，必須核對宣告、定義、完整參數型別與順序、回傳/輸出語意、可見範圍與所有 repository 引用位置。

第三方/standard API 必須核對對應版本正式宣告/原始碼，並確認 precondition、postcondition、error contract、ownership、lifetime、reentrancy 與 blocking 假設。

function pointer、callback、JNI method ID、Java method reference、listener、completion callback 與其他間接呼叫，同樣受本規則約束。

修改、移除或重新命名函式時，必須搜尋並檢查完整上下游契約，不得只修第一個 compiler error。

型態轉換必須檢查 range、signedness、width、alignment、truncation、pointer validity、ownership 與 downstream preconditions。不能證明安全時，不得以 cast 掩蓋。

ABI、wire format、request descriptor、completion record 等穩定資料結構，修改時必須更新其 canonical ABI 文件與所有 producer/consumer/test。

## 11. JNI 工程規則

JNI crossing SHOULD 粗粒度化；不得為單一 byte、單一 header 或極小片段反覆進入 Java。

`JNIEnv*` 是 thread-local；不得跨執行緒共享。native thread 必須依 JNI contract 管理 attach/detach。

禁止把 C request struct 逐欄物件化成大量 Java fields/Strings/header objects。預設優先使用 bounded descriptor、opaque handle、薄 Java facade 與 DirectByteBuffer data view；只有需要應用程式可見 semantics 時才建立對應 Java objects。

`Call*MethodA/V`、`NewObjectA/V` 等 JNI crossing 應維持在明確、可審查的 lifecycle boundary；String/Array objectification SHOULD 延遲。

`GetPrimitiveArrayCritical` 不得當作一般 zero-copy 策略。

JNI exception state、Throwable reference、GlobalRef/LocalRef、direct buffer、native allocation、callback reentrancy、shutdown 與 cancellation 必須沿成功及失敗路徑檢查；不得以無條件 `ExceptionClear()` 掩蓋錯誤，也不得以 `ExceptionDescribe()` 取代正式錯誤傳輸。

所有從 Java 傳入 C 的整數、長度、offset、count 與 handle 欄位，必須先依 JNI 宣告型別檢查 signedness、負值、上界及實際 buffer capacity，再做 unsigned/`size_t`/`DWORD` cast、allocation size、pointer arithmetic、`memcpy` 或 dereference。`jint` 與 `jsize` 是 signed 32-bit；任何把 `jint`/`jsize` 作為長度、offset 或 count 的路徑都必須拒絕負值，並以不會溢位的比較確認其值不超過來源與目的 buffer capacity、`SIZE_MAX` 及 downstream API 上界。傳入 `NewDirectByteBuffer` 的 `jlong` capacity 必須先檢查非負且不超過 `INT32_MAX`。`memcpy` 的 length 必須同時落在 source 與 destination allocation 範圍內；乘法、加法及 alignment rounding 必須在運算前證明不溢位。不得把 `jlong` 當成 native pointer 傳遞；Java 可見的 opaque integer capability 必須在 C 端經明確 registry/binding 驗證後才解析。

在受輸入控制的 JNI 迴圈中，每次建立的 local reference 必須在該輪結束前 DeleteLocalRef，或使用有界 PushLocalFrame/PopLocalFrame；不能依賴 native method 返回時才批次釋放。每個可能建立 pending exception 的 JNI 呼叫後，必須先檢查 exception state，再執行下一個需要正常 JNI 狀態的操作。ThrowNew 只設定 pending exception，不會中止目前 C 函式；C 必須自行停止正常流程並走明確錯誤傳播路徑。

每個成功且非 NULL 的 `NewGlobalRef` 必須由明確的 C owner 登記，並在所有借用者與 callback 已靜止後由該 owner 恰好呼叫一次 `DeleteGlobalRef`。GlobalRef 是強引用，不會因 Java GC 自動解除；建立後會持續保留目標 Java object，直到明確刪除。當來源 object 非 NULL 時，`NewGlobalRef` 回傳 NULL 或伴隨 pending exception 必須立即作為建立失敗處理，不得把 NULL reference 傳入後續正常 JNI object operation。並發 request 的同時存活 GlobalRef 數量必須有可證明的上限與資源不足處理；不得假定 JVM 有固定或可無限擴張的 JGR/global-reference table，也不得無界地逐 request 建立長期 GlobalRef。

JNI boundary review 必須把以下四類條件分別驗證；任一類通過都不代表其他類自動成立：

- **Type**：保留 JNI 原始 signedness/width，先驗證 range、capacity 與 arithmetic overflow，再 cast、allocate、copy 或做 pointer arithmetic。
- **String**：明確辨別 protocol encoding、standard UTF-8 與 Modified UTF-8，驗證 byte length、malformed sequence 與 NUL policy。
- **Lifetime**：分別追蹤 JNI local/global reference 與 native buffer borrow；確認最後一個 Java/native asynchronous user 退出後才做 exactly-once release。
- **Memory model**：明確證明跨 thread publication、visibility 與 synchronization；JNI crossing、Java reference、GC 或 DirectByteBuffer view 不會替 C shared memory 建立 C11 happens-before，`volatile` 也不是 synchronization primitive。

DirectByteBuffer 與 network-string 的詳細 ABI 邊界見 `docs/JNI_ABI.md` §§6、12；架構責任分界見 `docs/ARCHITECTURE.md` §3。

## 12. C/Java 非阻塞與 thread boundary

C event loop MUST NOT 執行未知時間或不可接受的 blocking operation。需要阻塞的作業必須移入合適的 worker/executor、使用明確 asynchronous primitive，或在 architecture document 證明其不會阻塞。

C event worker 只推進 native state machine、platform I/O 與 connection ownership；JNI bridge 只負責受控 dispatch/completion handoff；Java executor 負責 application-visible Servlet semantics。

任何 native event backend optimization MUST NOT 改變 request/response、ownership、JNI、Servlet 或 cancellation semantics。

## 13. HTTP、connection、buffer 與 lifecycle

HTTP/1.1 framing 必須只有一套 canonical parsing semantics。不同 parser、proxy parser、upstream parser 不得採互相衝突的 message-length rules。

每個 connection 必須有顯式 state machine，以及 bounded timeout 與 resource limit。`FINISHED`、`DRAINED`、keep-alive recycle、terminal close 等不同 lifecycle boundary 不得混為一談。request/response/stream pooling MUST NOT recycle an object until all concurrent processors, callbacks, asynchronous completions, and borrowed references have quiesced; one owner must perform exactly-once retirement.

request body producer/consumer 若使用 bounded queue，必須定義 queue capacity、full behavior、partial-write behavior、ownership、backpressure、EOF、error、cancel 與 shutdown semantics。需要 transactional acknowledgement 時，必須避免 rejected input 被重新 feed 而重播 parser state。

pipeline preservation 必須是明確 invariant：處理當前 request 後，屬於下一 request 的 leftover bytes 不得遺失、重複消費或被錯誤歸屬。 Protocol upgrade 必須建立新的 protocol state object；在發布新 state 前，舊 state 的 pending I/O、timer、callback 與引用必須完成 cancellation/retirement。upgrade 失敗及半升級路徑同樣適用。

HTTP request smuggling 是 blocking security requirement，不是 optional optimization。

## 14. Servlet 6.1 語意與相容性

Servlet 6.1 compatibility work MUST 以 specification/API behavior 為第一依據，Tomcat implementation 只作 cross-check。

涉及 `ServletInputStream`/`ReadListener` 等 non-blocking API 時，必須明確定義並測試 `isFinished()`、`isReady()`、`setReadListener()`、`read()`、`read(byte[],...)`、Servlet 6.1 `read(ByteBuffer)`、`onDataAvailable()`、`onAllDataRead()`、`onError()` 及其 illegal-call、EOF、callback sequencing、reentrancy、backpressure、error、cancel 與 shutdown semantics。

不得因 native queue 的「有資料」就直接假設 Servlet `isReady()` 必須為 true；Servlet-visible readiness 必須由 canonical Servlet state machine 決定。

未通過 TCK 前不得把測試通過 smoke slice、Tomcat comparison 或部分 API coverage 稱為「Servlet 6.1 相容」。

## 15. Error、completion、cancellation 與 retry

exception、error status、HTTP status、cancellation、timeout、client disconnect 與 process-fatal condition 不得混成單一 error channel；各層必須有唯一主要 error authority，並定義 propagation、precedence、terminal transition 與 recovery。

所有 asynchronous error/completion/cancellation path 必須定義 exactly-once terminal outcome，以及 late completion、duplicate completion、owner teardown、shutdown、timeout、cancel race 的優先序。不得依 callback arrival order 或未定義 race 推測結果。

清理責任必須與 request/connection/buffer owner 綁定；error path 不得產生 UAF、double free、leak 或已失效 owner 上的 completion。

client-visible error 與 internal diagnostic 必須分離。外部回應不得預設暴露 stack trace、server/build version、filesystem path、native pointer、credentials、TLS secret 或其他內部實作資訊。log 不得直接拼接未驗證外部輸入而造成 injection。

retry 不得由 exception 單獨觸發。任何 retry 必須先證明 operation semantics、idempotency、request replayability、bytes-sent state、timeout budget、upstream state 與 cancellation state 允許；非冪等 request 不得因一般 exception/error 自動 retry。

新增 error category/status/exception translation/fatal path/recovery transition 時，必須同步檢查 `docs/EXCEPTION_HANDLING_RESEARCH.md`、`docs/ERROR_STATE_MATRIX.md` 及受影響 architecture/JNI/lifecycle/security/test 文件。

## 16. Thread、shutdown 與程序入口

正式產品程序唯一外部入口為 C `main()`；Java `main()` 僅可用於測試或工具。

C main/control plane 擁有 process lifecycle、native configuration、native resources、listener/socket、worker 與 JVM bootstrap coordination。JVM 啟動由 C 透過 JNI Invocation API 依明確 startup state machine 管理。

第一階段禁止啟動 JVM 後 fork 並讓子程序繼承已建立 JVM。

shutdown 必須是有序 state transition，而非「各 thread 自行退出」。必須明確定義停止新工作、停止 dispatch、排空／取消 queue、完成或取消 Java task、connection close、worker stop、JNI detach、JVM termination 與 native cleanup 的順序及 ownership。Concurrency regressions SHOULD use Win32 events/barriers or test hooks to force relevant orderings around state validation, publication, close/cancel, completion, release, and reuse; describe exactly which schedules ran and never call finite coverage exhaustive.

## 17. Memory、zero-copy、static/proxy/session/security baseline

request-scoped memory 優先短生命週期與 bounded allocation。任何 external length/offset/count 必須做 overflow/range validation。

static file serving 預設可繞過 JVM，但必須防 path traversal、symlink escape、canonicalization mismatch、range abuse 與資源耗盡；不得無條件整個檔案載入 heap。

reverse proxy／load balancing 設計至少必須明確考慮 weighted round robin、failure counting、timeout、connection limit、backup server 與 upstream connection reuse。不得未分析 method semantics、replayability 與 sent-byte state 就 retry non-idempotent request。

Session semantics 由 Java Servlet container 管理；C 不得建立與 Java Session lifecycle 競爭的第二套 Servlet Session authority。

安全 baseline 至少涵蓋 TLS、HTTP security headers、request size limits、rate/connection limits、timeouts、access control、request smuggling、Slowloris、buffer/integer overflow、UAF、double free 與 least privilege。

TLS termination 原則上在 C data plane 完成，除非 architecture document 明確核准例外。部署 baseline 必須研究現代安全 TLS configuration，並覆蓋 protocol downgrade、invalid handshake、certificate validation 與 session resumption 等測試；TLS private key 必須由作業系統權限與 deployment policy 保護。

公開服務不得以 root 身分長期執行；需要較高權限的啟動步驟與長期 runtime privilege 必須明確分離，並以 least-privilege 原則驗證。

所有 parser SHOULD 使用 pointer + length 或等價的明確 bounded representation。禁止 `gets`、`strcpy`、`strcat` 與無界 `sprintf` 類用法。
