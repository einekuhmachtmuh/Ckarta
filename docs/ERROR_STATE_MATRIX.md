# Ckarta Error × Lifecycle × Owner × HTTP Outcome Matrix

本文件是 exception handling 與 request/completion state 對齊的唯一矩陣基線。

`FAILING` 是 C request 的 private error-publication state；它不對外表示 terminal outcome。它不取代 `docs/EXCEPTION_HANDLING_RESEARCH.md` 的長篇研究；本文件只固定 state transition、owner、error classification 與 protocol outcome 的對照。

## 1. 為什麼需要 error record

目前 `ck_request_state_t` 包含 PENDING、RUNNING、CANCELLING、FAILING、COMPLETED、FAILED；其中 FAILING 是 private publication state，不是對外 terminal outcome；單一 FAILED 無法保留 failure source。Java completion 目前只帶 `status`，也不足以區分 Java application exception、executor rejection、JNI failure、timeout 或 upstream/resource failure。

因此正式 request/completion boundary 需要一個小型、process-local、固定布局的 `ck_error_t`。它承載 stable category/code 與有限控制資訊；不保存 Java Throwable、stack trace、動態診斷字串或 owning heap pointer。

## 2. Lifecycle matrix

| Current state | Event | Winner/authority | Next state | Error category | Default HTTP outcome | Cleanup rule |
|---|---|---|---|---|---|---|
| PENDING | begin accepted | request owner | RUNNING | NONE | none | owner retains request |
| PENDING | cancel wins | request owner | CANCELLING | CANCELLATION | no response / close as phase permits | suppress future terminal overwrite |
| RUNNING | bounded executor rejects dispatch | native dispatch owner | FAILING → FAILED | RESOURCE | 503 | request owner publishes failure; no Java task/completion publisher was started |
| RUNNING | Java completes normally | request owner via completion | COMPLETED | NONE | application response | release after response ownership ends |
| RUNNING | Java application throws | Java/container then request owner | FAILING → FAILED | APPLICATION | 500 or Servlet-defined error dispatch | only the failure winner writes error record before publishing FAILED |
| RUNNING | JNI operation fails | JNI/native owner | FAILING → FAILED | JNI | 500 / close depending on phase | pending exception must be handled before further unsafe JNI use |
| RUNNING | timeout wins | request owner | CANCELLING | TIMEOUT | 408/504/close according to phase | cancel Java work; late completion is ignored |
| RUNNING | client disconnect | connection owner | CANCELLING | CANCELLATION | no client response | connection/resource teardown remains owner-controlled |
| RUNNING | invariant violation | server control plane | FAILED or FATAL | INTERNAL/FATAL | fail closed; process shutdown if fatal | stop using corrupted state |
| RUNNING | unknown private JNI completion status | process control plane | FATAL | FATAL | no HTTP response; controlled shutdown | leave request non-terminal; do not publish an ordinary 500 |
| CANCELLING | completion arrives | request owner | CANCELLING | late completion | no second HTTP outcome | do not free twice |
| CANCELLING | cancel repeats | same owner | CANCELLING | CANCELLATION | unchanged | idempotent |
| COMPLETED | duplicate completion | request owner | COMPLETED | INTERNAL/late duplicate | unchanged | ignore; diagnose if required |
| FAILED | duplicate failure | request owner | FAILED | INTERNAL/late duplicate | unchanged | ignore; diagnose if required |

## 3. Owner matrix

| Resource | Primary owner | Java may borrow? | Error authority |
|---|---|---|---|
| C connection | C connection owner | no direct ownership | connection state machine |
| C request | connection or explicit async owner | Java facade only | request owner |
| native body buffer | C request owner | yes, borrow-only | buffer owner |
| Java Servlet request | Java container | n/a | Java container |
| Java Throwable | Java execution/container | never as C-owned ABI object | Java layer |
| completion record | producer until publication, then consumer/owner | Java creates value record only | completion routing owner |
| JVM lifecycle | C process owner + bootstrap coordination | Java controls container semantics | process lifecycle |

## 4. Error category → HTTP mapping

| Category | Typical source | Client-visible by default | Typical status | Retry default |
|---|---|---|---|---|
| INPUT | malformed HTTP/config/request data | yes, sanitized | 400-class | no |
| POLICY | access/routing/resource policy, including TLS authority mismatch | yes, sanitized | 403/404/405/421/429/503 | no unless policy explicitly permits |
| UNSUPPORTED | syntactically valid but unimplemented protocol feature | yes, sanitized | 501 | no |
| RESOURCE | bounded queue/buffer/thread/connection capacity | yes, sanitized | 429/503 | only when operation is safely replayable |
| TIMEOUT | request/upstream/async deadline | yes, sanitized | 408/504 or close | only if semantics permit |
| CANCELLATION | disconnect/shutdown/async cancellation | usually no response | none/close | no |
| UPSTREAM | proxy/CGI/FastCGI/backend failure | yes, sanitized | 502/504 | only after idempotency/replayability proof |
| APPLICATION | Servlet exception | yes, via Servlet semantics | usually 500 | no |
| JNI | bridge/buffer/reference/invocation failure | minimal 500/close | 500 or close | no default |
| INTERNAL | violated invariant / unexpected implementation state | minimal generic failure | 500/close | no |
| FATAL | process/JVM/native integrity failure | generic failure if possible | connection close / process shutdown | no |

HTTP status must remain a protocol outcome, not the canonical failure identity. A single 503 may correspond to resource exhaustion, policy, maintenance or upstream strategy. The pre-dispatch TLS authority gate has a narrow mapping (including CONNECT and syntactically valid but unsupported IPvFuture as UNSUPPORTED): CK_HTTP_TLS_AUTHORITY_BAD_REQUEST → INPUT/400, MISDIRECTED → POLICY/421, and NOT_IMPLEMENTED → UNSUPPORTED/501. INVALID_SESSION is INTERNAL and fails closed (normally by closing the connection); it is not a client authority mismatch. MATCH is not an error and is the only result that permits routing. This enum is a transient protocol-admission result, not a substitute for ck_error_t.

## 5. Exactly-once terminal outcome

Terminal publication is defined as a compare-and-establish operation on request ownership. The first valid terminal winner controls response/completion and cleanup. Later events may be recorded for diagnostics, but cannot perform a second cleanup or change the externally visible outcome. In the executable smoke poll API, a consumed late/duplicate completion is reported as `2` so the producer event is acknowledged without counting a second terminal outcome; `-2` is reserved for a newly published failure.

Formally, for one request owner O:

`terminal_count(O) <= 1`

and after terminal ownership has been established:

`cleanup_count(O) = 1`

provided the object reached a cleanup-eligible state. `CANCELLING` is intentionally non-terminal because a cancellation request may still be followed by resource drain; however, it prevents a later ordinary completion/failure from becoming the request's visible terminal result.

## 6. ck_error_t design

Required fields are deliberately small:

- ABI version
- category
- stable code
- optional HTTP status
- retryability
- client-visible flag
- phase
- request_id

Not included:

- Java Throwable reference
- stack trace
- dynamic heap-owned message
- native pointer
- connection/socket descriptor
- arbitrary vendor-specific payload

The detailed diagnostic context remains in the owning layer and is correlated with request/connection identity.

## 7. Required tests

1. Every lifecycle transition in the matrix.
2. Resource rejection vs application exception classification.
3. JNI pending exception conversion.
4. timeout vs client-disconnect race.
5. cancellation vs completion race.
6. late and duplicate completion.
7. owner teardown before late completion.
8. client-disclosure sanitization.
9. retry suppression for non-idempotent operations.
10. serialization/layout test for the process-local error record.
11. saturated Java executor rejection returns to native request ownership without completion publication or submitter blocking.
12. Hold the winning failure publisher after RUNNING→FAILING; verify readers cannot observe the error record, competing cancel/finish/failure cannot win, and the original error becomes visible only after FAILED publication.

## 8. Implementation decision

`ck_error_t` is required as a process-local error/outcome record, but it is not a Java exception hierarchy and it is not yet a public plugin ABI. It should first be used internally by C request/completion state. A future externally loadable module ABI, if any, must define a separately versioned compatibility contract.

## 9. Completion queue and notification boundary

Completion record data 與 OS notification 是兩個不同物件。queue 擁有 record storage；notification backend 只負責可等待的 wake-up state。consumer 不得把收到 notification 解讀成「必有一個 record」；notification 可 coalesce，正確做法是 drain notification 後反覆 dequeue 直到 empty，再重新等待。queue overflow 是 data-plane capacity failure，不能只靠 notification counter 表示。

## 10. Concurrent-object correctness references

Herlihy and Wing 的 *Linearizability: A Correctness Condition for Concurrent Objects* 提供 concurrent object operation 必須可對應到單一線性化點的 correctness framework；本專案的 terminal winner CAS 正以此作為概念上的驗證基線，而不宣稱它本身完成了形式化 proof。來源：https://doi.org/10.1145/78969.78972

Michael and Scott 的 *Simple, Fast, and Practical Non-Blocking and Blocking Concurrent Queue Algorithms* 說明非阻塞 queue 可用 universal atomic primitive 建立並行 enqueue/dequeue，但其 memory reclamation 仍是獨立問題；因此 Ckarta 尚未因該研究而預設採 lock-free completion queue，未來必須另外證明 reclamation、overflow、shutdown drain 與 benchmark benefit。來源：https://doi.org/10.1145/248052.248106

完整 exception semantics 見 `docs/EXCEPTION_HANDLING_RESEARCH.md`。

## 11. Cross-layer terminal result matrix

native connection terminal result 現分成三種非錯誤結果：

| Result | 意義 | Java 行為 |
|---|---|---|
| CLAIMED | 此呼叫取得 native terminal ownership | 可發布 Java local terminal |
| ALREADY_SAME | 同一 terminal event 已由其他 path 先取得 native ownership | 進入 `TERMINAL_PENDING`；不建立第二次 terminal sink/listener/response transition，等待具身份驗證的 winner notification |
| ALREADY_DIFFERENT | 另一 terminal event 已先取得 native ownership | 進入 `TERMINAL_PENDING`；不覆寫 native winner，不發布 Java second terminal，等待具身份驗證的 winner notification |

negative result 代表 registry/identity/state error，不得被解讀為一般 race。Java 端的 `ALREADY_SAME` 是「native ownership 已由另一呼叫者取得」而非第二次發布許可；只有取得 `CLAIMED` 的呼叫者可以推進 Java terminal sink/listener/response transition。收到 `ALREADY_SAME` 或 `ALREADY_DIFFERENT` 時，Java context 進入 `TERMINAL_PENDING`，封鎖新 task/listener 與 recycle，直到獨立且具身份驗證的 winner-notification contract 傳遞確切勝出結果。該通知路徑尚未整合。這區分了「同一事件晚到」與「不同事件競爭失敗」，符合 exactly-once terminal outcome 的既有模型。

## 12. CK_REQUEST_FAILING publication and caller lifetime

`ck_request_fail()` first claims `RUNNING → FAILING` with an acquire-release compare/exchange. The winning caller then copies the error record and release-stores `FAILED`. `FAILING` is therefore a private in-progress publication state: the record must not be read while this state is visible. `ck_request_error()` performs an acquire-load and returns a pointer only when it observes `FAILED`; it returns NULL in `FAILING` as well as every other non-failed state. A NULL pointer by itself does not distinguish these states; use `ck_request_state()` when that distinction matters.

Every successful `ck_request_fail()` caller must keep the request object and the input error storage alive until the call returns. The request owner must also keep the object alive while any observer may use `ck_request_state()` or the pointer returned by `ck_request_error()`. The acquire/release state transition orders publication of the error fields; it does not pin the request allocation, prevent external recycling, or replace owner references. A returned error pointer is borrowed and must not outlive the request-owner pin.

While state is `FAILING`, cancellation, completion, and another failure attempt lose the terminal race and return `1`; none may read, overwrite, recycle, or destroy the request. On the current branch, source audit found two product failure callers in `c/jni/ck_jni_runtime.c`: the JNI dispatch worker and the completion-poll path. Both invoke `ck_request_fail()` synchronously while their request array/object remains owned by the active caller; the worker path joins its dispatch thread before the submit API returns. No product source currently calls `ck_request_error()`; existing reads are tests after `FAILED`. This caller inventory is a snapshot of the audited branch, not a permanent guarantee for future callers.

The `request-failing-state` regression uses a test-only atomic hook immediately after the actual winning CAS. It holds the publisher at the transient state, checks `ck_request_error() == NULL`, verifies cancel/finish/duplicate-failure rejection, then releases the writer and validates the exact error record after `FAILED`. The hook is compiled only under `CKARTA_TEST_BUILD` and is not part of the product ABI.

## 13. Java task Error is process-fatal, not application HTTP 500

An executor-accepted task that throws RuntimeException is an APPLICATION completion (status -1, HTTP 500 through the request error mapping). A task that throws Error is a different control condition: Java attempts to publish CK_RUNTIME_COMPLETION_STATUS_FATAL_JAVA_ERROR (INT32_MIN) and then rethrows the original Error. Native polling recognizes that exact sentinel, records a fatal diagnostic, requests controlled runtime shutdown and returns CK_RUNTIME_COMPLETION_FATAL. The request is deliberately left RUNNING with no ordinary ck_error_t and no synthetic HTTP 500; fatal runtime handling takes precedence over fabricating a normal request response.

If native completion publication itself fails while an Error is already being propagated, that publication failure is attached as suppressed where possible and the original Error remains the one rethrown to the executor. This preserves the primary failure identity without claiming that the native fatal notification was delivered.

The native/JVM integration regression also exercises the real private JNI callback rather than a fake publisher or manually inserted queue record: an injected Java AssertionError publishes the fatal sentinel, native polling identifies the matching RUNNING request, requests shutdown, and the test joins and cleans up the JVM. It does not claim an HTTP response for that fatal request.


## 14. IOCP accept notifier contention

The network accept notifier is a bounded, nonblocking publication callback executed inside a runtime submission reservation. In the current consumer implementation, `-ERROR_BUSY` can mean either the consumer queue lock or the registry lock could not be acquired by a try-lock. The accept dispatcher treats this value as transient contention: it retains the accepted generation handle as its sole owner and posts no further AcceptEx for that listener until retry succeeds or shutdown cleanup retires the handle. This is bounded to one deferred handle per dispatcher.

The dispatcher creates one Windows Thread Pool Timer during initialization; failure to create it rolls back the idle event and critical section and fails initialization. On notifier `-ERROR_BUSY`, it retains the same generation handle and schedules one-shot retries with a 1 ms initial delay and exponential backoff capped at 64 ms. A callback that overlaps an ACCEPT/retry callback reschedules rather than running a second publication. Successful publication transfers the lease exactly once and clears the timer state. A nontransient error moves the handle into retryable cleanup and marks the dispatcher failed; queue capacity exhaustion (`-ERROR_NOT_ENOUGH_MEMORY`) is not treated as lock contention.

`stop()` sets STOPPING and disarms the timer under the dispatcher lock, then waits outside the lock with `WaitForThreadpoolTimerCallbacks(timer, TRUE)` before closing the listener. This cancels queued callbacks that have not started and waits for callbacks already running. No callback may rearm after STOPPING. `wait_idle()` alone is not a timer-quiescence guarantee; after stop has drained timer callbacks and runtime admission is closed, `retry_cleanup()` retires an untransferred handle. The `iocp-connection-consumer` regression covers automatic retry under both consumer-lock and registry-lock contention, backoff saturation, exact handle transfer, and shutdown with contention still present.

## 15. TLS/HTTP ingress adapter outcomes

`ck_net_iocp_tls_http_ingress_t` exposes an event plus an optional transient HTTP status; it does not publish a durable `ck_error_t` or write a response. HTTP-input parser failures map to 400 (malformed/incomplete input), 414 (URI too long), 431 (header/input limit) or 501 (valid but unsupported input). TLS authority outcomes map BAD_REQUEST → 400, MISDIRECTED → 421 and NOT_IMPLEMENTED → 501. MATCH is the only outcome that allows the request-header event. INVALID_SESSION produces an authority-rejected/internal fail-closed event with status zero; the caller must close the connection and must not synthesize a 400/421 response from that internal condition. Transport errors are returned separately as native Win32 codes and are not HTTP protocol statuses. The managed event API also returns WAIT_ERROR when `WaitForSingleObject()` fails; it captures `GetLastError()` immediately, preserves that native code in `last_wait_error` and the output error, clears deadlines, marks the owner terminal, and aborts the connection. WAIT_ERROR is not an HTTP status and must not be collapsed into a generic protocol or transport error. These adapter values remain a component boundary until the production response owner maps them into exactly-once request error/response state. In particular, managed 408/413 values are currently event/status outputs only: no response bytes are serialized or transmitted. For this implementation phase, managed 408 and 413 use close-without-response. A timeout already aborts the TLS transport before returning its event; a 413 is terminal and the caller must run ingress-owner shutdown to close the connection. No synthetic response may be written after timeout, parser rejection or terminal TLS/IOCP failure. Tests must prove that the rejected connection is not reused and no later pipelined request is exposed. This is a component policy decision, not evidence that production error dispatch is implemented.


## 16. TLS outbound write and fence outcomes

The TLS application-write API is a transport operation, not an HTTP response outcome:

| Result/state | Meaning | Owner action |
|---|---|---|
| `CK_TLS_WANT_READ` / `CK_TLS_WANT_WRITE` | The same TLS write is pending; this is progress/backpressure, not terminal failure. | Retain the same immutable pointer, size and bytes; wait for the TLS write event and retry the exact call. Do not advance the response or release its buffer. |
| `CK_TLS_OK` | OpenSSL accepted the complete plaintext block under the current non-partial-write mode. | Record the returned outbound fence. The plaintext buffer is no longer borrowed, but the response is not locally drained yet. |
| `CK_TLS_BUSY` | Another write retry or unreleased fence prevents a new write. | Preserve caller state and do not enqueue a competing write. |
| Fence query = drained | Every logical ciphertext SEND through the exact token completed successfully through local Winsock/IOCP retirement. | Release that exact fence before starting the next application write. This does not prove remote receipt. |
| Early release / wrong token | Fence is not drained or the token is stale/unknown. | Treat `-ERROR_BUSY` / `-ERROR_INVALID_DATA` as contract violations; do not release the request/response owner. |
| `CK_TLS_ERROR` or negative fence query | The TLS transport is FAILED and exposes its raw Win32 diagnostic separately. | The transport clears its borrowed retry/fence state, closes the socket and signals the write event. Do not retry the write or synthesize a second HTTP response on this connection. |

A final SEND error, byte-count mismatch, counter overflow or synchronous WSASend submission failure is owned by the TLS transport and is terminal. A cancelled completion that follows an already-established transport failure is retirement of the cancellation path, not a successful fence. Partial physical WSASend progress is not counted as a completed logical SEND; the connection owner must finish the continuation before the TLS transport advances its completed-byte counter. No TLS transport error is converted directly into 400/408/413/500: native transport errors and HTTP outcomes remain separate channels. The future request-bound response adapter must decide 408/413 response-or-close behavior before production admission.



## 17. TLS server-initiated local close outcomes

| Result/state | Meaning | Owner action |
|---|---|---|
| `ck_net_iocp_tls_transport_graceful_close()` returns 0 | The transport accepted the local-close transition and began the local TLS shutdown pump. | Do not submit another application write or reuse the connection. Wait for the close state and retire all existing IOCP operations before destroy. |
| `-ERROR_BUSY` before transition | An application-write retry/fence, pending SEND, submitted-but-not-completed ciphertext, transport EOF or pending TLS ciphertext still exists. | Preserve response/transport ownership; drain/release the exact write fence and retry only when the preconditions hold. |
| `CK_TLS_WANT_READ` / `CK_TLS_WANT_WRITE` inside local shutdown | OpenSSL has not yet reported local shutdown completion; the TLS engine did not promote the `SSL_SENT_SHUTDOWN` attempt flag to success. | Keep LOCAL_CLOSING; allow only the transport's existing TLS progress/IOCP path to retry. Do not accept another application write. |
| Local alert staged and outbound ciphertext drained | The TLS alert has completed the local logical SEND path; the transport may start full SOCKET close. | Treat as local Winsock/IOCP completion only, not peer receipt or ACK. |
| Cancelled RECEIVE after local SOCKET close begins | Expected cancellation of an operation already owned by the connection/IOCP layer. | Retire its result and retain buffers/OVERLAPPED storage until retirement; do not turn this expected cancellation into a second TLS failure. |
| TLS shutdown, SEND submission or final SEND completion fails | The close cannot be claimed graceful. | Transition to FAILED, close/abort the connection, retain diagnostics and retire every completion before reclamation. |
| LOCAL_CLOSING destroy while operations/results/callbacks remain | I/O resources still have outstanding ownership. | Return `-ERROR_BUSY`; retry only after workers have retired all operations/results/callbacks and API/event waiters are quiescent. |

This local-close API performs TLS fast-close followed by full local socket close. It does not wait for peer close_notify and it does not establish delivery to the peer. It is not a substitute for RFC 9112 staged TCP half-close/read-drain where unread pipelined input may remain; that policy remains an HTTP response-adapter gate. Managed 408/413 continue to close without an HTTP response.
