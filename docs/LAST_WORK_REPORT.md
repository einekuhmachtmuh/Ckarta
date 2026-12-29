# Last Work Report — 2026-12-30

## Scope and baseline

Continued the UCRT64-dev network implementation after the standalone IPv4 AcceptEx slice. Read the repository entry rules and mandatory startup documents first. Live baseline before edits: branch `UCRT64-dev`, HEAD `02fd64401984bb244e3348e4f2e07f3b45bbdb74`; no open pull requests. Workflow run 975 for that baseline succeeded across environment verification, debug build/tests, release build/PE audit, and clean.

## Implemented

- Added `c/net/ck_iocp_connection.[ch]`: accepted-socket owner, one outstanding WSARecv, one serialized WSASend chain, bounded owned buffers, operation-kind routing, connection generation, operation counters, and explicit result references.
- Send payloads are copied into operation-owned storage (maximum 1 MiB); partial WSASend completion advances the cursor and resubmits the remainder only after the prior completion has been dequeued.
- Receive operations use a 16 KiB owned buffer and expose only the completed byte span. Successful zero-byte receive is reported as peer EOF.
- closesocket is serialized with socket submission. The connection and runtime remain non-destroyable until pending operations retire and returned I/O results are released.
- Updated listener IOCP completion keys to use the stable runtime pointer, avoiding a dangling listener-address completion key for accepted connections that outlive the listener.
- Extended `tests/net/ck_iocp_listener_test.c` to cover the connection owner, receive data, a 256 KiB send transfer, peer EOF, pending-receive close cancellation, operation/result lifetime guards, and pending AcceptEx shutdown.
- Updated `scripts/build.sh` and the owning documentation.

## Evidence and limits

- Microsoft Learn WSARecv and WSASend documentation specifies NULL for the byte-count output parameter when a non-NULL OVERLAPPED is supplied; both submission paths follow that contract.
- Microsoft Learn documents WSA_IO_PENDING as an initiated overlapped operation, synchronous errors other than WSA_IO_PENDING as failures without completion packets, and the requirement to preserve buffers/OVERLAPPED until completion. closesocket initiates cancellation but does not wait for completion.
- The large-transfer test exercises the send path, but does not guarantee that every OS/network run divides the send into multiple completion packets. Partial-send resubmission is implemented; deterministic execution of that branch remains a test improvement.
- The new commit's Windows UCRT64 workflow has not yet been observed. Run 975 succeeded only on the previous HEAD, so it is not evidence for this code.
- User reports local smoke tests passed on the preceding baseline. No claim is made that the new connection-owner test passed on the user's machine.
- No production IOCP worker pool, production listener dispatch, HTTP input/output integration, network global drain, or JVM/process shutdown integration is implemented.

## Next actionable step

Inspect the new commit's Windows UCRT64 Actions result and fix any compile/test failure. After it passes, expand cancellation/concurrency coverage (especially close-versus-success races, simultaneous receive/send and stale generations), then connect receive spans to the existing HTTP parser/input state and send completion to the response output cursor. Production workers and process/JVM shutdown drain follow that integration.
