# Last Work Report — 2026-12-30

## Scope

Investigated the reported Windows UCRT64 cancellation test failure on `UCRT64-dev`. Read the extensionless `WORKING_RULES` first, then WORK_PROMPT, DOCUMENT_MAP, WORK_STATE and the relevant Winsock/IOCP source and canonical lifecycle documents.

## Root cause

The cancellation test posts an overlapped `WSARecv`, closes the accepted socket through its owner, dequeues the failed operation from IOCP, and checks its status. The receive was confirmed pending before close. The Windows runner returned Win32 status 1236 (`ERROR_CONNECTION_ABORTED`), not only the 995 (`ERROR_OPERATION_ABORTED`) value originally hard-coded in the test.

The first status-diagnostic fix introduced `cancelled_by_close` as a separate lifecycle classification while preserving `result.error`. It is set only when the owner successfully closed the socket and the raw IOCP completion status is 995 or 1236. Run 978 showed that this classification and bounded status check passed, but a separate old assertion still required 995. Run 979 repeated that stale-assertion failure. The final correction removed this inconsistent assertion and explicitly checks both the classification flag and the two evidenced raw status values.

## Commits

- `06a247abe7ee011a77f5b567e97347b3266339c6`: distinguished pending and immediate Winsock submissions; added diagnostic output.
- `8c94e9e03dcfe81b6bab2fb69ce452ca3c6d5dd1`: preserved raw IOCP status and introduced `cancelled_by_close` classification.
- `1ba415f0e34b208f5f877f25902ae8dda5093d54`: fixed the remaining stale final test assertion and updated work-state documentation.

## Final Windows CI evidence

GitHub Actions run 980:
https://github.com/einekuhmachtmuh/Ckarta/actions/runs/52640284210

Commit: `1ba415f0e34b208f5f877f25902ae8dda5093d54`.

All Windows Server 2022 / MSYS2 UCRT64 / Temurin JDK 21.0.13 workflow steps passed:
- Verify UCRT64 environment — success.
- Build and test — success, including the IOCP listener/connection cancellation loopback test.
- Release build — success.
- Clean generated build — success.

Debug and release PE audits each printed `CKARTA_PE_IMPORT_CLOSURE_OK roots=2`; both builds printed `CKARTA_BUILD_OK`.

## Normative sources

- Microsoft, “closesocket function (winsock2.h)”: https://learn.microsoft.com/en-us/windows/win32/api/winsock2/nf-winsock2-closesocket
- Microsoft, “GetQueuedCompletionStatus function (ioapiset.h)”: https://learn.microsoft.com/en-us/windows/win32/api/ioapiset/nf-ioapiset-getqueuedcompletionstatus
- Microsoft, “System Error Codes (1000-1299)”: https://learn.microsoft.com/windows/win32/debug/system-error-codes--1000-1299-
- Microsoft, “Windows Sockets Error Codes”: https://learn.microsoft.com/en-us/windows/win32/winsock/windows-sockets-error-codes-2
- Microsoft, “WSARecv function (winsock2.h)”: https://learn.microsoft.com/en-us/windows/win32/api/winsock2/nf-winsock2-wsarecv

Microsoft documents `WSA_OPERATION_ABORTED` for pending overlapped Winsock operations canceled by closesocket. It also documents that `GetQueuedCompletionStatus` dequeues failed I/O with error details retrievable by `GetLastError`. The Win32 error table defines 1236 as `ERROR_CONNECTION_ABORTED`: “The network connection was aborted by the local system.”（「網路連線已由本機系統中止。」）The implementation preserves this observed IOCP status rather than converting it to 995.

## Remaining verification limits

The cancellation fix and complete `make test`, release build, PE import audit, and build-directory clean passed in Windows UCRT64 CI. This editing environment did not run a separate local UCRT64 build. The PowerShell isolated-PATH runtime probe and independent clean Windows x64 deployment test remain pending; they are not covered by run 980.

## Next work

Expand concurrent close-versus-success coverage, simultaneous receive/send cancellation, peer reset, stale-generation and exact-once retirement tests. Then integrate receive byte spans with HTTP input state and send cursors with HTTP output state before production IOCP worker and JVM/process shutdown integration.