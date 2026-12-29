# Last Work Report — 2026-12-30

## Scope and baseline

Investigated the UCRT64 cancellation test failure on `UCRT64-dev`. Base HEAD for the current correction: `06a247abe7ee011a77f5b567e97347b3266339c6`. Read the extensionless `WORKING_RULES`, WORK_PROMPT, DOCUMENT_MAP, WORK_STATE, and the relevant Winsock/IOCP source and canonical contracts.

## Reproducible CI evidence

Run 976, commit `122f709d0b4fc3c6781e3e3afa995639d05dd7f0`:
https://github.com/einekuhmachtmuh/Ckarta/actions/runs/52636987557

- Windows Server 2022, MSYS2 UCRT64, Temurin JDK 21.0.13.
- Environment verification and PE import closure passed.
- The loopback cancellation assertion failed, but that run did not log the actual `io_result.error`.

Run 977, commit `06a247abe7ee011a77f5b567e97347b3266339c6`:
https://github.com/einekuhmachtmuh/Ckarta/actions/runs/52638937326

- Environment verification and PE import closure passed.
- The newly added submission diagnostic did not print `CK_NET_CANCEL_TEST_EXPECTED_PENDING_RECEIVE`; therefore the receive was in fact pending when closesocket was called. The earlier hypothesis that immediate completion was being mistaken for pending was not the actual cause on this runner, though distinguishing these submission cases remains a valid API improvement.
- The IOCP completion diagnostic was:
  `error=1236 bytes=0 peer_eof=0 key=... runtime=... generation=2`.
- The assertion failed because the test expected only `ERROR_OPERATION_ABORTED` (995). The IOCP status was `ERROR_CONNECTION_ABORTED` (1236).
- Release build and clean were skipped because the debug test failed.

## Root cause

The actual observed failure is a status-contract mismatch: the operation was pending; after the connection owner successfully closed its socket, the failed IOCP completion was reported by `GetQueuedCompletionStatus` as Win32 `ERROR_CONNECTION_ABORTED` (1236), while the test only accepted `ERROR_OPERATION_ABORTED` (995).

Do not rewrite the raw status. The new result field `cancelled_by_close` separately classifies the lifecycle outcome only when:
1. the connection's socket is invalid because the owner successfully completed closesocket; and
2. the raw completion status is either `ERROR_OPERATION_ABORTED` (995) or `ERROR_CONNECTION_ABORTED` (1236).

The original `result.error` remains unchanged for diagnostics and higher-level error handling. The test checks both this cancellation classification and the bounded raw status set.

## Changes in the current pending commit

- Added `cancelled_by_close` to `ck_net_io_result_t`.
- Set it in the completion-retirement path only for a successfully closed socket and the two evidenced local-abort statuses.
- Kept the raw IOCP status in `result.error`.
- Updated the loopback cancellation test to assert the classification plus raw status 995 or 1236.
- Updated EVENT_BACKEND, CONNECTION_OWNERSHIP, CANCELLATION_MODEL, BUILD_SYSTEM, WORK_STATE, WORK_LOG and this report.

## Official API evidence

Microsoft Learn:
- “closesocket function (winsock2.h)”: https://learn.microsoft.com/en-us/windows/win32/api/winsock2/nf-winsock2-closesocket
- “GetQueuedCompletionStatus function (ioapiset.h)”: https://learn.microsoft.com/en-us/windows/win32/api/ioapiset/nf-ioapiset-getqueuedcompletionstatus
- “System Error Codes (1000-1299)”: https://learn.microsoft.com/windows/win32/debug/system-error-codes--1000-1299-
- “Windows Sockets Error Codes”: https://learn.microsoft.com/en-us/windows/win32/winsock/windows-sockets-error-codes-2
- “WSARecv function (winsock2.h)”: https://learn.microsoft.com/en-us/windows/win32/api/winsock2/nf-winsock2-wsarecv

The closesocket page describes cancellation of pending Winsock operations as `WSA_OPERATION_ABORTED`. The IOCP page says that a failed I/O completion packet is dequeued with error information retrievable through `GetLastError`. The System Error Codes page defines 1236 as `ERROR_CONNECTION_ABORTED`, “The network connection was aborted by the local system.”（「網路連線已由本機系統中止。」） These are distinct documented layers; the observed CI completion value is retained rather than rewritten.

## Verification status

- Source and test changes have been statically reviewed.
- No MSYS2 UCRT64 compiler or Windows runtime is available in this editing environment.
- The current source/test/documentation patch has not yet run in Windows CI. Do not mark it verified until its workflow passes.
- PowerShell isolated-PATH runtime probe and independent clean Windows x64 machine validation remain pending.

## Next action

Inspect the Windows UCRT64 workflow for the current patch. If the test still fails, use the raw completion code and `cancelled_by_close` value to inspect whether closesocket succeeded and whether the completion was correctly tied to this connection owner. Do not broaden accepted statuses beyond the two documented/observed codes without new evidence.
