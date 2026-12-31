# Ckarta Hot Path Review — Windows/UCRT64

## 1. Reference scope

Pinned Nginx is used for native networking, buffering, request and security-path comparisons. Pinned Tomcat is used for Servlet/container lifecycle, Java-side dispatch and request/response semantics. Exact revisions and inspected source locations are maintained in [`REFERENCE_SOURCES.md`](REFERENCE_SOURCES.md). Neither implementation is a normative specification for Ckarta.

## 2. Current executable path

The executable currently exercises only the JNI/software-completion path:

```text
C main
→ parse and validate configuration
→ bootstrap Windows JVM on a dedicated native thread
→ Java runtime / bounded executor
→ JNI value-only completion publisher
→ bounded native ring + software IOCP notification
→ native request completion / controlled shutdown
```

This is the current executable smoke path, not the production network data plane.

## 3. Separately tested network components

The repository has standalone Windows component paths:

- Winsock listener and connection owner with tracked AcceptEx/WSARecv/WSASend operations.
- Generation-protected connection registry, AcceptEx dispatcher and bounded downstream consumer.
- Shared multi-listener completion router and IOCP worker pool.
- HTTP receive/input and response/send adapters with connection/request identity checks.
- OpenSSL BIO-pair TLS engine and per-connection TLS/IOCP ingress adapter.
- Retryable process-level network shutdown coordinator, including explicit ownership/drain of registered TLS transports.

These tests establish the named component interactions and selected loopback schedules. They do not mean the listener, router, HTTP pipeline or TLS policy is started from production `main()`, nor do they prove the Java Servlet request path is integrated.

## 4. Hot-path design constraints

- Keep parsing/framing interpretation in one canonical native path.
- Use bounded queues and explicit overload/rejection behavior.
- Keep socket operations, OVERLAPPED storage and result retirement under connection-owner lifetime rules.
- Keep IOCP workers out of Servlet/application execution.
- Cross JNI at bounded semantic boundaries; do not create a Java mirror object for every native header/field.
- Preserve borrowed native buffers until explicit acknowledgement and completion quiescence.
- Do not add abstractions that duplicate ownership, platform or error semantics.

The detailed rules are owned by the specialist documents listed in [`DOCUMENT_MAP.md`](DOCUMENT_MAP.md), not duplicated here.

## 5. Performance evidence

No representative end-to-end Ckarta UCRT64 benchmark result currently exists. The former Linux-only primitive JNI harness was removed. Benchmark protocol is owned by [`THREAD_BENCHMARK_PLAN.md`](THREAD_BENCHMARK_PLAN.md). Do not infer speed from source shape, Nginx/Tomcat design choices, IOCP selection or microbenchmarks that do not measure the Ckarta workload.
