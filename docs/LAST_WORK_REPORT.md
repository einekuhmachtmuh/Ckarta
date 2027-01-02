# Latest Work Report — 2027-01-02

## Delivered

Added concurrent admission coverage for the staged TCP-drain budget, corrected a pre-existing test TOCTOU assumption exposed by the first sanitizer run, completed the exact-head CI cycle, and selected the next transport mailbox/wakeup contract. This slice changes tests and documents only; raw TCP discard and `CLOSE_REQUIRED` integration remain unimplemented.

## Concurrent active-drain admission test

- Added an event-gated Windows test in `tests/net/ck_iocp_tls_transport_test.c`.
- Sixteen worker threads are created before one shared manual-reset event releases them to contend for a budget with capacity four.
- Assertions require exactly four successful reservations, twelve `ERROR_NOT_ENOUGH_MEMORY` results, zero unexpected results, and an active count of four. Slots are released after all workers exit.
- Marker: `CKARTA_TLS_HTTP_DRAIN_BUDGET_CONCURRENT_ADMISSION_OK`.

## CI and test correction

- The first run #1601 / ID `53314520078` passed UCRT64 but CLANG64 failed at an existing test assertion that assumed `release_outbound_fence()` must return BUSY after a separate `outbound_fence_drained()` query returned false.
- The two calls hold the transport lock separately; SEND completion may win between them, so release may correctly succeed. Updated the test to accept BUSY while still pending or success if completion wins, without double release. No production transport semantics changed.
- Corrected exact-head workflow #1602 / ID `53315100814` PASSED on source/test SHA `9c82e17b9049afdc7ac2df9cc94c81192f9506e8`.
- UCRT64/OpenJDK 21: environment verification, Debug build/tests, Release build, and cleanup all passed. The log contains the new concurrent-admission marker and Debug/Release build markers.
- CLANG64 ASan/UBSan: all 25 instrumented native executables passed. The log contains the new concurrent-admission marker and `CKARTA_CLANG64_ASAN_UBSAN_OK target=x86_64-w64-windows-gnu tests=25`.
- [Workflow #1602](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/53315100814) verifies the exact source/test SHA above. No local MSYS2/UCRT64 or CLANG64 tests were run.

## Staged-drain transport design gate

Source tracing confirms current `LOCAL_CLOSING` discards a successful in-flight RECEIVE without raw-byte accounting/rearm and closes the socket after local TLS shutdown/SEND retirement; it does not perform `SD_SEND` plus raw discard. The existing plaintext/terminal event is sticky in `LOCAL_CLOSING`, and ingress `response_drained(owner, 0)` makes the owner closing so the current wait API rejects further calls.

Audited the branch-specific event consumers. Keep the legacy plaintext event (ingress wait/tests) and write event (response-owner WANT/fence progress) contracts unchanged; non-TLS connection-consumer events are separate.

Selected the next source design: a transport-owned manual-reset `drain_event` plus a single-result completion mailbox. The pinned completion callback publishes bytes/error/EOF/retirement tick under transport lock, while callback-pinned, and signals the event. The callback releases raw data without feeding OpenSSL/HTTP. The single ingress consumer takes the mailbox and resets the event under the same lock; it waits outside locks if empty. This prevents a completion between the empty check and wait from being lost. Do not rearm the sole limited RECEIVE until the result is consumed. Ingress owns limits, active admission and deadlines; transport/connection owns the socket, sole RECEIVE chain, mailbox/event and callback/result/lease retirement. TLS alert SEND must retire before `shutdown(SD_SEND)`; drain slot release follows terminal close and full IOCP retirement.

This is a documented contract, not an implementation claim. `CLOSE_REQUIRED` remains disconnected and production listener admission remains disabled.

## Canonical documents

Updated:
- `docs/HTTP_RESPONSE_STATE.md`: exact CI evidence, transport event seam and selected mailbox/wakeup contract.
- `docs/CONNECTION_OWNERSHIP.md`: transport mailbox/event ownership, callback and retirement ordering.
- `docs/WORK_STATE.md`: §§18–21, including CI success and selected architecture.
- `docs/WORK_LOG.md`: CI and event-consumer audit record.
- `docs/LAST_WORK_REPORT.md`: this handoff.

`docs/DOCUMENT_MAP.md` is unchanged because no canonical ownership or routing moved.

## Next

Implement the mailbox/drain-event contract and bounded raw progression on the existing sole RECEIVE chain; test admission fallback, exact byte/deadline boundaries, EOF/error/cancellation and complete IOCP retirement; only then connect response-owner `CLOSE_REQUIRED`. Keep production listener admission disabled until later production gates pass.
