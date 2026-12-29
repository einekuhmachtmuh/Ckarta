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
- 本次新增的 static PE import-closure audit 尚未在 UCRT64 執行；isolated-PATH PowerShell smoke 與獨立 clean Windows machine launch 仍待驗證。
- Fuzz/sanitizer、reproducible Windows benchmarks。

## 7. Verification status

使用者回報在本次 PE audit 變更前的 baseline `d165b6a75837b159b380ff714803c03ed6459ab9`，MSYS2 UCRT64 + Windows JDK 21 的 `make test` 已輸出 `CKARTA_SMOKE_OK` 與 debug `CKARTA_BUILD_OK`，`make release` 亦輸出 release `CKARTA_BUILD_OK`。這證明前一 baseline 的 JNI/software-completion smoke 與 release compile 成功，不涵蓋本次新增的 audit。

本次新增 `scripts/audit_pe_dependencies.sh`，由 debug/release build 自動遞迴檢查 product EXE 與 JDK `jvm.dll` static imports；新增 `scripts/verify-windows-runtime.ps1`，可在 64-bit Windows PowerShell 下把 child PATH 限縮至 System32 並執行 release JNI/JVM smoke。這些檢查尚未在 Windows 執行。

本地唯一實際檢查為對 PE audit Bash script 執行 `bash -n`；本環境沒有 MSYS2 UCRT64、Windows `objdump` 或 Windows loader，因此沒有宣稱新 audit、PowerShell probe、build 或 JVM runtime 已通過。

## 8. Next gates

1. 在 MSYS2 UCRT64 執行 `make clean && make test && make release && make clean`，確認新 static PE import-closure audit 及原有 smoke/tests 均成功。
2. 在 64-bit Windows PowerShell 執行 `scripts/verify-windows-runtime.ps1`，確認 System32-only PATH 下的 release JNI/JVM smoke。
3. 在未安裝 MSYS2 的 clean Windows x64 machine 驗證實際 release package。
4. 前置 deployment gates 完成後，實作 Winsock/IOCP network operation/lifetime model。
5. 完成 HTTP transport integration、TLS、Servlet routing/TCK。
