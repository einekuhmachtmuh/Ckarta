# Ckarta Build System — Windows x64 / UCRT64

## 1. 唯一 build authority

本文件是 build profile、toolchain、source selection、JNI/JVM、dependency 與驗證範圍的唯一權威文件。

唯一產品 target：Windows x64，MSYS2 UCRT64（MinGW-w64 GCC + UCRT），Windows OpenJDK 21。Linux、POSIX、WSL、Cygwin、MSYS runtime、MSVCRT/MINGW64 及跨平台 parity 不是產品 build target。

## 2. Entry points

Canonical entry point：

```bash
bash scripts/build.sh debug
bash scripts/build.sh release
bash scripts/build.sh clean
```

`make test`、`make debug`、`make release`、`make clean` 是 thin compatibility aliases；root Makefile 只呼叫 `scripts/build.sh`，不得自行維護 compiler flags 或 source list。

- `debug`：編譯 smoke executable、standalone Winsock listener/connection、bounded connection registry、IOCP worker、AcceptEx-to-registry dispatch、HTTP ingress/egress adapters、standalone OpenSSL TLS session engine and per-connection IOCP TLS ingress adapter with listener-scoped context-set sessions、transport-independent HTTP core 與指定 native/Java tests，執行 tests，並檢查 product EXE 的 static PE import closure；另以獨立 OpenSSL probe 驗證 app-local direct-import resolution。Product smoke config uses test-only server PEM credentials and explicit `tls_client_auth "none"` to prepare `SSL_CTX` before JVM bootstrap; a negative `main -t` invocation verifies that a mismatched server key pair fails before JVM startup. The TLS engine suite also rejects a client-auth-only certificate when used as the local server credential (`CKARTA_TLS_SERVER_CERT_PURPOSE_OK`). The TLS engine suite separately tests required client-certificate verification with trusted, missing and untrusted client credentials, plus the raw unset `SSL_CTX` depth sentinel (`-1`) and effective `X509_STORE_CTX` default depth (100), explicit values 0/1 and invalid engine-option combinations. A dedicated TLS 1.3 handshake presents a client leaf plus one intermediate CA: explicit depth 0 must fail with `X509_V_ERR_CERT_CHAIN_TOO_LONG`, while depth 1 must complete successfully (`CKARTA_TLS_CLIENT_CERT_CHAIN_DEPTH_OK`). The depth-setting marker is emitted on its own line (`CKARTA_TLS_CLIENT_CERT_VERIFY_DEPTH_OK`). Optional CRL coverage includes valid, revoked, expired and foreign-issuer CRLs plus malformed/missing files; a separate `main -T` smoke loads the required-auth CRL/depth configuration, checks both settings are reported and verifies continued private-key redaction.
- `release`：編譯相同 product source set、不編譯或封裝 test source/classes，並檢查 product EXE 的 static PE import closure.
- `clean`：只刪除 repository-local `build/`；不要求 JDK、GCC 或 network。

## 3. UCRT64 preflight

Script 檢查：

- `MSYSTEM=UCRT64`。
- `MINGW_PREFIX=/ucrt64`。
- `gcc` 位於 `/ucrt64/bin`，`gcc -dumpmachine` 為 `x86_64-w64-mingw32`。
- UCRT64 `objdump`、`curl`、`sha256sum` 可用。
- `JAVA_HOME` 指向 Windows x64 JDK 21。
- `%JAVA_HOME%/include/jni.h` 存在。
- **`%JAVA_HOME%/include/win32/jni_md.h` 存在。**
- `%JAVA_HOME%/bin/server/jvm.dll`、`javac.exe`、`java.exe` 存在。

不要把 Linux JDK 的 `include/linux` 或 Linux JNI library paths 傳給 Windows compiler。

## 4. JNI/JVM policy

Native source include paths：

- `$JAVA_HOME/include`
- `$JAVA_HOME/include/win32`

不使用 `include/linux`、ELF rpath 或 `-ljvm`。Smoke runtime 由 `GetEnvironmentVariableW`、`AddDllDirectory`、`LoadLibraryExW` 與 `GetProcAddress("JNI_CreateJavaVM")` 載入 Windows `jvm.dll`。`ck_runtime_t` 擁有該 module、DLL-directory cookie，以及明確宣告為 `ck_jni_create_java_vm_fn_t` 的 function pointer；型別包含 JNI 所要求的 `JNICALL` calling convention 與 `jint (JavaVM **, void **, void *)` 參數／回傳型別。載入時解析並保存 function pointer，卸載前先清空指標；module 與 cookie 必須保留到 worker shutdown 和 `DestroyJavaVM` 完成。

該 function signature/calling convention 已對照 OpenJDK 21.0.8-ga 的 `jni.h` 與 Windows `jni_md.h`：
- [OpenJDK 21.0.8-ga `jni.h`](https://github.com/openjdk/jdk21u/blob/jdk-21.0.8-ga/src/java.base/share/native/include/jni.h)
- [OpenJDK 21.0.8-ga Windows `jni_md.h`](https://github.com/openjdk/jdk21u/blob/jdk-21.0.8-ga/src/java.base/windows/native/include/jni_md.h)。

Java sources 以 `javac --release 21` 編譯。MSYS path 與 native Windows path 之間明確使用 `cygpath`；Windows classpath 使用分號。Servlet API 6.1.0 依固定 SHA-256 驗證，僅作 compile/test API dependency。

## 5. Native compile contract

- C11。
- `-Wall -Wextra -Wpedantic -Werror`。
- Stack protection: `-fstack-protector-strong` for product and debug-test C objects.
- `_WIN32_WINNT=0x0602`、Unicode definitions。
- Windows JDK 21 JNI include directories。
- 不使用 `-pthread`、`include/linux`、POSIX socket headers、epoll/eventfd source 或 Linux link flags。
- Winsock AcceptEx module links the documented MSWSock and Winsock import libraries (`-lmswsock -lws2_32`). The PE linker explicitly requests `--dynamicbase`, `--high-entropy-va` and `--nxcompat`; the PE audit checks `DllCharacteristics` for `DYNAMIC_BASE`, `HIGH_ENTROPY_VA` and `NX_COMPAT` on `ckarta.exe`.
- CRT-using thread 使用 `_beginthreadex`；native synchronization 使用 documented Win32 APIs。

### Optimization profile

`debug` uses `-O0 -g3 -DCKARTA_DEBUG`; `release` uses `-O2 -DNDEBUG`. Both profiles retain `-fstack-protector-strong` and the PE linker mitigations above.

GCC supports `-O3`, but it is not the current Release default. The project performance policy in `CODE_SIMPLICITY_AND_PERFORMANCE.md` requires representative workload and benchmark evidence before adopting a more aggressive compiler option. The current executable is a JNI/software-completion smoke target with standalone network components, not an integrated production server; there is no representative end-to-end Windows workload benchmark showing a benefit over `-O2`. Raising the level based only on compiler acceptance would therefore be an unsupported performance assumption. Reconsider `-O3` only with recorded UCRT64 GCC version, repeatable workload, binary-size comparison, and O2/O3 measurements. This decision does not claim that `-O2` is faster or safer than `-O3`; existing stack and PE mitigations remain independently required.


### OpenSSL dynamic-link contract

OpenSSL is the selected TLS implementation for the UCRT64 product. When product or test source selection includes `c/tls/*.c`, link against the UCRT64 shared import libraries dynamically (`-Wl,-Bdynamic -lssl -lcrypto`); do not use static OpenSSL archives. The current runtime DLL names are:

- `/ucrt64/bin/libcrypto-4-x64.dll`
- `/ucrt64/bin/libssl-4-x64.dll`

The build script inspects each generated executable's direct PE import table. If a TLS source is selected, its executable must directly import `libssl-4-x64.dll`; the script then requires both source DLLs to exist in `/ucrt64/bin`, copies both beside that executable and verifies byte equality. If either OpenSSL DLL appears in an executable's direct imports, the same pair is staged. This deliberately stages `libcrypto` even when it is only a transitive dependency of `libssl` and therefore does not appear in the executable's direct import table. The rule applies to product and test executables. The product PE audit resolves direct OpenSSL imports only from the executable directory and treats `libssl-4-x64.dll` and `libcrypto-4-x64.dll` as external leaf modules; it does not inspect their own PE import tables or recursively traverse their dependencies. The debug probe separately verifies that the staged pair loads with child `PATH` restricted to Windows `System32`. A missing DLL, a non-app-local OpenSSL resolution, or a failed isolated-PATH load is a build failure.

This is an application-local deployment policy that keeps the product independent of the developer's `/ucrt64/bin` PATH. It is not a claim that the PE file format itself mandates the DLLs' location. Copying these two PE dependencies alone does not deploy certificate stores, OpenSSL configuration, application certificates/private keys, or other separately managed runtime data.

The TLS engine uses `X509_check_certificate_times()` (introduced in OpenSSL 4.0) and the supported OpenSSL verification-parameter APIs `X509_VERIFY_PARAM_set1_host()`, `X509_VERIFY_PARAM_set_hostflags()` and `X509_verify_cert()` for the configured DNS-ID preflight; the current UCRT64 CI package baseline is OpenSSL 4.1.1. The build treats deprecation warnings as errors and must not suppress them to retain deprecated hostname APIs. The generated `build/debug/ckarta.conf` and `build/release/ckarta.conf` point to `tests/tls/fixtures/` only for smoke testing; they are not production deployment material. The tracked `conf/ckarta.conf` instead names operator-provisioned files under `conf/tls/`.

The product source set includes `c/tls/ck_tls_engine.c` and `c/net/ck_iocp_tls_transport.c`. The per-connection ingress adapter uses the existing connection owner/registry lease and bounded BIO-pair session; its RECEIVE/SEND callback is selected by the shared multi-listener completion router when installed. It is not started by production `main()`. The debug build's `iocp-network-shutdown` and `iocp-tls-transport` test targets both compile the shared TLS transport source and therefore link the context-set/config implementations. It separately runs the in-memory TLS engine regression—including trusted, missing and untrusted client-certificate cases for opt-in required mode (`CKARTA_TLS_CLIENT_CERT_AUTH_REQUIRED_OK`) and the optional DNS-ID/IP-ID preflights—a shared-router Winsock/IOCP TLS ingress loopback and a process-shutdown loopback that explicitly registers and drains a TLS transport. The transport loopback now prepares a three-host listener context set (IP-SAN default, `localhost`, and `www.example.com` with a wildcard DNS SAN). It verifies TLS 1.2 `localhost` SNI selects index 1, TLS 1.3 no-SNI selects the default index 0 on IPv4 and IPv6, and TLS 1.3 `www.example.com` SNI selects index 2; the client checks the presented leaf against each DNS/IP SAN, and the test verifies that context-set destruction remains busy until transport teardown (`CKARTA_IOCP_TLS_TRANSPORT_VHOST_BINDING_OK`). The IPv4/IPv6 no-SNI memory-BIO tests remain in the engine suite. These are standalone component tests, not production listener or issuer-chain-trust verification. The product smoke configuration defaults to client auth `none`; config tests reject required mode without a CA and a CA path supplied while mode is `none`. It also retains `tests/build/openssl_import_probe.c`, which imports `libssl`, stages both DLLs, checks the probe's direct imports resolve to the app-local pair without traversing those DLLs' own imports, and starts with child `PATH` restricted to `System32`. The probe validates deployment/load behavior, not a TLS handshake; production listener startup and peer authentication remain separate gates.

## 6. Current product source set

UCRT64 smoke executable 編譯：

- `c/core/main.c`
- `c/config/ck_config.c`
- `c/error/ck_error.c`
- `c/jni/ck_request.c`
- `c/jni/ck_jni_runtime.c`
- `c/completion/ck_completion_queue.c`
- `c/net/ck_iocp_listener.c` (standalone IPv4/IPv6-only Winsock/AcceptEx lifecycle; dual-stack sockets are not enabled)
- `c/net/ck_iocp_connection.c` (standalone tracked WSARecv/WSASend connection owner; not yet connected to main server flow)
- `c/net/ck_iocp_connection_registry.c` (bounded generation-protected connection lookup/lease registry; not yet wired into production dispatch)
- `c/net/ck_iocp_worker.c` (low-level IOCP worker-pool implementation; compiled into the product source set but not started by `main()`)
- `c/net/ck_iocp_accept_dispatch.c` (standalone AcceptEx → connection owner → generation registry → value-only handle notifier; not started by `main()`)
- `c/net/ck_iocp_connection_consumer.c` (bounded handle/lease queue, per-connection HTTP input context, tracked WSARecv and RECEIVE completion routing; not started by `main()`)
- `c/net/ck_iocp_completion_router.c` (bounded sealed multi-listener ACCEPT route table and shared RECEIVE/SEND worker callback; not started by `main()`)
- `c/net/ck_iocp_network_shutdown.c` (retryable process-level teardown of the running listener/router/consumer/worker/registry/runtime stack; not started by `main()`)
- `c/net/ck_iocp_http_input.c` (standalone copy/release bridge from retired WSARecv results into `ck_http_input`; not yet called by production dispatch)
- `c/net/ck_iocp_http_output.c` (standalone response serialization/final SEND bridge; carries and validates request ID/owner/lifetime tuple with connection generation; not yet called by production dispatch)
- `c/http/ck_http_parser.c`
- `c/http/ck_http_tls_authority.c` (synchronous authority check against the successful context-set TLS host; compiled into the product source set but not yet called by production dispatch)
- `c/http/ck_http_chunked.c`
- `c/http/ck_http_input.c`
- `c/output/ck_http_response.c`
- `c/tls/ck_tls_engine.c` (standalone bounded-BIO OpenSSL TLS server-session engine; no SOCKET ownership)
- `c/net/ck_iocp_tls_transport.c` (per-connection IOCP TLS ingress adapter; dispatched by the shared completion router and optionally owned by the process shutdown coordinator; not started by production `main()`)
- `c/net/ck_iocp_tls_http_ingress.c` (per-connection TLS-decrypted HTTP/1.1 request ingress owner; consumes the listener-indexed queued lease, bridges bounded plaintext staging into `ck_http_input_t`, validates authority before request exposure, and owns body/request borrow-aware component teardown; not registered with the process shutdown coordinator or started by production `main()`)

Java product source set 由 `java/` 編譯。

**這仍不是 production network server。** Product source set compiles the standalone IPv4/IPv6-only listener, connection-owner, low-level IOCP worker pool, AcceptEx-to-registry dispatcher, downstream connection consumer, shared multi-listener completion router, HTTP input/output adapters, TLS transport and TLS-decrypted HTTP request ingress owner. `main()` now validates the configured PEM server chain/key and optional required-client-auth trust bundle while preparing an SSL_CTX before JVM bootstrap, but does not start the listener, worker pool, dispatcher, consumer or router. Debug tests exercise a mixed-family pair (one IPv4 and one IPv6-only listener) through one shared IOCP worker pool and common consumer, the shared-router TLS transport and its retryable process-level shutdown drain. Production listener/TLS configuration and startup, request/Servlet dispatch, response facade mapping, worker sharding, JVM/process shutdown integration, static/proxy and Servlet routing remain unsupported. 未列入的舊 Linux transport不會因為在 tree 中存在就自動成為 build input.

## 7. Debug native/Java test inventory

Native tests：
- bounded IOCP connection-registry lifecycle test (`iocp-connection-registry`): fixed capacity, duplicate publish rejection, lease pinning, retirement/release, stale-handle rejection after slot reuse, and runtime shutdown admission.
- IOCP worker-pool loopback (`iocp-worker`): two workers dispatch AcceptEx completions, accepted sockets become connection owners, shutdown rejects new receive/send submissions, and owners are closed/destroyed before worker stop. This tests the low-level worker primitive, not production runtime integration.
- Accept-to-registry dispatch loopback (`iocp-accept-dispatch`): publishes accepted connection owners as value-only generation handles; covers successful lease acquisition, an explicitly assigned listener index stamped before registry publication, rejection of index changes after `start()`, notifier rejection cleanup, and a Win32-event-controlled shutdown-vs-notifier schedule proving `begin_shutdown()` waits for admitted publication.
- Downstream connection-consumer loopback (`iocp-connection-consumer`): bounded `{handle, lease}` queue, per-slot HTTP ingress adapter, first and subsequent tracked WSARecv, RECEIVE retirement/result copy-and-release, Content-Length body acknowledgement, next-request transition, close/cancellation completion retirement, and a gate-controlled case where runtime shutdown closes new admission while the already-admitted notifier still obtains its lease. `try_acquire_admitted` is callable only inside the dispatcher's existing submission reservation. Registry handle generation is not compared with connection generation. The deferred-ACCEPT schedule first holds the consumer lock from a helper thread, then uses a `CKARTA_TEST_BUILD`-only registry hook to pause inside `try_acquire_admitted()` after `registry_publish()` and immediately before the registry try-lock; another helper thread acquires the registry lock before the gate resumes. The dispatcher must preserve the same pending handle and back off while either lock remains contended, then the timer must transfer that handle exactly once after release; marker `CKARTA_IOCP_ACCEPT_DEFERRED_PUBLISH_AUTO_RETRY_OK` covers both lock sources and bounded backoff. Because `wait_queued()` reports queue insertion before the notifier returns, the test separately waits for `pending_publish` to clear, `accept_pending` to be set by the next-AcceptEx post, and the active retry callback count to reach zero before inspecting dispatcher state. A separate schedule keeps the consumer lock held while STOPPING disarms and quiesces the timer, verifies no later publication occurs, then checks `retry_cleanup()` retires the untransferred registry connection; marker `CKARTA_IOCP_ACCEPT_DEFERRED_PUBLISH_SHUTDOWN_CLEANUP_OK` records that path. The existing drain schedule verifies that shutdown wakes a blocked input waiter, cancels/retires a pending RECEIVE while workers remain active, and drains an unconsumed queued lease; marker `CKARTA_IOCP_CONNECTION_CONSUMER_GLOBAL_DRAIN_OK` covers the active-slot/waiter path, and marker `CKARTA_IOCP_CONNECTION_CONSUMER_DRAIN_BODY_ACK_OK` covers the borrowed-body acknowledgement path. These remain component-level tests, not the process-wide production network driver. The added `CKARTA_IOCP_TAKE_NEXT_LISTENER_IDENTITY_OK` case verifies that the listener index is returned with the moved handle/lease and that the handoff does not initialize plain HTTP input or post raw WSARecv.
- Shared multi-listener completion-router loopback (`iocp-completion-router`): one IPv4 listener (`127.0.0.1`) and one IPv6-only listener (`::1`) plus two worker threads share one runtime/IOCP/registry/consumer. The test checks `IPV6_V6ONLY == 1` and the two distinct parsed request targets. It covers immutable route registration/sealing, duplicate-route rejection, unsealed setup rollback, listener-owner ACCEPT routing, preservation of listener indices 0 and 1 from each dispatcher into the consumer connection owners, shared RECEIVE/HTTP parsing, SEND fallback retirement/result release, cancellation completion routing and destruction only after worker join; marker `CKARTA_IOCP_COMPLETION_ROUTER_MIXED_IPV4_IPV6_OK` is emitted after teardown.
- Process-level network shutdown loopback (`iocp-network-shutdown`): two listeners, dispatchers and workers share a sealed router. The test holds one plain HTTP BODY span and a second HTTP pending RECEIVE, transfers a third queued lease into a generic IOCP TLS transport and completes a TLS 1.2 handshake/application-data decrypt, then registers two TLS/HTTP protocol owners concurrently. It verifies duplicate pointer/connection identity rejection, embedded-transport double-registration rejection, `active_calls` gate contention, retention after a non-BUSY teardown error, and BUSY while an exposed request remains borrowed. After releasing the request, per-owner unregister retries until success, clears the pointer, and permits the same table hole to be reused by a new connection lifetime without increasing the high-water count. The process-wide run-first schedule rejects later unregister and drains the remaining owner; the global drain skips the cleared slot and clears the second owner pointer after successful teardown. The test then drains TLS cancellation callbacks, leases, plain HTTP consumer borrows and registry connections before dependency-ordered worker/router/listener/consumer/registry/runtime teardown. Markers include `CKARTA_IOCP_NETWORK_SHUTDOWN_PROTOCOL_OWNER_UNREGISTER_OK`, `CKARTA_IOCP_NETWORK_SHUTDOWN_PROTOCOL_OWNER_SLOT_REUSE_OK`, `CKARTA_IOCP_NETWORK_SHUTDOWN_RUN_UNREGISTER_ORDER_OK`, and the existing `CKARTA_IOCP_NETWORK_SHUTDOWN_TLS_HTTP_PROTOCOL_OWNER_DRAIN_OK`. This extends the existing executable; it adds no test target.

- OpenSSL TLS session-engine regression (`tls-engine`): bounded BIO-pair transport, TLS 1.2/1.3 handshake and application-data round-trip, TLS 1.0 rejection, SNI and no-SNI metadata, HTTP/1.1 ALPN selection (and no-ALPN handshake), unsupported-ALPN rejection, certificate/private-key mismatch and encrypted-key rejection, expired/not-yet-valid local leaf certificate rejection, configured DNS-ID SAN match/mismatch, CN-only rejection, full-leftmost wildcard one-label success, multi-label wildcard mismatch and partial-label wildcard rejection (`CKARTA_TLS_SERVER_DNS_NAME_PREFLIGHT_OK`), configured IPv4/IPv6 IP-ID SAN match, address mismatch, invalid-literal rejection, canonical IPv6 textual equivalence and simultaneous DNS-ID/IP-ID matching (`CKARTA_TLS_SERVER_IP_ADDRESS_PREFLIGHT_OK`), plus TLS 1.3 no-SNI handshakes that retrieve the server leaf actually presented to the client and verify its IPv4 and IPv6 `iPAddress` SAN values through `X509_VERIFY_PARAM_set1_ip_asc()` in a leaf-only test trust context (`CKARTA_TLS_SERVER_IP_ID_NO_SNI_OK`), default/explicit client-certificate verification-depth policy, bounded outbound backpressure with same-buffer retry, authenticated `close_notify` exchange, malformed/truncated handshake input and abrupt TCP EOF rejection. The depth regression checks that an unset `SSL_CTX` parameter reports `-1`, the initialized verification context applies the effective default of 100, explicit `SSL_CTX` values 0/1 read back unchanged, and invalid range/mode/presence combinations are rejected (marker: `CKARTA_TLS_CLIENT_CERT_VERIFY_DEPTH_OK`). The `ip-server-cert.pem` fixture carries DNS SAN `localhost` and IP SAN values `127.0.0.1` and `::1`; it reuses the existing test-only server key. The certificate and all private keys in `tests/tls/fixtures/` are test-only; they are not production credentials. The test also pins the TLS 1.3 early-data/resumption configuration at both `SSL_CTX` and per-connection `SSL` scope (`max_early_data == 0`, no tickets, session cache off, and required no-compression/no-renegotiation/no-ticket options); marker: `CKARTA_TLS_EARLY_DATA_DISABLED_OK`. This is a component-level memory-BIO regression, not an IOCP/socket integration test, issuer-chain trust test, production listener test or multi-host SNI-selection test.
- Transactional configuration-load regression (config-load): retains the legacy single-context tests for TLS chain/key, mTLS CA/CRL, verification depth, server DNS/IP identity and rollback. The listener/vhost extension adds two IPv4/IPv6 listeners, default and named hosts, case-folded DNS-name storage, per-host certificate/key and mTLS policy, equivalent IPv6 endpoint collision rejection, malformed IPv6 rejection, missing default/name rejection, duplicate DNS-name rejection, per-host CA/CRL/depth cross-field rejection, legacy/per-host mode exclusion, listener-capacity and wildcard/port/name-policy checks, plus preservation of an already committed listener/vhost snapshot after failed subsequent loads. Expected markers: CKARTA_CONFIG_LOAD_TRANSACTION_OK and CKARTA_CONFIG_LISTENER_VHOST_TRANSACTION_OK. This is a synchronous parser/configuration-state test, not certificate/SAN preparation, hot reload or thread-safe publication. The new assertions await exact-head UCRT64 CI.
- Main TLS configuration fail-closed regression (run by the debug script): invokes product `main -t` with a valid test certificate and a mismatched private key, requires `CKARTA_TLS_CONFIG_ERROR`, and rejects any path that reaches the JVM-ready marker. Marker: `CKARTA_TLS_CONFIG_FAIL_CLOSED_OK`. The separate `main -T` configuration smoke checks that the DNS and IP identities, CRL path and explicit client verification depth are reported while the server private-key path remains redacted (markers: `CKARTA_TLS_SERVER_DNS_NAME_CONFIG_OK`, `CKARTA_TLS_SERVER_IP_ADDRESS_CONFIG_OK`, `CKARTA_TLS_CLIENT_CRL_CONFIG_OK` and `CKARTA_TLS_CLIENT_VERIFY_DEPTH_CONFIG_OK`). The successful product smoke also emits `CKARTA_TLS_CONFIGURATION_OK` after SSL_CTX preparation.
- error record。
- OpenSSL shared-DLL deployment probe: dynamically link a small `SSL_CTX_new(TLS_method())` executable against UCRT64 OpenSSL, stage both `libssl-4-x64.dll` and `libcrypto-4-x64.dll` beside it, verify only that its direct imports resolve from the application directory, then execute with child `PATH` restricted to Windows `System32`. The probe does not inspect the OpenSSL DLLs' own PE imports and does not implement or test a TLS handshake.
- request lifecycle。
- request error race、terminal race（Win32 threads）。
- request-failing-state（在真實 `RUNNING→FAILING` publication 邊界暫停 winner，檢查 error accessor、取消／完成／重複 failure 競爭及最後的 release/acquire publication）。
- completion queue（concurrent producer、capacity、blocked producer wakeup、close）。
- JNI completion runtime lifecycle：closed-queue callbacks remain bound through rollback; successful DestroyJavaVM unbinds, failed DestroyJavaVM preserves the callback binding and queue.
- JNI executor-rejection integration：a native test executable starts the real Windows JVM, a test-only Java helper blocks the executor worker and fills its bounded queue, then a native JNI dispatch verifies the request reaches `FAILED` with RESOURCE / RESOURCE_EXHAUSTED / HTTP 503 and no completion record; the helper is released before orderly runtime shutdown.
- Per-connection TLS/HTTP ingress loopback (`iocp-tls-transport`): an AcceptEx callback publishes the accepted handle through the connection consumer; the TLS/HTTP owner takes the handle, lease and listener index together, checks that index against the context-set ordering, initializes the listener-aware TLS transport, then consumes copied plaintext without attaching the plain HTTP WSARecv adapter or a second completion handler. The loopback retains TLS 1.2 localhost-SNI and TLS 1.3 no-SNI IPv4/IPv6 plus wildcard-host cases. It sends a Host header in fragments, then exercises a Content-Length POST, a chunked POST with trailers and a pipelined GET, with the chunk-data terminating CR/LF deliberately split across TLS plaintext deliveries; each body span is acknowledged before parser advancement and the three requests are preserved in order. A separate case splits a Content-Length body across two TLS plaintext deliveries and checks two stable BODY spans/acknowledgements. A request with a mismatched authority but the correct listener port must emit 421 with no request pointer exposed. Another case sends an incomplete next HTTP header and a valid TLS close_notify, then requires the owner to call the HTTP EOF path and report 400; abrupt TCP EOF without close_notify remains covered by the TLS engine/transport tests. A borrowed BODY/request span makes owner shutdown return BUSY; after acknowledgement/release, close_notify, IOCP drain and retryable teardown complete. The existing authority checks still cover origin/asterisk Host handling, absolute-form request-target precedence, DNS case/percent normalization, IPv4/IPv6 address-byte equivalence, malformed and unsupported authority forms, and context-set ownership. Markers: `CKARTA_IOCP_TLS_HTTP_AUTHORITY_REJECT_BEFORE_EXPOSURE_OK`, `CKARTA_IOCP_TLS_HTTP_BODY_FRAGMENT_ACK_OK`, `CKARTA_IOCP_TLS_HTTP_CHUNK_CRLF_SPLIT_OK`, `CKARTA_IOCP_TLS_HTTP_CLOSE_NOTIFY_INCOMPLETE_400_OK`, `CKARTA_IOCP_TLS_HTTP_BORROWED_SHUTDOWN_OK`, and `CKARTA_IOCP_TLS_HTTP_INGRESS_OWNER_OK`. This remains component-level. The protocol owner is registered in the process-level coordinator and per-owner unregister is covered separately. The same executable adds twenty managed-owner loopback cases. Scenarios 1–12 cover phase timeouts, Content-Length/chunked quota boundaries, backpressure-paused BODY_TOTAL and Connection: close. Scenarios 13–14 cover already-queued plaintext, the deterministic NEED_INPUT-to-wait scheduling window, two TLS plaintext fragments coalesced before consumer drain, and manual-reset event reset after the final drain. Scenarios 15–16 cover authenticated close_notify and abortive peer-reset terminal wake. Scenario 17 verifies a real invalid-HANDLE WAIT_FAILED and preservation of ERROR_INVALID_HANDLE. Scenario 18 pipelines a POST with a body and a second GET, then verifies early/invalid/duplicate request binding rejection, application-owned body storage, PENDING state, stable sequence across BODY acknowledgement, and distinct request sequences for two requests that reuse the same parser pointer and connection generation. Scenario 19 verifies fail-closed request-sequence exhaustion before exposure. Scenario 20 sends pipelined HEAD then GET requests, binds RUNNING `ck_request_t` values to request/owner/lifetime tuple plus connection generation and ingress request sequence, rejects stale generation/sequence/zero identity, serializes the HEAD representation length without a wire body, checks an immutable response snapshot and request `Connection: close`, waits for exact outbound fences, verifies `next_event_wait()` stays BUSY with cleared outputs while response progress is pending, and advances/closes ingress only through the matching `response_drained()` transition. This is component-level TLS response serialization and wire-order coverage, not production dispatch integration. A fifth TLS 1.2 loopback now exercises server-initiated local close: it requires the client to receive the server close_notify, checks that graceful close is rejected while a write fence is unreleased, and drains the cancelled in-flight RECEIVE before transport teardown (`CKARTA_IOCP_TLS_TRANSPORT_GRACEFUL_CLOSE_NOTIFY_OK`). This verifies the transport's TLS fast-close/local IOCP lifecycle only; it does not prove peer delivery/ACK or the RFC 9112 staged TCP half-close/read-drain behavior. The one-shot wait hook is compiled only with CKARTA_TEST_BUILD; it is not present in the product build. A below-budget reservation is still rejected before lease handoff and reservations return to zero after shutdown. No new executable is introduced. Production request registration/worker dispatch, Servlet response facade and listener startup are not exercised; `main()` still does not start production listeners.
The `iocp-listener` test executable links `c/jni/ck_request.c` and `c/error/ck_error.c` because its HTTP output adapter regression exercises the real `ck_request_t` lifecycle and state accessors; do not replace these with test-only stubs.

- Winsock IOCP listener/connection plus HTTP ingress/egress loopback（WSAStartup、bind/listen、AcceptEx、SO_UPDATE_ACCEPT_CONTEXT、tracked WSARecv data、256 KiB WSASend transfer、peer EOF、確認 submission 為 WSA_IO_PENDING 後的 closesocket cancellation、原始 completion status 與 `cancelled_by_close` 分類、result/connection lifetime guards、pending AcceptEx drain）；ingress 測 Content-Length body 跨 receive、fragmented header、pipelined request、chunked CRLF split carry、body ack/result release 與 incomplete-request EOF；egress 測 finished response header/body wire bytes、copied WSASend submission、RUNNING request/connection binding、request ID/owner/lifetime tuple capture and mismatch rejection、final SEND result release、Interlocked state transition、duplicate submit rejection 與 close-after-send intent。Egress loopback 使用 60,000-byte response body 與 `CKARTA_TEST_BUILD`-only per-connection WSASend chunk limit（4 KiB）；每次仍執行真實 Winsock WSASend/IOCP completion，但提交的 `WSABUF.len` 被測試控制限制，確定性要求同一 logical SEND 經多次 completion continuation。測試驗證 completion byte count 不超過該次 submitted length、最低 continuation 次數、完整 wire bytes、request identity mismatch rejection 與 result release。該欄位及測試 API 不存在於 product build；此測試不宣稱模擬 provider 對單次 WSABUF 的 short completion 或 production queue backpressure。
- HTTP parser、chunked、input、request-body FIFO、response transaction/header serialization。

The product source set includes `c/net/ck_iocp_tls_http_response_owner.c`. The UCRT64 and CLANG64 `iocp-tls-transport` test target links that module and `c/output/ck_http_response.c` with the real request/error sources; `iocp-network-shutdown` links only the request/error dependencies required by ingress. No new test executable is introduced.

Java tests：

- `CkartaAsyncContextTest`
- `CkartaServletAsyncContextTest`
- `CkartaServletRequestAsyncTest`
- `NativeRequestTest`（metadata layout、range validation、buffer views）。
- `CkartaRuntimeTest`（executor saturation rejection、partial `start()` rollback、JNI public-static method descriptors/modifiers，以及 task AssertionError 的 fatal completion／原始 Error rethrow regression）。
- `CkartaRuntimeTestSupport`（test-only executor saturation/release controls used by the native JNI integration harness）。

最後執行 JNI executor-rejection integration executable，以 Windows JDK 21 啟動 JVM、確定性填滿 Java executor，透過 native JNI worker 提交 request 並檢查 FAILED/RESOURCE/503 與零 completion publication；接著執行 JNI/JVM smoke executable，以 Windows JDK 21 啟動 JVM、dispatch 兩筆 async request、接收 IOCP software completion 並 orderly shutdown。獨立的 iocp-listener、iocp-accept-dispatch、iocp-connection-consumer 與 iocp-completion-router tests 另行執行 Winsock listener/connection/worker loopback；這些測試不代表 main executable 已啟動 production network listener.

這是 `scripts/build.sh` 定義的 test inventory。實際 compile/run target 以該腳本為準；exact-head workflow 結果由 `WORK_STATE.md` 摘要，逐次的 run/commit provenance 由 `WORK_LOG.md` 保存。

## 8. PE/runtime dependency audit

Build script 會呼叫 `scripts/audit_pe_dependencies.sh <product.exe>`，每次只以一個 executable 為 PE root：

- `ckarta.exe`：debug/release 均檢查；依 application output directory 與 Windows `System32` 搜尋並遞迴檢查 Ckarta executable 的靜態 import closure。
- `openssl-import-probe.exe`：debug only；只驗證 probe 的直接 OpenSSL imports 可由 application directory 解析，不把 `libssl-4-x64.dll` 或 `libcrypto-4-x64.dll` 加入遞迴掃描。

本 audit 不再以 `%JAVA_HOME%/bin/server/jvm.dll` 為 root，也不檢查只由該 JDK module 引入的下游 imports。GNU `objdump -p` 用於讀取 Ckarta executable 及其一般相依模組的 DLL imports；API-set contracts（`api-ms-win-*`、`ext-ms-win-*`）視為 Windows loader 提供。`libssl-4-x64.dll` 與 `libcrypto-4-x64.dll` 必須先由 build script stage 到 executable directory；audit 只確認它們以 app-local path 解析，並把它們視為外部 leaf，不讀取其自身 PE import table。Ckarta executable import closure 內的其他 DLL 仍照常解析與遞迴檢查；若只能在 `/ucrt64/bin` 找到，build 即失敗；MSYS/Cygwin/winpthreads imports 仍拒絕。這是受限範圍的 static import-closure check，不涵蓋 JDK/OpenSSL 的內部 closure、任意 `LoadLibrary`、其他 JNI/native-library 動態載入、side-by-side manifest 或所有 Windows loader runtime 行為.

Release build 後，在 64-bit Windows PowerShell（非 MSYS shell）執行：

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\scripts\verify-windows-runtime.ps1
```

該 probe 暫時將子程序的 `PATH` 限縮為 `%SystemRoot%\System32`，移除 `MSYSTEM`／`MINGW_PREFIX`，然後從 release executable directory 啟動 JNI/JVM smoke，並要求輸出 `CKARTA_SMOKE_OK`。它能檢查目前 Windows 主機是否意外依賴 MSYS2/UCRT64 PATH，但**不等同另一台未安裝 MSYS2 的 clean Windows machine 驗收**。最終 distribution 仍需在獨立 clean Windows x64 machine 驗證。

The PE mitigation check is distinct from the recursive DLL import-closure audit. It inspects the executable's optional-header DllCharacteristics bits: HIGH_ENTROPY_VA (0x0020), DYNAMIC_BASE (0x0040) and NX_COMPAT (0x0100). These are the Windows PE/ASLR/DEP controls; Linux ELF labels such as PIE and Full RELRO are not applied or claimed as PE equivalents. The check does not establish Control Flow Guard (CFG), runtime exploit-protection policy, or equivalent hardening of every imported third-party DLL.

The primary product profile remains Windows x64 MSYS2 UCRT64 with MinGW-w64 GCC and UCRT; do not add sanitizer flags to `scripts/build.sh` or silently substitute CLANG64 for the product compiler. A separate diagnostic-only Windows x64 MSYS2 CLANG64 profile is implemented by `scripts/build-clang64-sanitizers.sh` and the `clang64-asan-ubsan` workflow job. It requires CLANG64 Clang/compiler-rt/LLD/OpenSSL and a Windows x64 JDK 21 for JNI headers, compiling the minimal Java integration class path and providing `jvm.dll`; it rejects a non-CLANG64 shell or non-Windows GNU target and checks the installed ASan/UBSan runtime artifacts before compiling.

The diagnostic profile uses `-O1 -g3 -fno-omit-frame-pointer -fno-optimize-sibling-calls -fno-inline-functions -fsanitize=address,undefined -fno-sanitize-recover=undefined`; the executable is linked with Clang/LLD. Before the test suite, its dedicated probe must fail with both the expected ASan heap-buffer-overflow and UBSan signed-integer-overflow diagnostics. It then builds and runs 24 standalone native C test executables, including the multi-host TLS context-set preparation/rollback/destruction test and the TLS-engine ClientHello SNI/mTLS/CRL regressions (the tls-engine test links `c/tls/ck_tls_context_set.c` and `c/config/ck_config.c`), plus one ASan/UBSan-instrumented native `jni-rejection-integration` executable.

The JNI integration executable is compiled from the existing `tests/jni/ck_runtime_rejection_integration_test.c` and its C runtime dependencies. The script compiles only the required Java bridge/test-fixture sources (`NativeRequest`, `CkartaRuntime` and `CkartaRuntimeTestSupport`) with Windows JDK 21, then launches the actual `jvm.dll` through `ck_runtime_init()`. The test fills the bounded Java executor, verifies native RESOURCE/503 rejection without a completion record, releases the worker, publishes the fatal-task status through the registered JNI callback, and checks runtime shutdown/cleanup. Only the native integration executable and its C dependencies are ASan/UBSan-instrumented; the Java bytecode, HotSpot/JVM and their internal allocations are not instrumented. This is a native/JNI integration regression, not a full Java unit-test suite or process-wide JVM instrumentation. The no-inline flag prevents the HTTP parser test harness's large test frames from being merged into an ASan-inflated stack frame; it does not disable instrumentation or change product code.

The diagnostic gate does not build/instrument the product executable or instrument OpenSSL or Windows system DLLs. Leak detection is disabled on this Windows profile; LLVM's ThreadSanitizer supported-platform list does not include Windows. Treat the result as a bounded native diagnostic profile, not as product-compiler support, complete process-wide memory instrumentation, proof of absence of defects, or a substitute for fuzz/resource-exhaustion and concurrency testing. Exact versions, references and the latest verification are recorded in `REFERENCE_SOURCES.md`, `WORK_STATE.md` and `WORK_LOG.md`.

## 9. Verification and deployment gates

The Windows workflow acceptance sequence is: verify the UCRT64/JDK environment, run Debug build/tests, build Release, clean generated outputs, then complete all post-job cleanup. A build/test claim applies only to the exact source/test commit named by the workflow's `head_sha`. Current pass/fail state belongs in `WORK_STATE.md`; dated run and failure provenance belongs in `WORK_LOG.md`.

The PowerShell isolated-PATH probe is a separate manual check:

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\scripts\verify-windows-runtime.ps1
```

It starts the Release JNI/JVM smoke with the child `PATH` restricted to Windows `System32`. This checks for accidental dependence on the developer's MSYS2/UCRT64 PATH; it is not an independent clean-Windows-machine deployment test.

Still separate from the build workflow are: clean-machine release deployment, Servlet 6.1 TCK compatibility, Java/JNI executor-rejection and third-party-runtime instrumentation, fuzz/negative/resource-exhaustion campaigns, concurrency schedules (including any suitable non-TSan strategy on Windows), and reproducible representative UCRT64 benchmarks. The current CLANG64 ASan/UBSan workflow covers 24 instrumented native C test executables plus one instrumented native JNI executor-rejection integration executable (25 executable tests total); this includes tls-context-set. It does not change the UCRT64 product compiler or make the current executable a production Web server. The checked-in manual log/sanitizer.log predates tls-context-set and still records 23 native C tests plus one JNI integration; the exact-head workflow result is tracked in WORK_STATE.md.
