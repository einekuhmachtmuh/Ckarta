# Latest Work Report — 2027-01-02

## Slice delivered

Added concurrent admission coverage for the staged TCP-drain budget, then persisted a source-traced integration constraint for the next raw-drain implementation. This does not implement raw TCP discard or connect `CLOSE_REQUIRED`.

## Test implementation

- Added an event-gated Windows worker test in `tests/net/ck_iocp_tls_transport_test.c`.
- Sixteen workers are created before one manual-reset event releases them to contend for a budget with capacity four.
- The test asserts exactly four successful reservations, twelve `ERROR_NOT_ENOUGH_MEMORY` outcomes, zero unexpected outcomes, and an active count of four. The main thread releases the four acquired slots after every worker exits, then destroys the budget.
- Marker: `CKARTA_TLS_HTTP_DRAIN_BUDGET_CONCURRENT_ADMISSION_OK`.
- The test covers concurrent Interlocked reservation admission only. It does not test concurrent release, init/destroy races, ingress-owner lifetime, fallback, raw discard, deadline/cap outcomes, or IOCP drain completion.

## Source-traced planning gate

Read the current transport completion, pump, event signal, ingress response-drained, managed wait and shutdown paths. The source confirms:

- A successful RECEIVE retired after transport enters `LOCAL_CLOSING` is discarded without raw-byte accounting or rearming another RECEIVE.
- The TLS pump closes the SOCKET after local TLS shutdown completes and pending SEND/ciphertext retires; it does not call `shutdown(SD_SEND)` and preserve the socket for raw discard.
- The existing plaintext/terminal event remains signalled in `LOCAL_CLOSING`.
- Ingress `response_drained(owner, 0)` marks the owner closing, and current `next_event_wait()` rejects further calls after that transition.

The next slice must therefore define an explicit drain-phase event/wakeup contract, audit all consumers of existing transport events, specify how raw RECEIVE outcomes are published to the single protocol consumer, define limited RECEIVE rearming, and order cancellation/result/callback/lease retirement before active-slot release. Whether to add a separate drain event or revise state-dependent event semantics remains OPEN. These constraints and design gates are recorded in `HTTP_RESPONSE_STATE.md`, `CONNECTION_OWNERSHIP.md`, and WORK_STATE §19. `DOCUMENT_MAP.md` remains unchanged.

## Canonical documents

- Updated `docs/CONNECTION_OWNERSHIP.md` with the transport/event/retirement boundary.
- Updated `docs/HTTP_RESPONSE_STATE.md` with the source-traced implementation seam and explicit open design decisions.
- Updated `docs/WORK_STATE.md` with §19.
- Appended this research/decision record to `docs/WORK_LOG.md`.
- Replaced this handoff.
- `docs/DOCUMENT_MAP.md` is unchanged; canonical ownership and routing remain stable.

## Live baseline and verification

- Repository: `einekuhmachtmuh/Ckarta`; branch: `UCRT64-dev`.
- Source/test commit: `f1f9a0402599017ae4261bbadec9eb99508e9998`.
- Exact-head GitHub Actions workflow #1601 / run `53314520078` was still IN PROGRESS at this handoff. The UCRT64 job had reached Build and test; CLANG64 had reached Build and run ASan/UBSan. A completed result has not yet been observed; do not claim success.
- This follow-up commit changes documentation only and is excluded by the repository's documented CI path filter. The #1601 result, once complete, applies to the unchanged source/test commit above.
- Previous exact-head workflow #1600 / run `53313085288` passed UCRT64/OpenJDK 21 and CLANG64 ASan/UBSan (25 instrumented executables).
- Local MSYS2/UCRT64 and CLANG64 tests were NOT RUN. The GitHub integration cannot inspect the user's local working tree.

## Next

Finalize the explicit drain event/reset/acknowledgement and transport-to-consumer ownership contract after auditing all event consumers. Then attach the immutable policy and active slot to managed ingress, implement bounded raw discard on the existing single RECEIVE chain, test terminal outcomes and full IOCP retirement, and only then connect `CLOSE_REQUIRED`. Production listener admission remains disabled.
