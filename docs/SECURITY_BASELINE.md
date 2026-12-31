# Ckarta 安全基線

## 1. 安全目標

Ckarta 的安全目標不是「參考 Nginx 與 Tomcat，所以一定同樣安全」。

目標是建立可測試、可審計、可拒絕不安全輸入的安全邊界。

## 2. 威脅模型

至少考慮：

- 惡意 HTTP client（客戶端）
- 惡意或失陷 upstream（上游）
- 超大標頭
- 超大本文
- 慢速傳輸
- 連線耗盡
- parser differential（解析器差異）
- request smuggling
- path traversal
- TLS 資源耗盡
- C memory corruption（C 記憶體毀損）
- Java application exception（Java 應用程式例外）
- upstream timeout
- queue exhaustion（佇列耗盡）
- privilege escalation（權限提升）

## 3. Request smuggling

HTTP request framing 必須只有一個權威語意來源。

特別檢查：

Content-Length
Transfer-Encoding
duplicate Content-Length
invalid chunk syntax
unexpected bytes after message body

代理轉送前應根據既定規則重新建立有效訊息框架。

RFC 9112 應隨 parser、input、body 與 proxy implementation 的進度逐步複核，而非只在初次實作時檢查。最少逐步核對 request-line、Host、field-value octets、obs-fold、Content-Length、Transfer-Encoding、chunk extensions、chunk-data CRLF 與 trailers；Ckarta 的具體拒絕政策以 docs/HTTP_FRAMING_POLICY.md 為準。

RFC 9112：
https://www.rfc-editor.org/rfc/rfc9112.html

## 4. Slowloris

必須設定有界：

header timeout
body timeout
keep-alive timeout
TLS handshake timeout

此外應考慮：

per-connection buffer cap（每連線緩衝上限）
global connection cap（全域連線上限）
per-client limit（每客戶端限制）

### HTTP parser 與記憶體生命週期補充

每次修改網路解析路徑時，除語法與 framing 外，還要追蹤 incomplete input、malformed input、size-limit、EOF、peer reset、timeout、cancellation、retry 與 destroy 路徑的 allocation/ownership/retirement。檢查錯誤分支是否釋放資源且只釋放一次，borrowed span 是否可能超過 backing buffer lifetime，以及錯誤後的 parser/decoder 是否仍可被誤用。

Nginx 歷年公開 security advisories 可作為漏洞類型與 regression-test 設計參考（例如 request-body discard、buffer bounds、use-after-free、memory disclosure）：https://nginx.org/en/security_advisories.html。這些公告不是 Ckarta 存在同一漏洞的證據，也不能取代對 Ckarta 自身 source、ownership 與測試的驗證。

## 5. C parser security

每個 parser 必須：

- 使用輸入長度。
- 檢查每次 pointer advance。
- 檢查整數加法／乘法溢位。
- 不依賴 NUL termination（NUL 結尾）作為邊界。
- parser/decoder 發生 framing error 或 size-limit error 後，狀態必須保持 terminal；input layer 不得在訊息完整前呼叫 reset 以重新解析同一連線上的後續 bytes。
- borrowed body span 的 backing storage 必須存活至 consumer acknowledgement；ack 前不得移動、重用或釋放該 storage。
- 對允許 `(NULL, 0)` 的 incremental API，必須避免 NULL pointer arithmetic，且確認空 feed 不建立假的 body span 或改變 framing progress。
- 失敗後不可繼續解析未知狀態。

### Format-string safety

Every format parameter passed to a printf-style or logging API (including `printf`, `fprintf`, `snprintf`, `vsnprintf`, `syslog` when present, and Ckarta/third-party logging wrappers) MUST be a source-level string literal or a macro that expands to a string literal. Network data MUST NOT flow into a format parameter directly, indirectly, through concatenation, localization, wrapper forwarding, or another derived value. Untrusted text may only be supplied as a separately typed data argument to a fixed format string, with the relevant output-length and encoding checks.

The `%n` conversion MUST NOT appear in any network-reachable format string. Any proposed exception requires an explicit security review and a documented proof that the format and destination are fixed, internal, and not influenced by any untrusted input. Length checks do not mitigate format-string interpretation: the weakness is the interpretation of attacker-controlled directives and can include unintended memory writes. This is a separate security class from the length and integer-overflow rules above.

CWE-134, Use of Externally-Controlled Format String:
https://cwe.mitre.org/data/definitions/134.html

### Protocol semantic validation

After structural decoding, every network message MUST be checked against the applicable protocol semantics before it changes connection/session state, reaches an application, or causes an external side effect. Validation MUST include cross-field constraints and relationships, role/direction, negotiated capabilities, state-dependent field meanings, and any protocol-defined ordering or combination rules. Individually well-formed fields do not make a message valid when their combination violates the protocol.

A semantically invalid message MUST be rejected before dispatch or side effects, leave the protocol in a defined fail-closed state, and produce a bounded security diagnostic that records the failure category without reflecting untrusted data into a format parameter. This is an independent validation class: it cannot be reduced to message-length inconsistency, pointer bounds, or integer overflow. HTTP framing and syntax details remain owned by `docs/HTTP_FRAMING_POLICY.md`; this rule covers the higher-level semantic relationships and state-dependent validity.

CWE-20, Improper Input Validation, is a broad taxonomy reference only. MITRE marks vulnerability mapping for CWE-20 as DISCOURAGED because the category is often overused and more specific root causes should be identified where possible. Do not use CWE-20 alone to classify a particular Ckarta finding:
https://cwe.mitre.org/data/definitions/20.html

### Composite protocol state-machine composition

Any implementation that composes multiple protocol state machines or protocol modes (including TLS versions/extensions/authentication modes, SCTP associations/streams, HTTP/2 connection and stream state, and protocol upgrades) MUST define the composition logic explicitly. The implementation MUST validate the combined transition relation, not infer correctness from tests of each component state machine in isolation. In particular, it MUST test that individually legal transitions cannot be interleaved into a combined sequence that violates the composed protocol, role, stream, negotiation, or lifecycle rules.

The TLS-specific research basis is Beurdouche et al., *A Messy State of the Union: Taming the Composite State Machines of TLS* (2015 IEEE Symposium on Security and Privacy). The paper studies TLS combinations of versions, extensions, authentication modes and key exchanges, and reports state-machine bugs caused by incorrect composition of individually understood protocol mechanisms. Extending this review requirement to SCTP, HTTP/2 and other compound protocols is Ckarta engineering policy; the cited paper is not being represented as an empirical study of those protocols. Full bibliographic information and the proceedings source are recorded in [REFERENCE_SOURCES.md](REFERENCE_SOURCES.md#composite-protocol-state-machines).


## 6. Native memory

禁止：

- use-after-free
- double free
- buffer overflow
- out-of-bounds read/write（邊界外讀寫）
- integer overflow leading to undersized allocation（整數溢位導致配置不足）

CI 應規劃 AddressSanitizer、UndefinedBehaviorSanitizer 等工具；實際工具版本與建置參數必須在 CI 文件確認後才列為正式基準。

## 7. Static file security

路徑處理必須防止：

- ../ 穿越
- encoded traversal
- symlink escape
- mount boundary escape（適用時）
- canonicalization mismatch

## 8. TLS

TLS is a core component of the C data plane. The default product configuration MUST enable a TLS listener. Missing/invalid certificate or key material must fail configuration validation or startup; it must not silently turn the default listener into plaintext HTTP. A plaintext endpoint, if explicitly supported, must be separately configured and must not be treated as a secure connection.

A standalone TLS server-session engine now exists at `c/tls/ck_tls_engine.[ch]`. It uses OpenSSL through the UCRT64 external shared DLLs and a bounded `BIO_new_bio_pair()` rather than a socket BIO. The engine requires TLS 1.2 or later, negotiates only HTTP/1.1 when ALPN is offered, rejects an offered ALPN list with no overlap, disables compression, renegotiation, session resumption/tickets and TLS early data, and does not request or verify client certificates. A client that omits ALPN is accepted with no negotiated ALPN value; the future HTTP layer must apply the documented default HTTP/1.1 policy.

The current engine loads a PEM certificate-chain file and an unencrypted PEM private-key file, checks that the leaf certificate and private key match, and rejects encrypted private keys rather than prompting. During server-context initialization it also calls OpenSSL 4.1's `X509_check_certificate_times()` on the configured local leaf certificate and fails closed when its `notBefore`/`notAfter` interval is invalid at the current system time. This is a local leaf-time check only and relies on the Windows system clock being accurate; clock synchronization/rollback protection remains a deployment responsibility. It does not validate the presented chain to a public trust anchor, revocation status, or SAN/reference-identity match, and it does not authenticate a remote peer.

### Required peer-certificate verification and identity binding

**Status: PENDING.** The standalone engine currently sets `SSL_VERIFY_NONE` and does not implement client-certificate authentication, peer trust-chain validation, peer-certificate time/revocation validation, or expected-peer hostname verification. Its separate local server-leaf time check does not satisfy any of those peer-authentication requirements. **BLOCKED:** no production connection may claim an authenticated certificate identity, enter an authorization path that relies on such an identity, or publish secure-transport identity attributes until the applicable checks below are implemented and verified.

Whenever a TLS client or server authenticates its peer using an X.509 certificate, the implementation MUST:

1. Explicitly enable peer-certificate verification and configure the intended trust anchors/trust store. Do not rely on a library default; for OpenSSL the default verification mode is `SSL_VERIFY_NONE`.
2. Invoke the appropriate certificate/path verification procedure and inspect its success result. For OpenSSL, require the verification result to equal `X509_V_OK` after the handshake, and check that the expected peer certificate is actually present when certificate authentication is required. `X509_V_OK` alone is insufficient when no certificate was presented.
3. Verify certificate validity time and the complete chain to an explicitly trusted anchor. Apply the configured revocation policy (such as a properly provisioned CRL or OCSP check); when revocation checking is required but cannot be completed, fail closed rather than silently treating the certificate as valid.
4. On a TLS client, configure the expected destination DNS name or IP address as a certificate reference identity before the handshake, check the name-verification API's return value, and require the certificate SAN to match that expected identity. SNI selection is not hostname verification. For OpenSSL 4.1, use `SSL_set1_dnsname()` or `SSL_set1_ipaddr()` as appropriate and check for a success return; `SSL_set1_host()` is deprecated as of OpenSSL 4.0.
5. On a TLS server that enables mutual TLS, require a client certificate when the policy requires one, verify its chain/time/revocation status, and map its verified identity to an explicit application principal before authorization. Do not apply the TLS-client DNS/IP destination check as a substitute for client-certificate principal validation.
6. Bind the verified TLS peer identity to the selected SNI/certificate policy and the effective HTTP Host/authority before HTTP/Servlet authorization. SNI is client-provided routing input; it does not by itself authenticate a host or client. The server's configured certificate must also be valid for the names it is configured to serve.

Handshake completion MUST NOT by itself be treated as proof that a peer certificate was trusted or that the peer's intended hostname matched. If any required verification step fails, or the required peer credential is absent, reject the connection before request dispatch and do not publish an authenticated identity or secure-transport attributes.

Relevant weakness classifications (use the most specific applicable root cause rather than assigning every case to the parent CWE):

- CWE-295, Improper Certificate Validation: https://cwe.mitre.org/data/definitions/295.html
- CWE-296, Improper Following of a Certificate's Chain of Trust: https://cwe.mitre.org/data/definitions/296.html
- CWE-297, Improper Validation of Certificate with Host Mismatch: https://cwe.mitre.org/data/definitions/297.html
- CWE-298, Improper Validation of Certificate Expiration: https://cwe.mitre.org/data/definitions/298.html
- CWE-299, Improper Check for Certificate Revocation: https://cwe.mitre.org/data/definitions/299.html

Certificate renewal and production key-file ACL policy remain separate configuration/deployment gates. Do not describe successful PEM loading or a key-pair match as evidence that a certificate is trusted, current, unrevoked, or valid for a production hostname.

The TLS session engine itself owns no SOCKET. `c/net/ck_iocp_tls_transport.[ch]` now adapts one already-accepted registry handle to one TLS session: its per-connection IOCP callback retires tracked RECEIVE/SEND results, feeds and pulls bounded ciphertext, and exposes a bounded plaintext queue plus `close_notify` completion. This adapter registers its per-connection RECEIVE/SEND callback with the connection owner before its first I/O, and the shared completion router selects it under a callback-lifetime pin. It does not implement certificate configuration/listener startup, and it is not invoked by production `main()`. The process-level network shutdown coordinator can explicitly own a started transport after registration and will cancel/drain it before releasing the TLS session and connection; this component test does not make that path part of production startup. The engine still uses `SSL_VERIFY_NONE`; the adapter therefore does not authenticate peers or create an authenticated identity. Its SNI value remains client-supplied connection metadata only, not an authenticated or authorized virtual-host identity. The TLS session must later be bound to an explicit certificate-selection and HTTP authority policy before the request can reach Servlet security constraints.

TLS private key 必須：
- 最小檔案權限
- 最小程序權限
- 不進入一般日誌
- 不進入 debug dump

The TLS engine regression additionally asserts that both the server `SSL_CTX` and a newly created per-connection `SSL` report a maximum early-data allowance of zero, that the session-ticket count is zero, that the session cache is `SSL_SESS_CACHE_OFF`, and that the no-compression/no-renegotiation/no-ticket options remain set (`CKARTA_TLS_EARLY_DATA_DISABLED_OK`). This is a configuration regression test; it is not a client-side PSK/0-RTT interoperability test, because session resumption and early-data processing are intentionally not implemented. The TLS engine regression covers TLS 1.2/1.3 handshakes, rejection below TLS 1.2, valid/mismatched/encrypted key loading, rejection of expired and not-yet-valid local leaf certificates, ALPN selection/rejection, SNI metadata, encrypted application data round-trip, bounded BIO backpressure, both-direction `close_notify`, malformed/truncated handshake input and unexpected transport EOF. The standalone IOCP TLS transport loopback additionally exercises one accepted Winsock connection, ACCEPT routing through the accept dispatcher, encrypted RECEIVE/SEND dispatch through the shared completion router and worker pool, client handshake/data, plaintext extraction and reciprocal `close_notify`. The process-shutdown loopback additionally verifies queued-lease transfer, coordinator TLS-owner registration, forced socket cancellation, worker-live completion drain, handler/session/lease teardown and registry/connection retirement. Session resumption is intentionally disabled; mTLS, peer-certificate trust/expiry/revocation validation, identity binding and production listener/request-dispatch integration remain future work.

For established TLS, a raw TCP EOF without authenticated TLS `close_notify` is not a clean end of the application byte stream. The transport owner must retain all IOCP operation buffers until their completions retire, drain ciphertext produced by handshake/read/write/shutdown even when OpenSSL reports WANT_READ, and only reclaim the session after transport operations and application-buffer borrows have ended. A completed engine-level TLS shutdown does not itself close the caller-owned SOCKET; the IOCP ingress adapter closes it after the final encrypted SEND completion.

Nginx TLS 模組文件：
https://nginx.org/en/docs/http/ngx_http_ssl_module.html

TLS identity binding is a precondition for virtual-host selection and authorization: the negotiated SNI, effective HTTP Host/authority and any future client-certificate authentication result must be bound into one request context before Servlet security constraints are evaluated. No layer may authorize from an incomplete identity supplied only by that layer.

NGINX's security-advisory index lists CVE-2026-132779 (excessive CPU use in TLS 1.3 when `ssl_early_data` is enabled) and CVE-2026-120967 (SNI bypass with client-certificate validation in the stream module). The pinned Nginx 1.30.4 reference lies within the affected version ranges listed by that index. This does not establish Ckarta exposure: the current Ckarta engine sets maximum early data to zero and does not enable client-certificate verification. The advisories do produce Ckarta regression requirements: assert early data remains disabled, and before enabling mTLS test absent/unknown SNI plus certificate/client-auth policy co-binding to the effective HTTP Host/authority. NGINX's HTTPS configuration documentation also warns that, without SNI, the default server's SSL configuration may establish the TLS connection before HTTP virtual-server selection changes; Ckarta must not split authenticated TLS policy from the eventual HTTP authority. See [REFERENCE_SOURCES.md](REFERENCE_SOURCES.md#nginx-tls-security-advisory-regression-prompts).

Until the TLS transport is connected to production request dispatch and its negotiated identity is validated, the runtime must not claim a request is secure or fabricate Jakarta Servlet secure-transport attributes such as `jakarta.servlet.request.secure_protocol`, cipher suite, key size or SSL session id. Populate those attributes only from the actual negotiated TLS connection and its validated request context.

## 9. HTTP security headers

可由 C output filter（輸出過濾器）提供設定化安全標頭。

可考慮：

Strict-Transport-Security
X-Content-Type-Options
Content-Security-Policy
Referrer-Policy

但不能假設所有網站都適合相同政策；設定應由部署者明確控制。

Tomcat HttpHeaderSecurityFilter：
https://tomcat.apache.org/tomcat-11.0-doc/api/org/apache/catalina/filters/HttpHeaderSecurityFilter.html

## 10. Access control

Ckarta must not rely on Java SecurityManager as a sandbox or authorization boundary. Servlet 6.1 no longer references SecurityManager APIs; isolation and authorization must be explicit in the OS deployment boundary, native capability/ownership validation, and Servlet-defined security constraints.

C：

IP/CIDR access control
rate limiting
connection limiting
route policy

Java：

Servlet/application authorization semantics

Nginx access module：
https://nginx.org/en/docs/http/ngx_http_access_module.html

## 11. Least privilege

公開服務不能長期以 root 執行。

master 與 worker 權限應可分離。

管理平面應與公開 HTTP listener 分離。

## 12. Error handling security

例外與錯誤回應本身是 attack surface，必須防止 stack trace/version/path 洩漏、log injection、retry amplification、error-path memory leak、double completion 與 cancellation 後 use-after-free。完整錯誤架構與 disclosure policy 見 `docs/EXCEPTION_HANDLING_RESEARCH.md`。

### Concurrent request isolation and object lifetime

Treat cross-request and cross-stream state confusion as a security issue, not merely a data-corruption defect. Authentication/tenant/session data and request/response/parser state must remain bound to an explicit request or stream identity. Shared-resource checks and use must be serialized under the same normalized resource identity. Pooled request/response objects, callback contexts, operation records, and buffers must not be recycled until all concurrent processing and asynchronous references have retired, and must have one exactly-once retirement owner.

Any check-then-act sequence over cross-thread shared connection state, TLS/session data, routing or runtime configuration, and configuration/connection/session counters MUST be one synchronized transition. Use a `CRITICAL_SECTION`, `SRWLOCK`, or an atomic read-modify-write/compare-and-swap operation whose atomic scope covers the complete decision and update. A separate atomic load/check followed later by an independent store is not sufficient. No unsynchronized check-then-act sequence may remain on a network request, connection completion, authentication, quota, admission, or shutdown path. This requirement extends the existing check/use invariant; the canonical detailed review is docs/THREAD_MODEL.md §71 (items 1 and 3). Do not duplicate its lock-order, ownership, and interleaving checklist here.

CWE-362, Concurrent Execution using Shared Resource with Improper Synchronization:
https://cwe.mitre.org/data/definitions/362.html

CWE-367, Time-of-check Time-of-use (TOCTOU) Race Condition:
https://cwe.mitre.org/data/definitions/367.html

C/CRT signal-handler code MUST follow the stricter handler contract in docs/rules/PROJECT_CONTRACTS.md §7.3: the handler may only assign a notification value to a `volatile sig_atomic_t` object and return. It MUST NOT call `malloc`, `free`, `printf`, `fprintf`, `syslog`, other logging/stdio/heap routines, blocking synchronization, or APIs that perform system calls; it MUST NOT read or write other shared application state. The UCRT `signal` handler contract and a Win32 console-control callback are different platform interfaces; do not substitute a POSIX async-signal-safe list for the UCRT/Win32 contract.

CWE-479, Signal Handler Use of a Non-reentrant Function:
https://cwe.mitre.org/data/definitions/479.html

The mandatory concurrency review checklist and version-scoped Apache httpd/Tomcat case studies are maintained in `docs/THREAD_MODEL.md` and `docs/REFERENCE_SOURCES.md`. The cited CVEs are regression-test prompts, not evidence that Ckarta is affected. Current IOCP connection and worker tests are standalone slices; production request/Servlet dispatch and cross-layer identity validation remain pending.

## 13. Security testing

必須逐步建立：

- parser fuzzing
- request smuggling test corpus
- Slowloris test
- header bomb test
- body bomb test
- path traversal corpus
- TLS malformed input
- connection exhaustion
- worker queue exhaustion
- upstream timeout／disconnect
- JNI lifetime race

## 13. 安全成熟度判定

「網路安全性不得低於 Nginx 與 Tomcat」不能用功能清單直接證明。

Ckarta 只有在以下證據完成後，才能對外宣稱達到相應安全基準：

1. 功能對標。
2. 安全測試通過。
3. fuzzing 結果。
4. memory sanitizer 結果。
5. dependency vulnerability review（相依套件弱點審查）。
6. protocol interoperability（協定互通）。
7. 長時間壓力測試。
8. 針對已知漏洞類型的 regression test（回歸測試）。

未達成前只能稱為「安全設計目標」，不能稱為「已達成」。

## CGI／FastCGI 額外攻擊面

若啟用 CGI／FastCGI，必須額外限制 executable allowlist、child process count、stdin/stdout/stderr buffer、CPU／wall-clock timeout、environment、working directory、client disconnect cancellation 與 child reaping。不得把 HTTP URI 或 query string 直接交給 shell interpretation（Shell 解譯）。完整方案見 docs/CGI_FASTCGI_RESEARCH.md。

## CGI/FastCGI 模組化安全邊界

CGI/FastCGI module 不屬核心安全邊界之外的「免費功能」；啟用後必須額外套用 executable／upstream allowlist、resource limit、timeout、environment、working-directory、client-disconnect cancellation 與 process／socket lifecycle 驗證。核心在未啟用時不得初始化不必要的 CGI execution state。


## Response splitting and future response-header APIs

The current response serializer emits only core-generated status/framing fields and has no arbitrary application-controlled response-header setter. The reviewed source does not establish a current response-splitting vulnerability. Treat every future response-header, reason-phrase or redirect-header API as a security boundary:

- Only the core serializer may emit HTTP status-line/header-line syntax; do not expose raw header-block concatenation to applications.
- Validate field names and values using RFC 9110 §§5.1 and 5.5. Reject CR, LF, NUL and prohibited control octets after all application transformations/decoding; do not emit obsolete folded lines.
- Validate the complete header set before committing or submitting any header bytes. Invalid metadata must fail the response transaction without emitting a partial response.
- Add wire-level regression tests for literal/percent-decoded CR/LF, NUL/control octets, malformed field names/values and attempted injected status/header lines.

RFC 9112 §11.1 discusses response splitting/CRLF injection and recommends limiting CR/LF emission in the header section to the core protocol implementation. See docs/HTTP_RESPONSE_STATE.md and the verified specifications in docs/REFERENCE_SOURCES.md:
https://www.rfc-editor.org/rfc/rfc9112.html
https://www.rfc-editor.org/rfc/rfc9110.html


## 14. Reassessment of secure_advice.txt

The root-level `secure_advice.txt` is a historical review whose stated source baseline is commit `102ba9e`, not the current UCRT64-dev HEAD. GitHub commit comparison shows that the branch was 15 commits ahead and 0 commits behind that baseline before this reassessment, with 17 changed paths. The report's 16 native proof-of-concept results were not independently reproduced in this pass. Its 32 findings therefore remain review inputs, not a verified count of current vulnerabilities.

### Revalidated in this change

- **RT-1 — JNI dispatch-worker lifetime:** addressed for the JNI smoke runtime. Admission reserves an active-worker reference under the runtime lock before thread creation; allocation/thread-creation failures roll it back; the worker releases it only after its final runtime access. Bootstrap shutdown closes admission and drains that count before Java stop/JVM teardown. A failed join transfers worker-argument cleanup to a race-safe handoff, and runtime destruction refuses while a dispatch worker remains active.
- **RT-3 — concurrent shutdown join:** addressed. One caller claims `shutdown_joining` while holding the runtime lock and becomes the sole owner of the bootstrap HANDLE wait/close. A concurrent shutdown call returns `ERROR_BUSY` rather than waiting on a HANDLE another caller may close. A failed wait clears the claim but retains the handle and runtime state for a later retry.
- **RT-4 — completion queue close/partial-consumption:** addressed for the current single-consumer software queue. The ring count, not the number of IOCP wake packets dequeued, is authoritative; partial batch consumption leaves a count that the next wait returns without blocking. Data wake packets are coalesced, blocked publishers are released by close, close-packet posting is retryable, and destroy does not close the IOCP beneath an active waiter.
- **RT-5 — native runtime state publication:** addressed for the current JNI smoke runtime. `bootstrap_done` is copied while holding the runtime critical section; the VM pointer is published, captured for dispatch workers, and cleared under the same lock; dispatch workers use their captured VM pointer while an active-worker reservation pins VM lifetime. Concurrent `shutdown_status` first-error updates and reads use the runtime lock. This does not establish publication for a future production network runtime.
- **RT-2 — executor rejection and bootstrap rollback:** partially addressed. `dispatchAsync` returns an internal rejection result when the Java executor is stopped or saturated; the JNI submission caller does not publish completion on rejection, and the native dispatch worker maps it to RESOURCE/503. A separate rollback fix now treats a throwing Java `start()` call as potentially partially initialized: it closes Java admission, closes the queue, drains submitters, and confirms `awaitStopped()` before DestroyJavaVM. The singleton callback binding remains installed through close/drain and is removed only after `DestroyJavaVM` returns `JNI_OK`. Full native-submission saturation-to-FAILED/RESOURCE/503 integration coverage remains open.
- **JAVA-9 — executor shutdown/JVM lifetime:** partially addressed. Java stop now closes admission and requests executor shutdown; native queue close then wakes blocked completion publishers; native submitters are drained; Java executor termination is checked before DestroyJavaVM. A timeout, interruption, or JNI stop failure skips DestroyJavaVM and retains the VM/runtime/queue/binding. This does not close the separate public-static-entrypoint and task-Error subfindings.
- **JAVA-1 — native terminal arbitration:** addressed at the current Java/native arbitration boundary. Only `CLAIMED` may publish Java terminal callbacks/state; `ALREADY_SAME`/`ALREADY_DIFFERENT` enters fail-closed `TERMINAL_PENDING`, preventing another terminal publication or new task/listener/recycle. Cycle invalidation precedes `COMPLETED`. A correlated native-winner-to-Java notification path is not yet implemented, so the pending state cannot self-complete.
- **JAVA-2 — async task/recycle race:** addressed in the Java semantic core. Task/listener admission and local terminal-state publication share a lifecycle lock; a reservation blocks admission while native arbitration runs outside the lock; accepted `start()` tasks are counted until exactly-once finally retirement; `recycle()` rejects while any task remains in flight.
- **JAVA-3 / JAVA-4 — callback lock and stream close:** these were already corrected before this change. Application ReadListener callbacks and BodySource interest registration execute outside `listenerLock`; `closeStarted` makes stream close at-most-once, while the BodySource contract retains backing storage until in-flight source calls have returned. The existing deterministic tests cover those guarantees.
- **JAVA-5 — readiness and callback retirement:** partially addressed. Read permits are per-thread, the waiting state is published before readiness observations, and a non-blocking WOULD_BLOCK result is followed by a readiness recheck. Every queued callback now has a rejection-retirement action. If Executor rejects a dispatch, the rejected item and all queued followers are drained under the queue lock; each item's coalescing flag is restored after releasing the lock, and the original rejection is reported. Data-callback retirement republishes `waitingForData`. The deterministic regression covers an accepted data dispatcher followed by queued all-data/error notifications and a rejected next submission. Delivery is not guaranteed while the Executor remains rejecting, and the production native BodySource/request failure integration is absent, so JAVA-5 remains partial.

### Findings retained as open or not yet revalidated

The remaining findings in `secure_advice.txt` are not closed by this patch. This includes the separate IOCP worker-pool startup/exit issue (NET-1), other listener/connection and HTTP parser/framing findings (NET-2 through NET-8 and HTTP-1 through HTTP-6), other request-state/configuration findings (RT-6 through RT-8), and Java ByteBuffer, Servlet adapter and listener-contract findings (JAVA-6 through JAVA-8 and JAVA-10). JAVA-9 is only partially addressed as described above; its remaining public-entrypoint and task-Error concerns are still open. Some of these source files were unchanged between the report's baseline and the pre-review HEAD; they must not be treated as resolved merely because their recommendations are now recorded here.

The next source-level review should prioritize the remaining end-to-end RT-2 saturation/rejection integration test, RT-6 and the open JAVA-9 subfindings, then the independently owned IOCP/connection and HTTP parser findings. Each item must be checked against its current owner, call sites, tests and Windows UCRT64 behavior before being closed. The report's PoCs and all remaining findings require independent reproduction or a documented reason why a finding does not apply.


### Verification evidence for the reassessment patch

The lifecycle/security changes were tested on exact commit `60700847f6bdf8bfc18cf6ff8bb404c592e3e2e5` by Windows Server 2022 / MSYS2 UCRT64 / Temurin JDK 21 Actions [run #1226, ID 52702305574](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/52702305574). Environment verification, Debug Build and test, Release build, clean and post-job cleanup all completed successfully. The run log includes debug/release PE mitigation flag `00000160`, JVM import closure `roots=2`, Servlet async API/request and native request smoke markers, plus OpenSSL app-local load probe success. This validates the checked-in JNI/software-completion smoke and standalone IPv4 IOCP loopback test scope; it does not close the production HTTP dispatch/Servlet integration or the remaining findings listed above.

## 15. Verification of executor and completion-queue shutdown changes

The source/test update at commit `81f021960560e36a5246a026a1e8388563416541` passed Windows UCRT64 GitHub Actions [run #1231 / ID 52720394725](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/52720394725): Debug Build and test, Release build, Clean and post-job cleanup completed successfully. The Debug test step executes the completion-queue partial-consumption/close, blocked-publisher wakeup, active-waiter destruction regressions and Java executor stop/restart/termination test. This does not close the remaining JAVA-9 subfindings, production network shutdown, Servlet TCK, fuzzing or sanitizer gates.

## 16. Verification of JNI executor rejection backpressure

The partial RT-2 change at exact source/test commit `1bb9e498d3addf8ecb3f2cd56e52dc911c7df64a` passed Windows Server 2022 / MSYS2 UCRT64 / Temurin JDK 21 Actions [run #1234 / ID 52724758142](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/52724758142). Environment verification, Debug `make test`, Release build, Clean and post-job cleanup all completed successfully. The Debug log contains `CKARTA_JAVA_TASK_REJECTED` and `CKARTA_RUNTIME_LIFECYCLE_OK`; PE mitigation and import-closure audits passed in Debug and Release.

The saturation regression exercises the Java rejection branch with the native publisher intentionally not loaded, so it proves the submitter does not call the native completion publisher when the bounded executor rejects work. The changed C JNI integer-return path and RESOURCE/503 mapping compile, and the accepted JNI path is exercised by the smoke test, but a native-submission saturation test proving the full `ck_request_t` failure transition remains open. The independent `ck_call_start` exception/unbind-before-queue-close ordering also remains open. This is not a complete closure of historical RT-2.

## 17. Verification of partial JNI bootstrap-start rollback

The implementation at exact source/test commit `8e37585476427e1e4ff3e119ec57af11a61a47a9` passed Windows Server 2022 / MSYS2 UCRT64 / Temurin JDK 21 Actions [run #1236 / ID 52729475730](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/52729475730). Environment verification, Debug `make test`, Release build, Clean, and all post-job cleanup completed successfully. The Debug log contains `CKARTA_JAVA_PARTIAL_START_ROLLBACK_OK` and `CKARTA_JNI_CALLBACK_BINDING_RETIREMENT_OK`; Servlet async API/request, native request, runtime lifecycle and smoke markers also passed. Debug/Release PE mitigation and import-closure audits passed.

The Java regression injects failure after the executor has been installed and verifies stop/await termination. Native regression verifies that a callback against a closed queue still reaches the bound queue, that successful DestroyJavaVM removes the binding, and that failed DestroyJavaVM retains it. This validates the current JNI smoke rollback path. The separate native-submission saturation-to-FAILED/RESOURCE/503 integration test remains open; this is not complete closure of historical RT-2.

### Per-connection completion-handler lifetime gate

The TLS ingress adapter is now selected by the shared completion router through a single native handler registered on each connection before its first I/O. The connection owner validates completion identity and pins the callback context until callback return; a handler cannot be removed while callbacks, operations or results remain. This prevents a dequeued completion from retaining a dangling TLS transport pointer after the operation result has been released. This lifetime gate does not authenticate peers and does not change the PENDING/BLOCKED requirements for peer trust-chain validation, certificate validity/revocation, DNS/IP reference identity, SNI/Host binding or mTLS. The TLS loopback client deliberately still uses `SSL_VERIFY_NONE` and test credentials, so it is transport regression coverage only.
