# Last work report

## Slice

Added Content-Length uint64 boundary coverage without changing production parser or ingress behavior:
- Parser unit coverage accepts the maximum representable uint64 value and retains rejection of the next decimal integer as overflow.
- Managed TLS/HTTP loopback scenario 11 verifies that `UINT64_MAX` is syntactically valid but rejected by the configured four-byte request-body ceiling with 413 before request exposure.
- Scenario 12 verifies that a decimal value one greater than `UINT64_MAX` is malformed framing and produces 400 before request exposure.

## Baseline and startup

- Branch: `UCRT64-dev`.
- Session-start HEAD: `97a283d8366b5ed610364b1e881c1e19cfb1eb46` (recursive tree: 292 entries).
- Completed mandatory startup: root `WORKING_RULES`, `docs/WORK_PROMPT.txt`, `docs/DOCUMENT_MAP.md`, `docs/WORK_STATE.md`; routed to the connection, HTTP framing, build, evidence, naming and Markdown owners; read the existing compile and sanitizer logs.
- Exact-head workflow #1516 / ID 53237411685 passed for prior source/test commit `e806c7cdd631940c53c8f7cb09c33107bd0fdc66`; workflow #1517 / ID 53238997172 passed on session-start HEAD after log-only updates. These runs verify the prior ten-scenario source tree, not this slice.
- No open PRs were returned. The GitHub integration does not expose a local checkout or local working-tree state.

## Implementation

- Added the two managed loopback cases to the existing `tests/net/ck_iocp_tls_transport_test.c` executable.
- Added parser-unit coverage in `tests/http/ck_http_parser_test.c`.
- Updated `HTTP_FRAMING_POLICY.md`, `CONNECTION_OWNERSHIP.md`, `BUILD_SYSTEM.md`, `WORK_STATE.md` and appended `WORK_LOG.md`. DOCUMENT_MAP is unchanged because document ownership/routing did not change.
- No production source, ABI, timeout policy, body ceiling, or public configuration changed.

## Verification

- Static inspection confirmed the parser's decimal conversion checks `result > (UINT64_MAX - digit) / 10` before multiplication/addition; therefore the maximum is representable and the next integer is rejected without wrap.
- Static inspection confirmed managed ingress applies the configured body ceiling after successful header parsing and before exposing the request; parser overflow maps to the existing Bad Request path.
- Exact-head CI for this source/test commit is pending. No local MSYS2 UCRT64/CLANG64 build or runtime test is claimed.

## Remaining work

- Continue the pre-admission regression gates in `CONNECTION_OWNERSHIP.md`: manual-reset event schedules/WAIT_FAILED injection, deadline races, exactly-once decoded-byte accounting across retry/ack, memory reservation concurrency/rollback, response-pending/pipeline ordering, and coordinator/event-loop quiescence.
- Production response/status serialization, HTTP-to-Servlet request identity and BodySource lifetime, principal mapping/security routing, startup partial-failure rollback, complete process-memory accounting, Servlet 6.1 TCK, fuzz/resource-exhaustion, Windows concurrency diagnostics, clean-machine deployment and reproducible UCRT64 benchmarks remain unverified.
- Production listener admission remains blocked. Session resumption/tickets remain disabled pending host-bound session identity.
