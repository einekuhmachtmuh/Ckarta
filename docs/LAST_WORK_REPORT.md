# Latest Work Report — 2027-01-02

## Delivered

Added concurrent active-drain admission coverage and persisted the staged-drain transport event seam. The first hosted CI run exposed an unrelated but real TOCTOU flaw in an existing TLS fence test; that test is corrected in the latest source commit. Raw TCP discard and `CLOSE_REQUIRED` integration remain unimplemented.

## Concurrent budget test

- Added an event-gated Windows worker test in `tests/net/ck_iocp_tls_transport_test.c`.
- Sixteen worker threads are created before a shared manual-reset event releases them to contend for a budget with capacity four.
- The assertions require exactly four successful reservations, twelve `ERROR_NOT_ENOUGH_MEMORY` outcomes, zero unexpected results, and an active count of four; slots are released only after all workers exit.
- Marker: `CKARTA_TLS_HTTP_DRAIN_BUDGET_CONCURRENT_ADMISSION_OK`.

## CI failure and correction

- Workflow #1601 / run `53314520078` ran on source/test commit `f1f9a0402599017ae4261bbadec9eb99508e9998`.
- UCRT64/OpenJDK 21 passed Debug build/tests, Release build and cleanup; the UCRT64 log contains the new concurrent-admission marker.
- CLANG64 ASan/UBSan failed in the existing `test_tls_transport_write_fence()` at a pre-existing assertion that required `release_outbound_fence()` to return BUSY after a separate `outbound_fence_drained()` query returned false.
- The two calls lock independently. A successful SEND completion can occur between the query and release, so release may correctly return success. The test was corrected to accept BUSY if the fence remains pending at release or success if completion wins the race; it avoids releasing the same fence twice.
- No production transport behavior was changed. The corrected source/test commit is pushed; its exact-head hosted CI is pending. No local MSYS2/UCRT64 or CLANG64 tests were run.

## Staged-drain integration boundary

Source tracing confirms the current `LOCAL_CLOSING` completion path discards a successful already-pending RECEIVE without raw-byte accounting or rearming another RECEIVE; the TLS pump closes the SOCKET after local TLS shutdown and SEND/ciphertext retirement. The existing plaintext/terminal event remains signalled in `LOCAL_CLOSING`. Ingress `response_drained(owner, 0)` marks the owner closing, and the current managed wait API then rejects calls. These facts are recorded in `HTTP_RESPONSE_STATE.md`, `CONNECTION_OWNERSHIP.md`, and WORK_STATE §19. The drain event/reset/acknowledgement and transport-to-consumer publication contract remains OPEN; do not connect `CLOSE_REQUIRED` to current fast-close.

## Canonical files

Updated `HTTP_RESPONSE_STATE.md`, `WORK_STATE.md`, `WORK_LOG.md`, and this handoff. `CONNECTION_OWNERSHIP.md` already contains the source-traced event/retirement boundary. `DOCUMENT_MAP.md` is unchanged because ownership did not move.

## Next

Wait for corrected exact-head hosted CI. Then finish the event/wakeup and transport-to-consumer ownership design before implementing policy/budget attachment, bounded raw discard on the sole RECEIVE chain, deadlines/byte cap and IOCP retirement tests. Production listener admission remains disabled.
