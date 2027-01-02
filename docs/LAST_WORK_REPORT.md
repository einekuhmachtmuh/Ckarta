# Latest Work Report — 2027-01-02

## Outcome

Completed a source-level race audit of the next staged TCP-drain implementation boundary. No source or test code changed. The previously selected mailbox contract needed one additional state-machine rule before implementation: raw-drain admission must take effect before local TLS shutdown, because the existing fast-close path closes the socket and has race-dependent handling of an already-pending RECEIVE.

## Live baseline

- Repository: einekuhmachtmuh/Ckarta
- Branch: UCRT64-dev
- HEAD at inspection: 41a3d2e9f022d56b9c5b310ffe3bba038c0249d7
- Latest commit: documentation-only; no push workflow run or combined status exists for this HEAD.
- No open pull requests were found; branch is unprotected.
- Previous source/test baseline: 9c82e17b9049afdc7ac2df9cc94c81192f9506e8, exact-head workflow #1602 / run 53315100814 passed UCRT64/OpenJDK 21 and CLANG64 ASan/UBSan.
- Local MSYS2/UCRT64 and CLANG64 tests were not run. The checked-in log/sanitizer.log was read; it is historical manual output, not a test run from this session.

## Source finding

- ck_net_iocp_tls_transport_graceful_close() sets LOCAL_CLOSING and close_after_send; the pump closes the socket after local TLS shutdown and SEND/ciphertext retirement. Calling shutdown(SD_SEND) afterward is invalid.
- In LOCAL_CLOSING, a successful RECEIVE after local_shutdown_complete is discarded without accounting. Before that flag, the callback stages the bytes as TLS ciphertext and feeds the TLS BIO. A post-half-close-only mailbox would omit or misclassify data from the RECEIVE already pending when drain admission occurs.
- Consequently, staged close must be a distinct entry path before local TLS shutdown. It must keep the socket open and route every subsequently retired RECEIVE result—including the already-outstanding operation—to an opaque one-result mailbox. The existing connection RECEIVE chain, callback pin, move-only result and lease remain the sole owners.
- After local close-notify SEND fully retires, perform connection-owned shutdown(SD_SEND). Do not rearm while a mailbox result is pending; after take/reset, submit the next RECEIVE with the exact remaining byte allowance.
- The ingress consumer owns immutable policy, active admission, byte accounting and monotonic deadlines. The transport owns socket state, half-close, RECEIVE operation, mailbox/event and retirement. Total deadline covers TLS shutdown and discard; idle begins at the first raw-mode RECEIVE submission and refreshes only on positive retired bytes. Bytes from the RECEIVE already pending at admission count toward the cap.

## Canonical documents updated

- docs/HTTP_RESPONSE_STATE.md: protocol/state-machine gate and implementation order.
- docs/CONNECTION_OWNERSHIP.md: RECEIVE/result/callback/lease lifetime and event-retirement contract.
- docs/WORK_STATE.md: current implementation blocker and next slice.
- docs/WORK_LOG.md: dated source finding and verification boundary.
- docs/LAST_WORK_REPORT.md: replaced with this handoff.
- docs/DOCUMENT_MAP.md: unchanged; ownership and task routing did not change.

## Next actionable slice

Implement the transport staged-close entry first: reserve the drain slot before close, suppress automatic socket close, switch all post-admission RECEIVE completions to opaque mailbox publication, and preserve pending-operation accounting. Then add mailbox take/reset and exact limited-receive rearm; integrate ingress policy/budget/deadlines; test the pre-half-close RECEIVE race, event lost-wakeup, exact byte cap, stop conditions, cancellation and final IOCP retirement. Connect response-owner CLOSE_REQUIRED only after those tests pass. Production listener admission remains disabled.
