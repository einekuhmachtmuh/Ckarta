# Last work report

## Slice

Deepen the native memory allocation research using Ckarta's security contracts and pinned NGINX, Tomcat and OpenJDK/JNI source evidence; clarify whether Ckarta needs an independent memory pool.

## Baseline and mandatory startup

- Completed mandatory startup in the prescribed order: root WORKING_RULES, docs/WORK_PROMPT.txt, docs/DOCUMENT_MAP.md, docs/WORK_STATE.md, live branch/HEAD/tree/working-tree availability/branches/PRs/CI, then the task-routed canonical memory, security, runtime, project-contract §21, JNI, connection ownership, thread, build, reference, evidence and Markdown documents.
- Branch: UCRT64-dev; pre-slice HEAD: 253ee219cdb93dac6c32e9fa310e30f410a2a5f0; no open PRs. Only the remote committed tree was available. GitHub does not expose a local working-tree state; no local checkout or MSYS2 UCRT64 toolchain was available.
- The earlier direct source inventory at 0f1dbc2764b325db6af9de04615df7ec905b07e0 remains current: comparison shows only documentation commits between that source baseline and pre-slice HEAD.
- Exact-head Windows x64 MSYS2 UCRT64 + OpenJDK 21 workflow #1415 / ID 53082838704 passed UCRT64/JDK verification, Debug build/test, Release build, clean and post-job cleanup. It predates this documentation-only slice.

## Findings and decision

- Mature-server memory failures repeatedly arise from lifetime/reference accounting, duplicate retirement, overflow/bounds, uninitialized state, cross-request reuse and unbounded resource growth—not from the allocator API name.
- NGINX's request pool makes request-scope allocation efficient but does not protect against premature pool reclamation. CVE-2026-97205 shows an 8-bit asynchronous-operation counter wrapping while operations still reference the request pool; CVE-2026-137663 shows duplicate request-body discard decrementing a request reference count twice.
- Tomcat provides distinct examples: HTTP/2 request/response recycling must wait for StreamProcessor completion and be exactly once; direct buffers and channel caches have separate memory budgets; thread context class-loader retention is a reachability leak; JNI/OpenSSL contexts require coordinated Java Cleaner, APR pool, OpenSSL handle and active-connection lifetimes.
- OpenJDK 21.0.8 and 21.0.11 HotSpot source tags show the JNI DirectByteBuffer constructor creates a view with no Cleaner/attachment for the caller-supplied address. Java GC does not own or free Ckarta's native storage. NMT does not track arbitrary JNI-library or third-party native allocations. The actual vendor Windows JDK binary's byte-for-byte correspondence to these tags was not independently established.
- Ckarta's current JNI smoke uses request-owned metadata storage and bodyless GET requests; production Java body streaming is not proven. The native 64 KiB SPSC body FIFO is a staging primitive, not the production Servlet body owner. IOCP receive/send submissions allocate operation records and buffers that must remain stable until completion retirement and result release.
- Peer-reviewed Llorente-Vazquez et al. (IEEE Access, 2023) and Lu et al. (ASPLOS, 2008) provide general concurrency/memory-corruption context only; they do not establish a Ckarta vulnerability or product-specific prevalence.
- Decision: retain UCRT/CRT malloc/calloc/free for ordinary Ckarta allocations. Do not add an independent process-wide memory pool/private heap now. A bounded IOCP operation cache and a request-scope arena are conditional future experiments only, gated by explicit owner/lifetime, hard byte caps, failure behavior and reproducible UCRT64 benchmarks.

## Documentation changes

- Expanded docs/MEMORY_ALLOCATION_RESEARCH.md with the NGINX/Tomcat/OpenJDK root-cause comparison, Ckarta-specific ownership map, optimization candidates, pool decision, diagnostics and peer-reviewed cross-check.
- Updated docs/rules/RUNTIME_ENGINEERING.md §8, docs/JNI_ABI.md §13, docs/SECURITY_BASELINE.md, docs/DESIGN_DECISIONS.md, docs/REFERENCE_SOURCES.md and docs/WORK_STATE.md.
- Appended docs/WORK_LOG.md and replaced this handoff.
- docs/DOCUMENT_MAP.md remains unchanged: existing ownership and task routing remain correct.

## Verification and limitations

- Read back the edited documents and checked their links, headings, ownership routing, cross-references and changed paths. Comparison against pre-slice HEAD shows documentation-only changes; no C/Java source, tests, allocator implementation, build profile, ABI layout or runtime behavior changed.
- The prior exact-head workflow #1415 passed before this slice. At pre-handoff documentation HEAD d263e8fb61d1644ad036dbd3eb58fb2bd1437a30, exact-head workflow #53088026034 was still in progress; no completed post-documentation CI result is claimed. This handoff-only documentation commit also triggers CI.
- No local build/test, sanitizer, Application Verifier, Full Page Heap, UMDH, ETW heap trace, fuzz, TSan, Servlet TCK or benchmark was run.
- The inventory is a bounded direct-call source review, not a runtime heap census, complete third-party/JVM audit or proof of every concurrent interleaving. No allocator performance improvement is claimed.

## Next gate

Keep the CRT baseline. If allocation profiling identifies meaningful IOCP allocation churn, design one bounded operation/buffer cache with explicit completion-retirement ownership, hard capacity and deterministic exhaustion tests before implementation. Do not start a global pool or production request arena until the HTTP-to-Servlet request owner and every asynchronous Java borrow have one verifiable retirement point.
