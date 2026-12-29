PROJECT AND EXTERNAL CONTRACTS

Purpose: Detailed mandatory rules split from the former WORKING_RULES. This file is subordinate to the quick entry at repository root; it preserves the complete topic rules. The section numbers are retained for traceability.

## 5. C/Java 邊界與專案目標

Ckarta 是以 Jakarta Servlet 6.1 為相容性目標的 Servlet container 與 Web server。是否宣稱相容以 Servlet 6.1 TCK／適用規格要求為準；未通過 TCK 前不得宣稱正式相容。

C 負責 native data plane：socket、event loop、I/O multiplexing、HTTP parsing/framing、connection management、native buffering、output I/O、platform integration，以及經 architecture 文件明確批准的其他低階資料平面功能。

Java 負責 Servlet API、ServletContext、Request/Response 語意、Filter、Listener、RequestDispatcher、AsyncContext、Session、web application lifecycle、class loading、deployment 與 application execution。

C event-loop／native I/O worker thread MUST NOT 執行 Servlet application code；Servlet application code MUST NOT 依賴 C event-loop thread 執行。

Java/Native 邊界不得把 C HTTP／connection implementation details 直接變成 Servlet-visible semantics；需要對 Servlet 應用程式可見的行為必須依 Servlet specification 定義。

## 6. Normative source policy

### 6.1 HTTP

HTTP framing、Content-Length、Transfer-Encoding、chunked encoding、重複或衝突標頭、message length、request smuggling 等，必須依適用 RFC 與 `docs/HTTP_FRAMING_POLICY.md`。

若不同 implementation reference 做法不一致，不能因「Nginx/Tomcat 如此實作」就繞過適用 RFC。

### 6.2 Servlet

Servlet externally observable semantics 以 Jakarta Servlet 6.1 specification/API 為準。Tomcat 只作 implementation reference；Nginx 只作 native networking/buffering/event architecture reference。

涉及 `ServletInputStream`、`ReadListener`、async dispatch、EOF、non-blocking read readiness、callback sequencing、request lifecycle 或 cancellation 時，修改前必須直接核對對應版本 Servlet specification/API，不得只依 Tomcat source 或記憶推定。

### 6.3 Java

Java 語言語意以指定 JLS 為準；JVM execution/linking/class file/runtime semantics 以指定 JVMS 為準；Java API 行為以對應版本正式 API specification 為準。

Java style convention 僅規範可讀性與一致性，不得用 style convention 解釋 language semantics。

### 6.4 JNI

JNI 語意以對應 JDK/JNI Specification 為準。任何 `JNIEnv*`、reference、exception、thread attachment、direct buffer、native method registration、callback 或 invocation 行為，都必須依該版本規格確認。

## 7. C 語言與編譯器基線

目前 Ckarta portable C language baseline 為 **ISO C11**。目前 CI build contract 以 `-std=c11 -Wall -Wextra -Wpedantic -Werror -O2 -pthread` 為基線；compiler version 是驗證環境的一部分，不得讓 compiler default dialect 決定專案 language standard。

GCC 版本升級時不得因此自動升級 C language baseline。C23（ISO/IEC 9899:2024）可以另行研究與評估，但在有明確 architecture／portability decision、相應 compiler/CI coverage 與 migration evidence 前，不得把 C23 作為現行 baseline。

Windows target 的 primary compiler contract 是 MSYS2 UCRT64 MinGW-w64 GCC（x86_64 Windows target + UCRT），仍採 ISO C11 language baseline。Linux 的 `-pthread`、JNI `include/linux`、ELF rpath 與 Linux library search path 不得無條件套用至 Windows。Windows target、CRT、JNI header/library layout 與 linker arguments 由 `docs/BUILD_SYSTEM.md` 定義及驗證；不得由 shell name 或人工 `-D` 猜測。

任何 GCC extension、POSIX、Linux UAPI、Windows API、JNI 或其他非 ISO C facility，必須視為額外 platform/API contract；portable core 不得假裝它們屬於 ISO C11。

C code MUST NOT rely on undefined behavior。特別必須檢查 signed overflow、invalid shift、out-of-bounds access/pointer arithmetic、invalid dereference、misalignment、uninitialized value、invalid function pointer call、object lifetime violation 與 data race。

implementation-defined 或 unspecified behavior 若被使用，必須知道其實際語意並證明 deployment/compiler contract 可接受；不可因在目前 GCC 上「看起來正常」就視為 portable behavior。

外部長度、offset、count、capacity、allocation size、multiplication/addition/alignment rounding 與 signed/unsigned conversion，都必須在運算及轉換前後檢查可表示範圍與錯誤條件。不得以 cast 掩蓋可能的截斷、符號改變、alignment 或 range violation。

### 7.1. C/Java formatting and naming policy

Ckarta source naming and formatting conventions are owned by `docs/NAMING_CONVENTIONS.txt`. Follow that file for C/Java identifiers, module prefixes, typedefs, macros, include guards, source/test file names, packages, and C formatting. This document continues to own the language/compiler and external API contracts; a naming convention never overrides ISO C, JLS, JVMS, JNI, Servlet, or platform requirements.

### 7.2. 自動產生碼與產物驗證

若程式碼由產生器、模板或其他自動化流程產生，必須能追溯輸入、產生器／模板版本與相關設定；產生碼與手寫碼的可修改邊界必須明確。

產生器或產物的任何修改仍須依本文件的函式簽名、前置／後置條件、型態轉換、變數生命週期、編譯、測試與安全規則驗證，不得因「自動產生」而降低審查標準。

能重現的產生流程應固定必要輸入與版本，避免同一來源在不同工作階段產生未解釋的差異；若產生碼預期不應手工修改，應使用可檢查的工程機制限制或偵測漂移。

## 18. Platform API、Linux 與 io_uring

平台特定 documented API 必須集中在明確 platform backend；portable core 不得散落 platform-specific conditionals。

Windows native backend 預設優先 documented Win32/Winsock API；UCRT64 僅指定 GCC/MinGW-w64 與 UCRT toolchain，不授權以 MSYS/POSIX compatibility runtime 取代 Windows native contract。Winsock `SOCKET`、generic `HANDLE`、Win32 error、Winsock error 與 C runtime errno 必須維持各自型別/namespace，並在 platform boundary 轉成 Ckarta-owned outcome。

新增/修改 platform API 呼叫時，必須核對對應版本官方文件、標頭/UAPI、完整參數與回傳契約、錯誤語意、descriptor/handle/OVERLAPPED ownership、lifetime、cancel、timeout 與 shutdown。

Linux 優先使用 libc 或正式 system-call wrapper；Windows 優先使用 documented Win32/Winsock API。不得以 hard-coded raw syscall number、未文件化 NT Native API 或不穩定 internal kernel interface 作一般 runtime ABI。

io_uring 是受控 Linux backend exception：可以在 platform backend 中使用 `<linux/io_uring.h>` UAPI、libc `syscall()` wrapper 與 kernel documented `io_uring_setup`、`io_uring_enter`、`io_uring_register`；不得硬編碼 syscall number，不得把 liburing 變成核心 runtime dependency，也不得複製 library-private implementation 作 Ckarta ABI。

io_uring activation MUST 由 runtime probe 決定，不得只以 kernel version 判定。至少核對 ring setup、required opcode support 與必要 feature flags；被 kernel/container/seccomp/security policy 拒絕時必須可回退到既有 backend。initial backend 不得把 SQPOLL、IOPOLL、ZCRX 等尚未驗證的 advanced facility 當成必要條件。

kernel version 是 deployment/research hint，不是 capability proof。

## 19. Nginx、Tomcat、第三方程式碼與 license

Nginx/Tomcat 是 reference implementations，不是 Servlet/HTTP/C language authority。固定 revision、用途與來源由 `docs/REFERENCE_SOURCES.md` 管理。

禁止未經架構決策直接複製 upstream code。任何移植、複製或衍生程式碼前，必須檢查 license、copyright、dependency、platform assumptions、安全與 semantics 差異。

`third_party` submodule 預設唯讀。若 upstream source 確實需要 patch，必須保存原因、upstream revision、可重現 patch、license/copyright impact 與驗證測試。

研究不得以「某行看起來相似」直接推導 semantic equivalence；必須檢查上下游資料流、state transition、ownership、error semantics 與 observable behavior。


## 20. Build profiles 與產物邊界

\`docs/BUILD_SYSTEM.md\` 是 \`scripts/build.sh\`、\`debug/release/clean\` profiles、C/Java compile-time instrumentation/test exclusion、UCRT64 toolchain、JDK/JNI link/load、runtime dependency isolation 與 build verification 的唯一規格 owner。

任何 build change 都必須維持 ISO C11/JLS/JVMS/JNI contract；debug/metrics/test code 的 release exclusion 必須在 C preprocessing 或 Java source-generation/source-selection 階段完成，不能只靠 runtime flag 或 optimizer dead-code elimination。MSYS2 build tools 不得成為產品 runtime dependencies。
