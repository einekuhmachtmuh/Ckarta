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
- `net/`：standalone Winsock listener/connection owner, bounded generation-protected connection registry, low-level IOCP worker pool, AcceptEx-to-registry dispatcher, bounded downstream connection consumer, shared multi-listener IOCP completion router, and HTTP ingress/egress adapters; not started by production `main()`.
- `http/`：HTTP parser、chunked framing、input/body FIFO。
- `output/`：transport-independent response transaction/header serialization。
- TLS 是核心產品契約且預設啟用，UCRT64 使用外部 OpenSSL shared DLL；TLS listener/handshake 與資料路徑仍屬後續實作階段。Proxy/static/cache/limit/logging 等為其他後續 subsystem。

POSIX socket/event/readiness transport、reader/writer、Linux connection registry glue 已移除。The standalone accept dispatcher and downstream consumer now wire the listener, worker pool, connection owner, registry lease queue, tracked WSARecv and HTTP input adapter in loopback tests; production startup, response dispatch and global completion drain remain unimplemented.

## Java

Java source includes bootstrap/runtime、native request facade、bounded async executor、AsyncContext semantic core、Servlet 6.1 adapters/prototypes。Presence of a prototype does not imply a complete Servlet container or TCK compatibility.

## Tests

Current test set: config/error/request lifecycle; Win32 request races; IOCP software completion queue and connection-registry lifecycle; standalone Winsock listener/connection/worker, AcceptEx-to-registry dispatch, downstream connection-consumer HTTP-ingress/cancellation, shared two-listener completion-router ACCEPT/RECEIVE/SEND loopback and HTTP adapter loopbacks; HTTP parser/chunked/input/body/response; Java AsyncContext/Servlet async semantics; JNI/JVM smoke executable. Build verification also performs static PE import closure checks; the release-only isolated-PATH PowerShell probe is manual.

The user reports that the preceding baseline's UCRT64 `make test` and `make release` passed. The new PE audit and isolated-PATH runtime probe have not yet run on Windows; do not extend the preceding result to the new HEAD.

The network shutdown coordinator in `c/net/ck_iocp_network_shutdown.[ch]` now owns the retryable teardown order for an already-running sealed-router stack. Its Debug loopback test starts two listener routes and workers, leaves accepted connection leases queued, then verifies the coordinator stops admission, drains ACCEPT/consumer work while workers remain alive, joins workers, and destroys borrowed components in dependency order. It is not wired into production `main()` or Java/JVM shutdown.
