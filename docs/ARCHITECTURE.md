# Ckarta Architecture — Windows x64 / UCRT64

## 1. Product boundary

Ckarta is a Windows x64 / MSYS2 UCRT64 product. Native networking uses documented Winsock/Win32 APIs and IOCP. C is the process and native-resource owner; Java owns Servlet/container semantics. Jakarta Servlet 6.1 is the target application-facing contract, not a current TCK compatibility claim.

Linux/POSIX transport is not a second product backend. Its historical algorithms may inform design only after their invariants are independently checked against Win32/Winsock semantics.

## 2. Target architecture

```text
C main / configuration
        |
native runtime + Winsock / IOCP / TLS data plane
        |
bounded, identity-checked request handoff
        |
Java runtime / Servlet container / application executor
        |
value-only completion and native response ownership
```

The C data plane owns sockets, IOCP operations, protocol framing, request/connection lifetime and TLS transport. The Java container owns Servlet lifecycle, application execution, sessions, filters, listeners and Servlet async semantics. JNI is a narrow, versioned boundary; Java does not own native pointers or free C buffers.

No IOCP worker may execute Servlet application code. Native and Java queues are bounded independently; queue rejection, cancellation and shutdown are explicit lifecycle events.

## 3. Canonical responsibility boundaries

- Overall architecture and this target: this document.
- Function flow: [`CKARTA_FUNCTION_FLOW.md`](CKARTA_FUNCTION_FLOW.md).
- Native/Java ABI: [`JNI_ABI.md`](JNI_ABI.md).
- Object lifetime and retirement: [`CONNECTION_OWNERSHIP.md`](CONNECTION_OWNERSHIP.md).
- Thread roles and synchronization: [`THREAD_MODEL.md`](THREAD_MODEL.md), [`CONCURRENCY_MODEL.md`](CONCURRENCY_MODEL.md).
- Network completion and IOCP operations: [`EVENT_BACKEND.md`](EVENT_BACKEND.md).
- HTTP/1.1 framing and response transaction: [`HTTP_FRAMING_POLICY.md`](HTTP_FRAMING_POLICY.md), [`HTTP_RESPONSE_STATE.md`](HTTP_RESPONSE_STATE.md).
- TLS and security gates: [`SECURITY_BASELINE.md`](SECURITY_BASELINE.md).
- Build and acceptance: [`BUILD_SYSTEM.md`](BUILD_SYSTEM.md).

## 4. Current implementation boundary

The current executable is a JNI/software-completion smoke path: C main loads and validates configuration, prepares an OpenSSL server `SSL_CTX` from the required PEM certificate-chain/private-key pair, bootstraps the Windows JDK, dispatches a bounded Java task, receives value-only completion records through a dedicated software IOCP and performs controlled shutdown. The context is not attached to a listener.

The repository also contains separately built and tested components for IPv4/IPv6-only Winsock listener and connection ownership, AcceptEx dispatch, a bounded generation-protected registry/consumer, network IOCP workers, a shared multi-listener completion router, HTTP ingress/egress adapters, a bounded-BIO OpenSSL TLS server engine, a per-connection TLS/IOCP adapter, and a retryable process-level network shutdown coordinator. These form component-level paths and loopback tests; they are not wired into production `main()`.

The TLS engine supports TLS 1.2+, an HTTP/1.1 ALPN policy, bounded ciphertext/plaintext handling and authenticated `close_notify`. Startup config requires a PEM chain/key pair and `main()` prepares the server context before JVM bootstrap. The standalone engine checks local server-leaf validity dates and server purpose; optional `tls_server_dns_name` requires one configured DNS-ID to match the local leaf's SAN dNSName (without CN fallback), while optional `tls_server_ip_address` requires one exact IPv4/IPv6 match against SAN iPAddress. When both are configured, both must match the same leaf. These are local-leaf preflights only; they are not peer reference-identity verification or proof of issuer-chain trust. Opt-in `tls_client_auth "required"` verifies client-certificate presence and its chain against the configured CA; optional CRL checking and client-certificate verification-depth configuration are also implemented. Complete configured-host coverage, client reference identity, certificate-to-principal mapping/authorization, SNI/certificate selection, no-SNI/default-certificate behavior, HTTP authority binding and production mTLS integration remain unimplemented.

## 5. Removed legacy implementation

The former Linux/POSIX socket, readiness/eventfd transport, pthread and Linux-specific JNI benchmark artifacts have been removed from this product branch. Transport-independent HTTP parsing/framing components remain. Linux source is not retained merely for parity.

## 6. Production integration gates

The following are not complete:

1. Production TLS listener activation, SAN/name and certificate-selection policy, peer-authentication and authority-binding policy.
2. Startup/rollback that assembles listener, router, consumer, TLS transports and network shutdown ownership under one process owner.
3. Request identity and lifetime propagation from production HTTP parsing through JNI/Servlet dispatch.
4. Production response status/close policy, Servlet response facade and deterministic application-level backpressure.
5. Servlet routing/security constraints and Servlet 6.1 TCK.
6. End-to-end deployment, fuzz/sanitizer coverage and reproducible UCRT64 workload benchmarks.

## 7. Verification claims

Component tests verify only their stated schedules and boundaries. They do not establish production integration, exhaustive concurrency correctness, Servlet compatibility certification or a performance advantage. Current verification and open gates are recorded in [`WORK_STATE.md`](WORK_STATE.md); build/test scope is owned by [`BUILD_SYSTEM.md`](BUILD_SYSTEM.md).
