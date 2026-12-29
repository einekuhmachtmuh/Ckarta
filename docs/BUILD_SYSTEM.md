# Ckarta Build System 與 UCRT64 建置契約

## 1. 唯一權威與目前狀態

本文件是 Ckarta build orchestration、build profile、compiler/source selection、test inclusion、artifact layout、toolchain 與 runtime dependency policy 的唯一權威文件。平台 API 語意由 `docs/WIN32_LINUX_PLATFORM_RESEARCH.md` 與各 subsystem contract 擁有；本文件定義 build 如何選擇、編譯及驗證它們。

**目前狀態：規格待實作。** 本 branch tree 尚無 `scripts/build.sh` 或 `scripts/` 目錄；root `Makefile` 仍是 Linux-oriented implementation；現有 GitHub Actions 只執行 Ubuntu/OpenJDK 21 `make test`。本文件定義目標，不能當成 build implementation 已完成的證據。

## 2. 唯一公開 build entry point

目標使用者介面固定為：

```bash
bash scripts/build.sh debug
bash scripts/build.sh release
bash scripts/build.sh clean
```

`scripts/build.sh` 是 Linux 與 Windows/MSYS2 UCRT64 的唯一公開 build entry point。root `Makefile` 可以保留為內部 build implementation，但不得形成第二套使用者入口。不得要求使用者自行選擇 platform Makefile target、手工 CFLAGS、JDK JNI include path 或 link flags。

參數與路徑規則：

- 必須明確指定且只指定一個 mode：`debug`、`release` 或 `clean`；不設隱含 default mode。
- Script 必須由自身位置解析 repository root，不得假設 current working directory 為 repository root。
- 正確處理空白、非 ASCII 字元與 MSYS/native Windows path conversion；不得以 `eval` 拼接命令或使用未 quoting 的路徑。
- `clean` 不應要求 GCC、JDK、網路或完整 UCRT64 environment；只能刪除 repository 內明確受控的 generated build directory。必須 canonicalize/validate 目標路徑，禁止空字串、filesystem root、repository root 或 repository 外路徑成為遞迴刪除目標。
- Bash、MSYS2 core utilities、`pacman`、`cygpath`、`curl`、checksum utilities 與 source generators 都是 build-time tools，不得由產品程序呼叫或成為 runtime dependency。

## 3. 三種 build mode

| Mode | Product compile | Measurement/debug code | Test compile/run | Output |
|---|---|---|---|---|
| `debug` | Debug native/Java product | Compile in | Compile and run dedicated tests | Debug-only artifacts |
| `release` | Release native/Java product | Excluded before compiler input | Not compiled, linked, packaged or run | Product artifacts only |
| `clean` | None | None | None | Remove generated build outputs |

### 3.1 Debug

Debug mode 必須：

- Native C 使用 debug symbols 與適合除錯的 optimization profile；仍維持 ISO C11、warnings 與 errors policy。
- 以 C preprocessor feature macros 編入 debug metrics、profiling、trace 與 test hooks。
- Java debug-only instrumentation 由 build-time source selection/generation 保留；不得依賴 runtime switch。
- 將 product debug output、objects、generated Java sources、test binaries/classes、compile manifests 與 dependency cache 分別置於 build tree；不得與 release object/class 共用。
- 編譯並執行所涵蓋的 unit/regression/integration tests；測試 target 必須能追溯完整 source list 與 compile command。
- 任一編譯或測試失敗都必須以非零 exit status 結束。

Debug artifacts 不等同 release product，也不得用 debug binary 作 production performance claim。

### 3.2 Release

Release mode 必須：

- 不定義任何 Ckarta debug/metrics/test-only macro。
- C compiler preprocessing input 不得包含被排除的 debug/test feature macros；release preprocessing output 不得含 debug metrics、profiling 或 test hook source body。
- Java compiler input source set 必須先完成 release source selection/generation；Java debug/test-only blocks 與 test sources 不得送入 `javac`。
- 不編譯、不連結、不封裝、不執行任何 C test translation unit、Java test source、test runner、debug-only class 或 test-only resource。
- 不在 release product 保留 debug-only counters、buffers、format strings、callbacks、timers、trace sites 或 test hook symbols，除非另有正式 product feature contract 核准。
- 使用獨立 release output tree，避免 debug object/class 被增量建置誤用。
- 不得依賴 `-O2`、LTO、linker dead-code elimination、runtime boolean/property 或 environment variable 來冒充 compile-time exclusion。

「Release 沒有量測及測試程式碼」必須由 preprocessing/source manifest、compiled objects/classes、link map/PE sections 與 packaged contents 驗證，不是「執行時不會啟用」的口頭保證。

### 3.3 Clean

Clean mode 只處理 Ckarta 管理的 generated outputs，例如 build directory 中的 object/executable/class、generated Java source、dependency download cache、link map、manifest 與 temporary files。不得刪除 source、tests、checked-in dependencies、設定檔、third_party submodule 或使用者指定外部目錄。

## 4. C compile-time instrumentation/test exclusion

Ckarta 使用 project-owned preprocessor macros：

- `CKARTA_DEBUG`：debug-only measurement、metrics、profiling 與 trace instrumentation。
- `CKARTA_TEST_BUILD`：僅供 debug test targets 使用的 test hooks、fault injection 或 test-only support code。
- `NDEBUG`：依 ISO C assertion contract 決定 release assertion behavior；assertion expression 不得承擔必要 side effect。

範例：

```c
#if defined(CKARTA_DEBUG)
/* Debug-only measurement state and operations. */
#endif

#if defined(CKARTA_TEST_BUILD)
/* Test-only hook; never part of the release product build. */
#endif
```

要求：

1. Debug product 可定義 `CKARTA_DEBUG`；test-support translation units 才可定義 `CKARTA_TEST_BUILD`。Release compile command 不得定義上述 Ckarta debug/test macros。
2. Macro guard 必須包住 debug/test-only structure fields、global state、function definitions、call sites 與專用 includes；只 guard call site 而保留 counter/storage 不合格。
3. C test source 必須由獨立 test targets 編譯，不得加入產品 executable source list。Production source 若需 test seam，只能在 `CKARTA_TEST_BUILD` 下存在。
4. Debug/release/test targets 必須使用隔離 output directory、object path、generated files 與 compile manifest；不得重用帶錯 macro 的 object。
5. Release verification 必須保存 compiler commands/response files，檢查 preprocessing output、object symbols、link map 與 PE sections。
6. 不得以普通 `if (debug_enabled)`、no-op callback、runtime environment variable 或 optimizer elimination 取代 preprocessor exclusion。

## 5. Java build-time source selection/generation

Java 沒有 C preprocessor 的 `#if/#define`。JLS reachability/type-checking rules 使 `if (false)` 或 `static final boolean DEBUG = false` 不能證明 debug source 已被 Java compiler 排除；不可用 runtime boolean、system property、environment variable、reflection switch 或 no-op instrumentation service 實現 release compile-out。

Java 等價方案是 **build-time source selection/generation**：

1. 一般產品邏輯保留為普通 Java source。含有 inline debug-only blocks 的 source 使用明確 template/input form；獨立 debug helper class 使用獨立 source file。
2. Build-time generator/preprocessor 依 mode 將 template 轉成實際 `.java` files，輸出到隔離的 `build/generated/java/debug/` 或 `build/generated/java/release/`。Generator 不得在 runtime 被呼叫。
3. Debug generation 保留 debug sections；release generation 在 javac 啟動前移除整段 debug/test sections。Standalone debug/test source 不得加入 release source manifest。
4. `javac` 僅接受生成後的 source manifest；template、test source、debug helper source 不得透過遞迴 `find java -name '*.java'` 混入 release compile。
5. Generator 必須 deterministic；對未配對/巢狀不合法 directive、未知 directive、path traversal、重複輸出、缺檔與覆寫衝突 fail closed。輸出使用 UTF-8/LF，manifest 可追溯輸入、mode 與 generator version。
6. Debug Java tests 編譯到獨立 test class directory，僅由 debug mode 執行。Release artifact 不得包含 test classes/resources、debug helper classes 或 test-only dependencies。
7. Release verification 必須保存 javac source manifest，檢查 generated release source、class/JAR contents；不得只因 JVM 未載入某 class 就聲稱它未被編譯或封裝。

Inline blocks 的 marker grammar 固定為獨立整行 Java comments：

```java
// CKARTA_BUILD_DEBUG_BEGIN
// Debug-only measurement code.
// CKARTA_BUILD_DEBUG_END
```

Debug generation 移除 marker lines、保留 block body；release generation 移除 marker lines 與整個 block body，並保留必要 blank lines 以維持接近原始 source line mapping。Marker 必須在行首（允許前置 whitespace）且整行完全符合 directive；不允許巢狀、重疊或未配對 markers。若未來需要 inline test hooks，使用獨立的 `CKARTA_BUILD_TEST_BEGIN/END` pair，且只進入 test-support source manifest，不進入 debug product 或 release product manifest。Standalone `tests/java/**` 永遠只進 test manifest。

Generator、directive grammar、parser error handling 與其 tests 目前均未實作；不可假設 javac 自己支援 conditional compilation。

## 6. MSYS2 UCRT64 toolchain contract

Windows build target 固定優先採用 MSYS2 **UCRT64 environment**，不是 MSYS、MINGW64/MSVCRT、Cygwin 或 WSL。

MSYS2 將 UCRT64 定義為 `/ucrt64` prefix、GCC、x86_64、UCRT environment；其 shell PATH 同時包含 `/ucrt64/bin` 與 `/usr/bin`。因此只檢查 `MSYSTEM=UCRT64` 不足以證明實際 compiler 是 native UCRT64 compiler。

UCRT64 preflight 至少驗證：

- `MSYSTEM=UCRT64` 且 `MINGW_PREFIX=/ucrt64`。
- GCC executable 確實由 `/ucrt64/bin` 提供；不得誤用 `/usr/bin/gcc`、`/mingw64/bin/gcc` 或 PATH 前方其他 compiler。
- `gcc -dumpmachine`、compiler verbose configuration 與 target macros 證明 target 是 x86_64 MinGW-w64 Windows，而不是 MSYS/Cygwin target。
- JDK 是 Windows x86_64 OpenJDK/JDK 21；`JAVA_HOME`、`javac`、JNI headers、Windows JNI platform headers、JVM DLL/import library 必須來自同一套 JDK。
- Build manifest 保存 MSYS2 environment、GCC exact version/target、JDK/Javac exact version、Windows version/build、compile/link flags 與 dependency versions。

基本 GCC package 為 `mingw-w64-ucrt-x86_64-gcc`。其 package dependency 不可直接推論為每個最終 executable 都會動態載入；每個 PE binary 的實際 runtime imports 仍須單獨稽核。

### 6.1 CRT 與 binary compatibility

UCRT 與舊 MSVCRT 不是可任意混合的同一 CRT ABI。UCRT64 objects/static libraries 必須來自一致的 UCRT toolchain。不同 CRT DLL 即使可同時載入，也不得在沒有明確 allocator/ownership ABI 的情況下跨 CRT boundary 傳遞或釋放 CRT-owned objects，例如 `FILE *` 或 allocator-owned memory。

Windows deployment baseline 暫定 x64 Windows 10+ / Windows Server 2016+，與目前 MSYS2 MinGW package support/UCRT availability 對齊。舊系統支援必須另立 UCRT deployment、API availability 與 test matrix；不得假定複製某個 UCRT DLL 即可解決。

### 6.2 Windows JDK/JNI

Linux Makefile 的 `include/linux`、`lib/server`、ELF rpath、colon classpath 與 `-ljvm` 不得照搬到 Windows。

UCRT64 build 必須確認 Windows JDK 21 的 JNI include/platform header、`jvm.dll` 位置/architecture/transitive dependencies、GNU linker 可用的 JNI import library 格式，或經審核的 `LoadLibraryExW`/`GetProcAddress` dynamic loading contract。JVM DLL 載入必須有 trusted path/search policy、error propagation、module lifetime、JVM shutdown/unload policy。

不得假設 MSVC import library 可直接交由 MinGW GNU linker 使用。實際 UCRT64 link/load/bootstrap test 通過前，JNI strategy 為 PENDING。

## 7. MSYS2 build environment 與產品 runtime 隔離

MSYS2 是 build platform，不是 Ckarta runtime platform。Bash、MSYS path conversion、`pacman`、`/usr/bin` utilities 與 MSYS compatibility runtime 只允許出現在 build/developer environment。

Release runtime acceptance：

- 產品不得靜態 import 或 runtime-load `msys-2.0.dll`、`cygwin1.dll` 或其他 POSIX emulation runtime。
- 產品啟動不得要求 MSYS2 installation、MSYS2 terminal、`MSYSTEM`、`MINGW_PREFIX`、`/usr/bin`、`/ucrt64/bin` 或 MSYS2 launcher/PATH。
- 不得把 MSYS2 PATH、Unix path、shell script、pacman database 或 MSYS runtime state 當產品設定來源。
- MinGW support DLL（例如 import audit 實際發現的 GCC runtime 或 winpthreads runtime）必須逐項決定：避免該 dependency、以經驗證且合規的方式靜態連結，或版本固定隨產品部署。不得假設 UCRT64 編譯結果必然沒有這些 DLL，也不得讓產品在開發機上藉 `/ucrt64/bin` 偶然找到它們。
- UCRT 是 Microsoft Windows runtime component，不是 MSYS runtime。Windows 10+ / Server 2016+ 系統通常提供 UCRT；舊系統需遵守 Microsoft UCRT deployment/update policy。
- OpenJDK/JVM 是產品明確的 non-MSYS runtime dependency。部署策略必須明定要求安裝相容 JDK/JRE，或隨產品提供核准 runtime image；未決前不得宣稱產品完全自包含。

MSYS2 path conversion 僅用於 build script 在 Unix-style shell 與 native Windows tool 之間傳遞路徑；必要時以 `cygpath` 明確轉換。Windows Java classpath/DLL path-list 使用分號，Unix shell path-list 通常使用冒號。Build script 必須避免 MSYS automatic argument conversion 對已轉換路徑做第二次轉換。

## 8. Win32 native API 優先政策

Windows build 雖使用 MinGW-w64 GCC/UCRT，runtime backend 仍必須使用 documented Windows native APIs。UCRT64 是 toolchain/CRT 選擇，不是要求把 POSIX API 轉成 Win32 同名 wrapper。

優先順序：

1. Documented Win32/Winsock API，呼叫點限於 `c/platform/` 或明確 platform-owned backend。
2. UCRT standard C API，僅在 C runtime 語意符合需求時使用。
3. 已審核且有 runtime dependency/deployment policy 的第三方 library。
4. POSIX compatibility API（例如 winpthreads）僅在有語意需求且證明 native wrapper 不適合時使用；不得因 Linux source 用 pthread 就自動把 winpthreads 變成產品 runtime requirement。

不得使用 undocumented NT Native API、未文件化 syscall、kernel-private interface 或 hard-coded syscall number。

| Responsibility | Windows primitive/API | Required boundary |
|---|---|---|
| TCP sockets | Winsock `SOCKET`, `WSAStartup`, `closesocket`, `WSAGetLastError`, `ioctlsocket` | Socket type/invalid sentinel/error/close is distinct from generic HANDLE/POSIX fd |
| Async I/O/event | `OVERLAPPED`, `CreateIoCompletionPort`, `GetQueuedCompletionStatus(Ex)`, `PostQueuedCompletionStatus` | Completion packet model; operation/buffer/OVERLAPPED lifetime extends through final completion/cancellation |
| Thread creation | `_beginthreadex` when thread uses CRT; Win32 wait/handle APIs | Preserve start, wait/join, CRT/TLS, shutdown and handle-close |
| High-resolution interval timing | `QueryPerformanceCounter` / `QueryPerformanceFrequency` | Debug metrics measure elapsed intervals; do not treat QPC as UTC wall-clock time |
| In-process synchronization | `SRWLOCK`, `CRITICAL_SECTION`, `CONDITION_VARIABLE`, Win32 interlocked APIs | Match recursion, ownership, wake-up and teardown semantics |
| Filesystem | UTF-8 internal path → validated UTF-16 → `CreateFileW` and related W APIs | No ANSI fallback; preserve path/handle/ACL/reparse-point policy |
| DLL/JVM loading | `LoadLibraryExW`, `GetProcAddress`, `FreeLibrary` where selected | Trusted DLL path/search policy and module lifetime |

不得把 `SOCKET` cast 成 `int`、用 `CloseHandle` 關 socket、從 `errno` 取得 Winsock operation error，或以 `closesocket` 關 generic `HANDLE`。`WSAStartup` 是 process-owned initialization/cleanup lifecycle；startup failure 使用 API 自身回傳的 error code。`WSAGetLastError` 必須緊接同一 thread 的失敗 Winsock operation 讀取。

`SRWLOCK` 不支援 recursive acquisition；替換 pthread mutex 前必須檢查 nested lock paths。若無法證明 recursion、fairness assumptions、wait atomicity、wake-one/wake-all、error handling 與 teardown semantics 可接受，不得直接替換。

## 9. Historical repository facts 與 blockers

以下 source/build observations 取自本文件建立時的 branch baseline `cc5ccb428267bfe136f67640fe3aeb845fd9ca9c`，屬於歷史檢查基線而非 live HEAD 訊息；目前狀態以 `docs/WORK_STATE.md` 與每次工作開始時的 live tree/source/CI recheck 為準：

- Root `Makefile` 是 Linux-oriented：`readlink -f`、JNI `include/linux`、`lib/server`、ELF rpath、colon classpath、shared `-pthread` 與 POSIX utilities。
- `scripts/build.sh` 與 `scripts/` 目錄不存在。
- `.github/workflows/build-smoke.yml` 只配置 Ubuntu 24.04/OpenJDK 21 並執行 `make test`；沒有 UCRT64 CI workflow。
- Socket abstraction 仍有 POSIX `int` handle/size/error assumptions；Linux event loop 是 epoll，completion notification 是 eventfd。Windows Winsock/IOCP backend 未實作。
- Connection registry source 使用 pthread mutex；connection race test 使用 pthread create/join。這是 source fact，不代表產品 PE 會 import `libwinpthread-1.dll`。
- Windows JDK 21 JNI headers/import/link/load strategy 與 PE transitive runtime dependency closure 尚未驗證。

## 10. 必須完成的 build/runtime verification gates

1. Linux `debug`、`release`、`clean` 均經 `scripts/build.sh` 工作，且現有 Linux test coverage 不退化。
2. UCRT64 preflight 能拒絕錯誤 MSYS environment、compiler path/target、CRT、architecture 或 JDK。
3. UCRT64 `debug` 編譯 native/Java debug targets、compile/run test targets，並記錄 compiler/JDK versions。
4. UCRT64 `release` manifests 不含 test sources/debug macros/templates；preprocessing/generated-source/PE/class/JAR audits 證明 debug/test implementation 已排除。
5. Debug/release 切換不會重用錯 profile 的 object/class/generated files。
6. `clean` 不要求 JDK/GCC，且不能刪除 repository-owned build directory 以外的路徑。
7. PE static/delay imports 與 dynamic loads 遞迴稽核；沒有 MSYS/Cygwin runtime；每項 MinGW/JVM non-system dependency 都已 stage 或有明確安裝契約。
8. 在沒有 MSYS2 installation、MSYS2 PATH 不存在的 clean Windows environment 啟動 release executable；JDK deployment 符合已聲明 policy。
9. Windows loopback socket、IOCP completion、thread/synchronization races、JNI bootstrap、shutdown 與 failure-path tests 通過。
10. Windows CI 成為 required gate；developer MSYS2 shell 的 local success 不足以宣稱 UCRT64 support。

## 11. References

- MSYS2 Environments: https://www.msys2.org/docs/environments/
- MSYS2 Filesystem Paths: https://www.msys2.org/docs/filesystem-paths/
- MSYS2 Supported Windows Versions and Hardware: https://www.msys2.org/docs/windows_support/
- MSYS2 versus Cygwin: https://www.msys2.org/wiki/How-does-MSYS2-differ-from-Cygwin/
- MSYS2 UCRT64 GCC package: https://packages.msys2.org/packages/mingw-w64-ucrt-x86_64-gcc?repo=ucrt64
- Microsoft Universal CRT deployment: https://learn.microsoft.com/en-us/cpp/windows/universal-crt-deployment
- Microsoft Creating Threads: https://learn.microsoft.com/en-us/windows/win32/procthread/creating-threads
- Microsoft QueryPerformanceCounter: https://learn.microsoft.com/en-us/windows/win32/api/profileapi/nf-profileapi-queryperformancecounter
- Microsoft Acquiring high-resolution time stamps: https://learn.microsoft.com/en-us/windows/win32/sysinfo/acquiring-high-resolution-time-stamps
- Microsoft `_beginthreadex`: https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/beginthread-beginthreadex
- Microsoft Winsock `WSAStartup`: https://learn.microsoft.com/en-us/windows/win32/api/winsock2/nf-winsock2-wsastartup
- Microsoft Winsock `WSAGetLastError`: https://learn.microsoft.com/en-us/windows/win32/api/winsock2/nf-winsock2-wsagetlasterror
- Microsoft `CreateIoCompletionPort`: https://learn.microsoft.com/en-us/windows/win32/api/ioapiset/nf-ioapiset-createiocompletionport
- Microsoft `GetQueuedCompletionStatus`: https://learn.microsoft.com/en-us/windows/win32/api/ioapiset/nf-ioapiset-getqueuedcompletionstatus
- Microsoft SRW locks: https://learn.microsoft.com/en-us/windows/win32/sync/slim-reader-writer--srw--locks
- Microsoft Critical Section Objects: https://learn.microsoft.com/en-us/windows/win32/sync/critical-section-objects
- Microsoft Condition Variables: https://learn.microsoft.com/en-us/windows/win32/sync/condition-variables
- Microsoft `CreateFileW`: https://learn.microsoft.com/en-us/windows/win32/api/fileapi/nf-fileapi-createfilew
- Microsoft `LoadLibraryExW`: https://learn.microsoft.com/en-us/windows/win32/api/libloaderapi/nf-libloaderapi-loadlibraryexw
- Oracle Java Language Specification 21, §14.22: https://docs.oracle.com/javase/specs/jls/se21/html/jls-14.html#jls-14.22
