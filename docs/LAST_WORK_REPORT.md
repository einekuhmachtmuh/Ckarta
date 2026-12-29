# Last Work Report — 2026-12-30

## Scope and baseline

Investigated the user-reported UCRT64 build/test failure on branch `UCRT64-dev`. Live base HEAD: `122f709d0b4fc3c6781e3e3afa995639d05dd7f0`. Root `WORKING_RULES`, session prompt, document map and work state were read first. Specialist review covered the Winsock listener/connection source, loopback test, event/connection/cancellation contracts, error handling, naming rules, and the live Windows workflow.

## Failure evidence

GitHub Actions run 976:
https://github.com/einekuhmachtmuh/Ckarta/actions/runs/52636987557

- Runner: Windows Server 2022; MSYS2 UCRT64; Temurin OpenJDK 21.0.13.
- UCRT64 environment verification succeeded.
- PE import audit succeeded: `CKARTA_PE_IMPORT_CLOSURE_OK roots=2`.
- Debug native/Java test stage then failed in `iocp-listener.exe` at the pending WSARecv cancellation assertion in `tests/net/ck_iocp_listener_test.c`.
- Release build and clean were skipped because `make test` failed.
- The job log did not include the actual `io_result.error`. The status observed by the failed assertion is therefore UNKNOWN; do not infer a specific Windows error code from that log.

## Root-cause analysis and correction

Official Winsock contracts distinguish two successful overlapped submission cases: WSARecv/WSASend can return zero when the operation completed immediately, or return SOCKET_ERROR with WSA_IO_PENDING when the operation remains pending. The original connection API returned zero for both cases. The cancellation test then called closesocket without proving that the receive was still pending. An already-completed successful receive cannot be retroactively converted into an aborted completion by a later socket close.

Changed the connection submit result contract:
- `CK_NET_SUBMISSION_PENDING = 0`: Winsock returned WSA_IO_PENDING; a later completion must be dequeued.
- `CK_NET_SUBMISSION_COMPLETED_IMMEDIATELY = 1`: Winsock returned zero; the completion indication is already due and the operation must still be retained/dequeued under the configured IOCP mode.
- Negative result: synchronous submission failure; no completion packet will arrive, so counters are rolled back and the operation is freed locally.

Applied the same distinction to receive, send, and partial-send continuation. Corrected operation cleanup to run only for negative synchronous failures, not positive immediate-success returns.

The cancellation test now requires an explicit pending receive before closesocket. If the completion still differs from ERROR_OPERATION_ABORTED, it prints the raw error, byte count, EOF flag, completion key, runtime address and generation before failing. This keeps the test strict while making the next failure diagnosable.

## Normative evidence

Microsoft Learn:
- `WSARecv function (winsock2.h)`: https://learn.microsoft.com/en-us/windows/win32/api/winsock2/nf-winsock2-wsarecv
- `closesocket function (winsock2.h)`: https://learn.microsoft.com/en-us/windows/win32/api/winsock2/nf-winsock2-closesocket
- `Overlapped I/O and Event Objects`: https://learn.microsoft.com/en-us/windows/win32/winsock/overlapped-i-o-and-event-objects-2
- `I/O Completion Ports`: https://learn.microsoft.com/en-us/windows/win32/fileio/i-o-completion-ports

The closesocket documentation states that pending overlapped send/receive operations are canceled and fail with WSA_OPERATION_ABORTED, and that their referenced OVERLAPPED resources must remain alive until completion. The WSARecv documentation states that zero is immediate completion and WSA_IO_PENDING is a successfully initiated operation whose completion is indicated later.

## Verification status

- Static source/diff review performed for submission result handling, rollback, send partial continuation and cancellation-test precondition.
- No MSYS2 UCRT64 compiler, Windows loader, or Windows runtime is available in this editing environment; no local Windows build/test claim is made.
- The updated source/test/doc commit's Windows workflow is PENDING at handoff. Do not mark this fix verified until its UCRT64 run passes.
- PowerShell isolated-PATH runtime verification and independent clean Windows x64 deployment remain separate pending gates.

## Next actionable step

Inspect the new commit's Windows UCRT64 workflow. If cancellation still fails, use the newly emitted `CK_NET_CANCEL_COMPLETION_STATUS` or `CK_NET_CANCEL_TEST_EXPECTED_PENDING_RECEIVE` diagnostic to determine whether submission was immediate or pending and what exact completion status was dequeued. Do not widen the accepted cancellation status without evidence and an explicit lifecycle justification.
