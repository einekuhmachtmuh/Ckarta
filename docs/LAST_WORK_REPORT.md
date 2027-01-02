# Latest Work Report — 2027-01-02

## CI failure investigation and repair

Task-start branch HEAD: `ac2cdb9c85e92c177b88abfa1e7fe8dfa5bb5b92`.

1. Workflow #1578 / ID `53293609672` compiled both Windows profiles and failed scenario 20 because terminal ingress `response_drained()` cleared `request_exposed` but left `request_bound` set. The terminal branch now retires both flags. This is a production state-machine correction.
2. Workflow #1579 / ID `53294316132` tested that correction and exposed the next test assertion at line 2144. The response-owner reservation correctly remains held while the owner is initialized in `CLOSE_REQUIRED`; the test incorrectly expected the ingress-only baseline before owner destroy. Corrected the assertion to expect ingress + response-owner reservation before destroy and ingress-only after successful destroy. Production memory lifetime was not shortened.
3. Exact source/test HEAD `f03a5a0c0d818f1f4c7f6dba518c96cacdb613c5` passed workflow #1581 / ID `53294718029`:
   - UCRT64 / OpenJDK 21: success, including Debug and Release build markers.
   - CLANG64 / ASan + UBSan: success.
   - Both logs contain `CKARTA_IOCP_TLS_HTTP_REQUEST_SEQUENCE_EXHAUSTION_OK` and `CKARTA_IOCP_TLS_HTTP_RESPONSE_OWNER_PIPELINE_OK`.

During tree construction, intermediate commit `e6061d03345ac88ccf5eba2f213fce376d211692` was found to use a stale base tree and temporarily omit files present in the task-start HEAD. The issue was caught by tree comparison; `f03a5a0c0d818f1f4c7f6dba518c96cacdb613c5` restores the full `ac2cdb9` tree and its net diff from that baseline contains only the intended test and documentation paths. Workflow #1580 ran against the intermediate commit and is not evidence for the restored branch. No force-push was used.

## Staged TCP close/read-drain research

The response owner still stops at `CLOSE_REQUIRED`; it does not invoke the existing TLS fast-close path. Reviewed RFC 9112 §§9.6/9.8, RFC 8446 §6.1, Microsoft Winsock `shutdown(SD_SEND)`, `SIO_TCP_INFO`/`TCP_INFO_v0.BytesInFlight`, `closesocket`, pinned NGINX 1.30.4 and Tomcat 11.0.25 source.

The candidate design is: finish the response fence; generate and send TLS `close_notify` through the existing SEND owner; atomically half-close only the TCP send side after the logical SEND chain retires; continue the single RECEIVE path in discard-only mode; use `TCP_INFO_v0.BytesInFlight` as candidate ACK evidence; then full-close and retire all IOCP operations/results/callbacks. `SD_RECEIVE` is prohibited because Windows documents reset behavior when receive data is queued or arrives later. Peer EOF alone does not prove the response was received.

No staged-close code was written: both build scripts currently target the Windows 8 API surface (`_WIN32_WINNT=0x0602`), while direct `SIO_TCP_INFO` declarations require `NTDDI_WIN10_RS2` / Windows 10 1703+. The product must decide whether to raise the target or preserve it with a separately verified fallback; total/idle drain deadlines, byte cap, concurrent-drain budget and the behavior when ACK remains unconfirmed are also policy decisions. These are recorded in `HTTP_RESPONSE_STATE.md`, `CONNECTION_OWNERSHIP.md`, `REFERENCE_SOURCES.md` and `WORK_STATE.md`; upstream defaults were not copied.

## Current boundaries and verification limits

- The managed TLS request bridge and component response owner remain standalone. Production request registry/token issuance, worker/Servlet dispatch, 204/205/304 wire variants, cancellation/terminal SEND error handling, startup rollback and production listener integration remain open.
- Production listener admission remains disabled until all documented gates pass.
- Exact source/test HEAD `f03a5a0c...` is hosted-CI verified by #1581. The documentation-only research commit created after it requires its own exact-head CI check.
- Local MSYS2/UCRT64 build/test: NOT RUN. GitHub integration cannot inspect or execute the user's local checkout.
- `log/compile.log` and `log/sanitizer.log` were read; they contain older hosted output and were not rewritten with results from this investigation.
