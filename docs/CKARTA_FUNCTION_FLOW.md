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

This is the current JNI/software completion smoke path. The IOCP created for this queue is **not associated with a Winsock SOCKET**. Separate socket-associated IOCP/Winsock components exist below; they are exercised by their own loopback tests and are not started by this executable smoke path.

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

## Standalone network components (not part of the executable smoke path)

The native `net/` subsystem has independent Windows loopbacks for listener/connection ownership, AcceptEx-to-registry dispatch, the bounded {handle, lease} consumer queue, shared multi-listener ACCEPT/RECEIVE/SEND routing, HTTP ingress, per-connection TLS 1.2 ingress, and retryable process-level shutdown. The TLS path transfers an accepted queued lease before the HTTP consumer posts WSARecv, installs the per-connection TLS handler, and routes its completions through the shared router. During shutdown, detached TLS transports must be registered before the first run; the coordinator aborts and drains their completions while workers remain alive, then detaches the handler, destroys the session, releases the lease, retires the registry handle and destroys the connection before draining remaining consumer entries.

These components remain standalone: `c/core/main.c` does not start the network listener/router/worker pool, and the JNI/software completion smoke IOCP remains a separate handle. Production listener/TLS configuration, peer trust and reference-identity policy, SNI/HTTP authority binding, HTTP response-to-request dispatch, Servlet routing/TCK, and Java/JNI/JVM coordinated network shutdown are not yet integrated.

## Production integration not yet implemented

Production network startup/rollback and listener configuration, end-to-end production request/connection identity binding, HTTP response status/close policy and response facade, authenticated TLS peer policy, static/proxy service and full Servlet container/TCK.

The Java bootstrap ABI is explicitly tested: start()V, stop()V, awaitStopped()Z and dispatchAsync(JJJLjava/nio/ByteBuffer;Ljava/nio/ByteBuffer;)I must be public static methods; publishCompletion(JJJJJI)I remains private static native. An accepted task RuntimeException publishes APPLICATION status -1; an accepted task Error attempts a dedicated INT32_MIN fatal completion, then rethrows the original Error. Native polling treats that sentinel as process-fatal and requests controlled shutdown rather than assigning an HTTP 500 to the request. The Java test covers the injected Error and publisher-failure precedence; the C completion test covers fatal sentinel classification.

The JNI regression submits an injected Java AssertionError on the executor and uses the registered native completion publisher, not a fake publisher. The native test dequeues the value-only fatal status, validates the matching RUNNING request and controlled-shutdown state, then joins and cleans up the JVM. This verifies the fatal callback handoff in the current smoke runtime, not a production network/Servlet server.


The standalone IOCP HTTP adapters validate connection affinity. In addition, request-bound HTTP output now requires a RUNNING request captured against the same connection generation, copies request ID/owner/lifetime identity into the SEND operation, and rejects a retired result with any mismatched identity without consuming it. RECEIVE remains connection-scoped for HTTP pipelining. This is not a production request registry or state-publication path; production dispatch and request lifetime/reclamation integration remain pending.
