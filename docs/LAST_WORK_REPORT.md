# Latest Work Report — 2027-01-02

## CI failure investigation

Task-start HEAD: `ac2cdb9c85e92c177b88abfa1e7fe8dfa5bb5b92`.

- #1578 / ID `53293609672` failed scenario 20 because terminal ingress `response_drained()` left `request_bound` set after clearing `request_exposed`. The terminal branch now clears both.
- #1579 / ID `53294316132` then exposed the reservation-lifetime assertion at line 2144. The response-owner fixed-buffer reservation correctly remains held until successful owner destroy; the test now checks ingress + response-owner reservation before destroy and ingress-only reservation after destroy.
- Source/test HEAD `f03a5a0c0d818f1f4c7f6dba518c96cacdb613c5` passed #1581 / ID `53294718029` in UCRT64/OpenJDK 21 and CLANG64 ASan/UBSan. Scenario 19 and 20 success markers were present; UCRT64 Debug and Release builds passed.
- Documentation research commits #1582 / #1583 / #1584 passed both Windows profiles. #1584 / ID `53295706548` ran on `b938cbee66f79b622b4304ffb97ff97b42af036d`; both jobs succeeded. The UCRT64 log includes request-sequence exhaustion, response-owner pipeline, Debug and Release build markers; CLANG64 built and ran the native sanitizer tests.
- Intermediate commit `e6061d03345ac88ccf5eba2f213fce376d211692` was detected to use a stale base tree and temporarily omit files from the task-start HEAD. `f03a5a0c0d818f1f4c7f6dba518c96cacdb613c5` restored the complete baseline; comparison from `ac2cdb9` showed only the intended test/document paths. Workflow #1580 on the intermediate commit is not evidence for the restored branch. No force-push was used.

## Implemented connection SEND half-close primitive

Added `ck_net_connection_t.send_shutdown` and `ck_net_connection_shutdown_send()`. The connection owner serializes the transition with the existing runtime submission gate and connection lock, requires `send_active == 0`, closes future SEND admission before calling `shutdown(SD_SEND)`, rejects later SENDs, and keeps RECEIVE available. The connection-handler loopback forces partial WSASend chunks, verifies BUSY through the whole logical send, checks exact response bytes and peer EOF, then sends another inbound payload and verifies RECEIVE still works after local send half-close. This adds no worker, socket, IOCP chain or lock.

The primitive is not yet wired into TLS close/read-drain. The response owner still stops at `CLOSE_REQUIRED`.

## Staged TCP close platform/design gate

Both build scripts use `-D_WIN32_WINNT=0x0602`. The actual UCRT64 and CLANG64 CI setup logs show MinGW-w64 headers package `14.0.0.r861.g1ab7bf398-1`; its pinned `mstcpip.h` gates `SIO_TCP_INFO` and `TCP_INFO_v0` behind `NTDDI_WIN10_RS2`. Direct use is unavailable under the current Windows 8 API target. `GetPerTcpConnectionEStats` is not a suitable default fallback because enabling it requires an Administrators-group caller and IPv4/IPv6 APIs are separate.

The staged-close design, RFC 9112 §§9.6/9.8, RFC 8446 §6.1, Winsock contracts, pinned NGINX 1.30.4/Tomcat 11.0.25 comparisons, security-derived tests and compatibility decision are recorded in `HTTP_RESPONSE_STATE.md`, `CONNECTION_OWNERSHIP.md`, `REFERENCE_SOURCES.md` and `WORK_STATE.md`. No arbitrary drain time/byte defaults were copied or invented.

## Current gates and verification

- Connection SEND half-close source/test HEAD `b5d2c3370a8c6de4c81426a4895ab2eb96c0c751` passed exact-head #1585 / ID `53296572648` in UCRT64 and CLANG64. This follow-up commit changes only the public header contract and documentation; source/test code is unchanged from the verified HEAD.
- TCP ACK evidence: BLOCKED on whether to retain `_WIN32_WINNT=0x0602` or raise to Windows 10 1703+, plus the fallback policy.
- Drain total/idle deadlines, byte cap, concurrent-drain budget and unconfirmed-ACK fallback: BLOCKED on explicit product policy.
- Local MSYS2/UCRT64 build/test: NOT RUN. Hosted CI is not a substitute for the user's local verification.
- `log/compile.log` and `log/sanitizer.log` were read; they contain older hosted output and were not rewritten with current hosted results.
- Production listener admission remains disabled.
