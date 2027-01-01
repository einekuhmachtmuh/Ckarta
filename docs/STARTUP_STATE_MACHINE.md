# Ckarta 啟動狀態機

本文件把 C main()、JVM 啟動、Java Servlet container（Java Servlet 容器）、C network data plane（C 網路資料平面）與停止流程固定成顯式狀態。

## 0. Target state vs current executable slice

本文件固定的是目標啟動／停止狀態機；目前 executable smoke 只實作 C main → config → JVM bootstrap → Java runtime → JNI request/completion → shutdown，尚未實作 NATIVE_RUNTIME_READY、NETWORK_READY 或 RUNNING 的完整 network data plane。另有 standalone `ck_net_iocp_network_shutdown_t` 可接管已組裝的 sealed-router network stack teardown，但尚未接入 `main()`，亦未決定它與 Java container/JNI/JVM 停止階段的 production 整合順序。不能把 smoke path 缺少的狀態寫成已完成。

## 1. 正常啟動

START
→ ARGS_READY
→ CONFIG_FILE_LOADED
→ NATIVE_CONFIG_VALIDATED
→ NATIVE_CONFIG_READY
→ NATIVE_RUNTIME_READY
→ JVM_BOOTSTRAP_STARTING
→ JVM_READY
→ JAVA_CONTAINER_READY
→ NETWORK_READY
→ RUNNING

C main 是正式程序入口。JVM 由 C 透過 JNI Invocation API 建立，但第一階段由專用 bootstrap thread（啟動執行緒）執行 `JNI_CreateJavaVM()`。

## 2. 狀態定義

ARGS_READY：命令列已解析。

NATIVE_CONFIG_READY：原生設定已驗證。

NATIVE_RUNTIME_READY：C memory／event／logging 等必要原生子系統已就緒。

JVM_BOOTSTRAP_STARTING：C main 已建立受控 bootstrap thread，該執行緒正在建立 JVM。

JVM_READY：`JNI_CreateJavaVM()` 已成功取得 `JavaVM*` 與該 bootstrap thread 的 `JNIEnv*`。

JAVA_CONTAINER_READY：Java bootstrap 已建立可接受 request 的 Servlet container；此時仍未開放公開 listener。

NETWORK_READY：listener、TLS context、event backend 與 worker state 已就緒。

RUNNING：允許 C event worker 收受請求並把 Servlet request 分派到 Java executor。

## 3. 失敗回滾

任何狀態失敗都必須 fail closed（失敗關閉）。

JVM 建立失敗：bootstrap thread 回報錯誤 → 確認 thread 已 join → native cleanup → EXIT。

Java bootstrap/start 失敗：若 JNI `start()` entry point 已被呼叫（即使 `CallStaticVoidMethod` 最後回傳 pending exception），仍須執行部分初始化 rollback：記錄原始 start error → 呼叫 Java `stop()` 關閉 admission → close completion queue → drain active JNI submitters → 呼叫 `awaitStopped()` 確認 executor 終止 → `DestroyJavaVM()`。Completion callback binding 必須在 queue close 與 publisher drain 期間維持有效；只有 `DestroyJavaVM()` 回傳 `JNI_OK` 才可 unbind。若 stop、await 或 destroy 失敗，保留 VM、closed queue、callback binding、runtime 與 borrowed storage 至 process termination。若 `start()` entry point 從未被呼叫，則不存在由該 entry point 建立的 executor，不執行 Java stop/await，但仍按 JVM/queue ownership 規則完成 teardown。

Network 失敗：先將所有 AcceptEx dispatchers 設為 STOPPING 並關閉 listening sockets → close runtime submission admission（等待已進入的 submitters 離開）→ keep IOCP workers alive while ACCEPT completions/dispatcher cleanup and consumer RECEIVE/body borrows drain → verify operation/socket/connection counters → join workers → destroy router → destroy dispatchers → destroy borrowed listener objects → destroy consumer/registry/runtime → stop Java container → await JNI-attached work → DestroyJavaVM → native cleanup → EXIT。

若 bootstrap-thread join 失敗，或 DestroyJavaVM 未成功，rollback 不得釋放任何可能仍被該 thread/JVM/callback 引用的 runtime、queue、lock、JVM module、class-path/configuration、request 或 borrowed buffer。這時只能記錄完整 OS/JNI error 並保留相關 storage 至 process termination；`ck_runtime_destroy()` 必須拒絕釋放仍有 live VM 或未確認 join 的 runtime。這是 fail-closed terminal path，不可假報 native cleanup 已完成。 被 pin 的 ck_runtime_t 不得再次呼叫 init 或由 caller 覆寫；init 只接受 zero-initialized、尚未使用的 runtime。

rollback（回滾）操作必須可重入並具有 idempotent（冪等）語意；但 idempotency 不授權在 owner lifetime 未結束時重複 free。

## 4. 停止

RUNNING
→ DRAINING
→ JAVA_DRAINING
→ CONNECTION_DRAINING
→ JAVA_STOPPING
→ JVM_DESTROYING
→ NATIVE_CLEANUP
→ EXITED

先停止新 request admission（請求准入）並關閉 Java executor admission。對目前 JNI smoke path，Java `stop()` 只請求 executor shutdown，不在 completion publisher 仍可能阻塞時等待 worker；native 隨後 close completion queue 以喚醒 blocked publishers，drain in-flight JNI submission callers，再呼叫 Java `awaitStopped()` 確認 executor workers 已終止。所有 JNI-attached native thread 必須在退出前完成 detach。

`CONNECTION_DRAINING` 的 network substage 必須依序關閉 runtime submission admission 並等待 admitted submitters 離開、停止每個 AcceptEx dispatcher/listener 並 retire pending ACCEPT completions、執行每個 consumer 的 retryable drain、確認 connection/operation/result/socket/listener counters 為零，再停止並 join network workers。Consumer drain 會等待 body-span acknowledgement 與 input waiters，但不等待或替代整個 process-level drain；workers 在 cancellation completions 全部 retire 前必須繼續運作。`ck_net_iocp_connection_consumer_drain()` 負責單一 consumer；新增的 `ck_net_iocp_network_shutdown_run()` 已將 runtime admission、所有 dispatcher/ACCEPT、consumer drain、worker join、router/dispatcher/listener/consumer/registry/runtime teardown 串成可重試的 network-stack shutdown。此協調器尚未接入 `main()`，也不替代 Java executor/JVM shutdown。

`DestroyJavaVM()` 不能被當成任意背景清理動作；它會等待 non-daemon threads（非 daemon 執行緒）終止，因此 shutdown controller（停止控制器）必須先建立明確的 thread ownership 與 join 順序。若 Java executor termination 無法確認，必須跳過 `DestroyJavaVM()` 並保留 VM、closed queue、callback binding 與 runtime storage。 `DestroyJavaVM()` 失敗時同樣不得 unbind completion publisher 或回收其 closed queue/runtime backing storage；只有成功返回且 bootstrap thread、completion consumer 均已退出，才可進行最終 native cleanup。

## 5. Nginx 對照

固定版本 Nginx 1.30.4 的 `src/core/nginx.c` `main()` 負責初始設定與 cycle；`src/os/unix/ngx_process_cycle.c` 的 `ngx_master_process_cycle()` 管理 worker 啟動、訊號、停止與重配置。main() 先完成 option、OS、module 與 cycle 初始化，再進入 single/master process cycle。

來源：
https://github.com/nginx/nginx/blob/017cf98dcce217946572a896f0992370475e189f/src/core/nginx.c
https://github.com/nginx/nginx/blob/017cf98dcce217946572a896f0992370475e189f/src/os/unix/ngx_process_cycle.c

## 6. Tomcat 對照

固定版本 Tomcat 11.0.25 的 `Bootstrap.main()` 先初始化 `Bootstrap`，再依 command 執行 `load()`、`start()`、`stopServer()` 等 lifecycle；Java container 與 Coyote pipeline 在 Java 層執行。

來源：
https://github.com/apache/tomcat/blob/cbe6e15ee81e2fc6232954292a80cca5d1e84009/java/org/apache/catalina/startup/Bootstrap.java

## 7. OpenJDK 21 對照

OpenJDK 21 Invocation API：
https://docs.oracle.com/en/java/javase/21/docs/specs/jni/invocation.html

規格明確指出：`JNI_CreateJavaVM()` 的呼叫執行緒會成為 JVM main thread；並建議不要用 primordial process thread（原始程序執行緒）直接載入 JVM，而應建立專用執行緒。`JNIEnv*` 只對當前 thread 有效；attached native thread 退出前必須 detach。

## 8. 實作前置門檻

第一個真正的 C entrypoint source file 建立前，必須確認：

- C main 如何建立與等待 bootstrap thread。
- JVM bootstrap thread 如何傳遞 `JavaVM*`、ready/error 狀態與例外結果。
- native configuration ownership
- listener ownership
- Java container startup API
- worker startup API
- failure rollback order
- signal／shutdown model
- JVM destroy timing
- 所有 JNI-attached native thread 的 attach／detach／join ownership

本文件只描述狀態與責任，不假造尚未實作的 Ckarta API。

## 9. 配置載入閘門

CONFIG_FILE_LOADED 表示已成功讀取主設定檔；NATIVE_CONFIG_VALIDATED 表示語法、指令參數與目前實作可證明的安全條件均通過。現行 gate 包含 `tls_certificate_chain`／`tls_private_key` 成對存在；`main()` 隨後在 JVM bootstrap 前以 `ck_tls_server_init()` prepare SSL_CTX，載入 PEM、檢查 key pair 與 local leaf validity，失敗即退出。`-t`／`-T` 也會準備並釋放該 context。這仍不建立 listener、完成 handshake 或進入 NETWORK_READY。只有到 NATIVE_CONFIG_READY 才能把設定快照交給 JVM／native runtime。任何設定錯誤都必須在建立不可逆 runtime state 前 fail closed.


## 10. Production network integration plan

This section is an implementation sequence, not a statement that the target states are implemented. Current main() prepares one SSL_CTX, starts the JNI smoke runtime, dispatches two synthetic requests and shuts down. It does not bind a listener, start network workers, accept a socket, route a production HTTP request or start a Servlet container. The existing listener/router/consumer/TLS transport/network-shutdown modules remain independently tested components.

### Configuration slice now implemented

ck_config_t now has bounded listener and virtual-host arrays. The flat directive grammar uses explicit IDs; endpoint parsing and per-host TLS cross-field validation are performed in the existing staging transaction. The parser performs no socket, Winsock, certificate-file, TLS-context, worker or JVM side effects. It rejects wildcard binds, duplicate endpoints/IDs/names, missing listener defaults, nameless named hosts, missing certificate/key pairs and inconsistent client-auth/CA/CRL/depth settings. Legacy global TLS config cannot be mixed with this mode.

This source/test slice does not yet have an exact-head Windows build/test result at the time of this document update. The tests are wired into the existing config-load executable and exercise the IPv4/IPv6 records, normalization, endpoint limits, cross-field policy and preservation of an already committed snapshot after failed subsequent loads. main() rejects the new mode before TLS initialization until a full TLS context set and network owner exist. No production listener or multi-host TLS readiness is implied.

### TLS context preparation now implemented

ck_tls_context_set_init() creates one OpenSSL server context per configured virtual host and rolls back all earlier contexts if any host fails. The test path verifies multi-name SAN coverage, IPv4/IPv6 default IP SAN coverage, per-host client-auth/CA/CRL/depth preparation, and retryable destruction while a contained server has an active session. main -t/-T now run this preparation; normal production invocation still fails closed before JVM/Winsock/listener startup. The context set is not yet connected to SNI-selected production sessions.

### Required ownership boundary

A process-level owner must retain the immutable configuration snapshot, TLS virtual-host context set, Winsock runtime, registry, consumer, listener/dispatcher set, sealed completion router, worker pool, per-connection TLS transports, network shutdown coordinator and JNI/Java runtime for their full dependency lifetimes. The exact C type/API name is intentionally not fixed before its ownership and failure contract is reviewed.

The existing ck_net_iocp_network_shutdown_init() is a full-stack teardown coordinator, not a partial-startup rollback primitive. It requires an initialized runtime, active workers, a sealed router, a nonempty complete route table, all registered listeners counted by the runtime, and every dispatcher already RUNNING. Therefore it cannot by itself clean up a failure that occurs while listeners, dispatchers, workers or routes are only partly initialized. The process owner must track each successfully initialized/started stage and provide a tested reverse-order partial rollback path; alternatively, a separately designed network-owner API may take responsibility for both partial startup and teardown. Do not call the current coordinator with a partially constructed stack or destroy borrowed components independently while callbacks may still reference them.

### Startup order

1. Parse arguments and load the complete configuration transaction. The configuration model validates endpoint bounds and uniqueness, explicit default-host relationships, DNS-name uniqueness, certificate/key declarations and client-auth cross-field policy. It does not yet inspect certificate contents or SAN coverage.
2. Prepare the immutable per-host TLS context set. This preparation is implemented and exercised by -t/-T: it checks each host's key pair, every DNS SAN, default-host IP SAN, and client-auth/CA/CRL/depth configuration. The ClientHello SNI callback is a separate pending stage: absent SNI selects the listener default; unknown supplied SNI is fatal; the complete selected client-auth policy must be applied before certificate verification.
3. Create the JVM through the existing controlled JNI bootstrap. The current JNI runtime starts the Ckarta Java runtime bridge but does not initialize a Servlet container; define and implement a separate container init/start/readiness contract. Java container readiness must be positively reported before accepting application requests.
4. Initialize the Winsock runtime, registry, bounded consumer, listener objects, accept dispatchers and completion router. Register every listener before sealing the router.
5. Start the IOCP workers only after the route table is sealed. Start AcceptEx dispatchers last; network admission is the final commit that permits external requests. Publish NETWORK_READY/RUNNING only after every required listener and dispatcher is confirmed active.

Binding sockets before the Java container is ready may be considered only if they remain non-accepting and the rollback/ownership proof is explicit. No accepted connection may reach an absent or unready Java request dispatcher.

### Runtime routing gates

- The TLS transport must retain the selected virtual-host identity for the connection lifetime.
- TLS SNI selection, no-SNI default selection, certificate coverage and per-host client-certificate verification must complete before HTTP application dispatch.
- HTTP routing must use the parser's effective_authority and its authority_source. The parser span is borrowed from parser storage and cannot be retained after that storage is reset or recycled.
- The selected TLS host and HTTP authority must be compared under one documented normalization policy before creating a request descriptor or dispatching to Java.
- Request identity and owner pinning must then continue through the production HTTP-to-Servlet path; the existing JNI smoke tokens do not establish a production request registry or BodySource lifetime.

### Failure and shutdown gates

Every startup stage needs an injected-failure regression proving that only acquired resources are released, in reverse dependency order, and that no callback can outlive its owner. In particular, test failure after each listener bind, route registration, router seal, worker creation, dispatcher start, JVM bootstrap and Java container start. If an AcceptEx has been posted, its completion must be dequeued and retired while the workers and route/dispatcher/listener storage remain alive.

On normal shutdown, stop new listener admission first; keep IOCP workers alive while ACCEPT/RECEIVE/SEND cancellation completions, registered TLS transports, connection leases, active HTTP body acknowledgements and operation/result counters drain. Join workers before destroying the router, dispatchers, listeners, consumer, registry or network runtime. Destroy each TLS context only after every session using it is retired. Then stop Java dispatch/executor admission, await executor termination, join/detach every JNI-attached native thread, and call DestroyJavaVM() only when the existing JNI shutdown contract permits it. Retain all borrowed configuration/class-path/runtime storage on any unconfirmed join or failed JVM destruction.

### Implementation order and acceptance

1. Complete the exact-head UCRT64 verification and fix any configuration transaction regressions from the current listener/vhost source slice.
2. Implement ClientHello SNI selection over the prepared context set, including strict raw-extension parsing, fatal unknown-SNI handling, no-SNI default selection, explicit per-connection verify mode/callback/depth, and set-level session/configuration lifetime pinning. Test both synchronous and asynchronous handshake continuations and keep resumption disabled until host-bound session policy is verified.
3. Add the process/network owner with stage-aware partial startup rollback and retryable normal shutdown. Exercise every startup failure boundary and verify all counters, handles, callbacks, leases and TLS sessions retire exactly once.
4. Only then enable production listener admission and integrate HTTP authority routing, request identity, BodySource and Servlet response/dispatch contracts.

OCSP policy, CRL refresh/reload, key ACL/renewal, certificate-to-principal mapping, outbound client reference-identity policy, Servlet 6.1 routing/security and TCK remain separate gates. No production-readiness claim is authorized by the configuration slice alone.

The current context-set teardown does not yet provide a shared lifetime pin for a connection whose SSL_CTX is changed by SNI. The future process owner must retain the immutable ck_config_t snapshot and context set until all TLS sessions, callbacks and selected-host references are retired.
