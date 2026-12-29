# Ckarta 工作現況

本文件只描述 UCRT64-dev 的 current state、實作邊界、尚未驗證事項與下一個 gates；不取代 Git history。

## 1. Product baseline

- 唯一產品平台：Windows x64 / MSYS2 UCRT64（MinGW-w64 GCC + UCRT）。
- Native API：documented Win32/Winsock/IOCP；C baseline C11。
- JVM：Windows OpenJDK 21；Servlet target：Jakarta Servlet 6.1。
- Linux/POSIX backend、pthread、epoll、eventfd、io_uring 與 Linux CI 不構成 acceptance requirements。
- Nginx reference 1.30.4：`017cf98dcce217946572a896f0992370475e189f`。
- Tomcat reference 11.0.25：`cbe6e15ee81e2fc6232954292a80cca5d1e84009`。

## 2. Build state

- 已新增唯一 build implementation：`scripts/build.sh debug|release|clean`。
- root Makefile 僅提供 `make test/debug/release/clean` thin aliases。
- Windows JDK JNI include path 使用 `include` + `include/win32`；不得使用 `include/linux`。
- Windows Actions workflow 使用 Windows 2022、MSYS2 UCRT64、Windows JDK 21，僅觸發 UCRT64-dev。
- Build target 是 JNI/software-completion smoke + transport-independent HTTP core，不是完整 Web server。
- Debug/release 會自動遞迴 audit `ckarta.exe` 與 Windows JDK 21 `jvm.dll` 的 static PE imports；release 另有 isolated-PATH PowerShell runtime probe。

## 3. Implemented source slices (execution pending)

- JNI runtime 使用 `_beginthreadex`、Win32 thread handles、CRITICAL_SECTION/CONDITION_VARIABLE。
- JVM 從 `JAVA_HOME\bin\server\jvm.dll` 透過 `LoadLibraryExW`／`GetProcAddress` 動態載入；`ck_runtime_t` 保存符合 JNI `JNICALL` signature 的 `ck_jni_create_java_vm_fn_t`，並在 module unload 前清空。避免 Linux JNI linker/rpath。
- Completion queue 是 64-record bounded ring；ring 用 CRITICAL_SECTION 保護，producer backpressure 使用 CONDITION_VARIABLE；獨立 IOCP 以不同 completion key 發布 data/close packets。
- 新增 standalone IPv4 Winsock listener module：WSAStartup/WSACleanup ownership、socket-associated IOCP、AcceptEx extension lookup/submission、stable accept OVERLAPPED/buffer、SO_UPDATE_ACCEPT_CONTEXT、accepted socket association、AcceptEx pending-operation/socket/listener counters 與 close/drain guards。尚未整合進 production runtime。
- Queue close packet 不會被計為 data record；wait API 只回報 data packet count。
- JNI `dispatchAsync` descriptor 與 Java method 的三個 long + 兩個 ByteBuffer 參數一致。
- HTTP parser、chunked framing、input/body FIFO、response transaction/header serialization 保留為 transport-independent components。

## 4. Removed/retired Linux transport

已從產品 build/source tree 移除 POSIX socket wrapper/listener、epoll/eventfd/io_uring modules、synchronous connection reader/output writer、Linux connection/registry transport binding、舊 JNI connection-registry bridge，以及只測試上述 transport 的 native tests。保留獨立 HTTP parser/framing/body/response 演算法與 tests。

Java `CkartaNativeAsyncBridge` 目前仍是未接上 native transport 的 prototype，不會列入 build smoke tests，也不得宣稱 native connection bridge 已整合。

## 5. Test inventory (configured; Winsock accept slice verified in CI)

- Config valid/invalid；native error。
- Request lifecycle；request error/terminal races（Win32 threads）。
- Completion queue concurrent producer/capacity/blocked producer wakeup/close。
- HTTP parser/chunked/input/request-body/response serialization。
- 新增但尚未執行的 Winsock IOCP listener loopback test：AcceptEx success、accepted socket context/association、listener close with pending accept、resource drain。
- Java AsyncContext、Servlet AsyncContext、ServletRequest async semantics。
- Java `NativeRequest` metadata layout/range validation and read-only buffer views。
- JNI/JVM smoke：Windows JDK 21 dynamic JVM load、兩筆 async dispatch、IOCP software completion、orderly stop。

## 6. Explicitly pending

- WSARecv/WSASend、connection owner、partial transfer continuation、per-connection send serialization。
- Production IOCP worker pool/sharding and integration with process/JVM shutdown.
- closesocket-vs-completion race for WSARecv/WSASend, late completion, final operation retirement, and global network shutdown drain.
- IPv6/dual-stack listener policy; the current standalone AcceptEx slice is IPv4-only.
- Production connection owner、HTTP network input/output integration。
- TLS、static/proxy、complete HTTP server、Servlet mapping/container、Servlet 6.1 TCK。
- 本次新增的 static PE import-closure audit 尚未在 UCRT64 執行；isolated-PATH PowerShell smoke 與獨立 clean Windows machine launch 仍待驗證。
- Fuzz/sanitizer、reproducible Windows benchmarks。

## 7. Verification status

使用者回報在 PE audit 變更前的 baseline `d165b6a75837b159b380ff714803c03ed6459ab9`，MSYS2 UCRT64 + Windows JDK 21 的 `make test` 與 `make release` 成功。這些結果涵蓋當時的 JNI/software-completion smoke，不涵蓋目前新增的 PE audit。

GitHub Actions 對該 baseline 的 run `52551936399` 在 `Verify UCRT64 environment` 失敗，原因是 MSYS2 shell 的 `PATH` 找不到裸命令 `javac`（`javac: command not found`）；Build and test/release steps 因前置步驟失敗而 skipped，並非 C compile/test 結果。已修正 workflow，改用 `JAVA_HOME` + `cygpath` 直接執行 `javac.exe` 與 `java.exe`。新 workflow run 仍須以實際結果確認修復。

本次新增 `scripts/audit_pe_dependencies.sh`，debug/release 會遞迴檢查 product EXE 與 JDK `jvm.dll` 的 static imports；`scripts/verify-windows-runtime.ps1` 可在 64-bit Windows PowerShell 下以 System32-only child PATH 執行 release JNI/JVM smoke。這兩項也尚未在 Windows 執行。

本地唯一實際檢查為 PE audit Bash script 的 `bash -n`；本環境沒有 MSYS2 UCRT64、Windows `objdump`、PowerShell 或 Windows loader，因此沒有宣稱新 audit、workflow 修復、build 或 runtime probe 已通過。使用者回報的前一輪 smoke tests 不涵蓋本次新增的 Winsock listener source/test；本次新增 loopback test 尚未在 Windows 執行。

## 8. Winsock/IOCP audit outcome

- The user reports that all smoke tests requested in the preceding session passed. The exact tested HEAD, commands, and raw outputs were not included in this handoff; preserve this as user-reported verification rather than independently reproduced evidence.
- The current software/JNI completion queue is a bounded single-consumer notification channel. It is not socket-attached and its destroy routine requires external producer/consumer quiescence.
- Current runtime shutdown stops Java admission/executor work, closes the software completion queue, then destroys the JVM. The standalone listener module has a listener owner and per-accept/global pending counters, but there is no production connection owner, network worker pool, or global network completion drain yet.
- The future network backend will use a separate socket-associated IOCP unless a later architecture decision explicitly merges software and network completion routing.
- Corrected the cancellation premise: Microsoft Winsock overlapped-I/O guidance recommends closing the socket rather than directly canceling socket I/O. closesocket initiates cancellation but does not wait for completion; OVERLAPPED records and buffers remain live until each completion is dequeued. Do not make CancelIoEx the default Winsock socket-cancellation path.
- AcceptEx requires a fresh unbound/unconnected accept socket, a stable output buffer, and runtime retrieval of its extension function pointer through WSAIoctl. The initial design uses zero initial receive bytes and applies SO_UPDATE_ACCEPT_CONTEXT before publishing an accepted socket.
- The first standalone Winsock listener/AcceptEx implementation is included in the build source set with a separate loopback test. GitHub Actions run 959 on commit 6e33bac6a6dade571bc520d7c3e1bff1e2bb1a07 passed environment verification, debug build/tests (including the loopback WSARecv association probe), release build/PE audit, and clean. It remains an isolated module, not a production server listener.

## 9. Next gates

1. Extend the standalone slice into a production connection owner with tracked WSARecv/WSASend operation records, stable buffers, partial-transfer continuation, and per-connection send serialization.
2. Add race tests for closesocket versus successful/aborted I/O completion, peer disconnect, close with multiple pending operations, exact-once retirement, and stale owner generations.
3. Integrate completed receive spans with the existing HTTP parser/input state and response output cursor; then add HTTP transport tests.
4. Add production IOCP workers and integrate network shutdown with process/JVM shutdown. TLS, Servlet routing/container, Servlet 6.1 TCK, fuzz/sanitizer, and reproducible Windows benchmarks remain later gates.
