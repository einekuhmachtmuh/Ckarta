# Latest Work Report — 2027-01-02

## Slice delivered

Added a length-limited RECEIVE submission primitive to the existing Winsock/IOCP connection owner and prevented documentation-only commits from starting the UCRT64 build/sanitizer workflow. The staged raw TCP drain itself remains blocked on product resource-policy decisions.

## Implementation

- Added `ck_net_connection_post_receive_limited(connection, receive_length)`, accepting 1..16,384 bytes. The operation allocation, `WSABUF.len` and retired result capacity use the same bound.
- Preserved `ck_net_connection_post_receive()` as the full-size compatibility wrapper. Both entry points share the existing runtime admission and one RECEIVE chain; no second socket, WSARecv owner, completion route, worker, lock or reclamation mechanism was added.
- Extended the connection-handler loopback to reject zero/oversized lengths and to read the first three bytes of `LATE` under a cumulative three-byte bound before reading its final byte with a one-byte request. The test tolerates legitimate provider partial completions and checks that no result exceeds its requested capacity. Success marker: `CKARTA_IOCP_CONNECTION_RECEIVE_LENGTH_LIMIT_OK`.
- Added the documentation-only Actions rule to `WORKING_RULES` and its detailed owner. The build workflow now ignores Markdown, `docs/`, root `WORKING_RULES`, the root security-review text and generated logs for push/PR triggers; explicit manual dispatch remains available. Workflow skips do not produce check runs, so any later required-check branch protection needs a compatible neutral gate or policy adjustment.

## Remaining staged-drain gates

The API is a strict receive-submission building block, not the drain implementation. Still unresolved: immutable total/idle deadline and byte-cap ranges/default authority, process-wide active-drain budget and exhausted-admission fallback, whether to retain ACK polling and its owner/interval, and the terminal UNCONFIRMED outcome. Raw discard, cancellation/retirement tests, and the later `CLOSE_REQUIRED` integration remain future slices. Production listener admission remains disabled.

The review reused RFC 9112 §9.6 and the pinned NGINX 1.30.4/Tomcat 11.0.25 implementation paths already recorded in the canonical research documents. No upstream defaults were adopted; the referenced NGINX advisories do not establish Ckarta exposure.

## Canonical documents

- `WORKING_RULES`: global no-Actions rule for documentation-only changes.
- `docs/rules/EVIDENCE_AND_VERIFICATION.md`: detailed trigger policy and skipped-check caveat.
- `docs/BUILD_SYSTEM.md`: exact push/PR path filters and manual override.
- `docs/CONNECTION_OWNERSHIP.md`: limited RECEIVE submission, buffer and result lifetime contract.
- `docs/HTTP_RESPONSE_STATE.md`: updated staged-close implementation boundary/order.
- `docs/WORK_STATE.md`: current implementation, remaining gates and verification status.
- `docs/WORK_LOG.md`: append-only slice record.
- `docs/LAST_WORK_REPORT.md`: this handoff.
- `docs/DOCUMENT_MAP.md`: unchanged; canonical ownership/routing did not move.

## Verification

Exact-head hosted GitHub Actions workflow #1599 / run ID `53311481754` passed for source/test HEAD `745aae03670a534edd4b58604ae1ec12605a4608`: [workflow run](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/53311481754). UCRT64/OpenJDK 21 passed Debug build/tests, Release build, cleanup and post-job cleanup. CLANG64 ASan/UBSan passed all 25 instrumented native executables (24 standalone C tests plus one native JNI integration). Both logs include `CKARTA_IOCP_CONNECTION_RECEIVE_LENGTH_LIMIT_OK`; CLANG64 emitted `CKARTA_CLANG64_ASAN_UBSAN_OK`. The first two iteration runs exposed a duplicate RECEIVE submission in the test and a Clang string-pointer warning; both were corrected before #1599. Local MSYS2/UCRT64 and CLANG64 tests were NOT RUN. Existing `log/compile.log` and `log/sanitizer.log` were read before implementation; neither was rewritten with hosted output.
