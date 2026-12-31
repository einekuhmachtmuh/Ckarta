# Ckarta 工作現況

本文件只描述 `UCRT64-dev` 的 current state、可驗證邊界與尚未完成的 gates；不作為 changelog。Git、source、tests、latest CI 與各 specialist owner 是驗證依據。

## 1. Product baseline

- 唯一產品平台：Windows x64 / MSYS2 UCRT64（MinGW-w64 GCC + UCRT）；C baseline C11。
- JVM baseline：Windows OpenJDK 21；Servlet target：Jakarta Servlet 6.1。
- Native networking contract：documented Win32/Winsock/IOCP。Linux/POSIX backend、pthread、epoll、eventfd、io_uring 與 Linux CI 不是本分支的 product acceptance gates。
- Fixed research references: Nginx 1.30.4 commit `017cf98dcce217946572a896f0992370475e189f`; Tomcat 11.0.25 commit `cbe6e15ee81e2fc6232954292a80cca5d1e84009`. Full source/spec/API provenance is in `docs/REFERENCE_SOURCES.md`.

## 2. Executable and component boundaries

**Executable path.** `c/core/main.c` loads/validates configuration, prepares an OpenSSL server `SSL_CTX` from the configured PEM chain/key before JVM bootstrap, starts the Windows JVM on a dedicated native bootstrap thread, dispatches JNI work to a bounded Java executor, receives value-only completion records through a bounded ring and dedicated software IOCP, and performs controlled smoke shutdown. The SSL_CTX preparation does not start a listener or make this a production network server.

**Configuration.** The startup loader applies registered directives to a private copy of the current core-owned configuration and commits only after the complete file has been read, parsed, processed by every directive handler, and closed successfully, and passed TLS chain/key pair validation. Open/read/syntax/unknown-directive/handler/close/cross-field failures discard the staging copy and preserve the caller's previous values and configured flags. The clone/destroy path covers all three owning path strings (`class_path`, `tls_certificate_chain_path`, `tls_private_key_path`) and their configured flags; future owning fields must be added to both clone and destroy paths. Directive handlers may mutate only the supplied staging configuration and must not perform external side effects. This is a synchronous startup-time transaction, not thread-safe atomic publication or hot reload. The regression scope is recorded in docs/BUILD_SYSTEM.md.

**Standalone network components.** The product source set includes an IPv4 Winsock listener and connection owner, tracked AcceptEx/WSARecv/WSASend, generation-protected connection registry, bounded downstream consumer, low-level IOCP worker pool, shared multi-listener completion router, HTTP ingress/egress adapters, per-connection TLS/IOCP ingress adapter and retryable process-level network shutdown coordinator. Windows loopback tests exercise these components, including a registered TLS transport drain while workers remain alive. They are not assembled or started by production `main()`.

**HTTP.** The C HTTP parser/chunked decoder/input/body FIFO and response transaction/serializer are transport-independent components. Standalone Winsock adapters bridge receive and send completions to them. Production HTTP request dispatch, response status/close policy and Servlet response facade are not integrated.

**TLS.** TLS is a core product requirement and the default configuration must enable a TLS listener; the server-session engine and IOCP ingress adapter exist as standalone components. `tls_certificate_chain` and `tls_private_key` are now required as a pair and loaded into an `SSL_CTX` by `main()` before JVM bootstrap; key match and local leaf validity are checked. `-t`/`-T` perform the same resource check and `-T` redacts the private-key path. The engine requires TLS 1.2+, supports HTTP/1.1 ALPN, disables resumption/tickets/early data and still sets `SSL_VERIFY_NONE`. Peer trust-chain/time/revocation validation, reference identity, server SAN/name policy, key ACL/renewal, SNI certificate selection, HTTP Host/authority binding, mTLS and production listener integration remain pending. No authenticated peer identity may be claimed.

**Java.** The repository contains JNI bootstrap/runtime and tested async/Servlet semantic adapters. It does not yet provide a complete production request/response container path or Servlet 6.1 TCK certification.

## 3. Build and verification baseline

- `scripts/build.sh debug|release|clean` is the only build implementation; the root Makefile provides thin aliases.
- Debug builds run the native/Java component suite and standalone Winsock/IOCP/TLS loopbacks. Release builds apply the configured optimization and PE hardening checks. Full source/test inventory is owned by `docs/BUILD_SYSTEM.md`.
- The PE import-closure audit is rooted at `ckarta.exe`; the debug OpenSSL probe checks its direct OpenSSL imports and app-local loading. This does not recursively inspect JDK JVM or OpenSSL DLL internal dependencies. The PowerShell isolated-PATH probe and separate clean Windows machine deployment test are distinct gates.
- Latest verified source/test implementation commit: bd8f528392634b42c99d2ed4890d3fc98a16d08e, Windows UCRT64 Actions run [#1340 / ID 52920978296](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/52920978296). UCRT64/JDK 21 environment verification, Debug Build/test, Release build, Clean and post-job cleanup all passed. The new CKARTA_CONFIG_LOAD_TRANSACTION_OK marker appeared exactly once. This verifies the transactional loader implementation commit.
- Final previously verified source/test commit: 9f78699cd0ec145cee886188d5dd30990e8af1c5 adds only the C Tab-indentation correction required by NAMING_CONVENTIONS on top of the verified transactional loader. Exact-head Windows UCRT64 Actions run [#1342 / ID 52921354521](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/52921354521) completed successfully: environment verification, Debug Build/test, Release build, Clean and post-job cleanup all passed. The CKARTA_CONFIG_LOAD_TRANSACTION_OK marker appeared exactly once; Debug/Release CKARTA_BUILD_OK markers each appeared exactly once. Later documentation/log-only commits reached parent HEAD `ef28d19a25f75f25156eed98e54c4c57c9016723`; pre-slice exact-head workflow #1345 passed there.
- No local MSYS2 UCRT64 execution, sanitizer run, fuzz campaign, Servlet TCK run or reproducible workload benchmark is claimed for this baseline.

## 4. Retired material

The Linux/POSIX socket/readiness transport and Linux-only JNI benchmark harness have been removed. Transport-independent HTTP algorithms remain. The UCRT64 benchmark protocol is `docs/THREAD_BENCHMARK_PLAN.md`; no benchmark executable or performance result currently exists.

## 5. Current gates

1. Complete production TLS configuration beyond the implemented PEM chain/key path pair and local SSL_CTX preparation: SAN/name coverage, peer trust/time/revocation/reference-identity verification, key-file ACL/renewal, SNI selection, effective HTTP authority binding and explicit mTLS policy.
2. Assemble listener, router, consumer, TLS owners and network shutdown into one production process owner with startup partial-failure rollback; coordinate network drain with Java executor stop, JNI-attached thread termination and `DestroyJavaVM()`.
3. Carry request identity (`request_id`, `owner_token`, `lifetime_token`, `cycle_id`) through production HTTP-to-Servlet dispatch with owner pinning, exactly-once retirement and BodySource lifetime.
4. Complete production HTTP response mapping, status/close policy, backpressure and Servlet response facade.
5. Implement Servlet routing/security constraints and run Servlet 6.1 TCK.
6. Complete fuzz/negative/resource-exhaustion testing, a supported sanitizer profile, isolated-PATH/clean-machine deployment, and reproducible UCRT64 benchmarks.

## 6. Next-work rule

Choose the next implementation slice only after checking the relevant canonical owners, current callers/tests, Windows API contracts and applicable upstream reference gaps. Do not infer production integration from component-test success. Keep the current status here; put dated implementation/verification history in `docs/WORK_LOG.md`.
