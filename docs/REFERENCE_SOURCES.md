# Ckarta 參考原始碼與規範基線

本文件保存 Ckarta 需要固定版本、正式規格、官方 API、reference implementation 與研究來源的位置。它不是工作守則，也不是目前工程狀態；工作程序由 `WORKING_RULES` 定義，目前狀態由 `docs/WORK_STATE.md` 定義。

## 1. Scope and authority

This document owns verified external references: normative specifications, official platform/API documentation, pinned reference implementations, peer-reviewed research metadata, source paths and evidence boundaries. The repository's own canonical document ownership and task routing are defined only in [`DOCUMENT_MAP.md`](DOCUMENT_MAP.md); current implementation status is defined only in [`WORK_STATE.md`](WORK_STATE.md).

Select external authority by domain. A reference implementation or research result may inform a Ckarta design, but does not replace a normative specification or establish that Ckarta has equivalent behavior. Exact source revisions and the limits of each comparison are recorded with the relevant entry below.

## 2. C language and compiler baseline

### ISO C11

Ckarta portable C 的目前 language baseline 為 ISO C11。ISO/IEC 9899:2011 定義 C programming language 的 syntax、constraints、semantics、representation 與 implementation limits。

Official ISO record:
https://www.iso.org/standard/57853.html

Ckarta build system 目前明確使用 `-std=c11`，因此不得依 GCC default language dialect 漂移。

### C23 status

ISO/IEC 9899:2024（C23）已於 2024-10 發布為 ISO C 第 5 版；它是未來可評估的 language baseline，不是目前 Ckarta baseline。

Official ISO record:
https://www.iso.org/standard/82075.html

GCC 15 起 C compilation 的 default 從 `-std=gnu17` 改為 `-std=gnu23`，因此 compiler upgrade 更不能被用來隱式改變 Ckarta language standard。

GCC 15 release notes:
https://gcc.gnu.org/gcc-15/changes.html

GCC C dialect options:
https://gcc.gnu.org/onlinedocs/gcc/C-Dialect-Options.html

## 3. Java SE baseline

目前開發與 CI baseline 為 OpenJDK 21；Java source/VM semantics 以 Java SE 21 specification 為準。這是目前 verification baseline，不代表 Servlet 6.1 只能在 Java 21 執行。

Java SE 21 specifications:
https://docs.oracle.com/en/java/javase/21/docs/specs/

JLS 21:
https://docs.oracle.com/javase/specs/jls/se21/html/

JVMS 21:
https://docs.oracle.com/javase/specs/jvms/se21/html/

JNI Specification 21:
https://docs.oracle.com/en/java/javase/21/docs/specs/jni/

JNI types and Modified UTF-8 strings (including signed primitive mappings and U+0000 encoding):
https://docs.oracle.com/en/java/javase/21/docs/specs/jni/types.html

JNI design overview and functions (GlobalRef disposal, local-reference lifetime, NewStringUTF, direct-buffer NIO support, and pending exceptions):
https://docs.oracle.com/en/java/javase/21/docs/specs/jni/design.html
https://docs.oracle.com/en/java/javase/21/docs/specs/jni/functions.html

## 4. HTTP normative specifications

### RFC 9112 — HTTP/1.1

Authors/editors: R. Fielding, M. Nottingham, and J. Reschke. IETF Standards Track, June 2022.

Official RFC:
https://www.rfc-editor.org/rfc/rfc9112.html

Ckarta HTTP request-line, message parsing, connection management, field syntax, transfer coding and message framing must be checked against this specification. §§9.3–9.3.2 are also the normative basis for persistent-connection and pipelining response-order behavior; the project-specific framing and managed-owner lifecycle choices are recorded in `docs/HTTP_FRAMING_POLICY.md` and `docs/CONNECTION_OWNERSHIP.md`.

### RFC 9110 — HTTP Semantics

Authors/editors: R. Fielding, M. Nottingham, and J. Reschke. IETF Standards Track, June 2022.

Official RFC:
https://www.rfc-editor.org/rfc/rfc9110.html

Use for method semantics shared across HTTP versions, including CONNECT's requirement for a non-empty, valid destination port (Section 9.3.6).

## 5. Jakarta Servlet 6.1

Jakarta Servlet 6.1 是 Ckarta 的 compatibility target。官方頁面列出 Servlet 6.1 的 minimum Java SE version 為 17，並提供 specification、API、TCK 與 6.1.0 API artifact。

Official release/specification page:
https://jakarta.ee/specifications/servlet/6.1/

Specification PDF:
https://jakarta.ee/specifications/servlet/6.1/jakarta-servlet-spec-6.1.pdf

Javadocs:
https://jakarta.ee/specifications/servlet/6.1/apidocs/

Servlet 6.1 specification sections 12.1 and 13.8 (URL-pattern selection, security-constraint combination, uncovered HTTP methods and http-method-omission) are normative for the corresponding container behavior.

## 6. 固定 reference implementations

### Nginx

版本：1.30.4 stable

Git tag：`release-1.30.4`

commit：`017cf98dcce217946572a896f0992370475e189f`

repository：
https://github.com/nginx/nginx

官方版本資訊：
https://nginx.org/2026.html

研究用途：event architecture、connection ownership、buffering、nonblocking I/O、request-body handling 與 resource control。Nginx 不作 Servlet semantics authority。

### Apache Tomcat

版本：11.0.25

Git tag：`11.0.25`

commit：`cbe6e15ee81e2fc6232954292a80cca5d1e84009`

repository：
https://github.com/apache/tomcat

官方版本資訊：
https://tomcat.apache.org/tomcat-11.0-doc/

研究用途：Servlet implementation、lifecycle、request/response interaction 與 nonblocking Servlet behavior。Tomcat 不取代 Servlet specification 或 HTTP RFC。
### HTTP request authority parsing trace

Normative authority:
- RFC 9112 §§3.2.2–3.3: https://www.rfc-editor.org/rfc/rfc9112.html#section-3.2.2
- RFC 9110 §§4.2.1–4.2.4: https://www.rfc-editor.org/rfc/rfc9110.html#section-4.2.1

Pinned Nginx 1.30.4 (`017cf98dcce217946572a896f0992370475e189f`):
- `src/http/ngx_http_parse.c`, `ngx_http_parse_request_line()`: recognizes the URI scheme/authority during request-line parsing and records host/port spans for absolute-form.
- `src/http/ngx_http_request.c`, `ngx_http_process_request_line()` and `ngx_http_process_host()`: validates the request-line host and the single Host field. When the request-line parser has already populated the server host from absolute-form, Host processing does not overwrite it.
- Fixed source: https://github.com/nginx/nginx/blob/017cf98dcce217946572a896f0992370475e189f/src/http/ngx_http_parse.c and https://github.com/nginx/nginx/blob/017cf98dcce217946572a896f0992370475e189f/src/http/ngx_http_request.c

Pinned Tomcat 11.0.25 (`cbe6e15ee81e2fc6232954292a80cca5d1e84009`):
- `java/org/apache/coyote/http11/Http11InputBuffer.java`, `parseRequestLine()`: retains request-line URI bytes for later request preparation.
- `java/org/apache/coyote/http11/Http11Processor.java`, `prepareRequest()`: parses the Host field and, for an absolute URI, compares it with the request-line host (after handling userinfo); inconsistent values are rejected.
- Fixed source: https://github.com/apache/tomcat/blob/cbe6e15ee81e2fc6232954292a80cca5d1e84009/java/org/apache/coyote/http11/Http11InputBuffer.java and https://github.com/apache/tomcat/blob/cbe6e15ee81e2fc6232954292a80cca5d1e84009/java/org/apache/coyote/http11/Http11Processor.java

The implementations are comparison evidence, not normative authority. Ckarta follows RFC 9112 §3.2.2 for an origin server: the received Host field is still required and validated, but absolute-form authority comes from the request-target and a valid Host mismatch does not replace it or cause this parser to reject the request. Tomcat's comparison/rejection path is not copied. Ckarta also rejects userinfo in HTTP(S) target URIs as recommended by RFC 9110 §4.2.4. This parser slice extracts a raw borrowed authority span; it does not normalize it or bind it to TLS/SNI, virtual-host routing or production dispatch.

### HTTP framing, response semantics and lifecycle review

Normative HTTP requirements:
- RFC 9112 §6.3 defines response message-body length precedence, including the bodyless handling of responses to HEAD and statuses 1xx, 204 and 304: https://www.rfc-editor.org/rfc/rfc9112.html#section-6.3
- RFC 9110 §8.6 prohibits Content-Length on 1xx and 204, and permits it on 304 only when it equals the content length of the selected representation that would have been sent in a 200 response: https://www.rfc-editor.org/rfc/rfc9110.html#section-8.6
- RFC 9110 §15.3.6 requires a 205 response not to generate content; Ckarta explicitly delimits its empty 205 response with Content-Length zero: https://www.rfc-editor.org/rfc/rfc9110.html#section-15.3.6

Pinned Nginx 1.30.4 (`017cf98dcce217946572a896f0992370475e189f`):
- `src/http/ngx_http_request.c`, `ngx_http_process_connection()`: Connection tokens are parsed as connection-management state independently of request body framing.
- `src/http/ngx_http_parse.c`, `ngx_http_parse_chunked()`: incremental chunk framing and bounded trailer parsing.
- `src/http/ngx_http_header_filter_module.c`, `ngx_http_header_filter()`: 204 response handling clears Content-Length, while 304 remains header-only and can retain the eligible representation length.
- Fixed sources: https://github.com/nginx/nginx/blob/017cf98dcce217946572a896f0992370475e189f/src/http/ngx_http_request.c ; https://github.com/nginx/nginx/blob/017cf98dcce217946572a896f0992370475e189f/src/http/ngx_http_parse.c ; https://github.com/nginx/nginx/blob/017cf98dcce217946572a896f0992370475e189f/src/http/ngx_http_header_filter_module.c

Pinned Tomcat 11.0.25 (`cbe6e15ee81e2fc6232954292a80cca5d1e84009`):
- `java/org/apache/coyote/http11/filters/ChunkedInputFilter.java`: bounded trailer parsing and size accounting.
- `java/org/apache/coyote/http11/Http11Processor.java`, `prepareResponse()`: 204, 205 and 304 use a void output filter; 205 explicitly sets Content-Length zero; HEAD is handled separately.
- Fixed sources: https://github.com/apache/tomcat/blob/cbe6e15ee81e2fc6232954292a80cca5d1e84009/java/org/apache/coyote/http11/filters/ChunkedInputFilter.java ; https://github.com/apache/tomcat/blob/cbe6e15ee81e2fc6232954292a80cca5d1e84009/java/org/apache/coyote/http11/Http11Processor.java

These are comparison references, not normative authority. Ckarta follows RFC semantics and preserves its own bounded component/lifetime contracts; no upstream code was copied. The request parser, chunked decoder and response transaction remain separate from production request dispatch and connection reuse policy.

### Bounded HTTP request-input lifecycle review for the TLS ingress owner

Normative input/framing authority remains RFC 9112, especially §§6–7 and 9.3–9.3.2 for persistence and pipelining response order; the implementation review does not replace those requirements: https://www.rfc-editor.org/rfc/rfc9112.html

Pinned NGINX 1.30.4 (`017cf98dcce217946572a896f0992370475e189f`):
- `src/http/ngx_http_request.c`, `ngx_http_process_request_line()` and `ngx_http_process_request_headers()`: request parsing advances through explicit line/header states while the connection's input buffer remains the source of the current request.
- `src/http/ngx_http_request_body.c`, `ngx_http_read_client_request_body()`, `ngx_http_request_body_filter()`, `ngx_http_request_body_length_filter()` and `ngx_http_request_body_chunked_filter()`: preread bytes and subsequently read body bytes pass through request-body filters; content-length and chunked framing retain separate progress. `ngx_http_copy_pipelined_header()` preserves bytes already read beyond the current request body so they can become the next request's input.
- `src/http/ngx_http_request.c`, `ngx_http_process_request()`, `ngx_http_finalize_request()`, `ngx_http_set_keepalive()` and `ngx_http_keepalive_handler()`: request execution/finalization precedes connection reuse and the next request's keep-alive read state; these functions were reviewed as lifecycle context, not transplanted into Ckarta.
- Fixed sources: https://github.com/nginx/nginx/blob/017cf98dcce217946572a896f0992370475e189f/src/http/ngx_http_request.c ; https://github.com/nginx/nginx/blob/017cf98dcce217946572a896f0992370475e189f/src/http/ngx_http_request_body.c

Pinned Apache Tomcat 11.0.25 (`cbe6e15ee81e2fc6232954292a80cca5d1e84009`):
- `java/org/apache/coyote/http11/Http11InputBuffer.java`, `fill(boolean)`, `parseRequestLine()` and `parseHeaders()`: the input ByteBuffer retains partial request-line/header data across fills and header parsing stops at a request boundary rather than discarding subsequent bytes.
- The same class's `endRequest()` and `available()` account for unconsumed request-body bytes and pipelined bytes already present in the buffer; bytes beyond the current request remain available to the next request rather than being treated as a reason to read a new socket buffer.
- `Http11InputBuffer.nextRequest()` recycles the current request state while compacting any unconsumed bytes to the start of its ByteBuffer. `Http11Processor.service()` loops only while keep-alive and error/async/upgrade conditions permit; `dispatchEndRequest()` completes request cleanup and advances input/output buffers before arming the keep-alive timeout for the next request.
- Fixed source: https://github.com/apache/tomcat/blob/cbe6e15ee81e2fc6232954292a80cca5d1e84009/java/org/apache/coyote/http11/Http11InputBuffer.java

Design decision and applicability:
- Ckarta preserves the same necessary lifetime invariant using its own C API: one bounded 64 KiB staging buffer is the backing storage for `ck_http_input_t`; parser-consumed bytes are compacted only when the input layer reports them consumed; a BODY span stays borrowed until explicit acknowledgement; chunked framing consumption is included in that acknowledgement; and the remaining pipeline tail survives `next_request()`.
- The owner does not implement a second socket reader. TLS transport retains sole encrypted WSARecv/WSASend and completion-handler ownership; the protocol owner copies from its bounded decrypted-plaintext ring into staging and applies backpressure while a BODY span is borrowed. This is the Win32/IOCP-specific boundary, not NGINX's event-loop integration.
- NGINX's body-filter/pipeline split and Tomcat's buffer-retention rules are lifecycle patterns only. Ckarta does not copy either implementation, Tomcat's Java ByteBuffer model, or NGINX event APIs; RFC 9112 and Ckarta's explicit consumed/borrow/ack contracts remain authoritative.
- The managed response/pipeline scenario 18 confirms that Ckarta's `response_pending` state blocks `next_event_wait()` until the caller confirms `response_drained()`, after which the parser resets and consumes the preserved staging tail as the next request. It is an owner/parser sequencing test only; it does not exercise a production response writer or establish wire-level response ordering.
- This slice is native C only and does not change JNI, Java executor, Servlet, or HotSpot interactions. No OpenJDK source-path review was necessary under PROJECT_CONTRACTS.md §21.2.

### Bounded HTTP response-output and persistence review

Pinned NGINX 1.30.4 (`017cf98dcce217946572a896f0992370475e189f`):
- `src/http/ngx_http_header_filter_module.c`, `ngx_http_header_filter()`: constructs the protocol-owned status/header block and passes it into the HTTP output chain.
- `src/http/ngx_http_write_filter_module.c`, `ngx_http_write_filter()`: retains unsent chain buffers, accounts their remaining size, distinguishes flush/last-buffer conditions, and does not mark a response sent until the output chain reaches its terminal state.
- Fixed sources: https://github.com/nginx/nginx/blob/017cf98dcce217946572a896f0992370475e189f/src/http/ngx_http_header_filter_module.c ; https://github.com/nginx/nginx/blob/017cf98dcce217946572a896f0992370475e189f/src/http/ngx_http_write_filter_module.c

Pinned Apache Tomcat 11.0.25 (`cbe6e15ee81e2fc6232954292a80cca5d1e84009`):
- `java/org/apache/coyote/http11/Http11OutputBuffer.java`, `doWrite()`, `flush()`, `end()`, `commit()`, `writeHeaders()` and `nextRequest()`: response commit/header emission, body output and final output completion are distinct operations; output state is recycled only at the next-request boundary.
- `java/org/apache/coyote/http11/Http11Processor.java`, `service()` and `endRequest()`: request completion and output finalization precede input/output buffer reuse and the next keep-alive cycle; I/O errors prevent normal reuse.
- Fixed sources: https://github.com/apache/tomcat/blob/cbe6e15ee81e2fc6232954292a80cca5d1e84009/java/org/apache/coyote/http11/Http11OutputBuffer.java ; https://github.com/apache/tomcat/blob/cbe6e15ee81e2fc6232954292a80cca5d1e84009/java/org/apache/coyote/http11/Http11Processor.java

Applicability: these paths support keeping response serialization, TLS plaintext acceptance, local socket completion and parser/request reuse as separate lifecycle milestones. They do not supply a Ckarta TLS write contract. NGINX's chain writer and Tomcat's SocketWrapper/ByteBuffer abstractions are not copied. Ckarta now implements the transport-owned plaintext-write path and outbound ciphertext fence described below; the request-bound HTTP response adapter and managed ingress `response_drained()` handoff remain pending. No Java/JNI/JVM behavior is changed, so no OpenJDK/HotSpot trace is applicable.

### OpenJDK 21u / HotSpot

目前 CI 的 Windows JDK baseline 為 Temurin HotSpot 21.0.13；OpenJDK upstream source review 使用下列固定 tag 作為可核對的 21u source baseline：

- Tag: `jdk-21.0.13-ga`
- Tag object: `3f79fd21d201f60c64a7cbe02d6424f5d2bdf3af`
- Target commit: `ba94eace682733f66e623c089bcafcf4a1b8e39c`
- Tag date: 2026-10-20.
- Tag verification: unsigned; no signature verification is claimed.

Repository:
https://github.com/openjdk/jdk21u

Fixed source tree:
https://github.com/openjdk/jdk21u/tree/jdk-21.0.13-ga

Relevant HotSpot source entry points:
- JNI entry and invocation machinery: https://github.com/openjdk/jdk21u/blob/jdk-21.0.13-ga/src/hotspot/share/prims/jni.cpp
- Java call machinery: https://github.com/openjdk/jdk21u/blob/jdk-21.0.13-ga/src/hotspot/share/runtime/javaCalls.cpp
- JNI local/global/weak handle storage: https://github.com/openjdk/jdk21u/blob/jdk-21.0.13-ga/src/hotspot/share/runtime/jniHandles.cpp
- VM thread implementation: https://github.com/openjdk/jdk21u/blob/jdk-21.0.13-ga/src/hotspot/share/runtime/thread.cpp
- JavaThread declarations: https://github.com/openjdk/jdk21u/blob/jdk-21.0.13-ga/src/hotspot/share/runtime/thread.hpp

Pinned blobs at the tag:
- `jni.cpp`: `86fb64429614808f863be242bdb341d5fa22ff19`
- `javaCalls.cpp`: `0ae0d4540e417e92f803eb43671e91cde24ea4fc`
- `jniHandles.cpp`: `a74b56063dceafd54548f551b5c9c78907d7f485`
- `thread.cpp`: `b0c43d146245beda59127c1c849019c97b37b31d`
- `thread.hpp`: `fabeb218ea8fd91f7c3e7213d98783521d07a7f8`

This upstream tag is a source-review baseline, not proof that the Temurin binary used by CI is byte-identical or has no vendor patches. The vendor build string and actual behavior must be recorded separately. The tag object is unsigned; do not claim a verified signature.

Research use: trace JNI dispatch, HotSpot call machinery, references, exceptions, attach/detach, direct buffers, GC-visible handles, native memory ownership, and VM teardown. Normative behavior remains defined by the Java SE/JNI specifications linked above; source observations do not establish portable API guarantees or benchmark results. See `docs/OPENJDK_21U_SOURCE_AUDIT.md` for the checked implementation trace and update comparison.

### Apache HTTP Server

版本：2.4.68

tag：`2.4.68`

tagged commit：`736bb657405eb73fd68a64772c3a908807bdb887`

repository：
https://github.com/apache/httpd

官方版本資訊：
https://httpd.apache.org/download

Apache httpd 2.4.68 目前作為外部固定研究來源，不加入 `third_party` submodule。

## 7. Java Servlet API dependency

Jakarta Servlet API：6.1.0
Maven coordinates：`jakarta.servlet:jakarta.servlet-api:6.1.0`

來源：
https://jakarta.ee/specifications/servlet/6.1/
https://central.sonatype.com/artifact/jakarta.servlet/jakarta.servlet-api/6.1.0

Ckarta 目前只使用 API artifact 作為 compile/test boundary，不把它視為 Servlet implementation。版本固定與 checksum verification 由 build system 管理；下載失敗不得以未驗證 artifact 替代。

## 8. Linux io_uring

Official API / UAPI references：
https://man7.org/linux/man-pages/man7/io_uring.7.html
https://man7.org/linux/man-pages/man2/io_uring_setup.2.html
https://man7.org/linux/man-pages/man2/io_uring_enter.2.html
https://kernel.org/doc/html/latest/userspace-api/io_uring.html

Kernel release lifecycle：
https://www.kernel.org/releases.html

Ckarta io_uring research follows runtime capability probing rather than kernel-version-only feature assumptions.

Academic sources：

Matthias Jasny, Muhammad El-Hindi, Tobias Ziegler, Viktor Leis, Carsten Binnig, "High-Performance DBMSs with io_uring: When and How to use it", Proceedings of the VLDB Endowment 19(9), 2317–2330 (2026), DOI 10.14778/3819518.3819553.
https://doi.org/10.14778/3819518.3819553

Constantin Pestka, Marcus Paradies, Matthias Pohl, "Asynchronous I/O -- With Great Power Comes Great Responsibility", arXiv:2411.16254 (preprint).
https://arxiv.org/abs/2411.16254

io_uring academic evidence is architecture/performance context only; Ckarta performance claims require Ckarta-versioned benchmark evidence.

## 9. Event-driven concurrency evidence

Matt Welsh, David Culler, Eric Brewer, "SEDA: An Architecture for Well-Conditioned, Scalable Internet Services", ACM SIGOPS Operating Systems Review 35(5), 230–243 (2001), DOI 10.1145/502059.502057.
https://doi.org/10.1145/502059.502057

SEDA is research evidence for explicit stage boundaries, queues and overload management; Ckarta does not claim to be a SEDA implementation.

Nickolai Zeldovich, Alexander Yip, Frank Dabek, Robert T. Morris, David Mazières, Frans Kaashoek, "Multiprocessor Support for Event-Driven Programs", USENIX Annual Technical Conference (2003), pp. 239–252.
https://www.usenix.org/conference/2003-usenix-annual-technical-conference/multiprocessor-support-event-driven-programs

## 10. Research and reproducibility policy

Research、benchmark 與 compatibility evidence 應記錄至少：

- Ckarta commit
- fixed upstream/reference commits
- compiler exact version
- JDK exact version
- OS / architecture
- kernel exact release
- build flags
- relevant configuration

不得使用未固定 upstream branch 作為正式 benchmark 基線。引用 upstream source 必須指出用途與 revision，不得以一行相似程式碼直接推導 semantic equivalence。

## 11. Third-party source modification

`third_party/nginx` 與 `third_party/tomcat` 預設唯讀。若日後確實需要 patch upstream source，必須記錄原因、upstream revision、可重現 patch、license/copyright impact 與驗證測試。

Ckarta 不因使用 submodule 而取得修改或重新授權第三方程式碼的額外權利；任何移植、複製或衍生程式碼都必須再次檢查適用 license 與 copyright notices。

## 12. Security and platform evidence

### UCRT64 OpenSSL package and runtime DLL names

MSYS2, UCRT64 package page, `mingw-w64-ucrt-x86_64-openssl` (package metadata and file list checked 2026-12-30; page reported package version 4.1.1-3):

https://packages.msys2.org/packages/mingw-w64-ucrt-x86_64-openssl?repo=ucrt64

The UCRT64 file list includes `/ucrt64/bin/libcrypto-4-x64.dll` and `/ucrt64/bin/libssl-4-x64.dll`; package metadata also declares `mingw-w64-ucrt-x86_64-ca-certificates` as a dependency. These are the currently selected shared runtime DLL names for Ckarta's UCRT64 OpenSSL linkage. The CA bundle remains separate runtime data: copying the two DLLs does not deploy it. Recheck the package file list when updating the OpenSSL package/ABI; a renamed DLL must not silently fall back to another path.

### OpenSSL nonblocking server sessions and BIO pairs

The TLS component follows the OpenSSL 4.1 public API contract; the package-specific UCRT64 DLL/import-library names are recorded above. These API documents are normative references for the calls used by the component:

- OpenSSL 4.1, `BIO_s_bio(3)`, `BIO_new_bio_pair()`, finite BIO-pair capacity, the two endpoints and shutdown of the application-side write end:
  https://docs.openssl.org/4.1/man3/BIO_s_bio/
- OpenSSL 4.1, `SSL_do_handshake(3)`, nonblocking handshake and retry after the transport BIO becomes ready:
  https://docs.openssl.org/4.1/man3/SSL_do_handshake/
- OpenSSL 4.1, `SSL_get_error(3)`, classification of WANT_READ/WANT_WRITE and the requirement to call it immediately after the SSL I/O result on the same thread:
  https://docs.openssl.org/4.1/man3/SSL_get_error/
- OpenSSL 4.1, `SSL_shutdown(3)`, the two-way close_notify exchange; return value zero means shutdown is still in progress and is not an input to `SSL_get_error()`:
  https://docs.openssl.org/4.1/man3/SSL_shutdown/
- OpenSSL 4.1, `SSL_CTX_use_certificate(3)`, certificate-chain/private-key loading and pair matching:
  https://docs.openssl.org/4.1/man3/SSL_CTX_use_certificate/
- OpenSSL 4.1, `SSL_CTX_set_alpn_select_cb(3)`, server ALPN callback result handling:
  https://docs.openssl.org/4.1/man3/SSL_CTX_set_alpn_select_cb/

### OpenSSL local server-certificate purpose validation

- OpenSSL 4.1, `X509_check_purpose(3)`: https://docs.openssl.org/4.1/man3/X509_check_purpose/ . `X509_check_purpose(x, X509_PURPOSE_SSL_SERVER, 0)` checks the leaf for the TLS server purpose; for a non-CA check it returns 1 when permitted, 0 when not permitted, and -1 on error. OpenSSL documents that these checks account for `keyUsage`, `extendedKeyUsage` and `basicConstraints`.
- OpenSSL 4.1, `SSL_CTX_new(3)` / `TLS_server_method()`: https://docs.openssl.org/4.1/man3/SSL_CTX_new/ . The default peer-path purpose is `X509_PURPOSE_SSL_CLIENT` on the TLS server side and `X509_PURPOSE_SSL_SERVER` on the TLS client side. That default applies to the *peer certificate path* and is distinct from checking the local server leaf loaded into Ckarta's `SSL_CTX`.
- Nginx 1.30.4, pinned commit `017cf98dcce217946572a896f0992370475e189f`: `src/event/ngx_event_openssl.c`, `ngx_ssl_certificate()`, loads and retains the configured leaf/chain in the context; `ngx_ssl_client_certificate()` separately configures the client trust store and verification depth. `src/http/modules/ngx_http_ssl_module.c` keeps `ssl_verify_client` and `ssl_verify_depth` as separate directives and wires client-certificate verification. No `X509_check_purpose()` call was found in the inspected `ngx_event_openssl.c`; this bounded observation is not a claim about all Nginx/OpenSSL code paths. Sources: https://github.com/nginx/nginx/blob/017cf98dcce217946572a896f0992370475e189f/src/event/ngx_event_openssl.c#L475-L580 and https://github.com/nginx/nginx/blob/017cf98dcce217946572a896f0992370475e189f/src/http/modules/ngx_http_ssl_module.c#L850-L885.
- Apache Tomcat 11.0.25, pinned commit `cbe6e15ee81e2fc6232954292a80cca5d1e84009`: `OpenSSLContext.addCertificate()` installs the local certificate, key and chain; `OpenSSLContext.init()` separately maps client-verification mode/depth through `SSLContext.setVerify()`; `SSLHostConfig` stores those client-verification settings independently. No local-leaf `X509_check_purpose()` check was found in the inspected `OpenSSLContext.java`; this is limited to that source path. Sources: https://github.com/apache/tomcat/blob/cbe6e15ee81e2fc6232954292a80cca5d1e84009/java/org/apache/tomcat/util/net/openssl/OpenSSLContext.java#L375-L415 and https://github.com/apache/tomcat/blob/cbe6e15ee81e2fc6232954292a80cca5d1e84009/java/org/apache/tomcat/util/net/openssl/OpenSSLContext.java#L519-L575.
- Ckarta applies the explicit OpenSSL purpose API to its local server leaf after key-pair matching and before accepting the context. A test-only client certificate whose EKU permits client authentication but not server authentication is the negative fixture; the existing local server certificate remains the positive fixture. No Nginx/Tomcat code was copied. This check does not define SAN/hostname policy or close the separate SNI/HTTP-authority integration gate.

### Bounded upstream TLS implementation review

The implementation review was restricted to relevant lifecycle and nonblocking paths; it did not port source code or infer semantic equivalence.

For the startup credential slice, the inspected Nginx `ngx_http_ssl_module.c` configures the server certificate/key separately from client-certificate verification, trusted certificates, CRLs and OCSP. Its `ngx_ssl_certificate()` path in `ngx_event_openssl.c` installs the leaf/chain and key into the SSL context, preserves certificate ownership until context cleanup, and has explicit error cleanup for failed chain/key operations. Tomcat 11.0.25's `OpenSSLContext.init()` likewise adds server certificate material before separately configuring client certificate verification and trust managers/CA files; `addCertificate()` loads key, chain and revocation material through distinct settings. Adopted: keep server chain/key references separate from peer-trust/mTLS directives, prepare the context before runtime admission, and let the SSL_CTX own parsed material. Rejected: treating local server certificate loading as peer authentication, or copying Nginx's cache/config-cycle ownership framework or Tomcat's Java object graph into Ckarta.

- Nginx 1.30.4, pinned commit `017cf98dcce217946572a896f0992370475e189f`, `src/event/ngx_event_openssl.c`: `ngx_ssl_handshake()` and receive-side handling classify `SSL_do_handshake()` results and map WANT_READ/WANT_WRITE to event readiness. `src/http/modules/ngx_http_ssl_module.c` owns TLS directive/configuration merge behavior, including certificate and key directives.
  https://github.com/nginx/nginx/blob/017cf98dcce217946572a896f0992370475e189f/src/event/ngx_event_openssl.c
  https://github.com/nginx/nginx/blob/017cf98dcce217946572a896f0992370475e189f/src/http/modules/ngx_http_ssl_module.c
- Apache Tomcat 11.0.25, pinned commit `cbe6e15ee81e2fc6232954292a80cca5d1e84009`, `OpenSSLContext.java`, `OpenSSLEngine.java`, `SSLHostConfigCertificate.java` and `AbstractEndpoint.java`: context/certificate construction, encrypted/plaintext separation and endpoint lifecycle.
  https://github.com/apache/tomcat/blob/cbe6e15ee81e2fc6232954292a80cca5d1e84009/java/org/apache/tomcat/util/net/openssl/OpenSSLContext.java
  https://github.com/apache/tomcat/blob/cbe6e15ee81e2fc6232954292a80cca5d1e84009/java/org/apache/tomcat/util/net/openssl/OpenSSLEngine.java
  https://github.com/apache/tomcat/blob/cbe6e15ee81e2fc6232954292a80cca5d1e84009/java/org/apache/tomcat/util/net/SSLHostConfigCertificate.java
  https://github.com/apache/tomcat/blob/cbe6e15ee81e2fc6232954292a80cca5d1e84009/java/org/apache/tomcat/util/net/AbstractEndpoint.java

### NGINX TLS security-advisory regression prompts

NGINX, *nginx security advisories*, accessed 2026-12-31:
https://nginx.org/en/security_advisories.html

The official index lists:

- CVE-2026-141128, “Segmentation fault in TLS 1.3 keepalive connections”: future regression prompt for any production keepalive/TLS lifecycle integration. This is not a Ckarta vulnerability finding.
- CVE-2026-132779, “Excessive CPU usage in TLS 1.3 with ssl_early_data”: vulnerable 1.21.4–1.31.9; not vulnerable 1.30.8+ and 1.31.10+.
- CVE-2026-120967, “SNI bypass when using client certificate validation in stream”: vulnerable 1.25.5–1.31.8; not vulnerable 1.30.7+ and 1.31.9+.

The pinned Nginx 1.30.4 reference is within the listed affected ranges for CVE-2026-132779 and CVE-2026-120967. This is a limitation of that reference revision, not a Ckarta vulnerability finding. Ckarta sets maximum TLS early data to zero, disables session tickets and turns the session cache off; it now also supports required client-certificate chain verification in the standalone TLS session engine. These facts do not establish exposure to either advisory: Ckarta has no production listener using this path and no SNI-driven virtual-host/certificate selection or SNI-specific client-auth policy. The separate CVE-2026-141128 entry remains a lifecycle regression prompt; this slice does not implement TLS keepalive. The regression in `tests/tls/ck_tls_engine_test.c` asserts that context-level and per-connection maximum early-data values remain zero, TLS session tickets remain disabled and the session cache remains off (`CKARTA_TLS_EARLY_DATA_DISABLED_OK`). This pins the configured no-0-RTT boundary; it does not claim to exercise an external TLS 1.3 PSK/0-RTT exchange. The SNI advisory remains a future production-integration prompt: before SNI virtual-host selection and mTLS policy are combined, test absent/unknown SNI, bind the selected certificate and client-auth policy to the same virtual host, and bind that identity to the effective HTTP Host/authority. The linked F5 advisory detail page for CVE-2026-120967 did not render during this review; the affected/fixed ranges above are taken only from the NGINX official advisory index.

Igor Sysoev (written by), Brian Mercer (edited by), *Configuring HTTPS servers*, NGINX documentation, accessed 2026-12-31:
https://nginx.org/en/docs/http/configuring_https_servers.html

The NGINX documentation describes the no-SNI case where the default server's SSL configuration is used to establish the connection and HTTP virtual-server selection may occur later. This is a concrete design warning for Ckarta's future SNI/client-certificate/HTTP authority binding. It is not a normative Windows, TLS or Servlet contract; those remain governed by the applicable specifications and Ckarta's security policy.

### Bounded upstream review for TLS 1.3 early-data policy

- Nginx 1.30.4, pinned commit `017cf98dcce217946572a896f0992370475e189f`: `src/http/modules/ngx_http_ssl_module.c` merges `ssl_early_data` with a default of `0` and invokes `ngx_ssl_early_data()` from the merged server configuration. `src/event/ngx_event_openssl.c` returns without enabling early data when the directive is off, and calls `SSL_CTX_set_max_early_data()` only on the enabled path. Relevant pinned source:
  - https://github.com/nginx/nginx/blob/017cf98dcce217946572a896f0992370475e189f/src/http/modules/ngx_http_ssl_module.c#L686-L698
  - https://github.com/nginx/nginx/blob/017cf98dcce217946572a896f0992370475e189f/src/http/modules/ngx_http_ssl_module.c#L952-L958
  - https://github.com/nginx/nginx/blob/017cf98dcce217946572a896f0992370475e189f/src/event/ngx_event_openssl.c#L1845-L1865
- Tomcat 11.0.25, pinned commit `cbe6e15ee81e2fc6232954292a80cca5d1e84009`: the inspected `OpenSSLContext.init()` path configures session-ticket behavior and client-certificate verification; `addCertificate()` loads server certificate/key/chain material. No early-data enablement call was found in these inspected paths. This bounded observation is not a claim about every TLS provider or every Tomcat code path:
  - https://github.com/apache/tomcat/blob/cbe6e15ee81e2fc6232954292a80cca5d1e84009/java/org/apache/tomcat/util/net/openssl/OpenSSLContext.java#L358-L389
  - https://github.com/apache/tomcat/blob/cbe6e15ee81e2fc6232954292a80cca5d1e84009/java/org/apache/tomcat/util/net/openssl/OpenSSLContext.java#L519-L545
- OpenSSL 4.1 documents `SSL_CTX_get_max_early_data()` and `SSL_get_max_early_data()` as the accessors for the configured maximum early-data allowance; nonzero server configuration permits early-data bytes. Ckarta deliberately pins both values to zero and does not call `SSL_read_early_data()`. Source: https://docs.openssl.org/4.1/man3/SSL_read_early_data/
- Adopted: keep the feature disabled and assert the context and connection settings; rejected: adding an early-data opt-in because Ckarta has no replay-safe request admission, resumption lifecycle or idempotency contract. No upstream code was copied.

### Composite protocol state machines

Benjamin Beurdouche, Karthikeyan Bhargavan, Antoine Delignat-Lavaud, Cédric Fournet, Markulf Kohlweiss, Alfredo Pironti, Pierre-Yves Strub, and Jean Karim Zinzindohoué, “A Messy State of the Union: Taming the Composite State Machines of TLS,” *2015 IEEE Symposium on Security and Privacy*, pp. 535–552, IEEE, 2015. DOI: 10.1109/SP.2015.39.

- IEEE conference paper/PDF: https://www.ieee-security.org/TC/SP2015/papers-archived/6949a535.pdf
- IEEE 2015 program listing the paper and its authors: https://www.ieee-security.org/TC/SP2015/program.html
- University of Edinburgh Research Explorer publication record: https://www.research.ed.ac.uk/en/publications/a-messy-state-of-the-union-taming-the-composite-state-machines-of-2/
- DOI: https://doi.org/10.1109/SP.2015.39

The paper is published in the IEEE Symposium on Security and Privacy 2015 proceedings. Its direct subject is TLS: combinations of versions, extensions, authentication modes and key exchanges can prescribe distinct message sequences, and incorrect composition of component state machines can create protocol-state bugs. The Ckarta rule applies that general composition discipline to other compound protocols as an engineering requirement; it does not claim that this paper tested SCTP or HTTP/2.

### C11 and UCRT signal-handler constraints

- ISO/IEC 9899:2011 committee draft N1570, section 7.14.1.1, “The signal function” (Committee Draft, 12 April 2011; use as an inspectable C11 draft, not as a substitute for the final ISO publication): https://www.open-std.org/jtc1/sc22/wg14/www/docs/n1570.pdf
- Microsoft Learn, signal, UCRT/CRT handler restrictions: https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/signal?view=msvc-180

The C11 draft limits which objects and library functions an asynchronously invoked C signal handler may access or call; it also defines `sig_atomic_t`. Microsoft documents additional UCRT-specific restrictions: a handler may run while a run-time operation is incomplete; low-level/stdio I/O, heap routines, and functions that generate system calls are prohibited. Microsoft also notes that a Win32 CTRL+C path creates a separate thread and is not the same as a POSIX single-thread signal model. Ckarta's stricter handler policy is owned by docs/rules/PROJECT_CONTRACTS.md §7.3.

### OpenSSL peer-certificate verification and reference-identity APIs

- OpenSSL 4.1, `SSL_CTX_set_verify(3)`: verification modes, client/server behavior, callback return semantics, and the default `SSL_VERIFY_NONE`: https://docs.openssl.org/4.1/man3/SSL_CTX_set_verify/
- OpenSSL 4.1, `SSL_get_verify_result(3)`: result inspection and the warning that `X509_V_OK` does not prove a certificate was presented or that the peer was authenticated: https://docs.openssl.org/4.1/man3/SSL_get_verify_result/
- OpenSSL 4.1, `SSL_set1_host(3)` reference page: current DNS/IP peer-name verification APIs and return values: https://docs.openssl.org/4.1/man3/SSL_set1_host/

For OpenSSL 4.1, `SSL_set1_dnsname()` and `SSL_set1_ipaddr()` are the preferred DNS/IP reference-identity functions; `SSL_set1_host()` and `SSL_add1_host()` are deprecated since OpenSSL 4.0. SNI is a distinct routing input and does not replace certificate reference-identity verification. Check the return value from name configuration, then inspect the peer-verification result and credential presence according to the authentication policy.

### Windows PE DLL loading

Microsoft, *Dynamic-link library search order*:

https://learn.microsoft.com/en-us/windows/win32/dlls/dynamic-link-library-search-order

The documented Windows desktop DLL search order includes the application directory. Ckarta's requirement to copy imported OpenSSL DLLs beside each executable is an explicit application-local deployment policy, not a claim that PE format requires a particular filesystem directory.

Microsoft, *Dynamic-Link Library Security*:

https://learn.microsoft.com/en-us/windows/win32/dlls/dynamic-link-library-security

Use the documented loader search and security rules when choosing DLL-loading flags and deployment directories. Do not add the UCRT64 toolchain directory to the production search path to make an incomplete package run.

### JNI local-reference lifetime

Oracle, *Java Native Interface Specification*, Java SE 21, Design Overview and JNI Functions:
https://docs.oracle.com/en/java/javase/21/docs/specs/jni/design.html
https://docs.oracle.com/en/java/javase/21/docs/specs/jni/functions.html

Use these JDK-versioned specifications for local-reference validity, explicit DeleteLocalRef, local-reference pressure in long-running native calls, and pending exception handling. Android ART implementation limits are not assumed to apply to Windows HotSpot.

### Servlet security-constraint semantics

Jakarta Servlet Team, *Jakarta Servlet Specification*, Version 6.1, especially §§12.1, 13.8.1, 13.8.3 and 13.8.4:
https://jakarta.ee/specifications/servlet/6.1/jakarta-servlet-spec-6.1.html

This is the authority for URL-pattern selection, combining security constraints, HTTP method omissions and uncovered-method behavior. The deployment configuration semantics must not be inferred from a Tomcat/Jetty implementation bug or simplified in C/JNI.

### Security advisories used as regression-test prompts

Apache Tomcat Project, Tomcat 11 security advisories, CVE-2026-24880 (invalid chunk-extension request smuggling):
https://tomcat.apache.org/security-11.html

Apache Tomcat Project, Tomcat 9 security advisories, CVE-2026-24733 (HTTP/0.9 method restriction and security-constraint bypass):
https://tomcat.apache.org/security-9.html

Debian Security Tracker, CVE-2026-18661 (Jetty Servlet security-constraint URL-pattern merging):
https://security-tracker.debian.org/tracker/CVE-2026-18661

Apache Tomcat Project, Tomcat 10 security advisories, CVE-2025-66614 (SNI/Host virtual-host identity mismatch and client-certificate authentication):
https://tomcat.apache.org/security-10.html

These advisories identify classes of defects to test for. They are not evidence that Ckarta contains the same defects.

### Windows PE hardening

Microsoft, *PE Format*, Optional Header / DllCharacteristics:
https://learn.microsoft.com/en-us/windows/win32/debug/pe-format

GNU Binutils Project, *The GNU Linker (LD), Options Specific to PE Targets*:
https://sourceware.org/binutils/docs/ld/Options.html

Use PE DllCharacteristics and the PE-target linker options for Windows ASLR/high-entropy VA and NX compatibility. ELF terminology such as PIE and Full RELRO is not to be copied into the Windows PE contract.

### Winsock stream close and completion semantics

Microsoft, *WSARecv function (winsock2.h)*:
https://learn.microsoft.com/en-us/windows/win32/api/winsock2/nf-winsock2-wsarecv

Microsoft, *closesocket function (winsock.h)*:
https://learn.microsoft.com/en-us/windows/win32/api/winsock/nf-winsock-closesocket

Microsoft, *GetQueuedCompletionStatus function (ioapiset.h):*
https://learn.microsoft.com/en-us/windows/win32/api/ioapiset/nf-ioapiset-getqueuedcompletionstatus

Microsoft, *WaitForSingleObject function (synchapi.h):*
https://learn.microsoft.com/en-us/windows/win32/api/synchapi/nf-synchapi-waitforsingleobject

Microsoft, *System Error Codes (0-499)*, `ERROR_NETNAME_DELETED` (64):
https://learn.microsoft.com/en-us/windows/win32/debug/system-error-codes--0-499-

Use these official contracts to distinguish Winsock's remote-reset semantic (`WSAECONNRESET`), the Win32 status returned by `GetQueuedCompletionStatus` for a failed I/O completion, and local closesocket cancellation. The current Windows runner observed `ERROR_NETNAME_DELETED` (64) for the abortive peer-reset loopback; Microsoft's system error table lists the exact message “The specified network name is no longer available.”（「指定的網路名稱已無法使用。」）This is an observed IOCP status for this scenario, not a universal mapping from `WSAECONNRESET`. The connection-owner result separately records whether Ckarta's local owner successfully closed its socket; raw completion status must be preserved.

The WAIT_FAILED return from WaitForSingleObject is a failure result; Microsoft specifies that extended error information is retrieved with GetLastError. Ckarta's join-failure test passes an invalid thread handle to exercise this branch and verifies the saved Win32 error and retained storage. This is a deterministic API-failure test, not a simulation of thread scheduling failure.

### Windows sanitizer toolchain limitation

MSYS2 MINGW-packages, Issue #3163, *AddressSanitizer does not appear to be available for mingw-w64-x86_64-gcc*:
https://github.com/msys2/MINGW-packages/issues/3163

This is issue-tracker evidence, not a normative compiler guarantee. It motivated keeping the primary UCRT64 GCC product profile unchanged and validating Clang/LLVM in a separate Windows profile.

**MSYS2 CLANG64 profile** (exact package versions observed in Windows workflow #1434 on 2027-01-01):

- MSYS2, *Environments*: https://www.msys2.org/docs/environments/ . CLANG64 uses LLVM/Clang with UCRT; UCRT64 uses GCC with UCRT.
- `mingw-w64-clang-x86_64-clang` 23.1.8-2: https://packages.msys2.org/packages/mingw-w64-clang-x86_64-clang?repo=clang64
- `mingw-w64-clang-x86_64-compiler-rt` 23.1.8-2 (ASan and UBSan runtime files): https://packages.msys2.org/packages/mingw-w64-clang-x86_64-compiler-rt?repo=clang64
- `mingw-w64-clang-x86_64-lld` 23.1.8-2: https://packages.msys2.org/packages/mingw-w64-clang-x86_64-lld?repo=clang64
- `mingw-w64-clang-x86_64-openssl` 4.1.1-3: https://packages.msys2.org/packages/mingw-w64-clang-x86_64-openssl?repo=clang64

**LLVM sanitizer contracts**:

- Clang, *AddressSanitizer*: https://clang.llvm.org/docs/AddressSanitizer.html . The Windows gate uses the documented Clang instrumentation/link model and frame-pointer-friendly diagnostic build. Leak detection is disabled; the documented LeakSanitizer platform support does not include Windows.
- Clang, *UndefinedBehaviorSanitizer*: https://clang.llvm.org/docs/UndefinedBehaviorSanitizer.html . The gate uses `-fsanitize=undefined`, `-fno-sanitize-recover=undefined`, debug information and runtime stack traces.
- Clang, *ThreadSanitizer*: https://clang.llvm.org/docs/ThreadSanitizer.html . Its supported-platform list does not include Windows; this project therefore does not claim a Windows TSan gate.

The exact CI profile instruments 23 native C test executables only. It does not instrument the product executable, Java/JNI integration, HotSpot/JVM, OpenSSL or Windows system DLLs. See `BUILD_SYSTEM.md` for build flags and scope, and `WORK_STATE.md` / `WORK_LOG.md` for exact-head verification and failure history.

### Threaded-server concurrency and request-lifetime evidence

**Vendor security advisories and inspected fixes**

- Apache HTTP Server Project, *Apache HTTP Server 2.4 vulnerabilities*, CVE-2019-0217. The advisory describes a race in `mod_auth_digest` in threaded-server configurations that could let a user with valid credentials authenticate as another username and bypass configured access control. It lists affected 2.4.38 and earlier releases and identifies 2.4.39 as the fixing release. The advisory does not disclose enough implementation detail to identify a particular shared field or exact interleaving; do not infer one. Discovered by Simon Kappel. https://httpd.apache.org/security/vulnerabilities_24.html

- Apache Tomcat Project, *Apache Tomcat 11 vulnerabilities*, CVE-2024-50379. On a case-insensitive file system with the Default Servlet write-enabled, concurrent reads and uploads of the same path could bypass case-sensitivity checks and cause an uploaded file to be treated as JSP. Affects Tomcat 11.0.0-M1 through 11.0.1; fixed in 11.0.2. https://tomcat.apache.org/security-11.html

- Mark Thomas, Apache Tomcat commit `cc7a98b57c6dc1df21979fcff94a36e068f4456c`, *Fix inconsistent resource metadata with current GET and PUT/DELETE* (1 November 2024). The inspected fix adds per-resource read/write locks keyed by normalized resource path; resource metadata construction and the write operation are protected for the relevant path. https://github.com/apache/tomcat/commit/cc7a98b57c6dc1df21979fcff94a36e068f4456c

- Apache Tomcat Project, *Apache Tomcat 11 vulnerabilities*, CVE-2024-56337. The advisory states that the previous CVE-2024-50379 mitigation was incomplete for the affected Tomcat releases and explains the Java-version-specific canonical-path-cache condition. It lists Tomcat 11.0.0-M1 through 11.0.1; Java 21 and later do not require the additional property because the problematic cache was removed. https://tomcat.apache.org/security-11.html

- Apache Tomcat Project, *Apache Tomcat 11 vulnerabilities*, CVE-2024-52317. Incorrect recycling of HTTP/2 request/response objects could cause requests or responses to be mixed between users. The advisory lists 11.0.0-M23 through M26 as affected and the fix in 11.0.0. https://tomcat.apache.org/security-11.html

- Mark Thomas, Apache Tomcat commit `9e840ccacb40881c03a03b1e0746bfba7369b3bd`, *Split Stream.recycle() into replace() and recycle()* (1 October 2024). The inspected fix separates stream replacement from request/response recycling, guards recycling against duplicate calls, and defers recycling until the StreamProcessor has completed the stream. https://github.com/apache/tomcat/commit/9e840ccacb40881c03a03b1e0746bfba7369b3bd

**Peer-reviewed research**

- Shan Lu, Soyeon Park, Eunsoo Seo, and Yuanyuan Zhou, “Learning from Mistakes — A Comprehensive Study on Real World Concurrency Bug Characteristics,” ASPLOS 2008, ACM. The study examined 105 real-world concurrency bugs from MySQL, Apache, Mozilla, and OpenOffice. In that sample, about one third of the non-deadlock bugs violated intended operation ordering; 34% involved multiple variables; about 92% could be triggered by controlling the order of no more than four memory accesses; and about 73% were not fixed simply by adding or changing locks. These are findings about that study's sample, not universal prevalence estimates. https://www.microsoft.com/en-us/research/publication/learning-from-mistakes-a-comprehensive-study-on-real-world-concurrency-bug-characteristics/

- Zhengyi Qiu, Shudi Shao, Qi Zhao, Hassan Ali Khan, Xinning Hui, and Guoliang Jin, “A Deep Study of the Effects and Fixes of Server-Side Request Races in Web Applications,” MSR 2022 Technical Papers, ACM, DOI 10.1145/3524842.3528463. The peer-reviewed study examines races between concurrent requests in server-side web applications. https://conf.researchr.org/details/msr-2022/msr-2022-technical-papers/39/A-Deep-Study-of-the-Effects-and-Fixes-of-Server-Side-Request-Race-in-Web-Application

- Oscar Llorente-Vazquez, Igor Santos-Grueiro, and Pablo Garcia Bringas, “When Memory Corruption Met Concurrency: Vulnerabilities in Concurrent Programs,” *IEEE Access*, vol. 11, pp. 44725–44740, published 3 May 2023, DOI 10.1109/ACCESS.2023.3272833. This peer-reviewed survey examines concurrency memory-corruption vulnerabilities, their exploitation, and detection. https://doi.org/10.1109/ACCESS.2023.3272833

**Applicability boundary**

These advisories concern specific server products and affected versions; they are not evidence that Ckarta has the same defects. The project's Tomcat reference is 11.0.25 and its Java baseline is 21, both beyond the cited Tomcat affected versions. Ckarta does not currently implement HTTP/2. Their value here is as threat models and regression-test prompts: request identity isolation, atomic check/use of shared resources, and deferred exactly-once object reclamation.


### OpenSSL local server-certificate validity check

OpenSSL Project Authors, *X509_check_certificate_times - OpenSSL Documentation*, OpenSSL 4.1:

https://docs.openssl.org/4.1/man3/X509_check_certificate_times/

`X509_check_certificate_times()` checks a certificate's `notBefore` and `notAfter` fields against the current system time unless an explicit verification time is supplied through `X509_VERIFY_PARAM`. Its error output distinguishes malformed time fields, a not-yet-valid certificate, and an expired certificate. The API was added in OpenSSL 4.0; Ckarta's recorded MSYS2 UCRT64 OpenSSL package baseline is 4.1.1. Ckarta currently applies this API only to the configured local server leaf during context initialization. It is not a substitute for verifying a peer's complete chain, revocation status, or DNS/IP reference identity.

### Bounded upstream review for local TLS certificate initialization

- Nginx 1.30.4, pinned commit `017cf98dcce217946572a896f0992370475e189f`: `src/event/ngx_event_openssl.c`, `ngx_ssl_certificate()`, loads the certificate chain and private key into the SSL context; `src/http/modules/ngx_http_ssl_module.c`, `ngx_http_ssl_merge_srv_conf()`, configures certificate directives and separately invokes client-certificate trust and CRL setup. Sources:
  https://github.com/nginx/nginx/blob/017cf98dcce217946572a896f0992370475e189f/src/event/ngx_event_openssl.c#L475-L618
  https://github.com/nginx/nginx/blob/017cf98dcce217946572a896f0992370475e189f/src/http/modules/ngx_http_ssl_module.c#L805-L885
- Apache Tomcat 11.0.25, pinned commit `cbe6e15ee81e2fc6232954292a80cca5d1e84009`: `OpenSSLContext.init()` configures client-certificate verification and trust managers/CA stores separately from `addCertificate()`, which loads the server certificate, key and chain and configures CRL paths. Sources:
  https://github.com/apache/tomcat/blob/cbe6e15ee81e2fc6232954292a80cca5d1e84009/java/org/apache/tomcat/util/net/openssl/OpenSSLContext.java#L375-L415
  https://github.com/apache/tomcat/blob/cbe6e15ee81e2fc6232954292a80cca5d1e84009/java/org/apache/tomcat/util/net/openssl/OpenSSLContext.java#L519-L545

These paths support keeping local server credential loading/time checks distinct from peer authentication, trust and revocation policy. They do not establish that the upstream implementations perform the same explicit local leaf-time check, and no upstream source was copied into Ckarta.

### Bounded upstream review for IOCP TLS record transport

- Nginx 1.30.4, pinned commit `017cf98dcce217946572a896f0992370475e189f`: `src/event/ngx_event_openssl.c`, `ngx_ssl_handshake()` / `ngx_ssl_handshake_handler()` separate WANT_READ and WANT_WRITE event progression; `ngx_ssl_recv()` and `ngx_ssl_handle_recv()` distinguish encrypted input, pending handshake/read work and authenticated `SSL_ERROR_ZERO_RETURN`; `ngx_ssl_send_chain()` preserves unsent output across backpressure. Relevant source: https://github.com/nginx/nginx/blob/017cf98dcce217946572a896f0992370475e189f/src/event/ngx_event_openssl.c
- Apache Tomcat 11.0.25, pinned commit `cbe6e15ee81e2fc6232954292a80cca5d1e84009`: `java/org/apache/tomcat/util/net/openssl/OpenSSLEngine.java`, `wrap()` / `unwrap()` and handshake/shutdown-state handling drain pending encrypted output separately from plaintext input/output and distinguish NEED_WRAP from NEED_UNWRAP. `AbstractEndpoint` stop paths also informed the requirement to wait for connection quiescence before reclaiming transport resources. Relevant sources: https://github.com/apache/tomcat/blob/cbe6e15ee81e2fc6232954292a80cca5d1e84009/java/org/apache/tomcat/util/net/openssl/OpenSSLEngine.java and https://github.com/apache/tomcat/blob/cbe6e15ee81e2fc6232954292a80cca5d1e84009/java/org/apache/tomcat/util/net/AbstractEndpoint.java
- Applicable design points: keep handshake/read/shutdown WANT_READ/WANT_WRITE as explicit progress states; drain queued TLS ciphertext before waiting indefinitely for another event; preserve application and ciphertext buffers until the corresponding consumer or I/O completion retires; distinguish authenticated `close_notify` from raw TCP EOF; do not reclaim a session while transport work remains. Rejected patterns: Nginx's readiness-event handlers and Tomcat's Java SSLEngine/socket wrapper are not copied; Ckarta uses its bounded BIO pair and Winsock overlapped I/O. No upstream source was copied.
- This slice changes only the native C transport boundary; Java/JNI/JVM behavior is unchanged, so no new OpenJDK source trace was required. Peer certificate verification, identity binding and production listener/HTTP/Servlet integration remain separate gates.

### Bounded upstream review for Windows IOCP completion dispatch and callback lifetime

- Nginx 1.30.4, pinned commit `017cf98dcce217946572a896f0992370475e189f`: `src/event/modules/ngx_iocp_module.c` associates a connection socket with the IOCP in `ngx_iocp_add_event()`; `ngx_iocp_process_events()` obtains the completion key and OVERLAPPED record, records failed I/O status on the event record, handles closed-socket/cancel statuses, then invokes the event-specific handler. Its `ngx_iocp_del_connection()` leaves the `CancelIo()` path disabled. `src/event/ngx_event_acceptex.c` associates a per-accept connection event handler with the OVERLAPPED event; on successful AcceptEx it applies `SO_UPDATE_ACCEPT_CONTEXT`, posts the next accept, then transfers the accepted connection to the listener handler. Sources:
  https://github.com/nginx/nginx/blob/017cf98dcce217946572a896f0992370475e189f/src/event/modules/ngx_iocp_module.c
  https://github.com/nginx/nginx/blob/017cf98dcce217946572a896f0992370475e189f/src/event/ngx_event_acceptex.c
- Apache Tomcat 11.0.25, pinned commit `cbe6e15ee81e2fc6232954292a80cca5d1e84009`: `NioEndpoint` selects a `NioSocketWrapper` from the selected key attachment and dispatches readable/writable work against that connection wrapper; `SocketWrapperBase.close()` uses an atomic closed guard before releasing the handler and transport. This is a different Java NIO topology, used only as a per-connection callback/close-lifetime comparison:
  https://github.com/apache/tomcat/blob/cbe6e15ee81e2fc6232954292a80cca5d1e84009/java/org/apache/tomcat/util/net/NioEndpoint.java
  https://github.com/apache/tomcat/blob/cbe6e15ee81e2fc6232954292a80cca5d1e84009/java/org/apache/tomcat/util/net/SocketWrapperBase.java
- Ckarta-specific conclusion: completion identity must be checked against the connection owner's runtime and generation; callback context lifetime must extend past result retirement and until callback return; handler removal must be serialized with dispatch pin acquisition and require zero in-flight operations/results; absence of a transport handler must preserve the established shared-consumer fallback. The new real-IOCP pin test exercises clear/destroy while a dequeued callback is blocked. The TLS loopback routes ACCEPT/RECEIVE/SEND through the same dispatcher/router/worker stack. Nginx's readiness/event handler and Tomcat's Java wrapper are architectural references only; no upstream code was copied.
- Review limit: the Nginx IOCP module handles provider-specific cancellation statuses and per-event handler dispatch but does not itself provide Ckarta's separate connection callback pin contract. Its AcceptEx error branches include TODO cleanup comments; these were not adopted as ownership precedent. This slice does not modify Java/JNI behavior, so no OpenJDK source review was required.


### Bounded upstream review for required TLS client-certificate authentication

- Nginx 1.30.4, pinned commit `017cf98dcce217946572a896f0992370475e189f`: `src/http/modules/ngx_http_ssl_module.c` keeps the client-verification mode, client certificate/acceptable-CA configuration, trusted certificate store, verification depth, CRL and OCSP policy as distinct configuration inputs. The merge path rejects an enabled client-verification policy without an applicable client/trusted CA source, then applies the configured trust/CRL/OCSP setup in the SSL context path. Sources:
  - https://github.com/nginx/nginx/blob/017cf98dcce217946572a896f0992370475e189f/src/http/modules/ngx_http_ssl_module.c
  - https://github.com/nginx/nginx/blob/017cf98dcce217946572a896f0992370475e189f/src/event/ngx_event_openssl.c
- Apache Tomcat 11.0.25, pinned commit `cbe6e15ee81e2fc6232954292a80cca5d1e84009`: `SSLHostConfig.java` models certificate verification modes (`NONE`, `OPTIONAL`, `OPTIONAL_NO_CA`, `REQUIRED`), verification depth and revocation inputs separately. `openssl/OpenSSLContext.java` maps required verification to native OpenSSL verify flags and configures trust managers/trusted CA locations separately from the accepted issuer-name list. Sources:
  - https://github.com/apache/tomcat/blob/cbe6e15ee81e2fc6232954292a80cca5d1e84009/java/org/apache/tomcat/util/net/SSLHostConfig.java
  - https://github.com/apache/tomcat/blob/cbe6e15ee81e2fc6232954292a80cca5d1e84009/java/org/apache/tomcat/util/net/openssl/OpenSSLContext.java
- OpenSSL 4.1 official API references:
  - `SSL_CTX_set_verify()`: https://docs.openssl.org/4.1/man3/SSL_CTX_set_verify/ — in server mode, `SSL_VERIFY_FAIL_IF_NO_PEER_CERT` rejects a missing peer certificate when used with `SSL_VERIFY_PEER`.
  - `SSL_CTX_load_verify_locations()`: https://docs.openssl.org/4.1/man3/SSL_CTX_load_verify_locations/ — loads the explicit certificate trust locations used for peer chain verification.
  - `SSL_load_client_CA_file()`: https://docs.openssl.org/4.1/man3/SSL_load_client_CA_file/ — reads PEM certificates and creates the `X509_NAME` list used as acceptable client CA names; this list is not itself the trust store. Ckarta therefore separately loads the CA bundle into the `SSL_CTX` verification store and installs the issuer-name list with `SSL_CTX_set_client_CA_list()`.
- Ckarta-specific implementation: the new options API keeps the old `ck_tls_server_init()` entry point as a no-client-auth compatibility wrapper. Required mode is opt-in through the transactional config directives `tls_client_auth "required"` and `tls_client_ca`; it uses the default OpenSSL chain-verification callback, requires the peer certificate, checks `X509_V_OK` and peer presence before reporting handshake completion. The trusted test identity passes; missing and untrusted identities fail in the exact-head Windows UCRT64 test suite.
- Opt-in revocation implementation: `tls_client_crl` is an optional PEM CRL bundle accepted only with `tls_client_auth "required"`. `ck_tls_load_client_crl()` obtains the `SSL_CTX`-owned `X509_STORE`, adds the file lookup with `X509_STORE_add_lookup(..., X509_LOOKUP_file())`, loads the PEM with `X509_LOOKUP_load_file(..., X509_FILETYPE_PEM)`, then enables `X509_V_FLAG_CRL_CHECK | X509_V_FLAG_CRL_CHECK_ALL`. Loading occurs during context initialization; no automatic refresh/reload is provided. An unset CRL path leaves existing client-chain behavior unchanged.
- OpenSSL 4.1 official revocation references:
  - `X509_LOOKUP_file()` / `X509_LOOKUP_load_file()`: https://docs.openssl.org/4.1/man3/X509_LOOKUP/ — the file lookup loads PEM objects into the associated store; Ckarta supplies `X509_FILETYPE_PEM` and retains the resulting CRLs with the `SSL_CTX` verification store.
  - `X509_VERIFY_PARAM_set_flags()`: https://docs.openssl.org/4.1/man3/X509_VERIFY_PARAM_set_flags/ — `X509_V_FLAG_CRL_CHECK` enables leaf CRL checking and fails when no suitable CRL is available; `X509_V_FLAG_CRL_CHECK_ALL` extends checking to the full chain.
  - Exact-head Windows UCRT64/OpenSSL 4.1.1 tests confirm valid-client success, revoked-client rejection, expired-CRL rejection, missing-applicable-CRL rejection, malformed/missing file initialization failure, and config/main handoff.
- Limits and rejected overclaims: no upstream code was copied. The implemented CA and CRL bundles are PEM files (no CA/CRL directory option); CRLs are loaded only when the context is initialized and are not automatically refreshed. OCSP, certificate-to-principal mapping, client reference-identity verification, SNI policy selection, HTTP authority binding, and production listener wiring are not implemented. The optional verification-depth setting is documented below and remains component-level only. Nginx/Tomcat are reference implementations, not normative specifications, and their richer modes are not claimed as Ckarta features.


### OpenSSL client-certificate verification-depth policy

- OpenSSL 4.1, `X509_VERIFY_PARAM_set_depth(3)`: https://docs.openssl.org/4.1/man3/X509_VERIFY_PARAM_set_flags/ — `X509_VERIFY_PARAM_set_depth()` configures the maximum number of intermediate CA certificates. When it is not called, the effective OpenSSL verification depth defaults to 100. A depth of zero permits the end entity to be signed directly by the trust anchor; a depth of one permits one intermediate CA. The setter returns void, so Ckarta reads the value back with `X509_VERIFY_PARAM_get_depth()` after applying an explicit value.
- OpenSSL 4.1.1 source, pinned tag `openssl-4.1.1`: `X509_VERIFY_PARAM_new()` initializes the raw parameter field to `-1` (unset), and `X509_VERIFY_PARAM_get_depth()` returns that stored field; the `default` parameter table supplies depth 100. `X509_STORE_CTX_init()` applies that default table to the verification context. Thus reading `SSL_CTX_get0_param()` before verification legitimately returns `-1`, while the initialized `X509_STORE_CTX` has the effective default 100. Sources: https://github.com/openssl/openssl/blob/openssl-4.1.1/crypto/x509/x509_vpm.c#L372-L383, https://github.com/openssl/openssl/blob/openssl-4.1.1/crypto/x509/x509_vpm.c#L935-L948, and https://github.com/openssl/openssl/blob/openssl-4.1.1/crypto/x509/x509_vfy.c#L3239-L3252.
- Nginx 1.30.4, pinned commit `017cf98dcce217946572a896f0992370475e189f`: `src/http/modules/ngx_http_ssl_module.c` declares `ssl_verify_depth` as a separate numeric directive from `ssl_verify_client`, initializes the field as unset, merges an explicit default of 1, and passes the configured depth to client-certificate verification. Sources: https://github.com/nginx/nginx/blob/017cf98dcce217946572a896f0992370475e189f/src/http/modules/ngx_http_ssl_module.c#L183-L188 and https://github.com/nginx/nginx/blob/017cf98dcce217946572a896f0992370475e189f/src/http/modules/ngx_http_ssl_module.c#L700-L704
- Apache Tomcat 11.0.25, pinned commit `cbe6e15ee81e2fc6232954292a80cca5d1e84009`: `SSLHostConfig` stores the certificate-verification depth independently from the verification mode, defaults it to 10, and records whether it was explicitly configured. `openssl/OpenSSLContext.java` passes that value separately to `SSLContext.setVerify(...)`. Sources: https://github.com/apache/tomcat/blob/cbe6e15ee81e2fc6232954292a80cca5d1e84009/java/org/apache/tomcat/util/net/SSLHostConfig.java#L161-L173, https://github.com/apache/tomcat/blob/cbe6e15ee81e2fc6232954292a80cca5d1e84009/java/org/apache/tomcat/util/net/SSLHostConfig.java#L649-L676, and https://github.com/apache/tomcat/blob/cbe6e15ee81e2fc6232954292a80cca5d1e84009/java/org/apache/tomcat/util/net/openssl/OpenSSLContext.java#L382-L390
- Ckarta intentionally does not copy either server's default: without `tls_client_verify_depth`, no depth-setting call is made and the existing OpenSSL default of 100 remains; an explicit decimal value is limited to 0–100 and accepted only with `tls_client_auth "required"`. The upper bound prevents this opt-in setting from relaxing the pre-existing OpenSSL default. No upstream code was copied.

### TLS DNS service identity and local leaf preflight
- RFC 9525, Peter Saint-Andre and Roy Salz, “Service Identity in TLS”, IETF Standards Track, November 2023, §§6.2, 6.4 and 7.4: https://www.rfc-editor.org/rfc/rfc9525.html. §6.2/§6.4 require an IP reference identifier to match an `iPAddress` subjectAltName value by its address octets; §7.4 notes that SNI carries domain names only and an IP-ID server therefore needs to present that identity when a connection is made without SNI. The standalone Ckarta engine has one configured SSL_CTX certificate and no SNI certificate-selection callback. Its TLS 1.3 regression omits SNI, retrieves the leaf actually presented to the client, and verifies the IPv4 and IPv6 iPAddress SAN values through X509_VERIFY_PARAM_set1_ip_asc() in a leaf-only X509_STORE_CTX. This verifies only single-context default-certificate behavior; it does not implement multi-host SNI selection, production listener integration or general client reference-identity policy.
- OpenSSL 4.1, `X509_VERIFY_PARAM_set1_host(3)` reference, IP address matching subsection: https://docs.openssl.org/4.1/man3/X509_VERIFY_PARAM_set1_host/. `X509_VERIFY_PARAM_set1_ip_asc()` accepts dotted-decimal IPv4 or colon-separated IPv6 text (including `::` compression), configures a reference IP against SAN `iPAddress`, and fails for an unparseable literal. `X509_verify_cert()` invokes the IP check when this identifier is configured. The implementation uses it in the same temporary `X509_STORE_CTX` as the optional DNS-ID, preserving both configured identifier checks without changing the server `SSL_CTX` peer-verification policy.

- RFC 9525, Peter Saint-Andre and Roy Salz, “Service Identity in TLS”, IETF Standards Track, November 2023. It obsoletes RFC 6125. DNS service identities are represented by the subjectAltName dNSName identifier; the subject Common Name is not a service-identity fallback. Internationalized DNS names are represented as ASCII A-labels, and a certificate wildcard is restricted to the complete leftmost label. Official text: https://www.rfc-editor.org/rfc/rfc9525.html
- OpenSSL 4.1, X509_VERIFY_PARAM_set1_host(3): https://docs.openssl.org/4.1/man3/X509_VERIFY_PARAM_set1_host/ — installs the reference DNS hostname checked against certificate SAN dNSName entries during X509_verify_cert(). The documented default does not consult the subject DN; X509_VERIFY_PARAM_set_hostflags(3) (https://docs.openssl.org/4.1/man3/X509_VERIFY_PARAM_set_hostflags/) sets X509_CHECK_FLAG_NEVER_CHECK_SUBJECT explicitly and X509_CHECK_FLAG_NO_PARTIAL_WILDCARDS to reject partial-label wildcard patterns. Without X509_CHECK_FLAG_MULTI_LABEL, a complete wildcard label matches only one label. Ckarta uses these APIs in a short-lived X509_STORE_CTX; its temporary store contains only the local leaf and X509_V_FLAG_PARTIAL_CHAIN terminates verification there, so this operation checks the DNS identity without establishing the issuer chain as trusted. References for context and chain behavior: X509_STORE_CTX_new(3) https://docs.openssl.org/4.1/man3/X509_STORE_CTX_new/ and X509_VERIFY_PARAM_set_flags(3) https://docs.openssl.org/4.1/man3/X509_VERIFY_PARAM_set_flags/. This does not become peer hostname verification or SNI/HTTP routing.
- Nginx 1.30.4, pinned commit 017cf98dcce217946572a896f0992370475e189f: ngx_http_ssl_servername() in src/http/ngx_http_request.c reads the TLS SNI name and may select an SSL context/virtual server, while later HTTP parsing and ngx_http_find_virtual_server() independently process the effective HTTP Host/authority. References: https://github.com/nginx/nginx/blob/017cf98dcce217946572a896f0992370475e189f/src/http/ngx_http_request.c#L879-L985 ; https://github.com/nginx/nginx/blob/017cf98dcce217946572a896f0992370475e189f/src/http/ngx_http_request.c#L2002-L2085 ; https://github.com/nginx/nginx/blob/017cf98dcce217946572a896f0992370475e189f/src/http/ngx_http_request.c#L2470-L2553
- Apache Tomcat 11.0.25, pinned commit cbe6e15ee81e2fc6232954292a80cca5d1e84009: AbstractEndpoint.getSSLHostConfig(String sniHostName) and checkSni() select/check an SSL host configuration based on SNI; SSLHostConfig.setHostName() stores the configured host mapping; OpenSSLContext.addCertificate() loads configured certificate material into a host context. References: https://github.com/apache/tomcat/blob/cbe6e15ee81e2fc6232954292a80cca5d1e84009/java/org/apache/tomcat/util/net/AbstractEndpoint.java#L893-L935 ; https://github.com/apache/tomcat/blob/cbe6e15ee81e2fc6232954292a80cca5d1e84009/java/org/apache/tomcat/util/net/SSLHostConfig.java#L887-L899 ; https://github.com/apache/tomcat/blob/cbe6e15ee81e2fc6232954292a80cca5d1e84009/java/org/apache/tomcat/util/net/openssl/OpenSSLContext.java#L519-L543
- RFC 9112, R. Fielding, M. Nottingham and J. Reschke, “HTTP/1.1”, IETF Standards Track, June 2022: https://www.rfc-editor.org/rfc/rfc9112.html. Section 3.2 requires an HTTP/1.1 Host field and rejects missing, duplicate or invalid Host fields. Section 3.2.2 requires an origin server receiving absolute-form to ignore the Host field and use the request-target authority; Section 3.3 defines how the effective target URI is reconstructed. This is why a TLS certificate DNS-ID check cannot be treated as HTTP authority validation.
- Scope of comparison: Nginx/Tomcat distinguish SNI host-context selection from later HTTP authority handling; RFC 9112 separately defines the effective HTTP authority. Ckarta's current slice only preflights one configured DNS-ID against one local leaf before JVM bootstrap; no upstream code was copied, and no SNI callback, virtual-host selection or HTTP authority binding was added.


### Nginx TLS SNI and client-certificate advisories

Official advisory records reviewed 2026-12-31:

- Nginx security advisory index: https://nginx.org/en/security_advisories.html
- F5, `CVE-2026-120967`, “NGINX ngx_stream_ssl_module vulnerability”: https://my.f5.com/manage/s/article/K000163934 . The advisory describes a client-certificate validation bypass when `ssl_verify_client on` is configured in a non-default stream virtual server; its mitigation requires client-certificate verification on the default server or a dedicated listening address/port.
- F5/NGINX announcement, `CVE-2025-23419`, “Client certificate authentication bypass with TLSv1.3 and session resumption”: https://mailman.nginx.org/pipermail/nginx-announce/2025/NYEUJX7NCBCGJGXDFVXNMAAMJDFSE45G.html . The advisory's stated preconditions include TLS 1.3 and enabled session resumption through a session cache or tickets across name-based virtual hosts.

Applicability review: Ckarta's present TLS engine has one configured `SSL_CTX`, no SNI certificate/virtual-host selection, `SSL_SESS_CACHE_OFF`, `SSL_OP_NO_TICKET` and zero TLS 1.3 tickets. The current no-SNI transport regression verifies that the one configured leaf is presented through the standalone IPv4 IOCP adapter; it does not exercise multiple virtual hosts or client-certificate selection. The two Nginx advisories therefore inform future multi-host/mTLS regression requirements but do not establish a Ckarta vulnerability or justify copying Nginx's callback/configuration machinery. Reassess both precondition sets before implementing SNI-based host selection or per-host client-auth policy.

### Windows Winsock IPv4/IPv6 sockets and AcceptEx address storage

Official Microsoft documentation reviewed 2027-01-01:

- AcceptEx: https://learn.microsoft.com/en-us/windows/win32/api/mswsock/nf-mswsock-acceptex — the local and remote address-length parameters must each be at least 16 bytes larger than the largest address structure for the transport protocol. Ckarta therefore supplies sizeof(SOCKADDR_STORAGE)+16 for each address region and retains the combined buffer inside the AcceptEx operation until completion retirement.
- Dual-stack Winsock sockets: https://learn.microsoft.com/en-us/windows/win32/winsock/dual-stack-sockets — documents the Windows IPv6 socket model and the IPV6_V6ONLY option. This slice sets the option to 1 before bind so an AF_INET6 listener has an explicit IPv6-only contract; it does not claim dual-stack or IPv4-mapped address support.
- IPv6 protocol socket options: https://learn.microsoft.com/en-us/windows/win32/winsock/ipproto-ipv6-socket-options — documents the supported IPV6_V6ONLY option and its Boolean DWORD value.
- WSASocketW: https://learn.microsoft.com/en-us/windows/win32/api/winsock2/nf-winsock2-wsasocketw — the `af` parameter selects AF_INET or AF_INET6, so test clients must use the address family's matching socket.
- getsockname: https://learn.microsoft.com/en-us/windows/win32/api/winsock/nf-winsock-getsockname — returns the local socket address and updates `namelen` to the actual returned size; the test therefore retains the family-specific sockaddr length.

Bounded reference implementation review:

- Nginx 1.30.4, pinned commit 017cf98dcce217946572a896f0992370475e189f: `ngx_sockaddr_t` in `src/core/ngx_inet.h` contains generic, IPv4 and conditional IPv6 sockaddr members; `ngx_event_accept()` in `src/event/ngx_event_accept.c` accepts into generic storage and retains the resulting address length. On Windows IOCP, `ngx_event_post_acceptex()` in `src/event/ngx_event_acceptex.c` creates the pending AcceptEx socket using `ls->sockaddr->sa_family`, stores the exact listening object in `c->listening`, and the completion handler `ngx_event_acceptex()` uses that object when invoking the listener's handler. This is a concrete comparison for preserving listener provenance across asynchronous ACCEPT completion, not evidence that Ckarta and Nginx share the same dispatch design. References: https://github.com/nginx/nginx/blob/017cf98dcce217946572a896f0992370475e189f/src/core/ngx_inet.h, https://github.com/nginx/nginx/blob/017cf98dcce217946572a896f0992370475e189f/src/event/ngx_event_accept.c and https://github.com/nginx/nginx/blob/017cf98dcce217946572a896f0992370475e189f/src/event/ngx_event_acceptex.c . No Nginx code was copied.
- Apache Tomcat 11.0.25, pinned commit cbe6e15ee81e2fc6232954292a80cca5d1e84009: `Acceptor.run()` obtains each socket from its owning endpoint's `serverSocketAccept()`, then applies socket options or destroys the accepted socket if stop/pause wins the race; `NioEndpoint.serverSocketAccept()` delegates to that endpoint's bound `ServerSocketChannel`. References: https://github.com/apache/tomcat/blob/cbe6e15ee81e2fc6232954292a80cca5d1e84009/java/org/apache/tomcat/util/net/Acceptor.java, https://github.com/apache/tomcat/blob/cbe6e15ee81e2fc6232954292a80cca5d1e84009/java/org/apache/tomcat/util/net/NioEndpoint.java and https://github.com/apache/tomcat/blob/cbe6e15ee81e2fc6232954292a80cca5d1e84009/java/org/apache/tomcat/util/net/AbstractEndpoint.java . This is an endpoint-owned accept lifecycle comparison, not a shared multi-listener router; no Java or Tomcat API was copied.

Security and scope review: the official Nginx advisory index was checked on 2027-01-01 (https://nginx.org/en/security_advisories.html). It currently lists 2026 advisories including request-body-discard use-after-free, TLS 1.3 keepalive, underscore-header buffer overflow and other HTTP/2/HTTP/3 paths. These do not exercise the listener-family/router path changed here; request-body and TLS keepalive remain future integration regression prompts, not evidence of equivalent Ckarta exposure. Existing SNI/client-auth advisories remain gated by the absence of production multi-host SNI selection. Since no Java/JNI behavior changes, no new OpenJDK/HotSpot source trace was applicable; RFC 9112 request framing and HTTP authority parsing are unchanged by the sockaddr-family extension.


### Windows IOCP accept publication backpressure and retry

- Microsoft Learn, `TryEnterCriticalSection`: https://learn.microsoft.com/en-us/windows/win32/api/synchapi/nf-synchapi-tryentercriticalsection . The API returns immediately; it returns zero when another thread owns the critical section and does not wait for that owner. This is the Win32 basis for treating the consumer/registry try-lock failure as transient contention rather than a blocking wait.
- Nginx 1.30.4, pinned commit `017cf98dcce217946572a896f0992370475e189f`: `src/event/ngx_event_acceptex.c`, `ngx_event_post_acceptex()`, creates the AcceptEx socket using the listener address family and stores the exact listening object in the connection; `ngx_event_acceptex()` retrieves that listener from the accepted connection and posts the next AcceptEx before invoking the listener handler. Source: https://github.com/nginx/nginx/blob/017cf98dcce217946572a896f0992370475e189f/src/event/ngx_event_acceptex.c . This confirms listener provenance and shows a different repost-before-handler ordering; it does not define Ckarta's bounded notifier behavior.
- Apache Tomcat 11.0.25, pinned commit `cbe6e15ee81e2fc6232954292a80cca5d1e84009`: `org.apache.tomcat.util.net.Acceptor.run()` checks stop/pause after `endpoint.serverSocketAccept()`; when stop/pause wins after an accept, it destroys the accepted socket instead of handing it to a processor. Source: https://github.com/apache/tomcat/blob/cbe6e15ee81e2fc6232954292a80cca5d1e84009/java/org/apache/tomcat/util/net/Acceptor.java . This is a blocking endpoint-owned accept lifecycle, not the same IOCP notification/lease model.
- Ckarta-specific decision: keep the notifier nonblocking and keep runtime admission out of any wait. On `-ERROR_BUSY`, the dispatcher retains at most one registry handle per listener, pauses further AcceptEx for that listener, and uses a per-dispatcher one-shot timer with 1 ms initial delay and exponential backoff capped at 64 ms. Timer callbacks obtain a fresh short runtime submission reservation and invoke the same try-lock notifier; they never wait for the consumer/registry lock. Queue capacity exhaustion is not conflated with lock contention. `stop()` sets STOPPING, disarms the timer, waits for queued/running timer callbacks, then closes the listener. The notifier callback must not call dispatcher `stop()` because `stop()` waits for timer callback quiescence. No Nginx or Tomcat source was copied.

### Windows Thread Pool Timer lifetime for deferred IOCP ACCEPT publication

Microsoft Learn API contracts:

- `CreateThreadpoolTimer`: https://learn.microsoft.com/en-us/windows/win32/api/threadpoolapiset/nf-threadpoolapiset-createthreadpooltimer
- `SetThreadpoolTimer`: https://learn.microsoft.com/en-us/windows/win32/api/threadpoolapiset/nf-threadpoolapiset-setthreadpooltimer
- `WaitForThreadpoolTimerCallbacks`: https://learn.microsoft.com/en-us/windows/win32/api/threadpoolapiset/nf-threadpoolapiset-waitforthreadpooltimercallbacks
- `CloseThreadpoolTimer`: https://learn.microsoft.com/en-us/windows/win32/api/threadpoolapiset/nf-threadpoolapiset-closethreadpooltimer

A one-shot timer uses period zero. A negative relative `FILETIME` expresses a due time in 100-nanosecond units. Passing a null due-time disarms future expirations but does not by itself retract a callback already queued. `WaitForThreadpoolTimerCallbacks(timer, TRUE)` cancels callbacks that have not started and waits for callbacks already running. The safe reclamation order is therefore: disarm with `SetThreadpoolTimer(timer, NULL, 0, 0)`; wait with `WaitForThreadpoolTimerCallbacks(timer, TRUE)` outside any lock a callback needs; then call `CloseThreadpoolTimer`. Do not free the callback context before that sequence. These APIs are available on Windows Vista and later; the UCRT64 build sets `_WIN32_WINNT=0x0602`.

The pinned Nginx 1.30.4 implementation (`017cf98dcce217946572a896f0992370475e189f`) keeps timer handling in its event-cycle architecture and preserves listener provenance through `src/event/ngx_event_acceptex.c`; the AcceptEx handler posts the next accept before invoking the listener handler. Ckarta does not adopt that event loop or repost-before-notifier ordering. Sources: https://github.com/nginx/nginx/blob/017cf98dcce217946572a896f0992370475e189f/src/event/ngx_event.c and https://github.com/nginx/nginx/blob/017cf98dcce217946572a896f0992370475e189f/src/event/ngx_event_acceptex.c .

The pinned Tomcat 11.0.25 implementation (`cbe6e15ee81e2fc6232954292a80cca5d1e84009`) uses `Acceptor.handleExceptionWithDelay()` in its blocking acceptor path, starting at 50 ms and increasing the delay up to 1,600 ms; `Acceptor.run()` destroys an accepted socket if stop/pause wins before handoff. This is a synchronous endpoint-owned design, not an IOCP callback scheduler. Ckarta adopts neither its blocking sleep nor its endpoint ownership model. Neither this path nor Nginx's event-cycle repost order models Ckarta's separate consumer queue notification and later dispatcher-state commit; the Ckarta regression therefore waits for its own callback completion, and the dispatcher keeps its active callback pin through `post_next()`. No upstream synchronization scheme was copied. Source: https://github.com/apache/tomcat/blob/cbe6e15ee81e2fc6232954292a80cca5d1e84009/java/org/apache/tomcat/util/net/Acceptor.java .

The Nginx security-advisory index was checked on 2027-01-01: https://nginx.org/en/security_advisories.html . Its 2026 advisories include CVE-2026-137663 (request-body-discard use-after-free), CVE-2026-141128 (TLS 1.3 keepalive segmentation fault), CVE-2026-141132 (header-buffer overflow involving underscores), and CVE-2026-141133 (memory disclosure involving `$document_root`). These are upstream regression prompts for lifetime, bounds, and transport-state reviews, not evidence of equivalent Ckarta exposure; the changed ACCEPT publication path does not implement the affected Nginx HTTP/TLS features. RFC 9112 parsing/framing is unchanged in this slice. No Java/JNI code changed, so an OpenJDK/HotSpot source trace was not applicable.

### Windows native memory allocation and secure-memory APIs

Microsoft Learn, *Heap Functions* (updated 2026-07-17; accessed 2027-01-01):
https://learn.microsoft.com/en-us/windows/win32/memory/heap-functions

Microsoft Learn, *HeapAlloc function (heapapi.h)* (updated 2024-02-02; accessed 2027-01-01):
https://learn.microsoft.com/en-us/windows/win32/api/heapapi/nf-heapapi-heapalloc

Microsoft Learn, *HeapFree function (heapapi.h)* (accessed 2027-01-01):
https://learn.microsoft.com/en-us/windows/win32/api/heapapi/nf-heapapi-heapfree

Microsoft Learn, *HeapCreate function (heapapi.h)* (updated 2024-02-02; accessed 2027-01-01):
https://learn.microsoft.com/en-us/windows/win32/api/heapapi/nf-heapapi-heapcreate

Microsoft Learn, *HeapReAlloc function (heapapi.h)* (updated 2024-02-02; accessed 2027-01-01):
https://learn.microsoft.com/en-us/windows/win32/api/heapapi/nf-heapapi-heaprealloc

Microsoft Learn, *VirtualAlloc function (memoryapi.h)* (accessed 2027-01-01):
https://learn.microsoft.com/en-us/windows/win32/api/memoryapi/nf-memoryapi-virtualalloc

Microsoft Learn, *VirtualFree function (memoryapi.h)* (updated 2024-02-05; accessed 2027-01-01):
https://learn.microsoft.com/en-us/windows/win32/api/memoryapi/nf-memoryapi-virtualfree

Microsoft Learn, UCRT/CRT reference, *malloc* and *free* (accessed 2027-01-01):
https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/malloc?view=msvc-170
https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/free?view=msvc-180

Microsoft Learn, *SecureZeroMemory function* (accessed 2027-01-01):
https://learn.microsoft.com/en-us/previous-versions/windows/desktop/legacy/aa366877(v=vs.85)

OpenSSL Project, OpenSSL 4.1, *OPENSSL_malloc(3)*, including `CRYPTO_set_mem_functions()`:
https://docs.openssl.org/4.1/man3/OPENSSL_malloc/

OpenSSL Project, OpenSSL 4.1, *OPENSSL_secure_malloc(3)*:
https://docs.openssl.org/4.1/man3/OPENSSL_secure_malloc/

NGINX, *Development Guide — Memory management*:
https://nginx.org/en/docs/dev/development_guide.html

Pinned NGINX 1.30.4 source (`017cf98dcce217946572a896f0992370475e189f`):
- `src/core/ngx_palloc.c`: https://github.com/nginx/nginx/blob/017cf98dcce217946572a896f0992370475e189f/src/core/ngx_palloc.c
- `src/core/ngx_palloc.h`: https://github.com/nginx/nginx/blob/017cf98dcce217946572a896f0992370475e189f/src/core/ngx_palloc.h
- `src/http/ngx_http_request.c`: https://github.com/nginx/nginx/blob/017cf98dcce217946572a896f0992370475e189f/src/http/ngx_http_request.c

Pinned Apache Tomcat 11.0.25 source (`cbe6e15ee81e2fc6232954292a80cca5d1e84009`):
- `SocketBufferHandler.java`: https://github.com/apache/tomcat/blob/cbe6e15ee81e2fc6232954292a80cca5d1e84009/java/org/apache/tomcat/util/net/SocketBufferHandler.java
- `NioEndpoint.java`: https://github.com/apache/tomcat/blob/cbe6e15ee81e2fc6232954292a80cca5d1e84009/java/org/apache/tomcat/util/net/NioEndpoint.java

These sources define or illustrate allocator API contracts and ownership strategies. The upstream NGINX/Tomcat sources are comparison evidence, not normative Windows API contracts and not code copied into Ckarta. The Windows API pages are not fully consistent on the exact maximum single-allocation size for a non-growable private heap; the research report records the discrepancy rather than assuming one limit.


### Pinned web-server, JNI and native-memory lifetime evidence

**NGINX 1.30.4** (017cf98dcce217946572a896f0992370475e189f):

- Pool allocation, cleanup, reset and destroy: src/core/ngx_palloc.c, src/core/ngx_palloc.h, and the request-pool creation/finalization path in src/http/ngx_http_request.c.
  - https://github.com/nginx/nginx/blob/017cf98dcce217946572a896f0992370475e189f/src/core/ngx_palloc.c
  - https://github.com/nginx/nginx/blob/017cf98dcce217946572a896f0992370475e189f/src/core/ngx_palloc.h
  - https://github.com/nginx/nginx/blob/017cf98dcce217946572a896f0992370475e189f/src/http/ngx_http_request.c
- Official security advisory index, checked 2027-01-01: https://nginx.org/en/security_advisories.html
- CVE-2026-137663 request-body discard / duplicate request-reference decrement: https://nvd.nist.gov/vuln/detail/CVE-2026-137663
- CVE-2026-97205 pending asynchronous-operation counter overflow. The inspected patch explains that r->main->blocked was an unchecked 8-bit count and wrapped at 256 pending operations, allowing pool reclamation while operations still referenced it. Patch origin and content: https://sources.debian.org/patches/nginx/1.26.3-3%2Bdeb13u10/CVE-2026-97205.patch/ and https://github.com/nginx/nginx/commit/587c47aed19ddec799eee953a38837936e585b39

**Apache Tomcat 11.0.25** (cbe6e15ee81e2fc6232954292a80cca5d1e84009):

- Request/response recycle separation and bounded channel/buffer reuse: java/org/apache/coyote/http2/Stream.java, StreamProcessor.java, java/org/apache/tomcat/util/net/SocketBufferHandler.java, and NioEndpoint.java.
  - https://github.com/apache/tomcat/blob/cbe6e15ee81e2fc6232954292a80cca5d1e84009/java/org/apache/coyote/http2/Stream.java
  - https://github.com/apache/tomcat/blob/cbe6e15ee81e2fc6232954292a80cca5d1e84009/java/org/apache/coyote/http2/StreamProcessor.java
  - https://github.com/apache/tomcat/blob/cbe6e15ee81e2fc6232954292a80cca5d1e84009/java/org/apache/tomcat/util/net/SocketBufferHandler.java
  - https://github.com/apache/tomcat/blob/cbe6e15ee81e2fc6232954292a80cca5d1e84009/java/org/apache/tomcat/util/net/NioEndpoint.java
- CVE-2024-52317 official Tomcat 11 security history: https://tomcat.apache.org/security-11.html
- Mark Thomas, Tomcat commit 9e840ccacb40881c03a03b1e0746bfba7369b3bd, Split Stream.recycle() into replace() and recycle() (2024-10-01/02). The change separates stream replacement from request/response recycling, guards duplicate recycle and waits until StreamProcessor completion: https://github.com/apache/tomcat/commit/9e840ccacb40881c03a03b1e0746bfba7369b3bd
- JNI/OpenSSL native-resource lifecycle and APR pool cleanup: OpenSSLContext.java, OpenSSLEngine.java, JreMemoryLeakPreventionListener.java, and ByteBufferUtils.java.
  - https://github.com/apache/tomcat/blob/cbe6e15ee81e2fc6232954292a80cca5d1e84009/java/org/apache/tomcat/util/net/openssl/OpenSSLContext.java
  - https://github.com/apache/tomcat/blob/cbe6e15ee81e2fc6232954292a80cca5d1e84009/java/org/apache/tomcat/util/net/openssl/OpenSSLEngine.java
  - https://github.com/apache/tomcat/blob/cbe6e15ee81e2fc6232954292a80cca5d1e84009/java/org/apache/catalina/core/JreMemoryLeakPreventionListener.java
  - https://github.com/apache/tomcat/blob/cbe6e15ee81e2fc6232954292a80cca5d1e84009/java/org/apache/tomcat/util/buf/ByteBufferUtils.java

**OpenJDK 21.0.8 GA** (jdk-21.0.8-ga, commit 54f2095960f01d957f2335cafa0defb956e13a2c):

- JNI entry and HotSpot NewDirectByteBuffer path: https://github.com/openjdk/jdk21u/blob/jdk-21.0.8-ga/src/hotspot/share/prims/jni.cpp
- JNI-created direct-buffer constructor and Cleaner/attachment fields: https://github.com/openjdk/jdk21u/blob/jdk-21.0.8-ga/src/java.base/share/classes/java/nio/Direct-X-Buffer.java.template

**OpenJDK 21.0.11 GA** (jdk-21.0.11-ga, commit d8615be992082324aaeb01bd6db275e30485aeea):

- JNI entry and NewDirectByteBuffer path: https://github.com/openjdk/jdk21u/blob/jdk-21.0.11-ga/src/hotspot/share/prims/jni.cpp
- JNI-created direct-buffer constructor: https://github.com/openjdk/jdk21u/blob/jdk-21.0.11-ga/src/java.base/share/classes/java/nio/Direct-X-Buffer.java.template

The inspected Direct-X-Buffer template is identical in the 21.0.8 and 21.0.11 tags; the relevant jni_NewDirectByteBuffer() → env->NewObject() path and NewObjectV/A object-allocation/local-handle/constructor path were inspected in both tags. This does not establish byte-for-byte identity with a separately supplied vendor JDK binary.
- Java SE 21 JNI contract: https://docs.oracle.com/en/java/javase/21/docs/specs/jni/functions.html
- Java SE 21 direct-buffer allocation and memory-footprint guidance: https://docs.oracle.com/en/java/javase/21/docs/api/java.base/java/nio/ByteBuffer.html
- HotSpot Native Memory Tracking scope: https://docs.oracle.com/en/java/javase/21/vm/native-memory-tracking.html
- JNI/native-library leak diagnosis and tracking limitations: https://docs.oracle.com/en/java/javase/21/troubleshoot/troubleshooting-memory-leaks.html

These sources support implementation observations and regression-test ideas only. NGINX/Tomcat CVEs are not evidence of equivalent Ckarta exposure. The fixed OpenJDK constructor behavior is implementation evidence for the pinned 21.0.8 build; the portable ownership requirement comes from the Java SE JNI specification. NMT does not account for arbitrary JNI or third-party native allocations.


### Executor admission, rejection, and JVM teardown source review

The bounded comparison for the CLANG64 JNI-integration regression used these pinned implementation paths:

- NGINX 1.30.4 `src/core/ngx_thread_pool.c`: `ngx_thread_task_post()` rejects admission when the protected waiting count reaches `max_queue`; workers remove tasks under the pool mutex, execute outside it, and publish completion records to a separate done queue notified back to the event loop. `ngx_thread_pool_destroy()` posts one exit task per worker and waits for each exit acknowledgement before destroying the condition variable and mutex. This is a POSIX reference, not a Windows/UCRT64 implementation contract. Source: https://github.com/nginx/nginx/blob/017cf98dcce217946572a896f0992370475e189f/src/core/ngx_thread_pool.c

- Apache Tomcat 11.0.25 `ThreadPoolExecutor.executeInternal()` rechecks executor state after queue admission and invokes the rejection handler if the task cannot be accepted; its `TaskQueue.offer()` can decline queueing to encourage worker growth, while `force()` retries queue insertion only when the parent executor remains active. These are Tomcat-specific adaptations and are not required by Ckarta's fixed one-worker bounded executor. Sources: https://github.com/apache/tomcat/blob/cbe6e15ee81e2fc6232954292a80cca5d1e84009/java/org/apache/tomcat/util/threads/ThreadPoolExecutor.java and https://github.com/apache/tomcat/blob/cbe6e15ee81e2fc6232954292a80cca5d1e84009/java/org/apache/tomcat/util/threads/TaskQueue.java

- OpenJDK 21.0.8 GA `ThreadPoolExecutor.execute()` follows the add-worker / queue-offer-and-recheck / reject sequence; the default `AbortPolicy` throws `RejectedExecutionException`. `shutdown()` initiates orderly shutdown but does not wait for workers; `awaitTermination()` is a separate operation. In the same pinned tag, HotSpot's `JNI_CreateJavaVM_inner()` serializes VM creation because runtime state is process-global, while `jni_DestroyJavaVM_inner()` attaches its caller and then enters `Threads::destroy_vm()`. These are implementation observations for the pinned source tag, not guarantees about every vendor JDK binary. Sources: https://github.com/openjdk/jdk21u/blob/jdk-21.0.8-ga/src/java.base/share/classes/java/util/concurrent/ThreadPoolExecutor.java and https://github.com/openjdk/jdk21u/blob/jdk-21.0.8-ga/src/hotspot/share/prims/jni.cpp

This slice reuses Ckarta's existing deterministic JNI executor-rejection / fatal-completion integration test rather than importing any upstream queue, thread-pool, or teardown implementation. The Windows JDK/HotSpot remains an uninstrumented external runtime; the new sanitizer coverage applies to the Ckarta native bridge and native test executable only.


### Production listener, virtual-host selection and lifecycle review

The bounded production-integration review used the following pinned implementation paths. These are design evidence, not normative Win32/HTTP/TLS contracts and no upstream implementation code was copied.

- NGINX 1.30.4 `src/core/nginx.c`: `main()` parses options and initializes OS/modules, calls `ngx_init_cycle()`, handles configuration-test exit, then enters the single/master process cycle. This supports separating complete configuration/resource preparation from the service/admission cycle. Source: https://github.com/nginx/nginx/blob/017cf98dcce217946572a896f0992370475e189f/src/core/nginx.c
- NGINX 1.30.4 `src/event/ngx_event_acceptex.c`: `ngx_event_acceptex()` checks the AcceptEx result, calls `SO_UPDATE_ACCEPT_CONTEXT`, extracts local/remote addresses, posts a replacement AcceptEx and then hands the accepted connection to its listener handler. The inspected error branches include TODO cleanup comments; Ckarta must retain its own exact-once socket/OVERLAPPED retirement contract rather than copy those incomplete branches. Source: https://github.com/nginx/nginx/blob/017cf98dcce217946572a896f0992370475e189f/src/event/ngx_event_acceptex.c
- NGINX 1.30.4 `src/http/ngx_http_request.c`: `ngx_http_ssl_handshake_handler()` transitions a completed TLS connection to HTTP request reading; `ngx_http_find_virtual_server()` performs virtual-name selection; request finalization/keepalive code releases request state before reusing the connection and preserves pipelined input. This is a reference for sequencing TLS selection, HTTP authority routing and request/connection reuse, not a contract to retain NGINX's parser or regex precedence. Source: https://github.com/nginx/nginx/blob/017cf98dcce217946572a896f0992370475e189f/src/http/ngx_http_request.c
- NGINX's 2026 fix for CVE-2026-120967, commit `77f90f1c0cbf79145e5667b7e171f8766ccb6765`, changes `src/stream/ngx_stream_ssl_module.c` to re-read the selected server's SSL configuration before checking `SSL_get_verify_result()`. Its commit message explains that a handshake completed in the first call could otherwise verify the client certificate with the default server's configuration instead of the SNI-selected virtual server's configuration. This is a concrete regression idea for both synchronous and asynchronous Ckarta handshake paths; it does not establish a Ckarta defect. Source: https://github.com/nginx/nginx/commit/77f90f1c0cbf79145e5667b7e171f8766ccb6765
- Apache Tomcat 11.0.25 `Bootstrap.main()`, `StandardServer.startInternal()/stopInternal()`, `AbstractEndpoint.bindWithCleanup()/start()/stop()/destroy()`, and `Acceptor.run()/stopMillis()`: the container has explicit load/start/stop lifecycle; endpoint bind failure invokes unbind cleanup; endpoint start and stop are separate from destroy; acceptor shutdown is signalled and awaited, and repeated accept errors use bounded backoff. This supports explicit Ckarta stage ownership, bind rollback, acceptor quiescence and bounded retry, but Tomcat's Java thread/socket model is not a UCRT64 implementation contract. Sources: https://github.com/apache/tomcat/blob/cbe6e15ee81e2fc6232954292a80cca5d1e84009/java/org/apache/catalina/startup/Bootstrap.java ; https://github.com/apache/tomcat/blob/cbe6e15ee81e2fc6232954292a80cca5d1e84009/java/org/apache/catalina/core/StandardServer.java ; https://github.com/apache/tomcat/blob/cbe6e15ee81e2fc6232954292a80cca5d1e84009/java/org/apache/tomcat/util/net/AbstractEndpoint.java ; https://github.com/apache/tomcat/blob/cbe6e15ee81e2fc6232954292a80cca5d1e84009/java/org/apache/tomcat/util/net/Acceptor.java
- OpenSSL 4.1 `SSL_CTX_set_tlsext_servername_callback()`: the servername callback can select a different configuration using `SSL_set_SSL_CTX()`; returning `SSL_TLSEXT_ERR_ALERT_FATAL` aborts an unaccepted SNI handshake. The documentation also states the callback occurs late in ClientHello processing, after session resumption, and that the servername callback runs before the ALPN callback. This establishes the documented callback mechanism and timing, but does not by itself prove that every Ckarta per-host verification setting is correctly selected/applied; that requires source-level inspection of the installed OpenSSL 4.1 build and dedicated handshake tests. Source: https://docs.openssl.org/4.1/man3/SSL_CTX_set_tlsext_servername_callback/

RFC 9112 §§3.2–3.3 were rechecked for authority routing: HTTP/1.1 requests require Host; an origin server receiving absolute-form uses the request-target authority and ignores Host for routing; authority-form is used by CONNECT; origin-form/asterisk-form reconstruct authority from Host. The parser's `effective_authority`/`authority_source` contract must preserve these distinctions. Official RFC: https://www.rfc-editor.org/rfc/rfc9112.html

NGINX's current official security advisory index was reviewed for the integration threat model: CVE-2026-120967 (SNI/client-certificate policy selection) is directly relevant as a regression pattern; CVE-2026-137663 (request-body discard lifetime) and CVE-2026-141128 (TLS 1.3 keepalive) are later HTTP/request-lifecycle review inputs. CVE-2026-141135 concerns HTTP/3 with OCSP and is outside Ckarta's current HTTP/1.1-only, no-OCSP implementation scope. These advisories do not establish Ckarta exposure. Index: https://nginx.org/en/security_advisories.html


### Listener and virtual-host configuration grammar review

Pinned NGINX 1.30.4 (017cf98dcce217946572a896f0992370475e189f):
- src/core/ngx_conf_file.c, ngx_conf_read_token() and ngx_conf_handler(), implement quoted token parsing, comments, semicolon termination, block scopes and directive argument-count/type checks. Ckarta retains its narrower line-oriented semicolon grammar and introduces no nested scope; explicit IDs make listener/vhost ownership unambiguous without importing the NGINX configuration engine. Source: https://github.com/nginx/nginx/blob/017cf98dcce217946572a896f0992370475e189f/src/core/ngx_conf_file.c
- src/http/ngx_http_core_module.c, ngx_http_core_listen(), parses endpoint arguments and a per-listener default_server designation; ngx_http_core_server_name() registers names and lowercases non-regex names. NGINX has wildcard/regex name precedence and wildcard endpoint behavior that are deliberately excluded from Ckarta's first version. Source: https://github.com/nginx/nginx/blob/017cf98dcce217946572a896f0992370475e189f/src/http/ngx_http_core_module.c

Pinned Apache Tomcat 11.0.25 (cbe6e15ee81e2fc6232954292a80cca5d1e84009):
- java/org/apache/tomcat/util/net/AbstractEndpoint.java, bindWithCleanup(), init(), start(), stop() and destroy(), separate binding, starting, stopping and destruction. A bind failure invokes unbind cleanup. This reinforces staged ownership and reverse cleanup, but the Java endpoint lifecycle is not a direct implementation template for Ckarta's Win32 startup owner. Source: https://github.com/apache/tomcat/blob/cbe6e15ee81e2fc6232954292a80cca5d1e84009/java/org/apache/tomcat/util/net/AbstractEndpoint.java
- java/org/apache/tomcat/util/net/SSLHostConfig.java, setHostName() lowercases host names and addCertificate() validates certificate-set composition. AbstractEndpoint.getSSLHostConfig() uses exact, wildcard and default fallback selection, while checkSni() checks the selected SNI/protocol-host relationship. Ckarta does not copy Tomcat's fallback behavior: its initial security decision is to reject a supplied unknown SNI rather than silently select a different tenant's default. Sources: https://github.com/apache/tomcat/blob/cbe6e15ee81e2fc6232954292a80cca5d1e84009/java/org/apache/tomcat/util/net/SSLHostConfig.java and https://github.com/apache/tomcat/blob/cbe6e15ee81e2fc6232954292a80cca5d1e84009/java/org/apache/tomcat/util/net/AbstractEndpoint.java

The first Ckarta configuration implementation is a flat, bounded declaration model: 16 listeners, 64 virtual hosts and 16 names per host; explicit numeric IPv4/IPv6 address, port, backlog and per-listener connection ceiling; one default host per listener; exact case-insensitive name uniqueness per listener; no wildcard or block syntax. The parser validates declarations only and performs no Winsock/OpenSSL side effects. Certificate SAN coverage, unknown-SNI rejection, no-SNI IP identity and complete per-host verification remain unverified until the separate TLS prepare/handshake slice. These upstream observations are design evidence, not normative requirements or evidence of Ckarta exposure.


### OpenSSL 4.1.1 ClientHello, SNI and verification-policy source trace

The OpenSSL 4.1.1 release tag openssl-4.1.1 resolves to commit e6d19b7ea82019f3b12f1dc6c291e4d7bda36e39 in the OpenSSL project. This source baseline matches the OpenSSL 4.1.1 package recorded by the CLANG64 build/sanitizer environment.

- ssl/ssl_lib.c: SSL_set_SSL_CTX() changes ssl->ctx, duplicates the selected CERT/custom-extension state and updates the context reference. It does not set the SSL connection's verify_mode, verify_callback or X509_VERIFY_PARAM depth. SSL_set_verify() updates verify_mode but only replaces verify_callback when the supplied callback is non-NULL; SSL_set_verify_depth() updates the per-SSL X509_VERIFY_PARAM depth. SSL_CTX_set_client_hello_cb() stores the callback and argument; SSL_client_hello_get0_ext() returns the raw preprocessed ClientHello extension bytes. Source: https://github.com/openssl/openssl/blob/e6d19b7ea82019f3b12f1dc6c291e4d7bda36e39/ssl/ssl_lib.c
- ssl/ssl_cert.c: ssl_verify_internal() uses the SSL certificate's explicit verify_store when present, otherwise the selected SSL_CTX cert_store; it applies the SSL connection's verification parameters and verify callback. The client-CA-list getter uses the selected SSL_CTX's client_ca_names when no SSL-level list overrides it. Source: https://github.com/openssl/openssl/blob/e6d19b7ea82019f3b12f1dc6c291e4d7bda36e39/ssl/ssl_cert.c
- ssl/statem/statem_srvr.c: tls_early_post_process_client_hello() invokes the ClientHello callback before ssl_choose_server_version() and before the later built-in extension parsing phase. The callback can change SSL_CTX before server protocol selection and before the server-name extension parser runs. Source: https://github.com/openssl/openssl/blob/e6d19b7ea82019f3b12f1dc6c291e4d7bda36e39/ssl/statem/statem_srvr.c
- ssl/statem/extensions_srvr.c: tls_parse_ctos_server_name() accepts one host_name SNI value. The source states that TLS 1.2 and below associate SNI with the session, while TLS 1.3 uses the SNI value from each handshake. This makes a no-SNI TLS 1.2 resumption unsafe for a ClientHello callback that must choose a host before session lookup; initial multi-host release should disable resumption/tickets pending a host-bound session design. Source: https://github.com/openssl/openssl/blob/e6d19b7ea82019f3b12f1dc6c291e4d7bda36e39/ssl/statem/extensions_srvr.c

These are upstream implementation observations, not normative protocol requirements. They do not establish a Ckarta vulnerability or prove the behavior of a different OpenSSL build. Ckarta must test the selected context's certificate, verify mode/callback/depth, trust/CRL store and acceptable-CA list on both immediate and asynchronous handshake paths.


### RFC 6066, NGINX and Tomcat SNI/lifecycle cross-check for the implemented selector

RFC 6066 §3 is the protocol authority for the SNI extension format and hostname representation: a ServerNameList cannot contain more than one item with the same name_type; HostName is ASCII without a trailing dot, permits internationalized names through A-labels, is case-insensitive, and cannot be a literal IPv4/IPv6 address. For an unrecognized supplied name, RFC 6066 allows a server either to abort with fatal `unrecognized_name(112)` or continue; Ckarta chooses the fail-closed fatal behavior. Source: https://www.rfc-editor.org/rfc/rfc6066.html

OpenSSL 4.1 documents that `SSL_client_hello_get0_ext()` is intended for a ClientHello callback and returns 1 when an extension exists and 0 when absent; the callback may return success or an alert error. The selected callback runs before normal ClientHello processing, which makes it the appropriate place for the pre-version-selection context choice. Source: https://docs.openssl.org/4.1/man3/SSL_CTX_set_client_hello_cb/

OpenSSL 4.1 documents `SSL_set1_param()` as copying verification parameters to the SSL connection and returning 1 on success, 0 on failure. `SSL_CTX_get_verify_depth()`/ `SSL_get_verify_depth()` return -1 when no explicit depth is set, meaning the default is used. `SSL_get_client_CA_list()` in server mode returns an SSL-level list if set, otherwise the list configured on the current SSL_CTX; that list identifies acceptable issuers but does not itself add those certificates to the trust store. The SNI tests therefore separately exercise client-certificate chain verification/revocation and inspect the selected acceptable-CA list. Sources: https://docs.openssl.org/4.1/man3/SSL_CTX_get0_param/ ; https://docs.openssl.org/4.1/man3/SSL_CTX_get_verify_mode/ ; https://docs.openssl.org/4.1/man3/SSL_CTX_set0_CA_list/ ; https://docs.openssl.org/4.1/man3/SSL_CTX_load_verify_locations/

Pinned NGINX 1.30.4 `src/stream/ngx_stream_ssl_module.c`, `ngx_stream_ssl_servername()`, selects the virtual server, changes SSL_CTX, then explicitly reapplies verify mode/callback, verify depth and SSL options. Its default path can continue after a declined name unless `reject_handshake` is configured; Ckarta instead rejects every supplied unknown SNI. This comparison motivated applying the complete selected context policy rather than only the certificate. The NGINX path and CVE-2026-120967 remain regression-design evidence, not proof of Ckarta exposure. Source: https://github.com/nginx/nginx/blob/017cf98dcce217946572a896f0992370475e189f/src/stream/ngx_stream_ssl_module.c

Pinned Tomcat 11.0.25 `SSLHostConfig.setHostName()` lowercases host names using `Locale.ENGLISH`; `AbstractEndpoint.bindWithCleanup()` attempts `unbind()` after bind failure, and the endpoint separates init/start/stop/destroy. These are relevant normalization and rollback observations, not UCRT64 implementation templates. Sources: https://github.com/apache/tomcat/blob/cbe6e15ee81e2fc6232954292a80cca5d1e84009/java/org/apache/tomcat/util/net/SSLHostConfig.java ; https://github.com/apache/tomcat/blob/cbe6e15ee81e2fc6232954292a80cca5d1e84009/java/org/apache/tomcat/util/net/AbstractEndpoint.java

### HTTP request authority, URI normalization and TLS virtual-host binding

Normative protocol sources:

- RFC 9112, “HTTP/1.1” (R. Fielding, M. Nottingham and J. Reschke, editors; June 2022), §3.2.2 specifies absolute-form request-target handling: an origin server must use the authority from the request-target and ignore the received Host field for target authority selection; the Host field remains subject to the protocol's validation requirements. §3.2.3 reserves authority-form for CONNECT, where the authority identifies the tunnel destination rather than an HTTP origin. Source: https://www.rfc-editor.org/rfc/rfc9112.html
- RFC 9110, “HTTP Semantics” (R. Fielding, M. Nottingham and J. Reschke, editors; June 2022), §§4.2.3 and 4.3.1 define URI normalization and origin components. Scheme and host are case-insensitive; an omitted/empty port normalizes to the scheme default, and decimal port spellings with leading zeroes denote the same numeric port. For HTTPS the default port is 443. §15.5.20 defines 421 Misdirected Request for a request the server cannot or will not serve in the current connection context. Source: https://www.rfc-editor.org/rfc/rfc9110.html
- RFC 3986, “Uniform Resource Identifier (URI): Generic Syntax” (T. Berners-Lee, R. Fielding and L. Masinter; January 2005), §§2.3 and 6.2.2.2 define unreserved characters and normalization of percent-encoded unreserved octets; §§3.2.2–3.2.3 define IPvFuture host literals and the decimal port grammar (port = *DIGIT). Ckarta decodes only those octets for DNS authority comparison; it rejects percent encodings that would introduce reserved or non-ASCII bytes into its configured DNS-name model. Source: https://www.rfc-editor.org/rfc/rfc3986.html
- Microsoft Learn, “inet_pton function (ws2tcpip.h)”, documents InetPton as parsing IPv4/IPv6 presentation strings into numeric network-address structures. Ckarta uses InetPtonA and compares the resulting address bytes with the configured listener address, rather than comparing textual IPv6 spellings. Source: https://learn.microsoft.com/en-us/windows/win32/api/ws2tcpip/nf-ws2tcpip-inet_pton

Pinned implementation cross-checks (design evidence only; no upstream code was copied):

- NGINX 1.30.4, commit 017cf98dcce217946572a896f0992370475e189f: src/http/ngx_http_parse.c (ngx_http_parse_request_line()) parses request-target forms and authority syntax; src/http/ngx_http_request.c (ngx_http_ssl_servername(), ngx_http_process_request_line(), ngx_http_process_host(), ngx_http_set_virtual_server() and ngx_http_find_virtual_server()) separates TLS SNI selection from HTTP request-host processing and can reject a request authority that conflicts with the selected TLS virtual server using 421. Sources: https://github.com/nginx/nginx/blob/017cf98dcce217946572a896f0992370475e189f/src/http/ngx_http_parse.c ; https://github.com/nginx/nginx/blob/017cf98dcce217946572a896f0992370475e189f/src/http/ngx_http_request.c
- Apache Tomcat 11.0.25, commit cbe6e15ee81e2fc6232954292a80cca5d1e84009: Http11InputBuffer.parseRequestLine() parses the request line; Http11Processor.prepareRequest() recognizes absolute-form and compares target authority with Host, then performs host/port and SNI checks. That Host-equality behavior is not copied as Ckarta's absolute-form routing rule because RFC 9112 requires the origin server to use request-target authority and ignore Host for that selection. Sources: https://github.com/apache/tomcat/blob/cbe6e15ee81e2fc6232954292a80cca5d1e84009/java/org/apache/coyote/http11/Http11InputBuffer.java ; https://github.com/apache/tomcat/blob/cbe6e15ee81e2fc6232954292a80cca5d1e84009/java/org/apache/coyote/http11/Http11Processor.java

These standards and source reviews support the contract documented in HTTP_FRAMING_POLICY.md and SECURITY_BASELINE.md; they do not prove production dispatch integration or establish an upstream vulnerability in Ckarta.

### Timeout, slow-input and resource-budget review

Pinned NGINX 1.30.4 at commit `017cf98dcce217946572a896f0992370475e189f`:
- `src/http/ngx_http_request.c`: `ngx_http_process_request_line()` / `ngx_http_process_request_headers()` and request finalization distinguish header acquisition, request completion and keep-alive/close lifecycle. Header timeout is not restarted by each protocol-layer wake; the keep-alive handler has its own idle timeout.
- `src/http/ngx_http_request_body.c`: `ngx_http_do_read_client_request_body()` and body discard paths apply body-read progress timing, preserve buffered pipeline bytes after body framing, and make discard/error handling a bounded lifecycle decision.
- `src/event/ngx_event_openssl.c`: OpenSSL handshake/read/write event paths distinguish WANT_READ/WANT_WRITE from terminal TLS errors and coordinate TLS state with the event loop.
- Fixed sources: https://github.com/nginx/nginx/blob/017cf98dcce217946572a896f0992370475e189f/src/http/ngx_http_request.c ; https://github.com/nginx/nginx/blob/017cf98dcce217946572a896f0992370475e189f/src/http/ngx_http_request_body.c ; https://github.com/nginx/nginx/blob/017cf98dcce217946572a896f0992370475e189f/src/event/ngx_event_openssl.c

Pinned Apache Tomcat 11.0.25 at commit `cbe6e15ee81e2fc6232954292a80cca5d1e84009`:
- `java/org/apache/coyote/http11/Http11InputBuffer.java`: `parseRequestLine()`, `parseHeaders()` and `endRequest()` delimit header parsing, body/request completion and buffer recycling while preserving bytes already read beyond the current request.
- `java/org/apache/coyote/http11/Http11Processor.java`: `service()`, `endRequest()` and `recycle()` separate request processing/response completion from next-request reuse; body swallowing is disabled on error so a rejected upload is not consumed without bound.
- `java/org/apache/coyote/AbstractProtocol.java`: `connectionTimeout` and `keepAliveTimeout` are distinct waits; upload timeout is a body-progress concern.
- Fixed sources: https://github.com/apache/tomcat/blob/cbe6e15ee81e2fc6232954292a80cca5d1e84009/java/org/apache/coyote/http11/Http11InputBuffer.java ; https://github.com/apache/tomcat/blob/cbe6e15ee81e2fc6232954292a80cca5d1e84009/java/org/apache/coyote/http11/Http11Processor.java ; https://github.com/apache/tomcat/blob/cbe6e15ee81e2fc6232954292a80cca5d1e84009/java/org/apache/coyote/AbstractProtocol.java

Normative cross-check: RFC 9112, `https://www.rfc-editor.org/rfc/rfc9112`, especially §§2.2 (message parsing), 6.3 (message body length), 7.1 (chunked transfer coding), 9.3 (persistence) and 9.5 (request smuggling). The implementation keeps parser framing authority separate from application body-byte quota and does not treat a parsed request as permission to reuse the connection before response drain.

Applicability to Ckarta:
- The new managed ingress owner uses one monotonic `GetTickCount64()` deadline per phase and a borrowed manual-reset event. It does not copy NGINX's event API or Tomcat's Java socket wrappers; the existing Winsock/IOCP/TLS transport remains the sole encrypted-I/O owner.
- BODY_IDLE is active only while waiting for peer body bytes and is suspended while a BODY span is borrowed under downstream backpressure. BODY_TOTAL's treatment of that backpressure is an explicit caller policy. The exact timeout durations and body ceiling are not selected as public configuration defaults.
- The 128 KiB reservation is exactly the two fixed buffers (TLS plaintext ring + HTTP staging). It does not include OpenSSL/runtime/OVERLAPPED/connection/metadata allocations and is not a complete process-wide memory bound.
- Content-Length is checked before exposing headers; chunked quota uses cumulative decoded body octets, not framing. The exact byte limit is accepted. Reuse is gated on a response-drained callback, HTTP/1.1 Connection: close state, and a still-open TLS transport.
- These references are design/review evidence, not evidence that Ckarta has the same vulnerabilities or should copy upstream defaults. No Java/JNI/JVM source changed in this slice, so no HotSpot trace is required.

### Nginx security-advisory history

Official index: https://nginx.org/en/security_advisories.html  
Publisher/title: NGINX, “nginx security advisories”. Accessed 2027-01-02.

For the TLS/HTTP event-owner review, the index was used to derive regression prompts for request-body discard lifetime (CVE-2026-137663), TLS 1.3 request-body read progress (CVE-2026-118899), TLS 1.3 keep-alive teardown (CVE-2026-141128), and TLS session-ticket handling (CVE-2026-97629). These advisories describe Nginx issues and do not establish Ckarta exposure, reachability, or implementation equivalence. Ckarta-specific conclusions require independent source-path and regression evidence.


### Windows event objects and wait-failure handling

Microsoft Learn, Event Objects (Synchronization):
https://learn.microsoft.com/en-us/windows/win32/Sync/event-objects

Microsoft Learn, SetEvent function (synchapi.h):
https://learn.microsoft.com/en-us/windows/win32/api/synchapi/nf-synchapi-setevent

Microsoft Learn, ResetEvent function (synchapi.h):
https://learn.microsoft.com/en-us/windows/win32/api/synchapi/nf-synchapi-resetevent

Microsoft Learn, WaitForSingleObject function (synchapi.h):
https://learn.microsoft.com/en-us/windows/win32/api/synchapi/nf-synchapi-waitforsingleobject

These primary Win32 references define manual-reset event persistence, explicit reset, the wait result values, and retrieval of extended error information with GetLastError after WAIT_FAILED. Ckarta's borrowed plaintext event is a one-consumer state notification, not an I/O completion counter. The application must drain owner state after each wake and must not reset the borrowed event independently of the transport's synchronized predicate update.


### OpenSSL application-write retry and Windows overlapped-send contract (2027-01-02)

OpenSSL 4.1 documentation, **SSL_write**:
https://docs.openssl.org/4.1/man3/SSL_write/

The documented default is all-or-nothing application-write acceptance: successful `SSL_write_ex()` means all requested application bytes were written to the SSL connection unless `SSL_MODE_ENABLE_PARTIAL_WRITE` is enabled. If `SSL_get_error()` returns `SSL_ERROR_WANT_READ` or `SSL_ERROR_WANT_WRITE`, the write must be repeated with the same arguments; unless `SSL_MODE_ACCEPT_MOVING_WRITE_BUFFER` is enabled, that includes the same pointer. Ckarta's current TLS context does not enable partial-write or moving-write-buffer mode, and its engine/transport contract deliberately requires the same pointer, size and unchanged bytes for retries. Source locations: `c/tls/ck_tls_engine.c`, `ck_tls_session_write_plaintext()` and TLS context initialization.

Microsoft Learn, **WSASend function (winsock2.h)**:
https://learn.microsoft.com/en-us/windows/win32/api/winsock2/nf-winsock2-wsasend

The official API documentation states that the WSABUF storage must remain valid for the send operation; overlapped submission may complete immediately or return `WSA_IO_PENDING` and complete later; the eventual completion reports transferred bytes. It also explicitly warns that successful WSASend completion does not establish successful delivery. Ckarta's connection owner retains copied SEND storage and internally continues a logical send after partial physical completions; the TLS fence counts only the final logical IOCP result. Accordingly, Ckarta's `outbound_fence_drained` means **local Winsock/IOCP completion through a byte boundary**, not peer receipt or peer-application processing.

Source-level comparison remains limited to the fixed NGINX 1.30.4 and Tomcat 11.0.25 output paths above. NGINX's `ngx_ssl_write()`/`ngx_ssl_send_chain()` preserve the TLS operation's retry buffer and readiness state; Tomcat's `Http11OutputBuffer.doWrite()/flush()/end()` separates output acceptance/finalization from next-request buffer reuse. Their event-loop and Java buffer abstractions are not copied into Ckarta's Win32/IOCP implementation.



### TLS shutdown and TCP close semantics (2027-01-02)

OpenSSL 4.1 documentation, **SSL_shutdown**:  
https://docs.openssl.org/4.1/man3/SSL_shutdown/

OpenSSL documents that `SSL_shutdown()` initiates the local TLS shutdown by sending `close_notify`; return value 0 means the local alert has been sent but the peer alert has not been received, while return value 1 means both directions have exchanged alerts. Negative results require `SSL_get_error()` handling for nonblocking progress. The `SSL_SENT_SHUTDOWN` flag indicates that sending was attempted; it is not proof that sending succeeded. A fast shutdown can close the underlying connection without waiting for the peer only when the peer is not expected to send further data and the connection will not be reused. Ckarta therefore exposes a separate local shutdown method and does not promote the attempt flag to completion. Source locations: `c/tls/ck_tls_engine.c`, `ck_tls_session_shutdown_local()`; `c/net/ck_iocp_tls_transport.c`, `ck_net_iocp_tls_transport_graceful_close()`.

RFC 8446 §6.1, **Alert Protocol — Closure Alerts**:  
https://www.rfc-editor.org/rfc/rfc8446.html#section-6.1

The TLS `close_notify` alert communicates that the sender will not send any more messages. This is distinct from TCP delivery acknowledgement and does not make a local Winsock send completion evidence of peer receipt.

Microsoft Learn, **closesocket function (winsock2.h)**:  
https://learn.microsoft.com/en-us/windows/win32/api/winsock2/nf-winsock2-closesocket

The documented behavior cancels pending overlapped send/receive operations. Completion notification may occur after `closesocket()` returns; the application must retain the WSAOVERLAPPED and associated buffers until the completion is observed. Ckarta's LOCAL_CLOSING path consequently retires an already-pending RECEIVE and requires zero outstanding connection operations/results and active callbacks before transport destruction.

RFC 9112 §§9.6 and 9.8, **Tear-down of the TCP Connection** and **TLS Connection Closure**:  
https://www.rfc-editor.org/rfc/rfc9112.html#section-9.6  
https://www.rfc-editor.org/rfc/rfc9112.html#section-9.8

RFC 9112 describes the risk that fully closing TCP while unread inbound data remains can cause a reset and obscure the final response; its staged-close guidance uses a write-side half-close and continued reading before final close. Its TLS discussion separately permits an incomplete close_notify exchange after the HTTP message boundary is known. Ckarta's new LOCAL_CLOSING path is a bounded TLS fast-close plus local full-socket close, not the full staged TCP procedure. A future HTTP response adapter must resolve the staged-close/read-drain policy when pipelined client bytes may already be in flight; no reset-avoidance or peer-ACK guarantee is claimed here.


### Bounded upstream review for parser reuse and per-request identity (2027-01-02)

- NGINX 1.30.4, pinned commit `017cf98dcce217946572a896f0992370475e189f`: `src/http/ngx_http_request.c` separates `ngx_http_process_request()`, `ngx_http_set_keepalive()` and `ngx_http_keepalive_handler()`. The keep-alive path explicitly detects already-buffered pipelined bytes before returning to request parsing. This confirms that buffered connection input and the current request lifecycle must be coordinated; it does not provide a durable Ckarta application-request identity or justify retaining a parser pointer.
  - https://github.com/nginx/nginx/blob/017cf98dcce217946572a896f0992370475e189f/src/http/ngx_http_request.c#L2097-L2140
  - https://github.com/nginx/nginx/blob/017cf98dcce217946572a896f0992370475e189f/src/http/ngx_http_request.c#L3264-L3313
  - https://github.com/nginx/nginx/blob/017cf98dcce217946572a896f0992370475e189f/src/http/ngx_http_request.c#L3492-L3523
- Apache Tomcat 11.0.25, pinned commit `cbe6e15ee81e2fc6232954292a80cca5d1e84009`: `Http11Processor.service()` loops through request parsing on a keep-alive connection; `CoyoteAdapter.service()` retrieves or creates and links protocol-side and Catalina request/response objects before invoking the Container Pipeline; `Request.recycle()` resets reusable request state and advances its request ID after a started request. The inspected code supports the need for an internal protocol-to-application handoff and an identity distinct from a reused request object.
  - https://github.com/apache/tomcat/blob/cbe6e15ee81e2fc6232954292a80cca5d1e84009/java/org/apache/coyote/http11/Http11Processor.java#L260-L350
  - https://github.com/apache/tomcat/blob/cbe6e15ee81e2fc6232954292a80cca5d1e84009/java/org/apache/coyote/Request.java#L1222-L1257
  - https://github.com/apache/tomcat/blob/cbe6e15ee81e2fc6232954292a80cca5d1e84009/java/org/apache/catalina/connector/CoyoteAdapter.java#L305-L347
- Adopted: Ckarta's managed ingress owner assigns a monotonically increasing C-only sequence and constructs a fresh caller-owned `ck_request_t` from its current authority-validated parser object. The sequence is paired with immutable connection generation and the existing application identity tuple; parser pointers are not retained.
- Rejected: copying Tomcat's Java object-pool/type boundaries, its request-ID generator or NGINX's event/pool abstractions. Ckarta keeps its caller-serialized Win32/IOCP owner, existing parser slot and JNI descriptor v2; the sequence does not cross the JNI/Java wire boundary.
- This is an implementation-reference comparison, not normative HTTP/Servlet evidence. No Java, JNI method, JVM or Servlet semantic behavior changed in this slice, so no OpenJDK/HotSpot execution-path change was required. The native API adds no Win32/Winsock call; existing RFC 9112 close semantics and TLS/IOCP ownership rules remain unchanged.


### Staged HTTP/TLS/TCP close and acknowledgement evidence (2027-01-02)

Normative protocol sources:

- IETF RFC 9112, R. Fielding, M. Nottingham and J. Reschke, **HTTP/1.1**, June 2022, §§9.3.2, 9.6 and 9.8: https://www.rfc-editor.org/rfc/rfc9112.html#section-9.3.2 ; https://www.rfc-editor.org/rfc/rfc9112.html#section-9.6 ; https://www.rfc-editor.org/rfc/rfc9112.html#section-9.8
- IETF RFC 8446, E. Rescorla, **The Transport Layer Security (TLS) Protocol Version 1.3**, August 2018, §6.1: https://www.rfc-editor.org/rfc/rfc8446.html#section-6.1

RFC 9112 §9.3.2 warns that a client that has closed its TCP sending direction may still be waiting for the server response. This HTTP-level half-close condition is distinct from the TLS closure-alert rules in RFC 9112 §9.8 and RFC 8446 §6.1.

Ckarta source/test cross-check (implemented in source/test commit 166ce5fba2ff5cb41ef159d3b4662513d999e0b6):

- c/net/ck_iocp_tls_transport.c: the RECEIVE completion path records peer EOF as transport_eof_pending. The pump forwards EOF immediately only while still in HANDSHAKING; after state becomes OPEN, the pending EOF keeps the plaintext event signalled while the existing bounded TLS plaintext ring is drained. ck_net_iocp_tls_transport_read_plaintext() forwards EOF to the TLS BIO only when the ring is empty and the consumer requests more input.
- c/tls/ck_tls_engine.c: ck_tls_session_notify_transport_eof() calls BIO_shutdown_wr() on the transport BIO; TCP FIN is not treated as receipt of TLS close_notify.
- tests/tls/ck_tls_engine_test.c: unexpected_transport_eof_rejected() continues to expect CK_TLS_ERROR from a subsequent SSL_read_ex() after transport EOF without a TLS close alert.
- tests/net/ck_iocp_tls_transport_test.c: managed scenario 21 sends a complete Connection: close request plus a second pipelined request, then client-side shutdown(SD_SEND). It verifies the first request completes, EOF remains pending and unsignalled to the TLS BIO, the exact final TLS/HTTP response is received, and the later request is not exposed after close intent. Scenario 22 verifies incomplete headers plus TCP FIN produce TRANSPORT_ERROR / ERROR_INVALID_DATA, no request exposure, and no synthetic HTTP 408/413.

The regression evidence covers a complete request and incomplete headers; it does not yet add a separate incomplete-body half-close case. The missing behavior is no longer an untested pre-response half-close gate for those scenarios. The separate post-response raw TCP discard/read-drain remains unimplemented; do not connect response-owner CLOSE_REQUIRED to the existing local TLS fast-close until its policy, resource limits and IOCP retirement are defined and tested.

Microsoft Winsock platform sources:

- Microsoft Learn, **shutdown function (winsock.h)**: https://learn.microsoft.com/en-us/windows/win32/api/winsock/nf-winsock-shutdown . `SD_SEND` disables later sends but preserves receive; TCP sends FIN after all data is sent and acknowledged. The documented graceful-disconnect sequence is `shutdown(SD_SEND)`, continue `WSARecv` until a successful zero-byte receive, then `closesocket`. `SD_RECEIVE` can reset TCP when receive-queue data exists or arrives subsequently; `shutdown` itself does not free socket resources.
- Microsoft Learn, **SIO_TCP_INFO Control Code**: https://learn.microsoft.com/en-us/windows/win32/winsock/sio-tcp-info . The control code retrieves per-socket TCP statistics through `WSAIoctl`; pass a DWORD version value of 0 and a `TCP_INFO_v0` output buffer of at least the structure size. With `lpOverlapped == NULL`, the query is synchronous and a successful call must report nonzero output bytes. Failure is `SOCKET_ERROR` with the Winsock error from `WSAGetLastError`; Microsoft states that this control code does not require elevated privileges.
- Microsoft Learn, **TCP_INFO_v0 structure (mstcpip.h)**: https://learn.microsoft.com/en-us/windows/win32/api/mstcpip/ns-mstcpip-tcp_info_v0 . `BytesInFlight` is the current number of sent bytes not yet acknowledged. Documented minimum support is Windows 10 version 1703 / Windows Server 2016.
- Microsoft Learn, **TCPSTATE enumeration (mstcpip.h)**: https://learn.microsoft.com/en-us/windows/win32/api/mstcpip/ne-mstcpip-tcpstate . `TCP_INFO_v0.State` reports the TCP state; this is retained as diagnostic information, not yet treated as an acknowledgement predicate.
- Microsoft Learn, **closesocket function (winsock.h)**: https://learn.microsoft.com/en-us/windows/win32/api/winsock/nf-winsock-closesocket . Closing cancels pending overlapped I/O; operation storage must remain alive until completion. Nonzero linger timeout on a nonblocking socket can return WSAEWOULDBLOCK and is not a substitute for an IOCP-owned close state.

Pinned NGINX 1.30.4, commit `017cf98dcce217946572a896f0992370475e189f`:

- `src/http/ngx_http_request.c`, `ngx_http_set_lingering_close()`: starts the absolute lingering deadline, drives TLS shutdown first, installs the read handler, then invokes write-side shutdown. `ngx_http_lingering_close_handler()` reads/discards into a fixed stack buffer, closes on EOF/error, and re-arms each idle timer no later than the remaining absolute deadline.
- `src/event/ngx_event_openssl.c`, `ngx_ssl_shutdown()`: TLS shutdown can require asynchronous WANT_READ/WANT_WRITE progress before the HTTP lingering-read state is installed. With `shutdown_without_free`, the completion path retains the SSL object but restores `c->recv = ngx_recv`, so the subsequent lingering phase consumes raw socket bytes rather than invoking the TLS receive path.
- Fixed sources: https://github.com/nginx/nginx/blob/017cf98dcce217946572a896f0992370475e189f/src/http/ngx_http_request.c#L3641-L3768 ; https://github.com/nginx/nginx/blob/017cf98dcce217946572a896f0992370475e189f/src/event/ngx_event_openssl.c#L3635-L3745

Pinned Apache Tomcat 11.0.25, commit `cbe6e15ee81e2fc6232954292a80cca5d1e84009`:

- `Http11Processor.endRequest()` disables request-body swallowing when an error already requires connection close, specifically to avoid holding a worker while a rejected large upload continues. Otherwise it invokes `Http11InputBuffer.endRequest()`.
- `Http11InputBuffer.endRequest()` delegates to the active input filter. `IdentityInputFilter.end()` and `ChunkedInputFilter.end()` enforce the configured `maxSwallowSize`; this is a bounded request-body policy, not a TCP half-close/ACK implementation.
- `AbstractHttp11Protocol.maxSwallowSize` defaults to 2 MiB in this pinned version. Ckarta must not copy that default as a TCP drain limit.
- Fixed sources: https://github.com/apache/tomcat/blob/cbe6e15ee81e2fc6232954292a80cca5d1e84009/java/org/apache/coyote/http11/Http11Processor.java#L1202-L1230 ; https://github.com/apache/tomcat/blob/cbe6e15ee81e2fc6232954292a80cca5d1e84009/java/org/apache/coyote/http11/Http11InputBuffer.java#L622-L632 ; https://github.com/apache/tomcat/blob/cbe6e15ee81e2fc6232954292a80cca5d1e84009/java/org/apache/coyote/http11/filters/IdentityInputFilter.java#L148-L176 ; https://github.com/apache/tomcat/blob/cbe6e15ee81e2fc6232954292a80cca5d1e84009/java/org/apache/coyote/http11/filters/ChunkedInputFilter.java#L191-L208 ; https://github.com/apache/tomcat/blob/cbe6e15ee81e2fc6232954292a80cca5d1e84009/java/org/apache/coyote/http11/AbstractHttp11Protocol.java#L653-L674

Security-advisory source:

- NGINX, **nginx security advisories** (dynamic index; accessed 2027-01-02): https://nginx.org/en/security_advisories.html . The 2026 advisories include a use-after-free while discarding a request body (CVE-2026-137663) and an infinite loop while reading a client request body over TLS 1.3 (CVE-2026-118899). These are not evidence of Ckarta exposure or code equivalence. They motivate Ckarta-specific tests that pin discard buffers/connection owners through every callback, reject duplicate retirement, and bound progress/work in every receive/discard loop.

Applicability and limits: RFCs are normative; Microsoft Learn documents the Windows API contract; NGINX/Tomcat are pinned implementation comparisons only. NGINX's lingering defaults and Tomcat's 2 MiB swallow default are not Ckarta policy. The selected Windows minimum and MinGW header gate are resolved below. `TCP_INFO_v0.BytesInFlight == 0` remains an optional candidate early-stop condition after every response/TLS-alert SEND has retired and `SD_SEND` has closed future SEND admission; it is not a remote-application receipt signal and still requires end-to-end loopback evidence around TLS records, retransmission, FIN and peer EOF. The preferred baseline close path remains peer EOF after `SD_SEND`.


### MinGW-w64 header gates and older Windows TCP statistics alternatives (2027-01-02)

- Ckarta's `scripts/build.sh` and `scripts/build-clang64-sanitizers.sh` now pass `-D_WIN32_WINNT=0x0A00` and `-DNTDDI_VERSION=0x0A000003`.
- The exact UCRT64 and CLANG64 setup logs for workflow #1581 install MinGW-w64 headers package `14.0.0.r861.g1ab7bf398-1`, corresponding to source commit `1ab7bf398d6e72d16186026ec47b37768bfe57eb`. Its `mstcpip.h` guards `SIO_TCP_INFO` and `TCP_INFO_v0` with `NTDDI_VERSION >= NTDDI_WIN10_RS2`: https://github.com/mingw-w64/mingw-w64/blob/1ab7bf398d6e72d16186026ec47b37768bfe57eb/mingw-w64-headers/include/mstcpip.h#L18-L18 ; https://github.com/mingw-w64/mingw-w64/blob/1ab7bf398d6e72d16186026ec47b37768bfe57eb/mingw-w64-headers/include/mstcpip.h#L105-L107 ; https://github.com/mingw-w64/mingw-w64/blob/1ab7bf398d6e72d16186026ec47b37768bfe57eb/mingw-w64-headers/include/mstcpip.h#L186-L207
- The same pinned `sdkddkver.h` defines Windows 8 as `0x0602`, Windows 10 as `0x0A00`, `NTDDI_WIN10_RS2` as `0x0A000003`, and derives pre-Windows-10 `NTDDI_VERSION` from `_WIN32_WINNT`: https://github.com/mingw-w64/mingw-w64/blob/1ab7bf398d6e72d16186026ec47b37768bfe57eb/mingw-w64-headers/include/sdkddkver.h#L13-L26 ; https://github.com/mingw-w64/mingw-w64/blob/1ab7bf398d6e72d16186026ec47b37768bfe57eb/mingw-w64-headers/include/sdkddkver.h#L139-L139 ; https://github.com/mingw-w64/mingw-w64/blob/1ab7bf398d6e72d16186026ec47b37768bfe57eb/mingw-w64-headers/include/sdkddkver.h#L176-L185
- Microsoft Learn, **TCP_INFO_v0 structure**: `BytesInFlight` is the current number of sent bytes not yet acknowledged; minimum client Windows 10 version 1703, minimum server Windows Server 2016: https://learn.microsoft.com/en-us/windows/win32/api/mstcpip/ns-mstcpip-tcp_info_v0
- Microsoft Learn, **GetPerTcpConnectionEStats**: retrieves IPv4 per-connection extended statistics and requires that extended statistics were previously enabled: https://learn.microsoft.com/en-us/windows/win32/api/iphlpapi/nf-iphlpapi-getpertcpconnectionestats
- Microsoft Learn, **SetPerTcpConnectionEStats**: the enabling call is restricted to a caller in the Administrators group; the API is defined from Windows Vista onward: https://learn.microsoft.com/en-us/windows/desktop/api/iphlpapi/nf-iphlpapi-setpertcpconnectionestats
- Microsoft Learn, **TCP_ESTATS_DATA_ROD_v0**: contains `SndUna`, `SndNxt` and `ThruBytesAcked`, but its statistics are only available after the privileged enablement step: https://learn.microsoft.com/en-us/windows/desktop/api/tcpestats/ns-tcpestats-tcp_estats_data_rod_v0

Decision and implementation: Ckarta adopts `SIO_TCP_INFO` with no Windows 8/8.1 compatibility shim. Both build profiles explicitly target `_WIN32_WINNT=0x0A00` and `NTDDI_VERSION=0x0A000003`; the supported minimum is Windows 10 version 1703 (desktop) / Windows Server 2016. `ck_net_connection_query_tcp_info()` now performs a synchronous version-0 `WSAIoctl` while holding the runtime submission admission and connection lock, validates the returned structure length, clears output on failure and preserves the raw Winsock error. It is a connection-level statistics primitive only; no staged TLS/TCP close or remote-application receipt guarantee is implemented. `GetPerTcpConnectionEStats` remains rejected as the default because its enabling call requires an Administrators-group caller and the IPv4/IPv6 APIs are separate.
