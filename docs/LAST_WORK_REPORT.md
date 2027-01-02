# Latest Work Report — 2027-01-02

## Slice delivered

Refined and persisted the RFC 9112 §9.6 staged TCP close/read-drain design gate. This was a documentation/research slice; no source or test code changed because the close-policy values and timer/admission ownership are still undefined.

## Verified current implementation boundary

- `ck_net_connection_shutdown_send()` owns TCP `SD_SEND` through the existing runtime submission gate and connection lock. It requires no active logical SEND, rejects later SEND submissions and leaves RECEIVE admission available.
- `ck_net_connection_query_tcp_info()` is a synchronous connection-owned `SIO_TCP_INFO` / `TCP_INFO_v0` query. It can be called after `SD_SEND`, serializes with socket close, validates output length, clears output on failure and preserves the Winsock error.
- `ck_net_iocp_tls_transport_graceful_close()` remains a local TLS fast-close: generate `close_notify`, complete the existing local SEND path, then full `closesocket`. It does not half-close TCP and continue read-drain.
- The response owner stops at terminal `CLOSE_REQUIRED`. Do not wire it to the current fast-close API.

## Research refinements recorded

- RFC 9112 §9.6 permits staged close by write-side half-close followed by continued reads until peer close or reasonable TCP acknowledgement evidence. §9.8 concerns TLS closure alerts, a separate layer.
- Microsoft Winsock documents the direct peer-EOF sequence: `shutdown(SD_SEND)`, continue `WSARecv` until zero-byte EOF, then `closesocket`. `SD_RECEIVE` is unsuitable because queued or subsequently arriving data can cause reset.
- A successful `TCP_INFO_v0` snapshot with `BytesInFlight == 0`, after all final response/TLS-alert SENDs have retired and further SENDs are forbidden, remains an optional ACK-branch candidate. It is TCP-layer evidence only and is not proof that the remote application read the response.
- Pinned NGINX 1.30.4 establishes a useful ordering: TLS shutdown first, raw socket receive restored for bounded lingering discard, then write-side shutdown and fixed-buffer drain under absolute and idle deadlines. Tomcat 11.0.25's `maxSwallowSize` is HTTP request-body policy, not a TCP drain cap. NGINX security advisories are test inspiration, not evidence of Ckarta exposure.

## Canonical documents updated

- `HTTP_RESPONSE_STATE.md`: normative/Windows contract, proposed single-owner transition, EOF-vs-ACK conditions, resource-policy gate, upstream findings and regression/implementation order.
- `CONNECTION_OWNERSHIP.md`: clarifies that response/close policy is owned by `HTTP_RESPONSE_STATE.md`, while this document owns connection, receive-buffer, callback and lease retirement.
- `REFERENCE_SOURCES.md`: canonical Microsoft shutdown URL and documented EOF sequence, `TCPSTATE`, more exact NGINX TLS/raw-receive behavior and ACK caveats.
- `WORK_STATE.md`: current state and remaining gates.
- `WORK_LOG.md`: append-only record for this slice.
- `DOCUMENT_MAP.md`: unchanged; no ownership or task-routing change.

## Remaining gates — do not bypass

Before implementing transport drain, decide the canonical owner and validated values/ranges for the absolute total deadline, per-read idle deadline, raw discarded-byte cap, process-wide simultaneous-drain budget, ACK poll interval/timer ownership, and fallback when a limit is reached before ACK confirmation. A strict byte cap also requires limiting the next RECEIVE to remaining allowance or explicitly specifying bounded one-buffer overshoot.

The transport should then switch the existing RECEIVE completion path to raw byte discard after local TLS `close_notify` and TCP `SD_SEND`; no further TLS engine, HTTP parser or Java/Servlet processing may occur. Keep the same IOCP receive chain and retain buffers, callbacks and registry lease through final retirement. Required tests include pipelined bytes, pre-response peer half-close, peer EOF, `BytesInFlight` positive/zero/error, caps/deadlines, drain admission exhaustion, outstanding-RECEIVE cancellation and exactly-once release.

Do not adopt NGINX/Tomcat defaults. Do not connect `CLOSE_REQUIRED` to transport close until this acceptance passes. Production listener admission remains disabled.

## Verification

At task start, exact branch HEAD was `74e72445c6d5401503b0f7d5abd943dc45264c6b`; hosted workflow #1589 / ID `53301188849` succeeded for UCRT64/OpenJDK 21 Debug build/test, Release build and cleanup, and CLANG64 ASan/UBSan (25 test executables). That verifies the task-start HEAD, not the documentation commit produced by this slice.

No local MSYS2/UCRT64 or local CLANG64 build/test was run. `log/compile.log` and `log/sanitizer.log` were read and not rewritten with hosted output. Check the push-triggered workflow for the resulting documentation commit before treating that commit as exact-head CI-verified.
