# Last work report

## Slice

Implemented the coordinator per-connection TLS/HTTP ingress unregister/retirement API, bounded owner-table slot reuse, and safe pointer clearing in both individual and process-wide teardown. Extended the existing Windows loopback regression and updated its canonical ownership/build/event documentation.

## Baseline and startup

- Branch: `UCRT64-dev`.
- Task-start HEAD: `9f299625d286b51a650a83d9e399997854dff783`.
- Recursive Git tree: 292 entries, not truncated. No open PRs were returned.
- Exact-head workflow #1507 / ID 53227466075 passed on the parent baseline; it does not verify this implementation.
- Read `WORKING_RULES`, `docs/WORK_PROMPT.txt`, `docs/DOCUMENT_MAP.md`, `docs/WORK_STATE.md`, canonical connection ownership, event/thread/cancellation, build, runtime/evidence and authoring rules, plus the checked-in sanitizer log. The live branch and relevant source/test files were re-read before editing.
- The GitHub integration does not expose a local checkout or local working-tree status. No local cleanliness or local MSYS2 execution is claimed.

## Implementation

- Added `ck_net_iocp_network_shutdown_unregister_tls_http_ingress()` to the public coordinator API. It shares the existing `active_calls` gate with register/run/destroy, finds the exact pointer without dereferencing an unregistered pointer, and rejects calls after process-wide `run()` starts.
- BUSY and non-BUSY teardown failures retain the table entry. Successful ingress shutdown zeroes the ingress owner, after which the coordinator clears its pointer and marks the slot complete. Successful unregister is the point at which the caller may reclaim owner storage, after quiescing its own event/API entrants.
- Registration now finds and reuses empty table slots, retaining duplicate pointer/handle checks and a bounded high-water count. Process-wide drain skips empty entries and clears each pointer after successful shutdown.
- The existing `iocp-network-shutdown` loopback now covers gate contention, BUSY/request-release/retry, non-BUSY error retention, NOT_FOUND, slot reuse without high-water growth, duplicate registration, unregister-first and run-first orderings, and global-drain pointer clearing. Existing generic TLS, plain consumer and global teardown paths remain in the test.

## Documentation

- Updated `docs/CONNECTION_OWNERSHIP.md` as the canonical lifecycle contract.
- Updated `docs/EVENT_BACKEND.md` with a concise contract cross-reference and `docs/BUILD_SYSTEM.md` with the actual regression coverage.
- Updated `docs/WORK_STATE.md`, appended to `docs/WORK_LOG.md`, and replaced this report.
- `docs/DOCUMENT_MAP.md` remains unchanged because no canonical owner or routing changed.

## Verification

- Exact-head UCRT64/OpenJDK 21 and CLANG64 ASan/UBSan CI had not completed at the time this report was first prepared. The parent workflow #1507 is not counted as verification of this slice.
- Hosted CI, not local MSYS2 execution, is the available verification path in this session. Final workflow IDs and job results must be read back before recording this slice as verified.
- No fuzz campaign, TSan, Servlet 6.1 TCK, clean-machine deployment or reproducible benchmark is claimed.

## Remaining work

The next component slice is the single-consumer TLS/HTTP event owner, gated on exact-head verification of this prerequisite. Production listener admission remains blocked pending timeout/body/memory policy, production request/response and Servlet dispatch, startup rollback and the other existing gates. No timeout, request-body or global memory defaults were invented. Session resumption/tickets remain disabled pending host-bound session identity design.
