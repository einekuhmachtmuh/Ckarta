# Ckarta implementation report — 2026-12-30

## Baseline

- Branch: `UCRT64-dev`.
- Base HEAD: `75b44d2db0bf445f92f293d619f32678373bd8da`.
- Previous commit `75b44d2db0bf445f92f293d619f32678373bd8da` failed exact Windows UCRT64 Actions run #1255; see the failure analysis below.
- Product remains a Windows x64 / MSYS2 UCRT64 JNI/software-completion smoke target with standalone IPv4 IOCP listener, connection owner, worker pool and HTTP adapters. Production listener/worker dispatch is not wired into `main()`.

## Failure investigation

- Exact run: [Windows UCRT64 Actions #1255](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/52751911308), tested HEAD `75b44d2db0bf445f92f293d619f32678373bd8da`.
- Environment verification, Debug compilation, PE mitigation/import audits, OpenSSL app-local load and all tests before the HTTP egress bridge passed.
- The test failed at `completion.bytes_transferred < expected_length`. The first real overlapped WSASend completed the full submitted 60,000-byte logical response; the test's expectation that small `SO_SNDBUF`/`SO_RCVBUF` values would force a short completion was invalid.
- Microsoft documents `SO_SNDBUF` as reserved per-socket send-buffer space, unrelated to the TCP send window. It does not promise a cap on a particular overlapped WSASend's completion count. See the official API sources below.
- Because the assertion stopped the test, HTTP output request-identity markers, Release build and Clean did not execute in run #1255. Do not count that run as passing.

## Corrective implementation

- Added a `CKARTA_TEST_BUILD`-only per-connection `test_max_send_chunk_size` field and `ck_net_connection_test_set_max_send_chunk_size()`. Both disappear from the product build and production connection layout. The setter uses the existing connection lock and rejects changes while a send chain is active.
- The HTTP egress loopback configures a 4 KiB maximum WSABUF for each real WSASend call. The 60,000-byte logical response must therefore advance over multiple genuine Winsock/IOCP completions; no socket-buffer tuning or provider scheduling assumption is involved.
- The test requires each completion count to be no greater than the submitted chunk, requires at least the mathematical minimum number of continuation completions, validates the final wire bytes and retains all request identity mismatch/result-release checks.
- Tightened `ck_net_connection_retire()` to reject any completion count greater than the exact `WSABUF.len` submitted for that operation, rather than only checking against the logical message remainder.
- The deterministic test does not simulate a provider returning fewer bytes than requested within one individual WSASend call. Application-level queue backpressure remains a separate pending feature.

## Official API references

- Microsoft Learn, “WSASend function (winsock2.h)”: https://learn.microsoft.com/en-us/windows/win32/api/winsock2/nf-winsock2-wsasend
- Microsoft Learn, “getsockopt function (winsock2.h)”: https://learn.microsoft.com/en-us/windows/win32/api/winsock2/nf-winsock2-getsockopt
- Accessed 2026-12-30.

## Verification

- Exact UCRT64 run #1255 / ID `52751911308` was inspected and its failed assertion traced to the test's invalid assumption that small `SO_SNDBUF`/`SO_RCVBUF` values guarantee a short overlapped WSASend completion.
- Corrective source/test commit `4d1681e49a076f7cffe52de5df46c77bdc6a095a` passed exact-commit Windows UCRT64 Actions run #1256 / ID `52754969873`. Environment verification, Debug `make test`, Release build, Clean and post-job cleanup all succeeded.
- The log contains `CKARTA_HTTP_INPUT_CONNECTION_IDENTITY_OK`, `CKARTA_HTTP_OUTPUT_CONNECTION_IDENTITY_OK`, `CKARTA_HTTP_OUTPUT_REQUEST_IDENTITY_OK` and `CKARTA_HTTP_OUTPUT_SEND_CONTINUATION_OK` once each; Debug/Release build markers and PE mitigation/import audits passed.
- No local MSYS2 UCRT64 compiler, Windows Winsock runtime or Windows JDK execution is available in this editing environment; verification evidence is from the exact-commit Windows runner.

## Next work

- Verify the deterministic continuation regression and full Debug → Release → Clean workflow on its exact commit; record the actual markers and run.
- Continue the generation-protected production connection/request registry and accept → worker → receive → HTTP parse integration. Preserve the existing TLS, response-facade, status-mapping and global network-drain gates.
