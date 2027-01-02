# Latest Work Report — 2027-01-02

## Slice delivered

Implemented pre-response peer TCP half-close handling in the TLS transport and added two managed TLS/IOCP loopback scenarios. This is a component-level transport/HTTP ingress change. It does not implement the distinct post-response raw TCP discard/read-drain or production listener integration.

## Behavior and code boundary

- A successful zero-byte RECEIVE records transport_eof_pending. In HANDSHAKING, EOF is still forwarded to the TLS BIO immediately so an incomplete handshake fails. Once the transport enters OPEN, TCP EOF remains pending while the pump drains available TLS plaintext into the existing bounded ring.
- ck_net_iocp_tls_transport_read_plaintext() forwards the pending EOF to the TLS BIO only after the ring is empty and the HTTP consumer requests more input. A TLS read without peer close_notify still fails closed; TCP FIN is not relabelled as a TLS alert.
- A complete HTTP message returns MESSAGE_COMPLETE before the next read. The response owner can therefore send its final response after client TCP SD_SEND shutdown. After Connection: close is committed by response drain, ingress closing prevents parsing an already-buffered next request.
- Managed scenario 21 covers a complete close-request, a pipelined second request, TCP half-close, exact final response delivery and no later request exposure. Scenario 22 covers incomplete headers plus TCP FIN, producing TRANSPORT_ERROR / ERROR_INVALID_DATA, no request exposure and no synthetic 408/413. The TLS-engine unexpected-transport-EOF regression remains in place.
- The implementation retains the existing TLS transport lock, RECEIVE chain, completion handler, lease and callback/retirement lifetime. No new worker, socket, completion route, lock or public API is added.

## Still open

The TLS transport graceful_close remains a TLS local fast-close followed by full socket close. Response-owner CLOSE_REQUIRED is still terminal and disconnected from fast-close. Before staged read-drain can be wired, still decide and implement absolute and idle deadlines, maximum discarded bytes, process-wide concurrent-drain budget, optional ACK polling owner/interval, unconfirmed-ACK exhaustion behavior and IOCP cancellation/retirement. A hard byte cap must bound the next RECEIVE length or define an explicit one-buffer overshoot. Do not copy NGINX/Tomcat defaults. Production listener admission remains disabled.

The new integration coverage exercises incomplete headers, not a separate incomplete-body half-close test. That remains a useful extension; existing incomplete framing and TLS truncation behavior remain fail-closed.

## Canonical documents updated

- HTTP_RESPONSE_STATE.md: records the implemented TCP EOF / TLS close_notify distinction and scenarios 21/22.
- CONNECTION_OWNERSHIP.md: records the unchanged receive/callback/lease lifetime and the consumer-triggered EOF transition.
- WORK_STATE.md: updates the current implementation state and next staged-drain work order.
- REFERENCE_SOURCES.md: records RFC 9112 §9.3.2 and the exact implementation/test evidence.
- WORK_LOG.md: appends this implementation slice.
- DOCUMENT_MAP.md: unchanged; no canonical owner or task route moved.

## Verification and limitations

Source/test commit 166ce5fba2ff5cb41ef159d3b4662513d999e0b6 triggered exact-head workflow #1594 / ID 53306959096 (https://github.com/einekuhmachtmuh/Ckarta/actions/runs/53306959096). It was still in progress when this report was authored; do not treat it as passed. The prior documentation-only HEAD d9eb9b158be47a60e5c5c9ec641ae3f76df53514 passed workflow #1593 / ID 53306251690. The final documentation-aligned HEAD will be verified separately.

No local MSYS2/UCRT64 or local CLANG64 build/test was run. log/compile.log and log/sanitizer.log were not rewritten with hosted output.
