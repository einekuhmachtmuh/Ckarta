# Latest Work Report — 2027-01-02

## Slice delivered

Implemented pre-response peer TCP half-close handling in the TLS transport and added two managed TLS/IOCP loopback scenarios. A follow-on design review clarified the ownership and byte-cap work required before the separate post-response staged raw TCP drain can be implemented. Production listener/application integration remains out of scope for this slice.

## Implemented behavior

- A successful zero-byte RECEIVE records transport_eof_pending. In HANDSHAKING, EOF is still forwarded to the TLS BIO immediately so an incomplete handshake fails. Once the transport enters OPEN, TCP EOF remains pending while the pump drains available TLS plaintext into the existing bounded ring.
- ck_net_iocp_tls_transport_read_plaintext() forwards the pending EOF to the TLS BIO only after the ring is empty and the HTTP consumer requests more input. A TLS read without peer close_notify still fails closed; TCP FIN is not relabelled as a TLS alert.
- A complete HTTP message returns MESSAGE_COMPLETE before the next read, allowing the response owner to send the final response after client TCP SD_SEND shutdown. Once Connection: close is committed, ingress closing prevents parsing an already-buffered next request.
- Managed scenario 21 covers a complete close-request, a pipelined second request, TCP half-close, exact final response delivery and no later request exposure. Scenario 22 covers incomplete headers plus TCP FIN, producing TRANSPORT_ERROR / ERROR_INVALID_DATA, no request exposure and no synthetic 408/413.
- The implementation retains the existing TLS transport lock, RECEIVE chain, completion handler, lease and callback/retirement lifetime. No new worker, socket, completion route, lock or public API was added.

## Next staged-drain design findings

- Managed ingress copies its caller-supplied timeout policy by value. Its single protocol consumer already owns absolute GetTickCount64() deadlines and nearest-deadline event waits without holding locks. Reuse this as the candidate wait owner, but add a separate raw-drain progression path after CLOSE_REQUIRED; the HTTP next_event_wait API is terminal and must not parse discarded bytes.
- The HTTP memory budget accounts bytes, not concurrent drains. The process network shutdown coordinator performs terminal abort/teardown, not live drain admission. Use a separate process-wide active-drain budget if simultaneous drains are capped.
- The current connection receive API has no length parameter and always submits its 16 KiB RECEIVE buffer. A strict discard-byte cap requires bounding WSABUF length to the remaining allowance before WSARecv on the existing single RECEIVE chain; checking only completed bytes permits one-buffer overshoot.
- Before coding the raw-drain state, settle immutable drain-policy ranges and configuration owner, active-drain budget capacity and no-capacity fallback, whether ACK polling is retained, and the terminal UNCONFIRMED outcome when a deadline/byte cap ends before ACK. Do not invent defaults or copy NGINX/Tomcat values.

## Canonical documents updated

- HTTP_RESPONSE_STATE.md: records the candidate process/per-connection policy, wait owner, admission and exact receive-length design.
- CONNECTION_OWNERSHIP.md: records the fixed 16 KiB RECEIVE limit and the single-chain requirement for exact byte-cap enforcement.
- THREAD_MODEL.md: clarifies component-level response owner status and the candidate single-consumer deadline/event wait.
- WORK_STATE.md: records successful exact-head CI and the next design/implementation order.
- WORK_LOG.md: appends this ownership and receive-length research.
- LAST_WORK_REPORT.md: refreshed this handoff.
- DOCUMENT_MAP.md: unchanged; canonical ownership/routing did not move.

## Verification

Source/test HEAD 166ce5fba2ff5cb41ef159d3b4662513d999e0b6 passed exact-head GitHub Actions workflow #1594 / ID 53306959096 (https://github.com/einekuhmachtmuh/Ckarta/actions/runs/53306959096). UCRT64/OpenJDK 21 passed Build and test, Release build and cleanup; both new half-close scenario markers were present in the UCRT64 log. CLANG64 ASan/UBSan passed all 25 tests, including both new scenario markers, and emitted CKARTA_CLANG64_ASAN_UBSAN_OK.

Documentation-aligned HEAD 77da6b6ecbeece0708e245d06399c35fc6c9c58a passed exact-head GitHub Actions workflow #1595 / ID 53307330609 (https://github.com/einekuhmachtmuh/Ckarta/actions/runs/53307330609) in both UCRT64 and CLANG64 jobs.

No local MSYS2/UCRT64 or CLANG64 build/test was run. No build/sanitizer log files in the repository were rewritten with hosted output.
