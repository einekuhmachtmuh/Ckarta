# Native memory allocation API 可行性與資安評估

Status: research assessment only. This document does not change the normative allocator contract or authorize a blanket allocator migration.

Baseline: `UCRT64-dev` at `0f1dbc2764b325db6af9de04615df7ec905b07e0` (2027-01-01), Windows x64 / MSYS2 UCRT64 / MinGW-w64 GCC + UCRT, C11, Windows OpenJDK 21, OpenSSL 4.1. Source and API references are catalogued in [`REFERENCE_SOURCES.md`](REFERENCE_SOURCES.md#-windows-native-memory-allocation-and-secure-memory-apis).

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
3. **Use pools by lifetime, not by operating-system branding.** A request-scope pool may simplify short-lived parser/request scratch data once the request owner and every borrowed reference have quiesced. Do not put pending IOCP `OVERLAPPED` records or buffers into a resettable pool whose lifetime can end before I/O completion. NGINX's pinned implementation demonstrates object-bound pools while its general heap wrapper still uses the system C allocator; this is evidence for lifetime-based grouping, not a requirement to copy NGINX's allocator.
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
