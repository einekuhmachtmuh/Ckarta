# Ckarta UCRT64 Working Tree

Product target: Windows x64 / MSYS2 UCRT64 only.

## Root

- `WORKING_RULES`、`README.md`、`docs/`：規則、入口、專題合約與工作狀態。
- `scripts/build.sh`：唯一 build implementation；自動呼叫 `scripts/audit_pe_dependencies.sh`。
- `scripts/audit_pe_dependencies.sh`：產品 EXE + JDK JVM DLL 的 static PE import-closure audit。
- `scripts/verify-windows-runtime.ps1`：System32-only PATH 下的 release JNI/JVM smoke probe。
- `Makefile`：only compatibility aliases to build.sh。
- `.github/workflows/build-smoke.yml`：Windows 2022/UCRT64/JDK 21 CI。
- `conf/`：startup configuration.
- `third_party/nginx`、`third_party/tomcat`：pinned upstream source references.
- `c/`、`java/`、`tests/`：native C、Java semantics、UCRT64-compatible tests.

## Native C

- `core/`：C main、config、JVM smoke orchestration。
- `config/`、`error/`：portable configuration/error modules。
- `jni/`：JNI request descriptor/runtime；runtime 使用 Windows JDK 21 jvm.dll。
- `completion/`：bounded software completion ring + dedicated IOCP notification。
- `net/`：standalone Winsock listener/connection owner, bounded generation-protected connection registry, low-level IOCP worker pool, AcceptEx-to-registry dispatcher, bounded downstream connection consumer, per-connection IOCP TLS ingress adapter, shared multi-listener completion router, retryable process-level network shutdown owner (including explicitly registered TLS transports), and HTTP ingress/egress adapters; none is started by production `main()`.
- `http/`：HTTP parser、chunked framing、input/body FIFO。
- `output/`：transport-independent response transaction/header serialization。
- `tls/`：standalone OpenSSL server-session engine；bounded BIO pair、TLS 1.2+、HTTP/1.1 ALPN policy、ciphertext feed/pull、plaintext read/write、close_notify，並在 context initialization 拒絕 expired/not-yet-valid local leaf certificate。Engine 不擁有 SOCKET；`net/ck_iocp_tls_transport.[ch]` 提供 per-connection IOCP ingress adapter，其 RECEIVE/SEND completion 經 shared router dispatch，且可由 process-level shutdown owner 在明確註冊後取消、drain 並回收。Peer trust/revocation、server SAN/hostname coverage、SNI/Host binding、production TLS listener/configuration、HTTP parsing/dispatch 與 Servlet path 仍待完成.
- TLS 是核心產品契約且預設啟用，UCRT64 使用外部 OpenSSL shared DLL。Proxy/static/cache/limit/logging 等為其他後續 subsystem。

POSIX socket/event/readiness transport、reader/writer、Linux connection registry glue 已移除。Standalone accept dispatcher, consumer, shared router and process-level shutdown coordinator now cover listener admission, registry lease queue, tracked WSARecv, HTTP input, explicitly registered TLS transport cancellation, and dependency-ordered global component drain in loopback tests; production listener startup, response dispatch, process/JVM coordination and `main()` wiring remain unimplemented.

## Java

Java source includes bootstrap/runtime、native request facade、bounded async executor、AsyncContext semantic core、Servlet 6.1 adapters/prototypes。Presence of a prototype does not imply a complete Servlet container or TCK compatibility.

## Tests

Current test set: config/error/request lifecycle; Win32 request races; IOCP software completion queue and connection-registry lifecycle; standalone Winsock listener/connection/worker, AcceptEx-to-registry dispatch, downstream connection-consumer HTTP-ingress/cancellation, shared two-listener completion-router ACCEPT/RECEIVE/SEND loopback, process network-shutdown drain with a TLS 1.2 transport plus active HTTP/queued-lease owners, per-connection IOCP TLS-ingress loopback, HTTP adapters, transport-independent HTTP parser/chunked/input/body/response; OpenSSL TLS engine tests for certificate/key matching, expired/not-yet-valid local leaf certificate rejection, TLS 1.2/1.3 handshake, ALPN/SNI metadata, encrypted application round-trip, bounded BIO backpressure, close_notify, malformed/truncated input and abrupt transport EOF; Java AsyncContext/Servlet async semantics; JNI/JVM smoke executable. TLS test certificates and private keys under `tests/tls/fixtures/` are test-only and must never be deployed. Build verification also performs static PE import closure checks; the release-only isolated-PATH PowerShell probe is manual.

The user reports that the preceding baseline's UCRT64 `make test` and `make release` passed. The TLS engine's local development tests were run on Linux with a Win32 synchronization shim and the host OpenSSL; this is not Windows UCRT64 evidence. The exact commit's UCRT64 workflow remains the acceptance gate.

The network shutdown coordinator in `c/net/ck_iocp_network_shutdown.[ch]` now owns retryable teardown for an already-running sealed-router stack. Its Debug loopback test keeps an HTTP body borrow, a second pending RECEIVE, a third accepted lease transferred into a real TLS 1.2 transport and registered with the coordinator, and a fourth queued lease. Shutdown aborts and drains TLS completions while workers remain alive, destroys the handler/session, releases the lease, retires/destroys the connection, then drains remaining consumer owners and destroys borrowed components in dependency order. This is component-level network shutdown, not production `main()` or Java/JVM termination.

The connection owner's native completion-handler API lives in `c/net/ck_iocp_connection.[ch]`. The router invokes a registered per-connection RECEIVE/SEND handler under an owner-lifetime pin; unhandled connections retain the consumer fallback. `tests/net/ck_iocp_connection_handler_test.c` verifies callback-pin reclamation, while `tests/net/ck_iocp_tls_transport_test.c` verifies TLS ingress through the shared accept dispatcher, router and worker pool.
