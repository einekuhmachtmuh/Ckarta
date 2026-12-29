# Ckarta Hot Path Review — Windows/UCRT64

## 1. Upstream reference scope

Nginx 1.30.4 and Tomcat 11.0.25 are pinned implementation references. Their internal event and thread mechanisms are evidence about those implementations, not Ckarta platform requirements.

Nginx's Linux epoll source may be discussed when tracing upstream behavior. Ckarta itself targets Windows x64/UCRT64 and must use native Winsock/IOCP semantics rather than carry an epoll readiness facade.

## 2. Current executable Ckarta path

```
C main
→ Windows JDK 21 jvm.dll bootstrap
→ bounded Java executor submission
→ JNI completion publisher
→ CRITICAL_SECTION-protected native completion ring
→ PostQueuedCompletionStatus
→ GetQueuedCompletionStatusEx
→ request terminal publication
```

The current IOCP is a dedicated software-completion notification port. It is not associated with a Winsock SOCKET.

## 3. Retained HTTP components

Future receive completion bytes will feed:
- incremental HTTP parser;
- Content-Length/chunked framing;
- bounded request-body FIFO.

Response transaction and header serialization are transport-independent. Socket output, partial WSASend continuation and completion-driven drain do not yet exist.

## 4. Not implemented

No WSAStartup/WSACleanup, listener, AcceptEx, WSARecv, WSASend, socket-attached IOCP, production connection owner, TLS, static/proxy path or full Servlet container. The previous synchronous POSIX reader/writer and epoll/eventfd transport were removed.

## 5. Performance claims

Bounded queues, completion batching, worker count and ownership-local state are design choices, not proven performance wins. Benchmark only after the Windows network backend exists, recording exact Windows build, CPU, GCC/JDK versions, worker/queue limits, workload, concurrency and latency quantiles.
