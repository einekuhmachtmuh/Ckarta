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
   │   └─ task Error: publish dedicated fatal status, rethrow original Error
   │                  → native fatal diagnostic → controlled runtime shutdown
   └─ REJECTED: native request failure (RESOURCE/503); no completion publication
→ Java stop
→ close completion queue
→ DestroyJavaVM
→ unbind completion callback after JNI_OK → unload jvm.dll and join bootstrap thread
```

## Bootstrap start-failure rollback

If `ck_call_start()` has entered Java `CkartaRuntime.start()` and that call throws after partial initialization, the bootstrap owner still calls Java `stop()`, closes the native completion queue, drains active JNI submission workers, and calls `awaitStopped()`. The callback binding remains installed while the closed queue returns the closed result to late publishers. It is removed only after `DestroyJavaVM()` returns `JNI_OK`; stop, await, or destroy failure pins the VM, queue, binding, and runtime storage. A failure before the Java `start()` entry point is invoked does not require Java executor rollback.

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

Debug build includes config/error/request lifecycle and races, including a deterministic `request-failing-state` barrier regression at the real RUNNING→FAILING boundary; completion queue concurrency/backpressure/close; HTTP parser/chunked/input/body/response tests; and Java AsyncContext/Servlet async semantic tests. The failure-publication test proves that the error record remains unreadable while FAILING, that cancel/finish/duplicate failure cannot win, and that the winning error becomes observable after FAILED. A dedicated native/JVM integration test saturates the real Java executor, submits a native request through the JNI worker, asserts FAILED/RESOURCE/RESOURCE_EXHAUSTED/503 and verifies that rejection publishes no completion record; it releases the test task and shuts down the JVM before reporting success.

## Explicitly not implemented

Winsock initialization, SOCKET owner, listener, AcceptEx, WSARecv, WSASend, socket-attached IOCP, OVERLAPPED operation records, partial network transfer, cancellation/final completion drain, TLS, production connection pipeline, static/proxy service and full Servlet container/TCK.

The Java bootstrap ABI is explicitly tested: start()V, stop()V, awaitStopped()Z and dispatchAsync(JJJLjava/nio/ByteBuffer;Ljava/nio/ByteBuffer;)I must be public static methods; publishCompletion(JJJJJI)I remains private static native. An accepted task RuntimeException publishes APPLICATION status -1; an accepted task Error attempts a dedicated INT32_MIN fatal completion, then rethrows the original Error. Native polling treats that sentinel as process-fatal and requests controlled shutdown rather than assigning an HTTP 500 to the request. The Java test covers the injected Error and publisher-failure precedence; the C completion test covers fatal sentinel classification.

The JNI regression submits an injected Java AssertionError on the executor and uses the registered native completion publisher, not a fake publisher. The native test dequeues the value-only fatal status, validates the matching RUNNING request and controlled-shutdown state, then joins and cleans up the JVM. This verifies the fatal callback handoff in the current smoke runtime, not a production network/Servlet server.


The standalone IOCP HTTP adapters validate connection affinity. In addition, request-bound HTTP output now requires a RUNNING request captured against the same connection generation, copies request ID/owner/lifetime identity into the SEND operation, and rejects a retired result with any mismatched identity without consuming it. RECEIVE remains connection-scoped for HTTP pipelining. This is not a production request registry or state-publication path; production dispatch and request lifetime/reclamation integration remain pending.
