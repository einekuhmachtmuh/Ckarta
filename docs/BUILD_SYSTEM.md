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

- `debug`：編譯 smoke executable、standalone Winsock listener/connection、bounded connection registry、IOCP worker、AcceptEx-to-registry dispatch、HTTP ingress/egress adapters、standalone OpenSSL TLS session engine and per-connection IOCP TLS ingress adapter、transport-independent HTTP core 與指定 native/Java tests，執行 tests，並檢查 product EXE 的 static PE import closure；另以獨立 OpenSSL probe 驗證 app-local direct-import resolution.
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

The TLS engine uses `X509_check_certificate_times()`, introduced in OpenSSL 4.0, so the UCRT64 OpenSSL headers and runtime DLLs must be version 4.0 or later; the current recorded CI package baseline is 4.1.1. A lower OpenSSL version is unsupported and must fail compilation rather than silently omit the local leaf validity check.

The product source set includes `c/tls/ck_tls_engine.c` and `c/net/ck_iocp_tls_transport.c`. The per-connection ingress adapter uses the existing connection owner/registry lease and bounded BIO-pair session; its RECEIVE/SEND callback is selected by the shared multi-listener completion router when installed. It is not started by production `main()`. The debug build separately runs the in-memory TLS engine regression, a shared-router Winsock/IOCP TLS ingress loopback and a process-shutdown loopback that explicitly registers and drains a TLS transport. It also retains `tests/build/openssl_import_probe.c`, which imports `libssl`, stages both DLLs, checks the probe's direct imports resolve to the app-local pair without traversing those DLLs' own imports, and starts with child `PATH` restricted to `System32`. The probe validates deployment/load behavior, not a TLS handshake; production listener startup and peer authentication remain separate gates.

## 6. Current product source set

UCRT64 smoke executable 編譯：

- `c/core/main.c`
- `c/config/ck_config.c`
- `c/error/ck_error.c`
- `c/jni/ck_request.c`
- `c/jni/ck_jni_runtime.c`
- `c/completion/ck_completion_queue.c`
- `c/net/ck_iocp_listener.c` (standalone IPv4 Winsock/AcceptEx lifecycle)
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
- `c/http/ck_http_chunked.c`
- `c/http/ck_http_input.c`
- `c/output/ck_http_response.c`
- `c/tls/ck_tls_engine.c` (standalone bounded-BIO OpenSSL TLS server-session engine; no SOCKET ownership)
- `c/net/ck_iocp_tls_transport.c` (per-connection IOCP TLS ingress adapter; dispatched by the shared completion router and optionally owned by the process shutdown coordinator; not started by production `main()`)

Java product source set 由 `java/` 編譯。

**這仍不是 production network server。** Product source set compiles the standalone IPv4 listener, connection-owner, low-level IOCP worker pool, AcceptEx-to-registry dispatcher, downstream connection consumer, shared multi-listener completion router, and HTTP input/output adapters. Debug tests exercise two listeners through one shared IOCP worker pool and common consumer, the shared-router TLS transport and its retryable process-level shutdown drain, but `main()` does not start the listener, worker pool, dispatcher, consumer or router. Production listener/TLS configuration and startup, request/Servlet dispatch, response facade mapping, worker sharding, JVM/process shutdown integration, static/proxy and Servlet routing remain unsupported. 未列入的舊 Linux transport不會因為在 tree 中存在就自動成為 build input.

## 7. Debug native/Java test inventory

Native tests：
- bounded IOCP connection-registry lifecycle test (`iocp-connection-registry`): fixed capacity, duplicate publish rejection, lease pinning, retirement/release, stale-handle rejection after slot reuse, and runtime shutdown admission.
- IOCP worker-pool loopback (`iocp-worker`): two workers dispatch AcceptEx completions, accepted sockets become connection owners, shutdown rejects new receive/send submissions, and owners are closed/destroyed before worker stop. This tests the low-level worker primitive, not production runtime integration.
- Accept-to-registry dispatch loopback (`iocp-accept-dispatch`): publishes accepted connection owners as value-only generation handles; covers successful lease acquisition, notifier rejection cleanup, and a Win32-event-controlled shutdown-vs-notifier schedule proving `begin_shutdown()` waits for admitted publication.
- Downstream connection-consumer loopback (`iocp-connection-consumer`): bounded `{handle, lease}` queue, per-slot HTTP ingress adapter, first and subsequent tracked WSARecv, RECEIVE retirement/result copy-and-release, Content-Length body acknowledgement, next-request transition, close/cancellation completion retirement, and a gate-controlled case where runtime shutdown closes new admission while the already-admitted notifier still obtains its lease. `try_acquire_admitted` is callable only inside the dispatcher's existing submission reservation. Registry handle generation is not compared with connection generation. The new drain schedule verifies that shutdown wakes a blocked input waiter, cancels/retires a pending RECEIVE while workers remain active, and drains an unconsumed queued lease; marker `CKARTA_IOCP_CONNECTION_CONSUMER_GLOBAL_DRAIN_OK` covers the active-slot/waiter path, and `CKARTA_IOCP_CONNECTION_CONSUMER_DRAIN_BODY_ACK_OK` covers the borrowed-body acknowledgement path. This remains a component-level consumer drain, not the process-wide network drain.
- Shared multi-listener completion-router loopback (`iocp-completion-router`): two IPv4 listeners and two worker threads share one runtime/IOCP/registry/consumer. Covers immutable route registration/sealing, duplicate-route rejection, unsealed setup rollback, listener-owner ACCEPT routing, shared RECEIVE/HTTP parsing, SEND fallback retirement/result release, cancellation completion routing and destruction only after worker join.
- Process-level network shutdown loopback (`iocp-network-shutdown`): two listeners, dispatchers and workers share a sealed router. The test holds one HTTP body span and a second HTTP pending RECEIVE, transfers a third queued lease into the IOCP TLS transport, completes a TLS 1.2 handshake and application-data decrypt, and leaves a fourth accepted lease queued. The coordinator explicitly registers the TLS transport, closes runtime admission after acceptor stop, retries TLS abort initiation until socket close starts, then waits for cancellation completions while workers remain live, destroys the TLS session/handler, releases its lease, retires/destroys its connection, then retries ordinary consumer drain and dependency-ordered teardown. The test marker is `CKARTA_IOCP_NETWORK_SHUTDOWN_TLS_TRANSPORT_DRAIN_OK`.

- OpenSSL TLS session-engine regression (`tls-engine`): bounded BIO-pair transport, TLS 1.2/1.3 handshake and application-data round-trip, TLS 1.0 rejection, SNI metadata, HTTP/1.1 ALPN selection (and no-ALPN handshake), unsupported-ALPN rejection, certificate/private-key mismatch and encrypted-key rejection, expired/not-yet-valid local leaf certificate rejection, bounded outbound backpressure with same-buffer retry, authenticated `close_notify` exchange, malformed/truncated handshake input and abrupt TCP EOF rejection. The certificate and all private keys in `tests/tls/fixtures/` are test-only; they are not production credentials. The test also pins the TLS 1.3 early-data/resumption configuration at both `SSL_CTX` and per-connection `SSL` scope (`max_early_data == 0`, no tickets, session cache off, and required no-compression/no-renegotiation/no-ticket options); marker: `CKARTA_TLS_EARLY_DATA_DISABLED_OK`. This is a component-level memory-BIO regression, not an IOCP/socket integration test.
- config load（valid/invalid config）。
- error record。
- OpenSSL shared-DLL deployment probe: dynamically link a small `SSL_CTX_new(TLS_method())` executable against UCRT64 OpenSSL, stage both `libssl-4-x64.dll` and `libcrypto-4-x64.dll` beside it, verify only that its direct imports resolve from the application directory, then execute with child `PATH` restricted to Windows `System32`. The probe does not inspect the OpenSSL DLLs' own PE imports and does not implement or test a TLS handshake.
- request lifecycle。
- request error race、terminal race（Win32 threads）。
- request-failing-state（在真實 `RUNNING→FAILING` publication 邊界暫停 winner，檢查 error accessor、取消／完成／重複 failure 競爭及最後的 release/acquire publication）。
- completion queue（concurrent producer、capacity、blocked producer wakeup、close）。
- JNI completion runtime lifecycle：closed-queue callbacks remain bound through rollback; successful DestroyJavaVM unbinds, failed DestroyJavaVM preserves the callback binding and queue.
- JNI executor-rejection integration：a native test executable starts the real Windows JVM, a test-only Java helper blocks the executor worker and fills its bounded queue, then a native JNI dispatch verifies the request reaches `FAILED` with RESOURCE / RESOURCE_EXHAUSTED / HTTP 503 and no completion record; the helper is released before orderly runtime shutdown.
- Per-connection IOCP TLS ingress loopback (`iocp-tls-transport`): one accepted socket is published through the registry/consumer and the TLS handler is selected by the sealed shared completion router and two-worker pool. A TLS 1.2 client performs the handshake and sends an HTTP-like byte sequence; the test reads decrypted bytes from the bounded queue, then checks reciprocal `close_notify` and drains all connection operation/results before lease and connection retirement. This covers shared-router dispatch, not application TLS writes, HTTP parser/Servlet integration, peer identity validation or production startup.
The `iocp-listener` test executable links `c/jni/ck_request.c` and `c/error/ck_error.c` because its HTTP output adapter regression exercises the real `ck_request_t` lifecycle and state accessors; do not replace these with test-only stubs.

- Winsock IOCP listener/connection plus HTTP ingress/egress loopback（WSAStartup、bind/listen、AcceptEx、SO_UPDATE_ACCEPT_CONTEXT、tracked WSARecv data、256 KiB WSASend transfer、peer EOF、確認 submission 為 WSA_IO_PENDING 後的 closesocket cancellation、原始 completion status 與 `cancelled_by_close` 分類、result/connection lifetime guards、pending AcceptEx drain）；ingress 測 Content-Length body 跨 receive、fragmented header、pipelined request、chunked CRLF split carry、body ack/result release 與 incomplete-request EOF；egress 測 finished response header/body wire bytes、copied WSASend submission、RUNNING request/connection binding、request ID/owner/lifetime tuple capture and mismatch rejection、final SEND result release、Interlocked state transition、duplicate submit rejection 與 close-after-send intent。Egress loopback 使用 60,000-byte response body 與 `CKARTA_TEST_BUILD`-only per-connection WSASend chunk limit（4 KiB）；每次仍執行真實 Winsock WSASend/IOCP completion，但提交的 `WSABUF.len` 被測試控制限制，確定性要求同一 logical SEND 經多次 completion continuation。測試驗證 completion byte count 不超過該次 submitted length、最低 continuation 次數、完整 wire bytes、request identity mismatch rejection 與 result release。該欄位及測試 API 不存在於 product build；此測試不宣稱模擬 provider 對單次 WSABUF 的 short completion 或 production queue backpressure。
- HTTP parser、chunked、input、request-body FIFO、response transaction/header serialization。

Java tests：

- `CkartaAsyncContextTest`
- `CkartaServletAsyncContextTest`
- `CkartaServletRequestAsyncTest`
- `NativeRequestTest`（metadata layout、range validation、buffer views）。
- `CkartaRuntimeTest`（executor saturation rejection、partial `start()` rollback、JNI public-static method descriptors/modifiers，以及 task AssertionError 的 fatal completion／原始 Error rethrow regression）。
- `CkartaRuntimeTestSupport`（test-only executor saturation/release controls used by the native JNI integration harness）。

最後執行 JNI executor-rejection integration executable，以 Windows JDK 21 啟動 JVM、確定性填滿 Java executor，透過 native JNI worker 提交 request 並檢查 FAILED/RESOURCE/503 與零 completion publication；接著執行 JNI/JVM smoke executable，以 Windows JDK 21 啟動 JVM、dispatch 兩筆 async request、接收 IOCP software completion 並 orderly shutdown。獨立的 iocp-listener、iocp-accept-dispatch、iocp-connection-consumer 與 iocp-completion-router tests 另行執行 Winsock listener/connection/worker loopback；這些測試不代表 main executable 已啟動 production network listener.

這是 script 設定的 test inventory。GitHub Actions run 980（commit `1ba415f0e34b208f5f877f25902ae8dda5093d54`）已在 Windows Server 2022 / MSYS2 UCRT64 / Temurin JDK 21.0.13 完成 environment verification、debug build/tests、release build、clean generated build，全部成功。該 run 的 debug/release PE import audit 均輸出 `CKARTA_PE_IMPORT_CLOSURE_OK roots=2`；debug 與 release 均輸出 `CKARTA_BUILD_OK`。此 run 包含修正後的 cancellation assertion。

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

ASan/UBSan are not enabled in the primary UCRT64 MinGW-w64 GCC profile because current project/toolchain evidence does not establish GCC MinGW sanitizer support. Keep sanitizer coverage as a separate pending toolchain gate; investigate a compatible Clang/LLVM Windows build profile without silently changing the product compiler contract. Never report sanitizer coverage until that profile is built and its tests are actually run.

## 9. Verification status

Windows UCRT64 run 1197（tested HEAD `04155aa275531e6f0f0b4c7479e5e7450e24a577`）已完成 environment verification、Debug Build and test、Release build、Clean 與所有 post-job cleanup。Debug log 包含 PE mitigation flags `00000160`、`CKARTA_PE_IMPORT_CLOSURE_OK roots=2` 與 `CKARTA_BUILD_OK`；該 run 編譯並執行新 IOCP HTTP ingress loopback assertions。

Adapter-integrated intermediate runs 1193/1194 曾在 PE mitigation audit 因 awk 提前 exit 導致 SIGPIPE/141 而失敗；`DllCharacteristics` 擷取現已改為讀完整個輸入，修正後 exact HEAD run 1197 通過。

本次 GitHub Actions 的 Windows UCRT64 workflow 在 `Verify UCRT64 environment` 使用 MSYS2 shell 執行裸命令 `javac` 時，曾因 setup-java 的 JDK `bin` 未出現在該 shell 的 `PATH` 而於 build 前失敗（`javac: command not found`）。Workflow 現改為由 `JAVA_HOME` 經 `cygpath` 取得 Windows JDK 路徑，再直接執行 `javac.exe`／`java.exe`；build script 本身亦使用同一絕對路徑，不依賴 PATH。

使用者回報在本次工具變更前的 branch baseline `d165b6a75837b159b380ff714803c03ed6459ab9`，MSYS2 UCRT64 + Windows JDK 21 的 `make test`（debug）與 `make release` 均成功；其輸出範圍仍是 JNI/software-completion smoke。這些結果不涵蓋本次新增的 PE audit script，也不構成 clean-PATH 或 clean-machine runtime evidence。

本次編輯環境沒有 MSYS2 UCRT64、Windows loader 或 Windows PowerShell，因此未在此環境執行 Windows 命令。Windows CI run 1197 已完成本輪 source/test 的 environment verification、debug build/tests、release build、clean，全部成功。PowerShell isolated-PATH runtime probe 與獨立 clean Windows machine test 仍待執行。

Next gates：

1. 在 MSYS2 UCRT64 執行 `make clean && make test && make release && make clean`；debug/release 會自動執行 Ckarta executable 的 static import-closure audit；debug 另對 OpenSSL probe 執行 direct-import resolution check（均不遞迴檢查 JDK JVM 或 OpenSSL DLL 自身 imports）。
2. 完成 release build 後，從 64-bit Windows PowerShell 執行 `powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\scripts\verify-windows-runtime.ps1`，確認 isolated-PATH JNI/JVM smoke。
3. 在未安裝 MSYS2 的 clean Windows x64 machine 驗證實際 release package 與 JDK deployment closure。
4. 擴大 standalone connection-owner 的 close-vs-success、simultaneous receive/send、peer reset、多 operation 與 stale-generation concurrency tests。
5. 整合 production HTTP network pipeline、listener startup、peer TLS certificate/authentication policy、Servlet routing/TCK 與 final deployment audit；component-level IOCP router/network drain 與 TLS transport 已有獨立測試，仍未由 production `main()` 啟動。

The `iocp-worker` test target links `tests/net/ck_iocp_worker_test.c` with `c/net/ck_iocp_listener.c`, `c/net/ck_iocp_connection.c`, and `c/net/ck_iocp_worker.c`. The connection-owner translation unit is required because the test constructs, submits through, closes, and destroys `ck_net_connection_t` instances. The canonical source list is `scripts/build.sh`.

## Latest request-state regression verification

The `request-failing-state` regression passed on exact commit `fcbb48e7da6c88ddce76232e50a9d70cbbc2d943` in Windows UCRT64 Actions [run #1240 / ID 52732589191](https://github.com/einekuhmachtmuh/Ckarta). The Debug log contains `CKARTA_REQUEST_FAILING_PUBLICATION_OK`; Debug tests, Release build, Clean and post-job cleanup all passed. This verifies the controlled FAILING publication window on the Windows runner, not every possible scheduler interleaving.

## JAVA-9 task Error and JNI entrypoint regression

The Java test suite reflects the JNI-called runtime methods and checks their public/static modifiers plus exact parameter and return types. It separately confirms publishCompletion remains private/static/native. An injected task AssertionError must be published as the INT32_MIN fatal completion sentinel, rethrown as the identical Error instance, and remain the primary thrown failure if native publication reports failure. The C jni-completion-status test verifies this sentinel requests controlled shutdown without creating an ordinary request error record. The end-to-end callback regression passed Windows UCRT64 run #1244 on exact source commit 1591ffc29302cc7a557824d0937035b645ecf739.

The JNI rejection integration harness also submits a test-only Java task that throws AssertionError after acceptance. It calls the actual registered private native publisher, waits for the completion queue record, asserts native fatal classification and joins the JVM with the expected fatal shutdown status. The run marker is CKARTA_JNI_NATIVE_TASK_ERROR_FATAL_OK. This test requires the real Windows JDK/JVM and runs in the Debug make test path.

JAVA-9 end-to-end verification: corrected commit 1591ffc29302cc7a557824d0937035b645ecf739 passed Windows UCRT64 Actions run #1244 / ID 52734909687. The native task Error callback marker CKARTA_JNI_NATIVE_TASK_ERROR_FATAL_OK appeared once; Debug tests, Release build, Clean and all post-job cleanup passed. The uncaught AssertionError line is expected evidence that the task Error is rethrown after native fatal publication.


## HTTP adapter connection-affinity regressions

The `iocp-listener` loopback test proves a RECEIVE result from one live connection is rejected by another connection's bound HTTP input adapter without releasing the operation result; the same result is then accepted by the correct reader. The egress test verifies a wrong-generation SEND result leaves output in SUBMITTED and retains the result until the correct generation is restored. The `iocp-worker` test asserts process-wide connection identities are positive and distinct. Exact commit 8d7239569de134a4cc4c70d50eccd3e3d83d3d3a passed Windows UCRT64 Actions run #1248 / ID 52741047657; both expected Debug markers appeared once, and Debug tests, Release build, Clean, PE audits and post-job cleanup passed.

The downstream consumer source/test slice passed exact-commit Windows UCRT64 Actions run #1290 / ID `52778467058`, tested HEAD `9bd59bef18436c8fa3640de9dda10288327ffbd3`. Both consumer markers appeared exactly once; Debug Build and test, Release build, Clean and every post-job cleanup step succeeded. This does not start the product listener from `main()` or verify a global drain/Servlet path.

The shared multi-listener completion-router source/test passed exact-commit Windows UCRT64 Actions run #1292 / ID `52784701751` at HEAD `749e053f2cd9a8725796111d6cc40923904c4655`. Both router markers appeared once; Debug Build and test, Release build, Clean, PE import-closure/mitigation audits, and every post-job cleanup step succeeded. The build-scope output names the router test explicitly after the follow-up script update.


## Consumer drain regression verification

The retryable consumer-drain source/test commit `096c829786a6f02ccf2bb1122b25db411e744d88` passed exact-commit Windows UCRT64 Actions run [#1298 / ID 52792536324](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/52792536324), with matching workflow `head_sha`. The Debug log contains `CKARTA_IOCP_CONNECTION_CONSUMER_GLOBAL_DRAIN_OK` and `CKARTA_IOCP_CONNECTION_CONSUMER_DRAIN_BODY_ACK_OK` once each, along with the existing consumer/accept-dispatch/worker markers. Debug Build and test, Release build, Clean and all post-job cleanup steps succeeded. Runs #1296 and #1297 failed at a test-only client-close ordering assertion after `WSACleanup()`; commit `096c829` moved both client closes before runtime teardown. These tests verify one consumer's retryable drain schedules, not the process-wide network drain or production `main()` integration.

## Per-connection completion handler and TLS router tests

Debug builds compile and run `iocp-connection-handler`, a real AcceptEx/WSARecv test that blocks after IOCP dequeue and verifies the handler callback pin prevents handler removal and connection destruction until the callback retires/releases its result and returns. The `iocp-tls-transport` test now links the accept dispatcher, connection consumer, shared completion router and HTTP input dependencies; it publishes a TLS transport from the accept dispatcher and routes all TLS RECEIVE/SEND completions through the same router and two-worker pool. The test requires the TLS connection not to reach the consumer fallback. These are Windows UCRT64 loopback tests; source inclusion and compilation alone are not acceptance evidence until the exact-commit workflow passes.
