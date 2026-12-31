# Ckarta implementation report — standalone OpenSSL TLS session engine — 2026-12-31

## Branch and starting state

- Branch: `UCRT64-dev`.
- Session starting HEAD: `e91d899af2da6da3b4bf3c358e83891f41c5c69e`.
- The starting HEAD's Windows UCRT64 Actions run #1303 passed; that run predates this TLS implementation and is not evidence for the new source.

## Implementation

- Added `c/tls/ck_tls_engine.[ch]`: a nonblocking OpenSSL server-session engine using one bounded BIO pair per session. It owns no SOCKET and makes no Winsock/IOCP calls.
- Added `tests/tls/ck_tls_engine_test.c` and TEST ONLY certificate/private-key fixtures.
- Added the engine to the product source set and a Debug TLS component regression to `scripts/build.sh`; existing dynamic OpenSSL linkage and app-local DLL staging are reused.
- Updated the TLS security baseline, architecture, build-system, event-backend, working-tree, references, work-state and work-log documents.

## Behavior and explicit limits

- TLS 1.2+; HTTP/1.1 ALPN selected only when offered; unsupported offered ALPN rejected; no ALPN remains accepted.
- Compression, renegotiation, session cache/tickets and early data disabled. Client certificate verification disabled.
- PEM certificate chain and unencrypted PEM key are loaded; key-pair match is checked. This does not validate public trust, certificate dates, SAN/hostname, revocation or production file ACLs. SNI is metadata only and is not bound to HTTP Host/authority.
- Ciphertext feed/pull, plaintext read/write, bounded BIO backpressure, same-buffer retry after WANT_READ/WANT_WRITE and close_notify are implemented. Raw TCP EOF without close_notify fails closed.
- The engine is not connected to IOCP WSARecv/WSASend, the listener, network shutdown coordinator, production `main()`, HTTP dispatch or Servlet security attributes. No production TLS listener exists yet.

## Development verification

Local Linux development checks used a temporary Win32 critical-section shim and host OpenSSL 3.5.x:
- Strict C11/`-Werror` compile and TLS component test passed.
- Release compile check passed.
- AddressSanitizer/UndefinedBehaviorSanitizer test passed.
- Test output covered TLS 1.2/1.3 round-trip, minimum protocol, bounded BIO write backpressure, unsupported ALPN, malformed/truncated input, local close_notify exchange and unexpected transport EOF rejection.

These results are not Windows UCRT64 evidence. The exact-commit Windows UCRT64 Actions run is pending. Do not claim target compiler/API/link compatibility or product acceptance until the workflow for the source commit is read back.

## Next gates

1. Build/test this exact source revision on Windows UCRT64 and resolve any failures.
2. Implement the socket-to-TLS IOCP adapter with overlapped buffer lifetime, WANT_READ/WANT_WRITE progression, cancellation and close ordering.
3. Define default-on listener configuration, certificate validity/trust/hostname policy, SNI/Host identity binding and explicit client-certificate policy.
4. Integrate listener/router/consumer/TLS/network-shutdown into production startup/rollback and Java/JVM termination.
5. Continue HTTP request identity, Servlet routing/security and Servlet 6.1 TCK work.
