# Ckarta per-connection IOCP TLS ingress adapter — 2026-12-31

## Branch and baseline

- Branch: `UCRT64-dev`.
- Starting HEAD: `729db6767353fce0c67a9c132c6c1673f7dd198c`.
- Starting HEAD's exact-commit Windows UCRT64 Actions run #1318 passed with matching `head_sha`; this is baseline evidence only.
- Source/test/build/documentation changes in this slice are being committed together; the resulting commit SHA and new Actions run must be recorded after Git updates complete.
- No production `main()`, shared-router, HTTP parser/response, Servlet or Java/JNI behavior was changed.

## Changes

- Added `c/net/ck_iocp_tls_transport.[ch]`, a per-connection ingress adapter. It obtains one registry lease, creates one server TLS session, handles only RECEIVE/SEND completions through the connection owner, verifies generation and receive-buffer bounds, copies encrypted input before releasing results, pumps the bounded BIO pair, and queues plaintext into a fixed 64 KiB ring.
- It pauses new receives when plaintext is full, retains unaccepted ciphertext suffixes, copies outbound TLS records into tracked SEND operations, responds to authenticated peer `close_notify`, and fails closed on raw EOF/TLS/transport errors. Its destroy contract requires terminal state, zero active I/O/results/callbacks, closed socket and external API/event-waiter quiescence. Connection-close errors are retained in diagnostics and socket-closed state is checked under the connection lock.
- Added `tests/net/ck_iocp_tls_transport_test.c` and the `iocp-tls-transport` Debug target. The test creates one Winsock loopback connection, runs a dedicated two-worker callback, performs TLS 1.2 handshake and encrypted data transfer, checks the plaintext queue and close_notify path, then retires all owners.
- Added the requested manual log-reading rule to `docs/WORK_PROMPT.txt`; updated EVENT_BACKEND, CONNECTION_OWNERSHIP, THREAD_MODEL, SECURITY_BASELINE, BUILD_SYSTEM, WORKING_TREE, WORK_STATE, WORK_LOG and REFERENCE_SOURCES. DOCUMENT_MAP ownership did not change.
- The starting `log/compile.log` was inspected and recorded prior successful manual Debug/Release/PE-audit markers. `log/debug.log` was not present in the starting tree.

## Verification

- Static source/document review performed for connection lease, operation/result ownership, adapter callback serialization, bounded queues, WANT_READ/WANT_WRITE, TCP EOF versus TLS close_notify, cancellation, and teardown ordering.
- Pinned Nginx 1.30.4 and Tomcat 11.0.25 TLS pump/read/write/shutdown/stop paths were reviewed; details and non-applicability boundaries are in `docs/REFERENCE_SOURCES.md`.
- **Exact-commit Windows UCRT64 Actions: PENDING.** Do not count run #1318 as verification of this source change.
- **Local MSYS2 UCRT64 test: NOT RUN.** Sanitizer, fuzz, production server/runtime, shared-router integration and HTTP/Servlet integration: NOT RUN.
- Peer trust-chain, peer time/revocation, DNS/IP reference identity, SNI/Host binding and mTLS remain PENDING/BLOCKED. This transport adapter does not authenticate peers.

## Next actions

1. Read the exact-commit UCRT64 Actions run. Require a matching `head_sha`, successful Debug compile/test including `CKARTA_IOCP_TLS_TRANSPORT_LOOPBACK_OK`, Release build, Clean and post-job cleanup. Record the actual first failing command/output and fix before claiming acceptance.
2. Once accepted, wire the transport into a bounded per-connection dispatch abstraction and process-level shutdown ownership without lifting peer-identity gates.
3. Continue peer-certificate trust/revocation/reference-identity/SNI-authority policy before any production secure identity or Servlet secure-transport attribute is published.
