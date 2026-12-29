# Last Work Report — 2026-12-30

## Scope and baseline

Investigated the UCRT64 cancellation test failure on `UCRT64-dev`. Current proposed correction is based on HEAD `c3e296716e7c7a166498b82e8ec118098664acc9`. Read the extensionless `WORKING_RULES`, WORK_PROMPT, DOCUMENT_MAP, WORK_STATE, and relevant Winsock/IOCP source and canonical contracts.

## CI evidence

Run 976, commit `122f709d0b4fc3c6781e3e3afa995639d05dd7f0`:
https://github.com/einekuhmachtmuh/Ckarta/actions/runs/52636987557

Environment verification and PE import closure passed. The loopback cancellation assertion failed, but the run did not log the raw IOCP error.

Run 977, commit `06a247abe7ee011a77f5b567e97347b3266339c6`:
https://github.com/einekuhmachtmuh/Ckarta/actions/runs/52638937326

The pending-receive precondition was satisfied. The IOCP returned raw error 1236 (`ERROR_CONNECTION_ABORTED`), while the assertion only accepted 995 (`ERROR_OPERATION_ABORTED`). Release build and clean were skipped after the test failure.

Run 978, commit `8c94e9e03dcfe81b6bab2fb69ce452ca3c6d5dd1`:
https://github.com/einekuhmachtmuh/Ckarta/actions/runs/52639749157

The new diagnostic did not print its `CK_NET_CANCEL_COMPLETION_STATUS` line. That condition would print if `cancelled_by_close` were false or if raw status were outside 995/1236. Therefore the close-cancellation classification and status whitelist passed, but the test then failed at a stale, separate assertion still requiring `ERROR_OPERATION_ABORTED` alone. Release build and clean were skipped.

## Root cause and corrections

The operation was pending when closesocket was called. The IOCP returned Win32 status 1236, `ERROR_CONNECTION_ABORTED`. Microsoft defines 1236 as “The network connection was aborted by the local system.”（「網路連線已由本機系統中止。」）

The connection result preserves the raw IOCP code in `result.error` and separately sets `cancelled_by_close` only if:
1. the owner successfully closed the socket (the stored SOCKET is `INVALID_SOCKET`); and
2. the failed completion status is `ERROR_OPERATION_ABORTED` (995) or `ERROR_CONNECTION_ABORTED` (1236).

The loopback test checked the classification and bounded status set in its diagnostic condition, but the final assertion remained stale. The current patch replaces that assertion with explicit assertions for `cancelled_by_close` and either evidenced status. Normal receive and successful peer EOF explicitly assert that `cancelled_by_close` is false.

## Official Microsoft documentation

- Microsoft, “closesocket function (winsock2.h)”: https://learn.microsoft.com/en-us/windows/win32/api/winsock2/nf-winsock2-closesocket
- Microsoft, “GetQueuedCompletionStatus function (ioapiset.h)”: https://learn.microsoft.com/en-us/windows/win32/api/ioapiset/nf-ioapiset-getqueuedcompletionstatus
- Microsoft, “System Error Codes (1000-1299)”: https://learn.microsoft.com/windows/win32/debug/system-error-codes--1000-1299-
- Microsoft, “Windows Sockets Error Codes”: https://learn.microsoft.com/en-us/windows/win32/winsock/windows-sockets-error-codes-2
- Microsoft, “WSARecv function (winsock2.h)”: https://learn.microsoft.com/en-us/windows/win32/api/winsock2/nf-winsock2-wsarecv

`closesocket` documents cancellation of pending Winsock operations as `WSA_OPERATION_ABORTED`; `GetQueuedCompletionStatus` documents that failed I/O packets are dequeued with status available through `GetLastError`. The Win32 error table defines 1236 separately as `ERROR_CONNECTION_ABORTED`. Ckarta preserves the observed IOCP value instead of rewriting it.

## Verification status

- The cancellation classification was observed to pass its diagnostic condition in run 978, but the overall test still failed due to the stale final assertion.
- The latest assertion correction is committed but has not yet completed Windows UCRT64 CI.
- This editing environment has no MSYS2 UCRT64 compiler or Windows runtime; no local Windows build/test claim is made.
- PowerShell isolated-PATH runtime probe and independent clean Windows x64 machine validation remain pending.

## Next action

Check the latest UCRT64 workflow. If the corrected test passes, proceed to the rest of the workflow's release and clean gates. Do not claim success until those steps complete.