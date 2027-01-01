# Ckarta UCRT64 Working Tree

Product target: Windows x64 / MSYS2 UCRT64 only. The live Git tree is authoritative; this document is a short directory/function guide, not an inventory of current work status.

## Root and build

- `WORKING_RULES`, `README.md`, `docs/`: work rules, entry points, canonical contracts and state.
- `scripts/build.sh`: only build implementation; `Makefile` contains compatibility aliases.
- `scripts/audit_pe_dependencies.sh`: recursive static import-closure audit rooted at the Ckarta executable. OpenSSL DLLs are staged app-local and treated as external leaf modules; JDK/OpenSSL internal import closures are not traversed.
- `scripts/verify-windows-runtime.ps1`: manual release JNI/JVM smoke with child `PATH` restricted to Windows `System32`; this is not a separate clean-machine deployment test.
- `.github/workflows/build-smoke.yml`: Windows 2022 / UCRT64 / JDK 21 build workflow.
- `conf/`: startup configuration; `conf/ckarta.conf` expects operator-provisioned PEM server chain/key files and must not point at test fixtures.
- `third_party/nginx`, `third_party/tomcat`: pinned read-only reference source trees.

## Native C

- `core/`, `config/`, `error/`: process entry, configuration and error record.
- `jni/`: request descriptor, JNI ABI and JVM runtime.
- `completion/`: bounded software-completion ring and its dedicated IOCP notification.
- `net/`: standalone Winsock listener/connection owner, generation-protected registry, IOCP worker pool, AcceptEx dispatcher, downstream consumer, shared multi-listener router, HTTP ingress/egress adapters, per-connection TLS ingress adapter and retryable network-shutdown coordinator. These are not started by production `main()`.
- `http/`: transport-independent HTTP/1.1 parser, chunked decoder, input and request-body FIFO, plus the standalone TLS-selected-host authority validator.
- `output/`: transport-independent response transaction and header serialization.
- `tls/`: OpenSSL bounded-BIO server-session engine. It owns no SOCKET; `main()` now prepares its SSL_CTX from the required config paths but does not start a production listener. Peer authentication and listener integration remain pending.

## Java

`java/` contains bootstrap/runtime, native request facade, bounded executor, AsyncContext semantic core and Servlet-facing adapters/prototypes. Their presence does not establish a complete Servlet container or TCK compatibility.

## Tests

`tests/` contains UCRT64-native unit tests, Java semantic tests and standalone Winsock/IOCP/TLS loopbacks. The build test inventory and exact compile/run commands live in [`BUILD_SYSTEM.md`](BUILD_SYSTEM.md); current pass/fail and pending gates live in [`WORK_STATE.md`](WORK_STATE.md).
