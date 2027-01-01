# Native memory allocation API 可行性與資安評估

Status: research assessment only. This document does not change the normative allocator contract or authorize a blanket allocator migration.

Research baseline: `UCRT64-dev` at `253ee219cdb93dac6c32e9fa310e30f410a2a5f0` (2027-01-01), Windows x64 / MSYS2 UCRT64 / MinGW-w64 GCC + UCRT, C11, Windows OpenJDK 21, OpenSSL 4.1. The direct allocation inventory was performed at `0f1dbc2764b325db6af9de04615df7ec905b07e0`; comparison confirms that the three intervening commits changed documentation only, so the inspected C source set is unchanged at this baseline. Exact-head UCRT64 workflow #1415 passed before this documentation slice. Source and API references are catalogued in [`REFERENCE_SOURCES.md`](REFERENCE_SOURCES.md#windows-native-memory-allocation-and-secure-memory-apis).

## 1. Conclusion

**Do not replace every allocation with Win32 allocation APIs.** Ckarta-owned C allocations can technically be migrated to `HeapAlloc`/`HeapFree`, or selected subsystems can use a private heap or page allocator. The reviewed code and authoritative API documentation do not establish a security advantage from changing the allocator API family alone. The migration would add allocator-pairing, heap-handle, concurrency, failure-path and shutdown obligations.

A literal whole-process conversion is not a meaningful or controllable target: Java heap objects are managed by HotSpot; OpenSSL owns its internal objects and allocator domain; Windows kernel objects use their own creation/close APIs. OpenSSL exposes an early allocator-hook API, but that is a separate library-wide integration with strict initialization ordering, not a way to convert the JVM or every dependency.

The recommended baseline is therefore to retain UCRT/CRT `malloc`/`calloc`/`free` for ordinary Ckarta-owned allocations. Improve explicit ownership, lifetime, size/resource bounds, failure-path testing and diagnostic coverage first. Consider a pool, private heap or `VirtualAlloc` only for a measured, bounded use case.

## 2. Repository inspection

A direct source-call inventory at the baseline commit covered all 23 product C files and all 25 native-test C files in the live tree.

- Ckarta-owned product allocations use direct `malloc`, `calloc` and matching `free` calls. No direct product calls to `HeapAlloc`, `HeapReAlloc`, `HeapFree`, `HeapCreate`, `VirtualAlloc`, `VirtualFree`, `LocalAlloc`, `GlobalAlloc`, `realloc`, `OPENSSL_malloc` or `CRYPTO_set_mem_functions` were found.
- Configuration owns dynamically copied path/identity strings; the transactional clone, rollback and destroy paths must continue to use one matching allocator family. The configuration stores the private-key path, not the PEM private-key bytes.
- IOCP connection operations own their `OVERLAPPED` record, `WSABUF` storage and associated receive/send buffer. The send path copies submitted bytes into operation-owned storage. The pointer must remain stable until completion retirement and result release; resizing or freeing it while I/O is pending is invalid.
- AcceptEx operations, connection-registry entries, consumer queues, route snapshots, worker argument/handle arrays and TLS plaintext buffers have explicit component lifetimes and bounded capacities in their respective owners.
- `ck_jni_runtime.c` creates native worker arguments and passes native memory to `NewDirectByteBuffer`. The Java object is a view over that address; it does not turn the storage into JVM-owned memory or authorize early native release.
- OpenSSL objects are created and destroyed through OpenSSL APIs such as `SSL_CTX_new`/`SSL_CTX_free`, `SSL_new`/`SSL_free`, `BIO_*` and `X509_*`. The scan found no project-installed OpenSSL allocator hooks. OpenSSL internal allocations are outside the direct Ckarta `malloc`/`free` call inventory.
- The native tests use CRT allocation for a small number of test-owned payloads and use the corresponding OpenSSL release functions for OpenSSL objects. No direct Win32 heap allocator use was found in the 25 test C files.

Representative source paths, pinned to the baseline commit: [`ck_config.c`](https://github.com/einekuhmachtmuh/Ckarta/blob/0f1dbc2764b325db6af9de04615df7ec905b07e0/c/config/ck_config.c), [`ck_iocp_connection.c`](https://github.com/einekuhmachtmuh/Ckarta/blob/0f1dbc2764b325db6af9de04615df7ec905b07e0/c/net/ck_iocp_connection.c), [`ck_iocp_listener.c`](https://github.com/einekuhmachtmuh/Ckarta/blob/0f1dbc2764b325db6af9de04615df7ec905b07e0/c/net/ck_iocp_listener.c), [`ck_iocp_connection_registry.c`](https://github.com/einekuhmachtmuh/Ckarta/blob/0f1dbc2764b325db6af9de04615df7ec905b07e0/c/net/ck_iocp_connection_registry.c), [`ck_iocp_worker.c`](https://github.com/einekuhmachtmuh/Ckarta/blob/0f1dbc2764b325db6af9de04615df7ec905b07e0/c/net/ck_iocp_worker.c), [`ck_iocp_tls_transport.c`](https://github.com/einekuhmachtmuh/Ckarta/blob/0f1dbc2764b325db6af9de04615df7ec905b07e0/c/net/ck_iocp_tls_transport.c), and [`ck_jni_runtime.c`](https://github.com/einekuhmachtmuh/Ckarta/blob/0f1dbc2764b325db6af9de04615df7ec905b07e0/c/jni/ck_jni_runtime.c).

This is a bounded lexical/source review, not a runtime memory census, exhaustive static analysis, dependency audit or proof that third-party DLLs/JVM internals make no other allocations. It records direct calls in the scanned C files only.

## 3. Allocation approaches

| Approach | Feasibility in Ckarta | Security and engineering assessment |
|---|---|---|
| UCRT/CRT `malloc` / `calloc` / `free` | Already implemented for Ckarta-owned blocks. | Retain as baseline. The allocator family is consistent and works with the current MinGW-w64/UCRT build contract. |
| `HeapAlloc(GetProcessHeap())` / `HeapFree()` | Technically straightforward for Ckarta-owned blocks if every allocation and release site is migrated together. | No inherent isolation or memory-safety improvement. Every block must be returned to the same heap using `HeapFree`; do not mix it with CRT `free`. `HEAP_ZERO_MEMORY` can implement zero-initialized allocation, but it is not a wipe-before-free operation. |
| `HeapCreate` private heap | Feasible for a subsystem with one explicit lifetime owner. | Can provide allocation accounting, a separate heap handle and bulk teardown after quiescence. It is still in the same process/address space, not a security boundary. `HeapDestroy` invalidates the heap and all its blocks, so every user, pending completion and borrowed pointer must already be retired. |
| `VirtualAlloc` / `VirtualFree` | Feasible for page-based arenas or selected large buffers. | Not a direct small-object allocator replacement. It works on page regions, with reserve/commit/decommit/release rules; `MEM_RELEASE` requires the original reservation base and size zero. A guard-page design may detect selected overruns, but adds page granularity and lifecycle complexity. |
| `HeapReAlloc` | Available if resizing is ever required; no direct `realloc` use was found in the product scan. | Unless `HEAP_REALLOC_IN_PLACE_ONLY` is requested, the block may move. Never resize an `OVERLAPPED` operation buffer or a JNI-borrowed buffer while another component can retain its address. |
| OpenSSL allocator hooks / secure heap | OpenSSL supports its own hooks and optional secure heap. | Do not install hooks by default. `CRYPTO_set_mem_functions()` must run before OpenSSL allocations; the documentation recommends replacing malloc/realloc/free together. OpenSSL secure heap is a targeted option, not a universal process allocator, and serializes secure-heap allocation/free under a lock. |
| JVM heap and Java direct buffers | Not a Ckarta Win32 allocator migration target. | HotSpot owns Java objects and its managed heap. `ByteBuffer.allocateDirect()` is a JVM-managed Java API; JNI `NewDirectByteBuffer` merely exposes a native address to Java, while the native owner remains responsible for its lifetime. |

### A private-heap size constraint relevant to the current SEND contract

The current `CK_NET_MAX_SEND_SIZE` is 1,048,576 bytes (1 MiB). Microsoft documents that a fixed-size private heap (`HeapCreate` with nonzero `dwMaximumSize`) has a maximum single-allocation size below 1 MiB for a 64-bit process. The separate `HeapAlloc` page states a different, lower numeric threshold (`dwBytes < 0x7FFF8`) for a non-growable heap. These official pages therefore do not agree on the exact threshold. Both descriptions are below the current 1 MiB maximum SEND buffer, so a fixed-size private heap cannot be assumed to support every currently accepted single SEND allocation. A growable private heap avoids that fixed-heap ceiling but no longer provides the same hard fixed-size cap; any proposed design must be verified against the actual target Windows version and regression-tested.

## 4. Security assessment

Changing `malloc` to `HeapAlloc` does not by itself prevent out-of-bounds access, integer overflow, use-after-free, double-free, stale asynchronous completion, or disclosure through a pointer bug. A private heap is private to the process, not isolated from other code running in that process. The Windows documentation explicitly describes ordinary and private-heap allocations as equivalent memory blocks for application use.

The API change creates new failure modes unless ownership is exact:

- A CRT allocation must be released by its matching CRT family; a `HeapAlloc` block must be released by `HeapFree` using the corresponding heap handle. Cross-family release is invalid.
- Heap serialization is required when multiple threads access the same heap concurrently. `HEAP_NO_SERIALIZE` can permit concurrent metadata corruption and is not suitable as an unmeasured optimization for Ckarta's multi-threaded process.
- `HEAP_ZERO_MEMORY` clears a block when allocating it; it does not securely erase sensitive contents on release.
- `HeapDestroy` or pool reset before IOCP completion retirement, worker exit, registry-lease release or Java borrow completion would turn an allocator optimization into a use-after-free.
- `VirtualFree` releases page regions, not arbitrary object blocks. Incorrect base/size/state handling can leak reservations or invalidate unrelated data within the region.

For sensitive bytes actually owned by Ckarta, explicit `SecureZeroMemory` before release is a separate and more direct control. The current configuration contains a private-key path, while parsed TLS objects are owned through OpenSSL APIs; do not claim that wiping the path clears OpenSSL's private-key representation. OpenSSL 4.1's optional secure heap can store private-key BIGNUM values when enabled, but its documentation says intermediate computations are not necessarily all stored there and that secure-heap allocation/free operations serialize. Its benefit must be assessed against the actual key-handling threat model and concurrency cost.

For defect detection, Windows Application Verifier Full Page Heap, UMDH and ETW heap tracing provide more direct evidence about heap corruption, overruns, use-after-free and allocation growth than changing API names. The current primary UCRT64 MinGW-w64 GCC profile does not claim supported ASan/UBSan coverage; the Clang/LLVM sanitizer profile remains a separate verification gate. None of Application Verifier, Full Page Heap, UMDH, ETW heap tracing, ASan or UBSan was run as part of this research.

## 5. Recommendation for Ckarta

1. **Keep ordinary Ckarta-owned allocations on UCRT/CRT `malloc` / `calloc` / `free` for now.** There is no source-level or measured security/performance evidence requiring a blanket switch.
2. **Prioritize lifetime and capacity invariants.** Preserve the existing rule that an IOCP operation record and its buffers remain valid until completion is dequeued, retired and all result references are released. Retain checked arithmetic, request/connection bounds, fixed-capacity registries and queues, and explicit OOM rollback.
3. **Use pools by lifetime, not by operating-system branding.** A request-scope arena may simplify short-lived scratch data only when the request owner and every borrower have quiesced before reset. This is a conditional option, not a requirement to create a process-wide pool. Do not put pending IOCP `OVERLAPPED` records, operation buffers or Java-borrowed DirectByteBuffer storage into a resettable arena. NGINX's pinned implementation demonstrates object-bound pools while its general heap wrapper still uses the system C allocator; it is evidence for lifetime-based grouping, not a requirement to copy NGINX's allocator.
4. **Reserve `HeapCreate` for a measured subsystem boundary.** Define one owner, capacity accounting, OOM behavior and a teardown point after every worker, completion and borrower has retired. Do not use executable heap memory for ordinary data. Do not assume a fixed-size private heap supports Ckarta's 1 MiB SEND limit.
5. **Reserve `VirtualAlloc` for a specific page-level requirement**, such as a large arena or guard-page experiment; do not replace every object allocation with it.
6. **Keep OpenSSL and JVM memory under their respective owners.** Evaluate OpenSSL secure heap only if a documented secret-memory threat requires it; do not replace OpenSSL's allocator hooks or JVM allocation strategy merely to make the repository appear uniformly Win32-native.
7. **Wipe only actual secret buffers owned by Ckarta.** Use a non-optimizable zeroization primitive before release when Ckarta itself holds secret bytes; allocator choice is not a substitute for this.

## 6. Acceptance gates for any future allocator change

A future, narrowly scoped migration should not begin until it has a specific security, resource-accounting or measured performance objective. Before acceptance, it must:

- Inventory every allocation/release pair, heap handle, ownership transfer, required alignment, size calculation and zero-size/OOM behavior.
- Test allocation failure at each initialization, partial-construction, rollback, cancellation, timeout, disconnect and shutdown branch.
- Prove that no heap/pool/arena is destroyed while an IOCP completion, operation buffer, registry lease, TLS owner, worker, JNI caller or Java direct-buffer borrower can still reference it.
- Verify the 1 MiB SEND boundary and all relevant large-buffer behavior on the supported Windows target; do not rely on conflicting documentation thresholds without a concrete test.
- Exercise multi-threaded allocation/free under stress without `HEAP_NO_SERIALIZE` unless the same heap has a separately proven synchronization owner.
- Run an appropriate memory diagnostic profile and the existing Debug/Release regression suite; record tool versions, exact commit, logs and uncovered interleavings.
- Benchmark representative allocation sizes, contention, throughput, tail latency, fragmentation and working set against the current UCRT baseline. No performance benefit is claimed by this report.

## 7. Canonical boundaries

This report is research only. Existing normative contracts remain in [`RUNTIME_ENGINEERING.md`](rules/RUNTIME_ENGINEERING.md), [`PROJECT_CONTRACTS.md`](rules/PROJECT_CONTRACTS.md), [`SECURITY_BASELINE.md`](SECURITY_BASELINE.md), [`JNI_ABI.md`](JNI_ABI.md), [`CONNECTION_OWNERSHIP.md`](CONNECTION_OWNERSHIP.md), [`THREAD_MODEL.md`](THREAD_MODEL.md) and [`BUILD_SYSTEM.md`](BUILD_SYSTEM.md). External API and pinned upstream source metadata are owned by [`REFERENCE_SOURCES.md`](REFERENCE_SOURCES.md).

No allocator, ABI, ownership, build profile or runtime behavior was changed by this research slice.


## 8. Root-cause patterns in mature servers

The security-relevant distinction is not simply "heap versus pool". The recurring failure classes are spatial bounds, temporal lifetime, ownership/reclamation, initialization, cross-request reuse, and attacker-controlled resource growth. A pool can reduce allocation churn, but it cannot repair a broken lifetime counter or an invalid retirement transition.

### NGINX: request-pool lifetime is coupled to asynchronous request accounting

Pinned NGINX 1.30.4 (017cf98dcce217946572a896f0992370475e189f) uses request pools as lifetime-scoped allocators. Small allocations advance through pool blocks; large allocations are tracked separately; cleanup handlers are registered with the pool. ngx_reset_pool() frees tracked large allocations and rewinds pool blocks, while ngx_destroy_pool() runs cleanup handlers and releases pool storage. Small allocations are not individually reclaimed. This makes request teardown efficient only when every asynchronous operation and subrequest has stopped referencing the request and its pool.

Later NGINX advisories illustrate why lifetime accounting remains security-critical even when the allocator is a pool:

- **CVE-2026-97205:** the pending asynchronous-operation count r->main->blocked was an 8-bit field and increments were unchecked. At 256 pending operations it wrapped to zero, allowing request memory/pool reclamation while asynchronous operations still referenced it. This is a lifetime-reference overflow, not an allocator-family defect.
- **CVE-2026-137663:** a subrequest created while the request body was being discarded inherited the discard state. Finalizing the subrequest discarded the body again and decremented the main request reference count twice, freeing the request while it was still in use. This is duplicate terminal cleanup / reference-accounting failure.
- Other advisories on buffer overflow and uninitialized-memory disclosure show separate spatial and initialization failures; they must not be collapsed into the UAF category.

Ckarta-specific review prompts are therefore: check every pending-operation/reference counter for width and overflow; make terminal body-discard/cancel/finalize transitions exactly once; ensure a request pool cannot be reset while any IOCP completion, callback, subrequest-equivalent or Java borrower remains; and test duplicate, late and reordered completion paths. The advisories are not evidence that Ckarta has these defects or implements the affected NGINX features.

### Tomcat: object recycling, direct buffers, class-loader reachability and JNI native resources

Tomcat demonstrates several distinct memory-lifetime domains:

- **Request/response reuse:** CVE-2024-52317 concerned incorrect recycling of HTTP/2 request/response objects, allowing cross-user request/response mix-up. The inspected fix separates Stream.replace() from Stream.recycle(), makes request/response recycling at-most-once, and confines recycling to the StreamProcessor after stream processing has ended. This is a reuse/ownership boundary failure; it is not evidence of a native heap overflow. The affected releases were older than the project's pinned Tomcat 11.0.25 reference.
- **Socket/direct-buffer lifecycle:** SocketBufferHandler can allocate heap or direct read/write buffers. NioEndpoint maintains a bounded channel cache and releases socket buffers during connection/endpoint teardown. Direct-buffer memory is outside the ordinary Java heap and must be included in process memory budgeting; cache bounds and teardown timing matter as much as the Java object count.
- **Class-loader retention:** long-lived threads or runtime singletons initialized while a web-application class loader is the thread context class loader can retain that loader after undeploy/reload. JreMemoryLeakPreventionListener initializes selected runtime singletons while the server/common loader is the context loader. This is a reachability/retention leak, not the same defect class as native use-after-free; the listener is targeted prevention, not a universal leak detector.
- **JNI/OpenSSL native resources:** Tomcat's pinned OpenSSLContext owns an APR pool and native OpenSSL context handles through an OpenSSLState registered with a Java Cleaner. Its source deliberately keeps the context reachable while active connections use it, and synchronizes Cleaner cleanup against APR library termination. OpenSSLEngine separately owns an SSL object, network BIO and direct encrypted-data buffer; explicit engine destruction cleans these resources. The Java wrapper, Cleaner state, APR pool, OpenSSL handles, and direct buffer are distinct objects with coordinated but non-identical lifetimes.

The reusable principle is that a Java wrapper becoming unreachable is not itself proof that native users have quiesced. Native teardown must be tied to connection/engine retirement, and global runtime shutdown must not race a Cleaner or an in-flight native callback.

### OpenJDK/JNI: a direct-buffer view is not a native-memory owner

The Java SE 21 JNI contract for NewDirectByteBuffer requires the supplied address to identify a valid accessible region and restricts capacity to a nonnegative value no greater than Integer.MAX_VALUE. It creates a Java view over the supplied address; it does not copy the C allocation into the Java heap.

The fixed OpenJDK 21.0.8 and 21.0.11 HotSpot tags have the same relevant Direct-X-Buffer template and the same NewDirectByteBuffer path: jni_NewDirectByteBuffer() resolves the current JavaThread from JNIEnv, initializes direct-buffer support, converts the address to jlong, and calls env->NewObject() with the JNI-only DirectByteBuffer(long,long) constructor. The constructor checks capacity in [0, Integer.MAX_VALUE], sets the supplied address, and sets cleaner=null and att=null. NewObjectV/A allocate the Java object, create a JNI local handle, and invoke its constructor. The Java SE JNI contract requires the supplied native region to remain valid; the pinned HotSpot source confirms that this JNI constructor does not attach a Cleaner or an owner object to release/pin the supplied allocation. Java GC of the view therefore does not free the caller's C allocation or establish a lifetime pin on the C owner. This is an implementation observation for the two pinned OpenJDK tags, not a portable guarantee about every JVM or proof that a vendor JDK binary is byte-identical. Ckarta must retain backing storage until every Java task/view that may access it has completed or been cancelled and retired.

HotSpot Native Memory Tracking (NMT) tracks HotSpot/JVM allocations, not arbitrary JNI-library allocations or third-party native allocations. A process containing Ckarta, HotSpot and OpenSSL therefore needs separate accounting/evidence for each domain; an NMT report alone cannot establish that Ckarta or OpenSSL has no native leak.

Peer-reviewed cross-check: the existing project bibliography includes Llorente-Vazquez, Santos-Grueiro and Garcia Bringas, "When Memory Corruption Met Concurrency: Vulnerabilities in Concurrent Programs," IEEE Access 11 (2023), 44725–44740, DOI 10.1109/ACCESS.2023.3272833, and Lu, Park, Seo and Zhou, "Learning from Mistakes — A Comprehensive Study on Real World Concurrency Bug Characteristics," ASPLOS 2008. These works support treating concurrency ordering and memory reclamation as coupled review dimensions; they do not establish a Ckarta vulnerability, a product-specific prevalence rate, or a direct causal explanation for every cited server advisory. Bibliographic records and URLs are in REFERENCE_SOURCES.md, "Threaded-server concurrency and request-lifetime evidence."

## 9. Ckarta-specific allocation and lifetime map

The current source inventory and implementation review identify these materially different allocation patterns:

- **Startup configuration:** seven owned strings are cloned/destroyed transactionally using the CRT family. This is low-frequency startup/reload-style work, not a demonstrated hot-path allocation problem.
- **Request metadata:** ck_request_t embeds a fixed 8,320-byte metadata storage area. The descriptor points into this request-owned storage; metadata construction is bounded and its exported length is checked against INT32_MAX.
- **JNI request views:** ck_call_dispatch_async() creates direct-buffer views over metadata and the optional body pointer. After CallStaticIntMethod returns, C deletes its local references; the Java dispatchAsync() executor lambda has already captured the ByteBuffer objects, and NativeRequest stores read-only views without copying the payload. This extends Java object reachability, not native allocation ownership. The metadata pointer targets request-owned embedded storage; the body pointer is borrowed from its caller. Descriptor validation caps both lengths at INT32_MAX. The current JNI smoke path uses bodyless GET requests and static-duration request storage. It does not prove production Java request-body streaming or the production request-owner/AsyncContext borrow interval. The native 64 KiB SPSC body FIFO and transactional acknowledgement are separate staging primitives, not yet the Java Servlet body owner.
- **IOCP operations:** each receive/send submission currently allocates an operation record and a separate buffer. A receive buffer has a fixed capacity; a send copies submitted bytes into operation-owned storage. The OVERLAPPED, WSABUF and buffer address must remain stable through completion dequeue, retirement and result release. This is the clearest potential allocation-churn candidate, but reuse is safe only after the existing completion/result lifetime ends.
- **Bounded long-lived structures:** the connection registry, consumer queue/entries and other fixed-capacity arrays are allocated at component initialization and reused within their explicit owner lifetime. They already avoid per-request/per-completion allocation for those structures.
- **External domains:** OpenSSL objects use OpenSSL create/free APIs; HotSpot owns Java heap and JVM-native allocations; JNI-created views do not own C memory. Do not cross-release or account these as CRT allocations.

The source inventory remains a bounded direct-call review, not a runtime heap census, full dependency audit, or proof of every failure interleaving. Current production listener/HTTP-to-Servlet integration is incomplete, so no production request-body lifetime or end-to-end memory profile is claimed.

## 10. Pool and optimization decision

**No independent process-wide memory pool or private heap is justified by the current evidence.** It would add a second allocator domain and a global teardown dependency across listeners, IOCP operations, TLS, JNI and Java borrowers without creating a process isolation boundary or fixing the demonstrated root-cause classes. Retain UCRT/CRT malloc/calloc/free for ordinary Ckarta-owned allocations.

This does not rule out narrow, owner-scoped reuse:

1. A bounded receive-operation cache or fixed-size slab may be evaluated if measurement shows per-receive allocation cost is material and the connection/worker topology gives one unambiguous cache owner. A slot may return to the cache only after completion retirement and result release; shutdown must prove the cache is empty or intentionally retain it until process exit.
2. Variable-size SEND reuse would require measured size classes, a strict retained-byte cap, a defined oversize path and backpressure. Do not retain attacker-sized buffers indefinitely merely to avoid calling free.
3. A request-scope scratch arena is a later candidate only after production request ownership, asynchronous borrows, cancellation and Servlet recycle have one defined retirement point. It must not contain pending IOCP records, connection-owned buffers, TLS state or Java-borrowed storage unless the arena lifetime explicitly extends through every such user.
4. Existing fixed-capacity registry/consumer/body structures should remain bounded and owner-scoped; do not add a second pool merely to wrap already bounded storage.

Any optimization must preserve checked size arithmetic, hard memory budgets, OOM rollback, per-owner accounting, zeroization for actual secret buffers owned by Ckarta, and exactly-once reclamation. No throughput, latency, fragmentation or memory-footprint benefit is claimed without a reproducible Windows UCRT64 workload benchmark.

## 11. Diagnostics and verification plan

- Use HotSpot NMT for HotSpot-owned memory only; pair it with native allocation tracking and OS-level evidence for Ckarta/OpenSSL/other DLL allocations.
- Evaluate Windows Application Verifier / Full Page Heap for heap misuse, UMDH or ETW heap tracing for allocation growth, and a separately verified Clang/LLVM ASan/UBSan profile. The current MinGW-w64 GCC profile does not claim sanitizer support.
- Add deterministic allocation-failure tests at each owner initialization/partial-construction/rollback path; test allocation-size overflow, queue/resource exhaustion, duplicate completion, cancellation, timeout, disconnect, failed join and shutdown.
- For any pool/cache experiment, record outstanding and peak bytes, allocation/free counts, size histogram, retained free bytes, high-water mark, contention, OOM/backpressure behavior and teardown state. Compare against the unchanged CRT baseline with the same Windows build, UCRT64 compiler, JDK, workload and concurrency.
- Include request reuse and asynchronous completion schedules; verify that a recycled slot cannot be reached through an old generation/token, callback, Java ByteBuffer or stale completion.

## 12. Conclusion

The mature-server evidence points to **lifetime accounting, bounded arithmetic, state transitions and cross-runtime ownership** as the primary memory-security controls. Pools can make scoped allocation efficient, but pool reset/destroy is itself a reclamation event and is safe only after every asynchronous user has quiesced.

For current Ckarta, retain the CRT allocator and do not introduce an independent global memory pool. The next useful optimization experiment, if profiling justifies it, is a narrowly bounded IOCP operation/buffer reuse design; a request arena remains contingent on completion of production request/Servlet ownership. The evidence does not justify a blanket allocator migration or a security claim based on allocator branding.
