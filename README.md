# Ckarta

Ckarta 的目標是以 Jakarta Servlet 6.1 為相容性目標的 Windows Web server／Servlet container。**UCRT64-dev 是獨立產品分支，唯一產品平台為 Windows x64 + MSYS2 UCRT64（MinGW-w64 GCC + UCRT）**。Linux/POSIX backend、pthread、epoll、eventfd、io_uring 不是本產品的 build 或 acceptance requirement。

## 工作入口

依序閱讀：

1. `WORKING_RULES`
2. `docs/WORK_PROMPT.txt`
3. `docs/DOCUMENT_MAP.md`
4. `docs/WORK_STATE.md`

## Build

在 **MSYS2 UCRT64 shell** 執行：

```bash
bash scripts/build.sh debug
bash scripts/build.sh release
bash scripts/build.sh clean
```

`make test` 保留為相容 alias，等價於 `bash scripts/build.sh debug`；Makefile 不含第二套 compiler/source recipe。

Build script 會驗證 UCRT64 GCC、Windows JDK 21 與 JNI headers。Windows JDK 的平台 header 從 `%JAVA_HOME%/include/win32/jni_md.h` 提供；不得使用 `include/linux`。Debug/release 也會呼叫 `scripts/audit_pe_dependencies.sh`，遞迴檢查 product EXE 與 `jvm.dll` 的 static PE imports。

Release build 後，可在 64-bit Windows PowerShell（不從 MSYS2 shell 啟動）執行：

```powershell
powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\scripts\verify-windows-runtime.ps1
```

它會把 smoke child process 的 `PATH` 限制為 `System32` 並清除 MSYS2 environment variables。這是目前主機上的 isolated-PATH probe，不取代獨立 clean Windows machine 驗收。

## Current implementation boundary

目前 executable 是 UCRT64 JNI/software-completion smoke target，不是完整網路伺服器：

- Win32 thread/synchronization：`_beginthreadex`、HANDLE、CRITICAL_SECTION、CONDITION_VARIABLE。
- Bounded native completion ring，以獨立 IOCP 送出 software completion packets。
- Windows JDK 21 `jvm.dll` 透過 `LoadLibraryExW`／`GetProcAddress` 載入。
- HTTP parser、chunked framing、request input/body FIFO 與 response transaction 保留為 transport-independent components。

尚未實作 Winsock SOCKET ownership、WSAStartup、listener、AcceptEx、WSARecv、WSASend、socket-attached IOCP、TLS listener/handshake、production HTTP network pipeline 或完整 Servlet container/TCK。TLS 已選定為核心且預設啟用的產品契約，並使用 UCRT64 外部 OpenSSL shared DLL；目前尚無產品 TLS source 或 HTTPS listener。debug build 的 OpenSSL probe 只驗證 DLL 動態匯入、app-local 複製與載入，不代表 TLS 功能已完成。**目前的 IOCP 只用於 JNI/software completion，不代表 network IOCP 已完成。**

## Reference versions

- Nginx 1.30.4：`017cf98dcce217946572a896f0992370475e189f`
- Apache Tomcat 11.0.25：`cbe6e15ee81e2fc6232954292a80cca5d1e84009`
- OpenJDK 21 source audits：見 `docs/OPENJDK_21U_SOURCE_AUDIT.md`

所有「已實作」「已通過」「更快」或「更安全」的宣稱都必須由 UCRT64/Windows 可重現的 source review、tests 或 measurement 支持。
