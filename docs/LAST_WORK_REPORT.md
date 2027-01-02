# Latest Work Report — 2027-01-02

## Slice delivered

Completed a focused pre-response TCP half-close investigation and persisted the additional implementation gate. This is a research/documentation slice; no C source or test code changed because current TLS EOF handling does not establish the required HTTP response behavior after client TCP half-close.

## Verified current implementation boundary

- `ck_net_connection_shutdown_send()` owns TCP `SD_SEND` through the existing runtime submission gate and connection lock. It requires the logical SEND chain to be idle, rejects later SENDs and leaves RECEIVE available.
- `ck_net_connection_query_tcp_info()` provides a synchronous, connection-owned `SIO_TCP_INFO` / `TCP_INFO_v0` query. It serializes with socket close and clears the output on failure.
- `ck_net_iocp_tls_transport_graceful_close()` remains a TLS fast-close: it generates `close_notify`, completes its local SEND path, then fully closes the SOCKET. There is no staged raw TCP read-drain state.
- Response-owner `CLOSE_REQUIRED` remains terminal and disconnected from both the fast-close and any staged drain.
- **Additional pre-response gap:** the TLS RECEIVE callback records a zero-byte RECEIVE as `transport_eof_pending`; the transport pump forwards it to `ck_tls_session_notify_transport_eof()`, which calls `BIO_shutdown_wr()`. The existing TLS-engine test `unexpected_transport_eof_rejected()` expects a later `SSL_read_ex()` to fail with `CK_TLS_ERROR` when no TLS `close_notify` was received. No current regression proves that a complete HTTP request can still receive its final response after the client TCP send-side half-close.

## Research and design consequence

RFC 9112 §9.3.2 says client TCP half-close does not imply that the client no longer wants the response; TLS `close_notify` is a separate TLS-layer event. Before implementing post-response drain, Ckarta must define how already-buffered TLS plaintext is preserved, how TCP EOF is distinguished from TLS closure, and how incomplete HTTP framing fails closed. Do not ignore TLS truncation or synthesize a TLS close alert from TCP FIN.

Required pre-response tests are: (1) complete TLS/HTTP request then peer TCP half-close, with exact final response; (2) incomplete headers/body then TCP EOF, with no request exposure or synthetic 408/413; and (3) pipelined bytes plus EOF, with the current response preserved but no later request exposed after close intent.

The separate staged-close policy is still unresolved: total and idle deadlines, maximum discarded bytes, concurrent-drain admission, ACK-poll owner/interval if the ACK branch is retained, and the unconfirmed-ACK exhaustion outcome. A strict byte cap also requires receive-length control or a documented one-buffer overshoot. Do not adopt NGINX/Tomcat defaults.

## Canonical documents updated

- `HTTP_RESPONSE_STATE.md`: added pre-response TCP EOF gate and required regression matrix before the staged-close transition.
- `CONNECTION_OWNERSHIP.md`: linked the EOF behavior gate to the existing RECEIVE result, callback, connection lease and retirement ownership.
- `REFERENCE_SOURCES.md`: recorded RFC 9112 §9.3.2 and the exact Ckarta EOF code/test evidence.
- `WORK_STATE.md`: marked the prerequisite BLOCKED and reordered the next implementation steps.
- `WORK_LOG.md`: appended this investigation.
- `DOCUMENT_MAP.md`: unchanged; canonical ownership and task routing did not move.

## Verification and limitations

At task start, branch `UCRT64-dev` was at `0351f8867e34b2273eae1f0657d9e3e2a67b4b51`; its exact-head push workflow #1590 / ID `53304351591` completed successfully. This verifies the task-start HEAD only, not the documentation commit created in this slice. The new commit's exact-head workflow must be checked before claiming its CI gate passed.

No local MSYS2/UCRT64 or local CLANG64 build/test was run. `log/compile.log` and `log/sanitizer.log` were read but not rewritten with hosted output.
