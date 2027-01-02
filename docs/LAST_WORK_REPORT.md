# Latest Work Report — 2027-01-02

## Slice delivered

Completed the staged TCP close/read-drain policy decision and persisted it in the canonical owners. This was a planning/documentation slice: no C source or tests changed because the transport state machine must be implemented against the newly fixed resource and ownership contract.

## Decisions

- A managed connection copies one immutable drain policy: positive finite total and idle deadlines, plus a positive finite raw-byte ceiling. Valid ranges are `1..INT64_MAX` milliseconds/bytes, with idle timeout no greater than total timeout.
- A separate process-wide active-drain budget is required; the ingress memory budget is byte accounting and the network shutdown coordinator is terminal teardown. Active capacity is `1..LONG_MAX`.
- The total deadline starts after the response fence drains and a drain slot is admitted; it includes TLS `close_notify`, TCP send half-close and raw discard. Idle time starts with the first raw RECEIVE and refreshes only on positive retired bytes. Both use `GetTickCount64()`.
- Reserve the drain slot before TLS shutdown. If the budget is full, use the existing local TLS graceful-close path and record `FAST_CLOSE_FALLBACK`; do not half-close without an admitted drain owner.
- After the alert SEND retires, use connection-owned `shutdown(SD_SEND)`, then switch the existing RECEIVE chain to opaque raw-byte discard. Submit no more than the remaining byte allowance; never overshoot. Do not feed bytes to TLS, HTTP or Java after this boundary.
- Version 1 omits ACK polling and ACK-based early stop. Peer EOF, byte cap, idle/total deadline and I/O error are terminal outcomes. Byte/deadline exhaustion is `UNCONFIRMED`; peer EOF is not proof of HTTP application consumption.
- Hold the active-drain slot until operation/result/callback/lease retirement; release exactly once after successful owner shutdown. No per-connection timer thread or second IOCP receive owner.

## Upstream review

Rechecked pinned NGINX 1.30.4 TLS shutdown and lingering-read code, and pinned Tomcat 11.0.25 request-finalization and input-filter end paths. NGINX supports the sequence and separate absolute/idle bounds; its event model/defaults are not copied. Tomcat's rejected-body swallow policy is distinct from TCP drain. Existing NGINX discard UAF/TLS read-loop advisories remain regression prompts only, not evidence of Ckarta exposure. No Java/JNI/JVM behavior changed, so no OpenJDK/HotSpot trace was applicable.

## Canonical documents

- `docs/HTTP_RESPONSE_STATE.md`: staged-close policy, transition and regression order.
- `docs/CONNECTION_OWNERSHIP.md`: single RECEIVE chain, limited submissions, budget slot and retirement lifetime.
- `docs/WORK_STATE.md`: new section 16 and next implementation gate.
- `docs/WORK_LOG.md`: append-only decision and verification record.
- `docs/LAST_WORK_REPORT.md`: this handoff.
- `docs/DOCUMENT_MAP.md`: unchanged; existing canonical ownership and routing remain correct.

## Live baseline and verification

- Branch: `UCRT64-dev`; task-start HEAD: `6fc5d6de0aa97d7c4679c439e39f084cf1a8c24e`; parent: `745aae03670a534edd4b58604ae1ec12605a4608`.
- No open PRs target the repository; branch protection is disabled. The GitHub integration cannot inspect the user's local working tree.
- Source/test parent HEAD passed exact-head GitHub Actions workflow #1599 / ID `53311481754`: UCRT64/OpenJDK 21 Debug build/tests, Release build and cleanup; CLANG64 ASan/UBSan passed 25 instrumented executables.
- The current task-start HEAD is documentation-only and has zero check runs, as expected from the repository's documented path filters. No local MSYS2/UCRT64 or CLANG64 tests were run.
- Next: implement immutable drain policy/budget types and the explicit drain progression/wait path, then raw discard and bounded regressions. Keep response-owner `CLOSE_REQUIRED` disconnected until those pass. Production listener admission remains disabled.
