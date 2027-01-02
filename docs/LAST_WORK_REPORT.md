# Last work report

## Slice

Refreshed the live UCRT64-dev baseline, verified exact-head Windows CI, and resolved the next source prerequisite into a concrete per-connection coordinator unregister/retirement design. This remains a documentation/design slice; no source or tests changed because the coordinator ownership contract must be implemented and verified before the deadline-driven event owner can safely reclaim a registered ingress object.

## Baseline and mandatory startup

- Branch: `UCRT64-dev`.
- Task-start branch HEAD / latest verified source-test baseline: `697c704278080272869397e6ef9c89fdcfc068fe`.
- Documentation-only handoff commit: `4dfccdc0919ce9da2ff7fd58a3ee0b9ac37e91e2` (five existing documents; no source/test changes).
- Recursive Git tree: 292 entries, not truncated.
- Compared with prior recorded HEAD `8be0006fbf6caaa6f12419369778c1bbc01f481e`: 13 commits ahead, 0 behind; intervening changes are documentation-only.
- Branch search included `UCRT64-dev`, `main`, and historical Codex branches. No open PRs were returned.
- Read root `WORKING_RULES`, `docs/WORK_PROMPT.txt`, `docs/DOCUMENT_MAP.md`, and `docs/WORK_STATE.md`; routed the task through CONNECTION_OWNERSHIP, CORE_CONFIGURATION_CANDIDATES, HTTP_FRAMING_POLICY, SECURITY_BASELINE, THREAD_MODEL, EVENT_BACKEND, BUILD_SYSTEM, REFERENCE_SOURCES and EVIDENCE_AND_VERIFICATION.
- Read the checked-in `log/sanitizer.log`. It predates current HEAD's workflow #1505 and is not used as evidence for that run.
- GitHub connector exposes the remote branch/tree/files but not a local checkout working-tree status. No local cleanliness claim is made.

## Verification

- Exact-head workflow #1505 / ID 53221646264 passed on the task-start source-test baseline `697c704278080272869397e6ef9c89fdcfc068fe`.
- Documentation handoff commit `4dfccdc0919ce9da2ff7fd58a3ee0b9ac37e91e2` triggered workflow #1506 / ID 53227389235; both Windows jobs were still running at readback. No result is claimed for #1506.
- UCRT64/OpenJDK 21: environment verification, Debug build/test, Release build, clean and post-job cleanup passed. The job log contains the protocol-owner and TLS/HTTP ingress markers plus Debug/Release `CKARTA_BUILD_OK`.
- CLANG64 ASan/UBSan passed with `CKARTA_CLANG64_ASAN_UBSAN_OK target=x86_64-w64-windows-gnu tests=25`.
- This is hosted Windows CI, not a local MSYS2 UCRT64/CLANG64 execution.
- No fuzz campaign, TSan, Servlet 6.1 TCK, clean-machine deployment or reproducible benchmark is claimed.

## Design work recorded

- Inspected the exact coordinator/ingress code. `active_calls` serializes coordinator registration, process-wide run and destroy. The protocol-owner table retains raw ingress pointers; successful ingress shutdown zeroes the ingress object; no per-owner unregister currently exists.
- Added a concrete proposed `ck_net_iocp_network_shutdown_unregister_tls_http_ingress()` contract to CONNECTION_OWNERSHIP.md. It reuses the coordinator's exclusive gate, retains entries on BUSY/error, clears the pointer only after successful ingress shutdown, reuses empty slots, and defines both orderings of the unregister-vs-global-run race. Added the corresponding regression matrix. This API is not yet implemented.
- Completed a bounded review of pinned Nginx request/body/TLS event sources and Tomcat HTTP input/processor/endpoint lifecycle sources. The Nginx advisory index was reviewed for request-body discard lifetime, TLS 1.3 body-read progress, TLS keep-alive teardown and session-ticket regression prompts. These are test-design prompts only; no Ckarta vulnerability or equivalence is inferred.
- No OpenJDK/HotSpot source trace was required because this slice is native C and changes no Java/JNI/JVM behavior.
- No timeout, body, or global memory defaults were selected. The operational values and body-total behavior during server-side backpressure remain product policy decisions, not RFC-mandated values.

## Next implementation step

Implement and test the per-owner unregister/retirement API before adding deadline callbacks. Preserve the existing global protocol-owner drain regression and add BUSY/retry, pointer clearing, slot reuse, duplicate registration and both run/unregister race schedules. Then implement the single-consumer event owner. Keep production listener admission disabled until timeout/body/memory policy, response/Servlet integration and startup rollback gates are complete.
