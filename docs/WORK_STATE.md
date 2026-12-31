# Ckarta 工作現況

本文件只描述 `UCRT64-dev` 的 current state、可驗證邊界與尚未完成的 gates；不作為 changelog。Git、source、tests、latest CI 與各 specialist owner 是驗證依據。

## 1. Product baseline

- 唯一產品平台：Windows x64 / MSYS2 UCRT64（MinGW-w64 GCC + UCRT）；C baseline C11。
- JVM baseline：Windows OpenJDK 21；Servlet target：Jakarta Servlet 6.1。
- Native networking contract：documented Win32/Winsock/IOCP。Linux/POSIX backend、pthread、epoll、eventfd、io_uring 與 Linux CI 不是本分支的 product acceptance gates。
- Fixed research references: Nginx 1.30.4 commit `017cf98dcce217946572a896f0992370475e189f`; Tomcat 11.0.25 commit `cbe6e15ee81e2fc6232954292a80cca5d1e84009`. Full source/spec/API provenance is in `docs/REFERENCE_SOURCES.md`.

## 2. Executable and component boundaries

**Executable path.** `c/core/main.c` loads/validates configuration, prepares an OpenSSL server `SSL_CTX` from the configured PEM chain/key before JVM bootstrap, starts the Windows JVM on a dedicated native bootstrap thread, dispatches JNI work to a bounded Java executor, receives value-only completion records through a bounded ring and dedicated software IOCP, and performs controlled smoke shutdown. The SSL_CTX preparation does not start a listener or make this a production network server.

**Configuration.** The startup loader applies registered directives to a private copy of the current core-owned configuration and commits only after the complete file has been read, parsed, processed by every directive handler, and closed successfully, with TLS chain/key and client-auth/CA/CRL/depth cross-field validation passed. Open/read/syntax/unknown-directive/handler/close/cross-field failures discard the staging copy and preserve the caller's previous values and configured flags. The clone/destroy path covers all five owning path strings (`class_path`, `tls_certificate_chain_path`, `tls_private_key_path`, `tls_client_ca_path`, `tls_client_crl_path`), the scalar client verification-depth value and its configured flag; future owning fields must be added to both clone and destroy paths. Directive handlers may mutate only the supplied staging configuration and must not perform external side effects. This is a synchronous startup-time transaction, not thread-safe atomic publication or hot reload. The regression scope is recorded in docs/BUILD_SYSTEM.md.

**Standalone network components.** The product source set includes an IPv4 Winsock listener and connection owner, tracked AcceptEx/WSARecv/WSASend, generation-protected connection registry, bounded downstream consumer, low-level IOCP worker pool, shared multi-listener completion router, HTTP ingress/egress adapters, per-connection TLS/IOCP ingress adapter and retryable process-level network shutdown coordinator. Windows loopback tests exercise these components, including a registered TLS transport drain while workers remain alive. They are not assembled or started by production `main()`.

**HTTP.** The C HTTP parser/chunked decoder/input/body FIFO and response transaction/serializer are transport-independent components. Standalone Winsock adapters bridge receive and send completions to them. Production HTTP request dispatch, response status/close policy and Servlet response facade are not integrated.

**TLS.** TLS is a core product requirement and the default configuration must enable a TLS listener; the server-session engine and IOCP ingress adapter exist as standalone components. `tls_certificate_chain` and `tls_private_key` are required as a pair. `tls_client_auth "none"|"required"` defaults to `none`; `required` must be paired with `tls_client_ca` (PEM bundle). Optional `tls_client_crl` accepts one PEM CRL bundle only with required auth. Optional `tls_client_verify_depth` is a strict decimal integer from 0 to 100 and is accepted only with required client authentication; when absent, the engine makes no depth-setting call and preserves OpenSSL's default of 100. `main()` prepares the configured `SSL_CTX` before JVM bootstrap. In required mode the engine loads CA trust anchors separately from the acceptable issuer-name list, sets `SSL_VERIFY_PEER | SSL_VERIFY_FAIL_IF_NO_PEER_CERT`, and only reports handshake completion when a client certificate is present and `SSL_get_verify_result() == X509_V_OK`. When a CRL bundle is configured, it is loaded into the context-owned `X509_STORE` and `X509_V_FLAG_CRL_CHECK | X509_V_FLAG_CRL_CHECK_ALL` make revoked certificates, expired CRLs and missing applicable CRLs fail verification. With no CRL configured, existing chain-verification behavior is unchanged. CRLs are loaded at context initialization and require context recreation after bundle updates. Exact-head UCRT64 CI tests trusted/missing/untrusted certificates and valid/revoked/expired/foreign CRL cases, plus malformed/missing CRL files and `main -T` CRL-path reporting/private-key redaction. `-t`/`-T` perform the same resource check and `-T` redacts the private-key path. The engine requires TLS 1.2+, supports HTTP/1.1 ALPN and disables resumption/tickets/early data. OCSP, CRL refresh/reload, certificate-to-principal mapping, client reference-identity policy, server SAN/name policy, key ACL/renewal, SNI certificate selection, HTTP Host/authority binding and production listener/identity integration remain pending. The depth slice is implemented in source but awaits exact-head Windows UCRT64 verification; the parent run #1359 does not verify this source change. No application principal or authenticated request identity may be claimed.

**Java.** The repository contains JNI bootstrap/runtime and tested async/Servlet semantic adapters. It does not yet provide a complete production request/response container path or Servlet 6.1 TCK certification.

## 3. Build and verification baseline

- `scripts/build.sh debug|release|clean` is the only build implementation; the root Makefile provides thin aliases.
- Debug builds run the native/Java component suite and standalone Winsock/IOCP/TLS loopbacks. Release builds apply the configured optimization and PE hardening checks. Full source/test inventory is owned by `docs/BUILD_SYSTEM.md`.
- The PE import-closure audit is rooted at `ckarta.exe`; the debug OpenSSL probe checks its direct OpenSSL imports and app-local loading. This does not recursively inspect JDK JVM or OpenSSL DLL internal dependencies. The PowerShell isolated-PATH probe and separate clean Windows machine deployment test are distinct gates.
- Latest verified source/test implementation commit: `b5caaa627eac0ff72b36dee2afa06b469da4050f` (CRL fixture correction included), Windows UCRT64 Actions run [#1355 / ID 52946832519](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/52946832519). UCRT64/OpenSSL 4.1.1 and JDK 21 environment verification, Debug build/test, Release build, clean and post-job cleanup all passed. `CKARTA_CONFIG_LOAD_TRANSACTION_OK`, `CKARTA_TLS_CONFIG_FAIL_CLOSED_OK`, `CKARTA_TLS_CLIENT_CRL_CONFIG_OK`, `CKARTA_TLS_CLIENT_CERT_CRL_CHECK_OK`, `CKARTA_TLS_CONFIGURATION_OK`, and Debug/Release `CKARTA_BUILD_OK` markers appeared. This verifies the standalone required-client-certificate and opt-in CRL component path plus config/startup smoke only; it does not verify production listener or request-dispatch integration.
- Earlier verified transactional-loader baseline: commit `9f78699cd0ec145cee886188d5dd30990e8af1c5`, exact-head UCRT64 Actions run [#1342 / ID 52921354521](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/52921354521), completed successfully. The later pre-slice documentation-only history reached parent HEAD `ef28d19a25f75f25156eed98e54c4c57c9016723`; exact-head workflow #1345 also passed there. These older runs are historical and are not the verification for the current slice.
- No local MSYS2 UCRT64 execution, sanitizer run, fuzz campaign, Servlet TCK run or reproducible workload benchmark is claimed for this baseline.

## 4. Retired material

The Linux/POSIX socket/readiness transport and Linux-only JNI benchmark harness have been removed. Transport-independent HTTP algorithms remain. The UCRT64 benchmark protocol is `docs/THREAD_BENCHMARK_PLAN.md`; no benchmark executable or performance result currently exists.

## 5. Current gates

1. Complete production TLS integration: OCSP revocation policy, CRL refresh/reload orchestration, certificate-to-principal mapping, client/server reference-identity/name policy as applicable, key-file ACL/renewal, SNI certificate/client-auth selection, effective HTTP authority binding, and a production listener/startup owner. The standalone required-client-certificate chain-verification and opt-in CRL-checking components are implemented but do not satisfy this integration gate.
2. Assemble listener, router, consumer, TLS owners and network shutdown into one production process owner with startup partial-failure rollback; coordinate network drain with Java executor stop, JNI-attached thread termination and `DestroyJavaVM()`.
3. Carry request identity (`request_id`, `owner_token`, `lifetime_token`, `cycle_id`) through production HTTP-to-Servlet dispatch with owner pinning, exactly-once retirement and BodySource lifetime.
4. Complete production HTTP response mapping, status/close policy, backpressure and Servlet response facade.
5. Implement Servlet routing/security constraints and run Servlet 6.1 TCK.
6. Complete fuzz/negative/resource-exhaustion testing, a supported sanitizer profile, isolated-PATH/clean-machine deployment, and reproducible UCRT64 benchmarks.

## 6. Next-work rule

Choose the next implementation slice only after checking the relevant canonical owners, current callers/tests, Windows API contracts and applicable upstream reference gaps. Do not infer production integration from component-test success. Keep the current status here; put dated implementation/verification history in `docs/WORK_LOG.md`.
