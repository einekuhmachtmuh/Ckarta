PROJECT AND EXTERNAL CONTRACTS

Purpose: Detailed mandatory rules split from the former WORKING_RULES. This file is subordinate to the quick entry at repository root; it preserves the complete topic rules. The section numbers are retained for traceability.

## 5. C/Java 邊界與專案目標

Ckarta 是以 Jakarta Servlet 6.1 為相容性目標的 Servlet container 與 Web server。是否宣稱相容以 Servlet 6.1 TCK／適用規格要求為準；未通過 TCK 前不得宣稱正式相容。

C 負責 native data plane：socket、event loop、I/O multiplexing、HTTP parsing/framing、connection management、native buffering、output I/O、platform integration，以及經 architecture 文件明確批准的其他低階資料平面功能。

Java 負責 Servlet API、ServletContext、Request/Response 語意、Filter、Listener、RequestDispatcher、AsyncContext、Session、web application lifecycle、class loading、deployment 與 application execution。

C event-loop／native I/O worker thread MUST NOT 執行 Servlet application code；Servlet application code MUST NOT 依賴 C event-loop thread 執行。

Java/Native 邊界不得把 C HTTP／connection implementation details 直接變成 Servlet-visible semantics；需要對 Servlet 應用程式可見的行為必須依 Servlet specification 定義。

### TLS core product contract

TLS is a core C data-plane component, not an optional build feature. The default product configuration MUST enable a TLS listener; absence of valid certificate/key configuration must fail startup rather than silently downgrade that listener to plaintext. A plaintext listener, when deliberately supported, must be a separately and explicitly configured endpoint. It must never inherit secure-transport attributes from an unrelated TLS listener.

OpenSSL is the selected TLS implementation for the UCRT64 product and is consumed through its external shared DLLs, not statically linked into Ckarta. The exact DLL names, dynamic-link and application-local deployment rules are owned by `docs/BUILD_SYSTEM.md`; protocol, certificate, handshake, identity-binding and security-test requirements are owned by `docs/SECURITY_BASELINE.md`.

This is the normative target contract. It does not claim that TLS is implemented in the current source tree or that the current smoke executable is a production HTTPS server.

## 6. Normative source policy

### 6.1 HTTP

HTTP framing、Content-Length、Transfer-Encoding、chunked encoding、重複或衝突標頭、message length、request smuggling 等，必須依適用 RFC 與 `docs/HTTP_FRAMING_POLICY.md`。

若不同 implementation reference 做法不一致，不能因「Nginx/Tomcat 如此實作」就繞過適用 RFC。

### 6.2 Servlet

Servlet externally observable semantics 以 Jakarta Servlet 6.1 specification/API 為準。Tomcat 只作 implementation reference；Nginx 只作 native networking/buffering/event architecture reference。

security-constraint 合併、url-pattern 最佳匹配、@ServletSecurity 與 web.xml 混合配置、http-method/http-method-omission、uncovered HTTP methods 與 deny-uncovered-http-methods 必須直接依 Servlet 6.1 規範實作與測試。C parser 和 JNI bridge 不得建立另一套近似 Servlet authorization semantics；Tomcat 只能作 cross-check。

涉及 `ServletInputStream`、`ReadListener`、async dispatch、EOF、non-blocking read readiness、callback sequencing、request lifecycle 或 cancellation 時，修改前必須直接核對對應版本 Servlet specification/API，不得只依 Tomcat source 或記憶推定。

### 6.3 Java

Java 語言語意以指定 JLS 為準；JVM execution/linking/class file/runtime semantics 以指定 JVMS 為準；Java API 行為以對應版本正式 API specification 為準。

Java style convention 僅規範可讀性與一致性，不得用 style convention 解釋 language semantics。

### 6.4 JNI

JNI 語意以對應 JDK/JNI Specification 為準。任何 `JNIEnv*`、reference、exception、thread attachment、direct buffer、native method registration、callback 或 invocation 行為，都必須依該版本規格確認。

Java-origin numeric values must be range-checked before casts or pointer arithmetic; raw native addresses must not cross the Java ABI as jlong. Local-reference scope and exception handling follow the selected JDK's JNI specification.

## 7. C 語言與編譯器基線

目前 Ckarta portable C language baseline 為 **ISO C11**。UCRT64 build contract 以 `-std=c11 -Wall -Wextra -Wpedantic -Werror -O2` 為 C language baseline；Windows native thread/synchronization APIs 定義 thread contract，不以 `-pthread` 或 winpthreads 作為產品依賴。compiler version 是驗證環境的一部分，不得讓 compiler default dialect 決定專案 language standard。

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


### 7.3. C/CRT signal-handler constraints

A C signal handler MUST follow the ISO C signal-handler constraints and the UCRT `signal` contract documented in `docs/REFERENCE_SOURCES.md`. As a stricter Ckarta product rule, a handler may perform only one operation: assign a notification value to an object declared `volatile sig_atomic_t`, then return. It MUST NOT read or write other shared application objects, call another function, allocate/free memory, log, perform stdio or low-level I/O, acquire a lock, wait, or initiate network/OS work. In particular, `malloc`, `free`, `printf`, `fprintf`, `syslog`, and wrappers that transitively perform heap, stdio, logging, or system-call work are forbidden in the handler.

The ISO C11 committee draft allows a limited set of other operations (including access to lock-free atomic objects) in the specified signal context; Ckarta deliberately adopts the narrower `volatile sig_atomic_t` notification-only rule. That flag is for signal-to-normal-flow notification, not inter-thread synchronization. Normal worker/thread state MUST be observed and changed only after returning to ordinary execution and using the synchronization primitives defined by the concurrency/thread contracts.

Do not treat POSIX `async-signal-safe` classifications as a Windows/UCRT guarantee. A Win32 console-control callback is a separate API contract and MUST be reviewed against the documented Windows API rather than assumed to be an ISO C or POSIX signal handler.

## 18. UCRT64-only native Windows platform contract

UCRT64-dev is an independent Windows x64 product, not a cross-platform branch. Its runtime, build, test, release, and acceptance requirements are Windows/UCRT64-only. Linux/main CI and Linux runtime behavior are not gates for this branch.

The primary implementation contract is documented Win32 and Winsock API under MSYS2 UCRT64 MinGW-w64 GCC + UCRT. The minimum runtime is Windows 10 version 1703 (desktop) or Windows Server 2016; Windows 8/8.1 is outside this branch's support baseline because the staged TCP-close design uses `SIO_TCP_INFO` / `TCP_INFO_v0`. UCRT supplies the C runtime; it does not turn POSIX or Linux APIs into the product ABI. Do not add Cygwin/MSYS runtime dependencies, winpthreads, or POSIX compatibility layers to preserve source-level similarity.

Implementation policy:
- Prefer direct Windows-native APIs and data models: `SOCKET`, `HANDLE`, `OVERLAPPED`, IOCP, SRW locks, condition variables, events, waitable timers, and CRT-compatible thread creation as appropriate.
- Preserve native type and error domains. Winsock errors, Win32 errors, and CRT `errno` are distinct; convert them only at explicit Ckarta-owned boundaries.
- Optimize for Windows: completion-driven I/O, batched completion dequeue, minimal kernel transitions, cache-local owner state, bounded queues, and explicit cancellation/shutdown. These are design objectives, not performance claims; benchmark before claiming speedups.
- Avoid POSIX-shaped wrappers that merely rename native APIs or force readiness semantics onto completion APIs. Ckarta-owned contracts should expose only the semantics actually required by callers.
- Use documented, supported Windows APIs. Do not depend on undocumented NT syscalls, kernel internals, or unstable ABI.
- Every asynchronous operation must define OVERLAPPED storage, buffer and owner lifetime, cancellation races, completion retirement, and shutdown drain before implementation.

The UCRT64 compiler remains ISO C11. Platform APIs are explicit extensions to that language baseline. Exact compiler flags, Windows JDK/JNI paths, linking, runtime DLL closure, packaging, and tests are owned by `docs/BUILD_SYSTEM.md`.

## 19. Linux/POSIX research disposition

Linux/POSIX material is historical research and optional algorithmic reference only. It does not define product behavior, required source layout, build flags, test gates, portability promises, or acceptance criteria for UCRT64-dev. This includes epoll/io_uring, eventfd, glibc/NPTL, pthread, POSIX descriptors, errno, and Linux socket lifecycle.

A Linux algorithm may be reused only after its invariants are independently checked against Win32/Winsock semantics. A Linux source file, backend, test, Makefile target, or dependency should be removed when caller/dependency/reference review shows no remaining UCRT64 value. Do not retain Linux code solely for parity.

## 20. Native API verification

For every Win32/Winsock API added or changed, verify the official Microsoft contract for supported Windows versions, parameter and return semantics, error retrieval, blocking/overlapped behavior, cancellation, object lifetime, and shutdown. Headers and observed MinGW declarations are not substitutes for the documented API contract.

## 21. Nginx, Tomcat, OpenJDK, and third-party source review

Nginx and Tomcat are implementation references, not Servlet/HTTP/C language authority. OpenJDK/HotSpot source is an implementation reference for the selected JVM, not a substitute for JLS, JVMS, JNI Specification, Java API specifications, or the vendor's actual shipped build. Fixed revisions, source locations, and evidence boundaries are owned by `docs/REFERENCE_SOURCES.md`.

### 21.1 Reference-gap review before implementation

Do not let the first implementation plan become a tunnel vision boundary. Before finalizing a substantial source change, inspect the analogous end-to-end path in the pinned Nginx and/or Tomcat revision and identify relevant structures outside the immediate function: admission, ownership, state transitions, buffering/backpressure, limits/timeouts, security checks, error propagation, cancellation, async completion, reuse/reclamation, and shutdown. Select references by responsibility: Nginx for native networking/event/request/security structure; Tomcat for Servlet/container/request lifecycle and Java-side handoff. Read adjacent callees/callers and tests where they establish the invariant; a symbol-name or architecture-diagram comparison is insufficient.

The review is bounded by relevance and must not turn into indiscriminate source browsing. Record the upstream paths/functions inspected, the concrete invariant or failure mode learned, whether it applies to UCRT64/Servlet 6.1, and why any attractive but inapplicable design was rejected. Cross-check candidate changes against Ckarta's existing contracts and current implementation; do not duplicate an existing subsystem merely because upstream uses a different abstraction.

Nginx/Tomcat advisories and inspected fixes may generate threat models and regression-test ideas. They do not establish that Ckarta is exposed, affected, or semantically equivalent. Every suspected Ckarta issue requires an independent source path, reachability, precondition, impact, and test analysis.

### 21.2 Java, JNI, and JVM implementation tracing

When a Java/JNI/JVM change depends on runtime behavior, inspect the exact OpenJDK update/tag and relevant HotSpot source used as the implementation baseline. Trace the full path from the JNI entry or Java call site through helper/runtime machinery and back, including relevant caller/callee relationships, VM state transitions, thread attachment/detachment, JNIEnv thread affinity, local/global/weak-reference creation and retirement, pending-exception propagation, native-buffer/direct-buffer ownership, GC interaction, and VM/executor shutdown. Inspect failure and teardown paths as well as the success path. Do not infer behavior solely from a public function name, Java wrapper, API summary, or a different JDK major/update.

Keep four claims separate: (1) normative behavior guaranteed by JLS/JVMS/JNI/Java API/Servlet specifications; (2) behavior observed in the pinned OpenJDK/HotSpot source; (3) behavior confirmed in the actual Windows JDK distribution/build; and (4) Ckarta's own contract and tests. A source tag is not proof that a vendor binary is byte-identical; record vendor/build differences or mark them UNKNOWN. HotSpot implementation details must not be promoted into portable Java/JNI guarantees. Source reading does not prove performance: performance claims require measurements on the actual supported UCRT64/JDK build.

### 21.3 Code reuse, licensing, and platform applicability

Do not copy upstream code without an architecture decision and license/copyright review. Before porting, copying, or deriving code, inspect license, copyright, dependencies, platform assumptions, security properties, and semantic differences. An Nginx/Linux event mechanism is not a Windows/Winsock contract; a Tomcat class is not automatically the required Ckarta Servlet architecture. `third_party` submodules are read-only by default.

## 22. Build profiles and artifact boundary

`docs/BUILD_SYSTEM.md` is the sole owner of build entry points, debug/release/clean profiles, compile-time instrumentation/test exclusion, UCRT64 toolchain, Windows JDK/JNI link/load, runtime dependency isolation, packaging, and build verification.

Debug/metrics/test code must be excluded from release at C preprocessing or Java source-generation/source-selection time, not merely by runtime flags or optimizer dead-code elimination. MSYS2 build tools must not become product runtime dependencies.
