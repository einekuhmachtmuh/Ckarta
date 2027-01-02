# Last work report

## Result

Implemented and verified the server-initiated TLS local-close transport prerequisite in the existing TLS engine and IOCP transport. The new state and API are on branch `UCRT64-dev`; managed ingress shutdown, loopback tests and canonical contracts were updated. This is a transport prerequisite for response `Connection: close`, not an HTTP response adapter or production server integration.

Source commits:
- [`070fcc4c17f9e67d75bc6b35e2906873f4467e1a`](https://github.com/einekuhmachtmuh/Ckarta/commit/070fcc4c17f9e67d75bc6b35e2906873f4467e1a) — add server-initiated TLS graceful close.
- [`ec9c8c8c3b76fad7524f45fe12687624b6dc8d7f`](https://github.com/einekuhmachtmuh/Ckarta/commit/ec9c8c8c3b76fad7524f45fe12687624b6dc8d7f) — tighten local shutdown completion and active-fence rejection.

## Mandatory startup and repository state

Executed the extensionless `WORKING_RULES` MANDATORY STARTUP sequence in order: `WORKING_RULES`, `docs/WORK_PROMPT.txt`, `docs/DOCUMENT_MAP.md`, `docs/WORK_STATE.md`, followed by live branch/tree/PR/Actions and canonical source/document review. Starting source HEAD was `bf7b2fe0358e86a04b45cb6b0ea150acf7a7ff8a`; the recursive tree contained 292 entries and was not truncated; no open PR was returned. The GitHub connection cannot inspect the local clone's working-tree state or run local MSYS2 commands.

## Implementation

- Added `ck_tls_session_shutdown_local()`, separate from the existing peer-close, two-direction `ck_tls_session_shutdown()`. OpenSSL result 0/1 completes the local-alert operation; negative results preserve WANT_READ/WANT_WRITE handling through `SSL_get_error()`. The implementation does not use `SSL_SENT_SHUTDOWN` as success evidence.
- Added `CK_NET_TLS_TRANSPORT_LOCAL_CLOSING` and `ck_net_iocp_tls_transport_graceful_close()`. It rejects the transition with `-ERROR_BUSY` while an app write retry/fence, pending SEND, incomplete submitted-byte drain, transport EOF or TLS ciphertext remains. It reuses the existing locks, TLS pump, SEND chain and IOCP callback.
- The transport drains local close_notify ciphertext through the same logical SEND accounting before fully closing the SOCKET. Already-pending RECEIVE is not freed early: it is retired by the existing IOCP completion path, expected close cancellation is tolerated after close initiation, and successful late input is discarded. Destroy remains BUSY while operations/results/callbacks remain. Ingress shutdown recognizes LOCAL_CLOSING and does not replace the close with abort.
- Added a TLS 1.2 loopback scenario requiring client-side observation of server close_notify, `-ERROR_BUSY` while an outbound fence remains unreleased, and retired receive/socket state before destruction. Regression marker: `CKARTA_IOCP_TLS_TRANSPORT_GRACEFUL_CLOSE_NOTIFY_OK`.

## Verification

Exact source/test HEAD `ec9c8c8c3b76fad7524f45fe12687624b6dc8d7f` passed hosted workflow [#1547 / ID 53271188270](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/53271188270):

- UCRT64/OpenJDK 21: environment verification, Debug build/test, Release build, clean and post-job cleanup all succeeded. Its log contains `CKARTA_IOCP_TLS_TRANSPORT_GRACEFUL_CLOSE_NOTIFY_OK`.
- CLANG64 ASan/UBSan: the job succeeded; its log contains the same graceful-close marker and `CKARTA_CLANG64_ASAN_UBSAN_OK target=x86_64-w64-windows-gnu tests=25`.
- Earlier workflow #1546 / ID 53271054072 on the first source commit `070fcc4...` also succeeded in both jobs. It is supplementary; #1547 verifies the corrected source/test HEAD.

These are hosted Windows CI results. No local UCRT64/MSYS2 build or test was executed. Documentation-only workflow #1548 (ID 53271733183) on `c7f13417...` has completed successfully. At the latest status check, #1549 (ID 53271774526), #1550 (ID 53271816297), #1551 (ID 53271914459) and #1552 (ID 53271951708, docs HEAD `35bf90f...`) remained in progress. They do not change source/test code. The exact source/test commit is separately verified by successful workflow #1547. The final work-state/report update creates another documentation-only commit and will trigger its own workflow; the latest docs HEAD must not be reported as CI-passed until that run completes. Existing manual compile/sanitizer logs were not overwritten with unverified output.

## Semantic boundary

OpenSSL 4.1 `SSL_shutdown`, RFC 8446 §6.1, Microsoft `closesocket`, and RFC 9112 §§9.6/9.8 were reviewed and recorded in `REFERENCE_SOURCES.md`. The implementation is TLS fast-close followed by full local socket close after local SEND completion. It does not prove peer receipt/ACK and does not implement RFC 9112 staged TCP half-close/read-drain to reduce reset risk when unread inbound bytes remain. Callers must establish that no further peer application data may be processed and must not reuse the connection. The future response adapter must resolve staged TCP close when already-pipelined data may be in flight; the new API alone does not eliminate that risk.

## Documents updated

Updated `WORK_STATE.md`, `HTTP_RESPONSE_STATE.md`, `CONNECTION_OWNERSHIP.md`, `EVENT_BACKEND.md`, `ERROR_STATE_MATRIX.md`, `REFERENCE_SOURCES.md`, `BUILD_SYSTEM.md`, `THREAD_MODEL.md`, and appended dated records to `WORK_LOG.md`. Replaced this handoff. `DOCUMENT_MAP.md` remains unchanged because the existing canonical document ownership/routing and connection/completion owners did not change.

## Remaining work

The next slice remains the request-bound TLS HTTP response adapter: exact parsed-request-to-`ck_request_t` identity/lifetime binding; bounded immutable response serialization; response owner retention through WANT retries and the matching fence; release of the exact fence and exactly-once managed ingress `response_drained()`; two-request/two-response wire ordering; HEAD/204/205/304 and close-intent handling; staged TCP close/read-drain; close-without-response 408/413; terminal errors/cancellation/stale identity regressions. Production listener admission remains disabled. Timeout, body, process-memory and public configuration defaults remain unresolved and must not be guessed. No Servlet 6.1 TCK, clean-machine deployment test, fuzz campaign, TSan run or benchmark is claimed.
