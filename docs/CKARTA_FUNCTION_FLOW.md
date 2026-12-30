# Ckarta Function Flow — UCRT64 current smoke path

## Executable smoke path

```
C main
→ parse startup configuration
→ initialize bounded native completion queue
→ _beginthreadex bootstrap thread
→ load %JAVA_HOME%\bin\server\jvm.dll
→ JNI_CreateJavaVM
→ RegisterNatives(publishCompletion)
→ Java CkartaRuntime.start()
→ native worker attaches to JVM
→ dispatchAsync(request, metadata ByteBuffer, body ByteBuffer) returns ACCEPTED/REJECTED
   ├─ ACCEPTED: Java bounded executor → native publishCompletion(value-only record)
   │            → bounded CRITICAL_SECTION-protected ring
   │            → PostQueuedCompletionStatus(data key)
   │            → GetQueuedCompletionStatusEx → pop/route completion record
   │            → native request terminal publication
   └─ REJECTED: native request failure (RESOURCE/503); no completion publication
→ Java stop
→ close completion queue
→ DestroyJavaVM
→ unload jvm.dll and join bootstrap thread
```

This is the current JNI/software completion smoke path. The IOCP created for this queue is **not associated with a Winsock SOCKET**.

## Current native modules in the smoke build

| Module | Responsibility |
|---|---|
| `c/core/main.c` | config + JNI smoke orchestration |
| `c/config/ck_config.c` | startup config parsing |
| `c/error/ck_error.c` | structured native error |
| `c/jni/ck_request.c` | request descriptor and atomic request lifecycle |
| `c/jni/ck_jni_runtime.c` | JVM bootstrap, worker thread, JNI invocation and shutdown |
| `c/completion/ck_completion_queue.c` | bounded ring + software IOCP notification |
| `c/http/ck_http_parser.c` | transport-independent HTTP parsing |
| `c/http/ck_http_chunked.c` | transport-independent chunked decoder |

The build also compiles the Java product source set against Jakarta Servlet API 6.1.0.

## Tests

Debug build includes config/error/request lifecycle and races, completion queue concurrency/backpressure/close, HTTP parser/chunked/input/body/response tests, and Java AsyncContext/Servlet async semantic tests.

## Explicitly not implemented

Winsock initialization, SOCKET owner, listener, AcceptEx, WSARecv, WSASend, socket-attached IOCP, OVERLAPPED operation records, partial network transfer, cancellation/final completion drain, TLS, production connection pipeline, static/proxy service and full Servlet container/TCK.
