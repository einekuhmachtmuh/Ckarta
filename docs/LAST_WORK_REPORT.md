# Latest Work Report — 2027-01-02

## Slice delivered
Added the connection-owned `SIO_TCP_INFO` query primitive for `UCRT64-dev` and made the platform compatibility decision needed to expose the API through the pinned MinGW-w64 headers.

## Platform decision
- Use Winsock `SIO_TCP_INFO` / `TCP_INFO_v0`; do not add a Windows 8/8.1 compatibility shim.
- Both UCRT64 and CLANG64 compiler profiles define `_WIN32_WINNT=0x0A00` and `NTDDI_VERSION=0x0A000003` (`NTDDI_WIN10_RS2`).
- Runtime minimum: Windows 10 version 1703 (desktop) / Windows Server 2016.
- `GetPerTcpConnectionEStats` remains rejected as the default because enabling it requires an Administrators-group caller and IPv4/IPv6 APIs are separate.

## Implementation
- Added `ck_net_connection_query_tcp_info()` to `c/net/ck_iocp_connection.c` and its public declaration to `c/net/ck_iocp_connection.h`.
- The method passes TCP-info version 0 to synchronous `WSAIoctl(SIO_TCP_INFO)`, returns a complete caller-owned `TCP_INFO_v0`, serializes socket access with `closesocket()` using the existing runtime submission gate and connection lock, clears output on failure, checks returned structure size, and preserves the negative Winsock error.
- It adds no IOCP operation, completion handler, thread, socket or separate lock. It remains callable after `SD_SEND`; it reports TCP-layer state and does not prove that the remote application consumed the response.
- Extended `ck_iocp_connection_handler_test` to query a live accepted TCP socket and verify that querying after owner close fails with cleared output. UCRT64 and CLANG64 logs both contain `CKARTA_IOCP_CONNECTION_TCP_INFO_OK`.

## Repository commits
- Source/test commit: `0b92fd5804be6361242c265f35c0dfd911634fe7`.
- Design/document commit: `f0e673bc00969e01ac58836f7d2d23b3f5843e6c`.
- `DOCUMENT_MAP.md` was not changed because canonical ownership and document routing did not change.

## Hosted CI verification
Exact source/test HEAD `0b92fd5804be6361242c265f35c0dfd911634fe7` passed GitHub Actions workflow [#1587](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/53300573818) on 2027-01-02.
- UCRT64 / Windows OpenJDK 21: environment verification, Debug build/test, Release build, PE mitigation audit, recursive PE import-closure audit and generated-build cleanup all passed.
- CLANG64 / ASan+UBSan: all 25 test executables passed (24 standalone native C tests plus one native JNI integration); the TCP-info regression marker was present.
- UCRT64 log markers include `CKARTA_IOCP_CONNECTION_TCP_INFO_OK`, `CKARTA_BUILD_OK mode=debug`, `CKARTA_BUILD_OK mode=release`, `CKARTA_PE_MITIGATIONS_OK` and `CKARTA_PE_IMPORT_CLOSURE_OK`.
- Local MSYS2/UCRT64 and local CLANG64 builds were not run. Existing `log/compile.log` and `log/sanitizer.log` were not rewritten.

## Remaining gates — do not bypass
This slice does not implement RFC 9112 staged TCP close/read-drain and does not connect response-owner `CLOSE_REQUIRED` to transport closure. The current TLS local-close API remains a fast-close path and does not prove peer TCP acknowledgement.
Before transport integration, the project still needs explicit ownership and values/ranges for total drain deadline, per-read idle deadline, maximum discarded bytes, maximum simultaneous draining connections, and behavior when ACK evidence remains unavailable or `BytesInFlight` remains positive at the deadline.
The transport design must also settle whether post-alert drain reads raw encrypted bytes or uses a TLS-decoded discard sink, while preserving the existing single RECEIVE chain and IOCP retirement lifetimes. Do not copy NGINX/Tomcat defaults or invent product values. `BytesInFlight == 0` remains a candidate TCP acknowledgement condition, not evidence of remote application processing.
Production listener admission remains disabled until response/Servlet dispatch, startup rollback, coordinator ownership and staged close/read-drain acceptance are complete.