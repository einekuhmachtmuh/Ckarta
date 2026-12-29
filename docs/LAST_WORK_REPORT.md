# Last Work Report — Winsock IOCP AcceptEx first implementation slice

Date: 2026-12-30
Branch: UCRT64-dev

## Baseline and prior verification

- Re-read WORKING_RULES, WORK_PROMPT, DOCUMENT_MAP, WORK_STATE, and the canonical event, connection, thread, cancellation, completion, error, and build contracts.
- The user reported that all smoke tests requested in the preceding session passed.
- Corrected the socket-cancellation premise against Microsoft Winsock guidance: use closesocket through the socket owner to initiate cancellation; retain operation/buffer storage until completion dequeue. CancelIoEx is not the default Winsock socket-cancellation mechanism.

## Implementation

- Added c/net/ck_iocp_listener.[ch] for Winsock 2.2 startup/cleanup, a dedicated network IOCP, IPv4 listener ownership, AcceptEx function lookup, fresh accept socket creation, stable operation/address storage, generic IOCP completion dequeue, SO_UPDATE_ACCEPT_CONTEXT, accepted socket IOCP association, and explicit close/accounting.
- Listener lock serializes accept submission, listener close, and completion-side context update. If a successful accept is dequeued after listener shutdown has won the lock, it is discarded rather than using a closed listening socket.
- Added tests/net/ck_iocp_listener_test.c for loopback accept success, peer/local address checks after SO_UPDATE_ACCEPT_CONTEXT, a test-only WSARecv completion through the accepted socket's IOCP association, accepted socket close, listener close with a pending accept, completion retirement, and zero-resource runtime destruction.
- Updated scripts/build.sh to compile the module, link Mswsock/Winsock, and run the loopback test in debug mode.
- Updated EVENT_BACKEND, COMPLETION_NOTIFICATION_RESEARCH, CONNECTION_OWNERSHIP, CANCELLATION_MODEL, THREAD_MODEL, BUILD_SYSTEM, WORK_STATE, WORK_LOG, and this handoff.

## Verification

GitHub Actions run 968 (ID 52566699250), on commit 3b5dd275c288c33ce4ac113c331a623d548517b0, completed successfully on Windows UCRT64. It verifies the same source/build/test implementation as run 959, plus the intervening contract documentation/header-comment updates. Run 959 (ID 52566512742) on source commit 6e33bac6a6dade571bc520d7c3e1bff1e2bb1a07 also completed successfully. The verified steps were:
- Verify UCRT64 environment: success.
- Build and test: success, including the new IOCP listener loopback test and accepted-socket WSARecv association probe.
- Release build: success, including static PE import audit.
- Clean generated build: success.

The branch head after run 968 received additional documentation/report-only updates; no C/Java source, test logic, or build-script logic changed after the successful Windows workflow.

## Remaining limits

- The listener module is IPv4-only and is not connected to the main runtime or a production server.
- The runtime's counters track listener sockets and AcceptEx operations only. The test-only WSARecv is explicitly drained before socket close; production WSARecv/WSASend operation tracking is not implemented.
- No production connection owner, IOCP worker pool, HTTP network transport, or JVM/process shutdown integration exists yet.
- PowerShell isolated-PATH runtime probe and separate clean Windows x64 machine test remain pending.

## Next actionable step

Implement the production connection owner and tracked WSARecv/WSASend operation records, including buffer lifetime, partial transfer continuation, per-connection send serialization, closesocket cancellation races, and exact-once retirement. Integrate completed byte spans with the existing HTTP input/output state only after those lifetime tests pass.
