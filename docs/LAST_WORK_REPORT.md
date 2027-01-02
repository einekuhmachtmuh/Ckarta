# Latest Work Report — 2027-01-02

## Slice delivered

Added concurrent admission coverage for the staged TCP-drain budget before attaching that budget to the ingress owner. This is a test and evidence slice; it does not implement raw TCP discard or connect `CLOSE_REQUIRED`.

## Implementation and regression

- Added an event-gated Windows worker test in `tests/net/ck_iocp_tls_transport_test.c`.
- Sixteen workers are all created before the start event is signalled. They contend for a budget with capacity four.
- The test asserts exactly four successful reservations, twelve `ERROR_NOT_ENOUGH_MEMORY` outcomes, zero unexpected results, and an active count of four. The main thread releases the four acquired slots and destroys the budget.
- Marker: `CKARTA_TLS_HTTP_DRAIN_BUDGET_CONCURRENT_ADMISSION_OK`.
- The test covers concurrent Interlocked reservation admission. It does not test concurrent release, init/destroy races, owner retirement, no-slot fallback, raw discard, deadline/cap outcomes, or IOCP drain completion.

## Canonical documents

- Updated `docs/CONNECTION_OWNERSHIP.md` with concurrent admission evidence and the remaining owner-lifetime boundary.
- Updated `docs/HTTP_RESPONSE_STATE.md` with the completed concurrent-capacity test and remaining staged-drain gates.
- Updated `docs/WORK_STATE.md` with section 18 and the current pending gates.
- Appended this slice to `docs/WORK_LOG.md`.
- Replaced this handoff.
- `docs/DOCUMENT_MAP.md` is unchanged; ownership and task routing remain stable.

## Reference and lifecycle boundary

Reused the existing bounded review of pinned NGINX 1.30.4 TLS shutdown/lingering-read paths and Tomcat 11.0.25 request-finalization/input-swallow paths. No HTTP, TLS, Java, JNI, or upstream-derived behavior was changed in this test-only slice. The current TLS transport's `LOCAL_CLOSING` path still closes the socket after its local TLS alert; it is not a staged raw-drain implementation. Keep `CLOSE_REQUIRED` disconnected until the separate drain progression, bounded stop conditions, and IOCP retirement are implemented and tested.

## Live baseline and verification

- Repository: `einekuhmachtmuh/Ckarta`; branch: `UCRT64-dev`.
- Task-start HEAD: `eb291c2e99fe31c5432bd6dbbec198eec7cd0a53`.
- Exact source/test parent: `7fc59adac1a0d0507b2207612fc4f4cbb7e6f428`.
- Previous exact-head GitHub Actions workflow #1600 / run `53313085288` PASSED. UCRT64/OpenJDK 21 completed environment verification, Debug build/tests, Release build and cleanup. CLANG64 ASan/UBSan passed all 25 instrumented native executables.
- The new commit changes test source; exact-head hosted CI is PENDING until the new run completes.
- Local MSYS2/UCRT64 and CLANG64 tests were NOT RUN. The GitHub integration cannot inspect the user's local working tree.

## Next

Integrate the immutable drain policy and active-budget reservation into managed ingress with retryable lifecycle semantics. Then add a distinct bounded drain wait/progression path, switch only the existing RECEIVE chain to opaque raw discard after local TLS `close_notify` and `shutdown(SD_SEND)`, test terminal conditions and operation/result/callback/lease retirement, and only then connect response-owner `CLOSE_REQUIRED`. Production listener admission remains disabled.
