# Last work report

## Slice

Verified the protocol-owner shutdown integration at the current branch head and completed the design/acceptance plan for the next TLS/HTTP single-consumer event owner. No source code was changed in this slice because the production timeout/configuration contract and per-connection cancellation ownership are not yet settled.

## Baseline and startup

- Branch: UCRT64-dev.
- Exact branch HEAD at session start: 8be0006fbf6caaa6f12419369778c1bbc01f481e.
- Compare against prior verified source baseline 5da7ae3a8b5756197b8e983d4b6333c01a05ee15: 16 commits ahead, zero behind.
- No open PRs were returned. The GitHub integration does not expose a recursive repository-tree/working-tree listing; no local tree status is claimed.
- Followed WORKING_RULES MANDATORY STARTUP and the routed canonical owners. Read the prior sanitizer log and inspected the ingress/transport, HTTP input/parser/chunked sources, tests and build scripts.

## Verification

- Exact-head workflow #1492 / ID 53205615323 passed on 8be0006fbf6caaa6f12419369778c1bbc01f481e.
- UCRT64/OpenJDK 21: environment verification, Debug build/test, Release build, clean and post-job cleanup passed. The log includes the protocol-owner drain and TLS/HTTP ingress markers plus Debug/Release CKARTA_BUILD_OK.
- CLANG64 ASan/UBSan passed with CKARTA_CLANG64_ASAN_UBSAN_OK target=x86_64-w64-windows-gnu tests=25.
- This is hosted Windows CI evidence. No local MSYS2 UCRT64/CLANG64 execution is claimed.

## Design work recorded

- Added the canonical event-owner plan to CONNECTION_OWNERSHIP.md: single-consumer ownership; manual-reset transport event semantics; lock-free wait/recheck; monotonic phase deadlines; body quota accounting; global memory reservations; downstream backpressure; response-drain-aware HTTP/1.1 reuse; timeout/cancellation ownership; and the required regression matrix.
- Cross-referenced the plan from HTTP_FRAMING_POLICY.md, SECURITY_BASELINE.md, THREAD_MODEL.md and EVENT_BACKEND.md.
- Updated WORK_STATE.md with the exact-head #1492 result and the next-work gate. DOCUMENT_MAP.md was unchanged because existing ownership/routing is sufficient.
- Two issues prevent responsible source implementation now: timeout/body/memory values in CORE_CONFIGURATION_CANDIDATES.md are not committed public configuration, and ck_net_iocp_network_shutdown_run() drains the whole process rather than one connection. The current coordinator stores raw owner pointers and has no per-owner unregister/drain API. A per-connection timeout must not invoke the global drain or destroy an owner while its pointer remains registered. These decisions must be settled before implementing the deadline callback/retirement path.

## Next step

Commit the HTTP timeout/body/memory policy values and configuration ownership, then define a per-connection terminal/retirement transition that safely reconciles the registered protocol-owner table. After that, implement the event/wakeup owner and its deadline/quota/backpressure tests. Keep production listener admission disabled until the production response/Servlet and startup/rollback gates are also satisfied.
