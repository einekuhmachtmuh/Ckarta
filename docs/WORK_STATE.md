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

## 3. Implemented source slices (execution pending)

- JNI runtime 使用 `_beginthreadex`、Win32 thread handles、CRITICAL_SECTION/CONDITION_VARIABLE。
- JVM 從 `JAVA_HOME\bin\server\jvm.dll` 透過 `LoadLibraryExW`／`GetProcAddress` 動態載入；`ck_runtime_t` 保存符合 JNI `JNICALL` signature 的 `ck_jni_create_java_vm_fn_t`，並在 module unload 前清空。避免 Linux JNI linker/rpath。
- Completion queue 是 64-record bounded ring；ring 用 CRITICAL_SECTION 保護，producer backpressure 使用 CONDITION_VARIABLE；獨立 IOCP 以不同 completion key 發布 data/close packets。
- Queue close packet 不會被計為 data record；wait API 只回報 data packet count。
- JNI `dispatchAsync` descriptor 與 Java method 的三個 long + 兩個 ByteBuffer 參數一致。
- HTTP parser、chunked framing、input/body FIFO、response transaction/header serialization 保留為 transport-independent components。

## 4. Removed/retired Linux transport

已從產品 build/source tree 移除 POSIX socket wrapper/listener、epoll/eventfd/io_uring modules、synchronous connection reader/output writer、Linux connection/registry transport binding、舊 JNI connection-registry bridge，以及只測試上述 transport 的 native tests。保留獨立 HTTP parser/framing/body/response 演算法與 tests。

Java `CkartaNativeAsyncBridge` 目前仍是未接上 native transport 的 prototype，不會列入 build smoke tests，也不得宣稱 native connection bridge 已整合。

## 5. Test inventory (configured, not yet run)

- Config valid/invalid；native error。
- Request lifecycle；request error/terminal races（Win32 threads）。
- Completion queue concurrent producer/capacity/blocked producer wakeup/close。
- HTTP parser/chunked/input/request-body/response serialization。
- Java AsyncContext、Servlet AsyncContext、ServletRequest async semantics。
- Java `NativeRequest` metadata layout/range validation and read-only buffer views。
- JNI/JVM smoke：Windows JDK 21 dynamic JVM load、兩筆 async dispatch、IOCP software completion、orderly stop。

## 6. Explicitly pending

- WSAStartup/WSACleanup、SOCKET owner、listener、AcceptEx。
- WSARecv/WSASend、socket-attached IOCP、OVERLAPPED/buffer lifetime、partial transfer。
- CancelIoEx-vs-completion race、late completion、final operation retirement、shutdown drain。
- Production connection owner、HTTP network input/output integration。
- TLS、static/proxy、complete HTTP server、Servlet mapping/container、Servlet 6.1 TCK。
- Clean Windows PE dependency closure audit、fuzz/sanitizer、reproducible Windows benchmarks。

## 7. Verification status

使用者回報的 `make test` failure 已定位為 `NativeRequest` metadata parsing bug 有兩處：其一，Java 端讀取三個 big-endian length 欄位後，錯誤地以剩餘長度比較包含 12-byte header 的總長度公式；其二，三個 payload slice 原本從 offset 13 開始，但 C writer 的 payload 起點是 offset 12。前者令合法 request 拋出 `IllegalArgumentException`，後者會令欄位視圖錯位；Java worker 將其轉為 `status=-1`，native completion router 再將已匹配 request identity 的 failure 映射為 `-2`。這不是 IOCP notification loss 或 request identity mismatch。

已修正為在讀取 length 欄位前保存原始 metadata remaining length，並將 method/target/protocol slice 起點對齊至 12-byte length header 之後；同時以具名常數表示固定 header/flag 大小。加入 `NativeRequestTest` 覆蓋合法 metadata、各欄位 slice、connection-close flag、caller buffer position 與負長度 rejection。Java worker 現於 server stderr 記錄 request identity、exception type/message 與 stack trace；executor rejection 另有 request-scoped diagnostic。Throwable 不跨 JNI，也不傳給 client。

Standalone Java regression check 使用本機 OpenJDK 21（Linux）以 `javac --release 21 -Xlint:all -Werror` 編譯並以 `java -ea` 執行，輸出 `CKARTA_NATIVE_REQUEST_OK`。這只驗證 Java metadata parser/test，不是完整 UCRT64 build 或 Windows JVM smoke。編輯環境的 `MSYSTEM`／`MINGW_PREFIX` 未設定，compiler 是 Linux `/usr/bin/gcc`，不是 MSYS2 UCRT64 toolchain；因此 UCRT64 `make test`、release build 與 PE audit 仍未通過驗證。新 HEAD 的 Windows Actions 與使用者端 UCRT64 驗證仍是必要 gate。

## 8. Next gates

1. Windows UCRT64 runner 執行 `make test`、release build、clean。
2. 修復 compile/test/JVM bootstrap issues。
3. 完成 PE dependency closure 和 clean-machine launch。
4. 直接實作 Winsock/IOCP network operation/lifetime model。
5. 完成 HTTP transport integration、TLS、Servlet routing/TCK。
