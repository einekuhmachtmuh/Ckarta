# Latest Work Report — 2027-01-02

## Slices delivered

First, finalized and persisted the staged TCP close/read-drain policy. Then implemented the first source slice: policy validation and a process-wide active-drain admission counter. The raw drain state machine and `CLOSE_REQUIRED` integration remain pending.

## Policy decisions

- A managed connection will copy one immutable drain policy: positive finite total/idle deadlines and a positive finite raw-byte ceiling. Valid ranges are `1..INT64_MAX` milliseconds/bytes, with idle timeout no greater than total timeout.
- A separate process-wide active-drain budget is required; the ingress memory budget is byte accounting and the network shutdown coordinator is terminal teardown. Active capacity is `1..LONG_MAX`.
- The total deadline begins after the response fence drains and a drain slot is admitted; it includes TLS `close_notify`, TCP send half-close and raw discard. Idle time starts with the first raw RECEIVE and refreshes only on positive retired bytes. Both use `GetTickCount64()`.
- Reserve the drain slot before TLS shutdown. If the budget is full, use the existing local TLS graceful-close path and record `FAST_CLOSE_FALLBACK`; do not half-close without an admitted drain owner.
- After the alert SEND retires, use connection-owned `shutdown(SD_SEND)`, then switch the existing RECEIVE chain to opaque raw-byte discard. Submit no more than the remaining byte allowance; never overshoot. Do not feed bytes to TLS, HTTP or Java after this boundary.
- Version 1 omits ACK polling and ACK-based early stop. Peer EOF, byte cap, idle/total deadline and I/O error are terminal outcomes. Byte/deadline exhaustion is `UNCONFIRMED`; peer EOF is not proof of HTTP application consumption.
- Hold the active-drain slot until operation/result/callback/lease retirement; release exactly once after successful owner shutdown. No per-connection timer thread or second IOCP receive owner.

## Source/test implementation

- Added `ck_net_tls_http_drain_policy_t` and `ck_net_tls_http_drain_policy_validate()` for finite positive policy limits.
- Added `ck_net_tls_http_drain_budget_t` with Interlocked reserve/release and fixed active capacity. Capacity exhaustion, underflow and destroy-while-active are rejected.
- Added `test_staged_drain_policy_and_budget()` to the existing TLS/HTTP transport test executable. It is sequential coverage; concurrent admission is still pending.
- This does not yet attach the policy/budget to ingress owners or implement raw discard/deadlines/byte-cap close.

## Upstream review

Rechecked pinned NGINX 1.30.4 TLS shutdown and lingering-read code, and pinned Tomcat 11.0.25 request-finalization and input-filter end paths. NGINX supports TLS shutdown, write-side half-close and fixed-buffer raw discard with separate absolute/idle bounds; its event model/defaults are not copied. Tomcat's rejected-body swallow policy is distinct from TCP drain. Existing NGINX discard UAF/TLS read-loop advisories remain regression prompts only, not evidence of Ckarta exposure. No Java/JNI/JVM behavior changed, so no OpenJDK/HotSpot trace was applicable.

## Canonical documents

- `docs/HTTP_RESPONSE_STATE.md`: staged-close policy, transition and implementation order.
- `docs/CONNECTION_OWNERSHIP.md`: RECEIVE chain, limited submissions, active budget and lease lifetime.
- `docs/WORK_STATE.md`: sections 16–17, implementation state and next gate.
- `docs/WORK_LOG.md`: append-only decision, implementation and verification record.
- `docs/LAST_WORK_REPORT.md`: this handoff.
- `docs/DOCUMENT_MAP.md`: unchanged; existing canonical ownership and routing remain correct.

## Live baseline and verification

- Branch: `UCRT64-dev`; source/test commit: `7fc59adac1a0d0507b2207612fc4f4cbb7e6f428`.
- Exact-head workflow #1600 / ID `53313085288` PASSED for source/test commit `7fc59adac1a0d0507b2207612fc4f4cbb7e6f428`. UCRT64/OpenJDK 21 Debug build/tests, Release build and cleanup succeeded; CLANG64 ASan/UBSan passed all 25 instrumented native executables. Both logs contain `CKARTA_TLS_HTTP_DRAIN_POLICY_BUDGET_OK`; CLANG64 emitted `CKARTA_CLANG64_ASAN_UBSAN_OK target=x86_64-w64-windows-gnu tests=25`. The logged injected Java task exception is part of the expected JNI failure-to-503 regression, followed by its success marker; both jobs concluded SUCCESS.
- Previous exact source/test HEAD `745aae03670a534edd4b58604ae1ec12605a4608` passed workflow #1599 / ID `53311481754`.
- No open PR targets the repository; branch protection is disabled. The GitHub integration cannot inspect the user's local working tree.
- No local MSYS2/UCRT64 or CLANG64 tests were run.
- Next: integrate policy/budget ownership into managed ingress, implement the explicit drain progression/wait path and raw discard on the existing RECEIVE chain, add concurrent admission/deadline/byte-cap/cancellation/retirement tests, then connect `CLOSE_REQUIRED`. Production listener admission remains disabled.
