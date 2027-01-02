# Last work report

## Slice

Implemented the managed single-consumer TLS/HTTP ingress event owner: monotonic phase deadlines, fixed-buffer memory admission, Content-Length/decoded-chunked body ceilings, BODY acknowledgement backpressure, handshake transition notification and response-drained HTTP/1.1 reuse gating. Added nine managed Winsock/TLS loopback scenarios and a pre-handoff memory-budget rejection check.

## Baseline and startup

- Branch: `UCRT64-dev`.
- Task-start HEAD: `e2d2717de1c9f5e40a5830617ee12616d52f63cc`.
- The prior per-owner coordinator unregister/source-test commit `64bc77b980045f267380d1ce8c58a47cfbf9000a` passed exact-head workflow #1508 / ID 53229709526 in UCRT64/OpenJDK 21 and CLANG64 ASan/UBSan.
- Workflow #1509 / ID 53231448881 on task-start HEAD completed successfully; it is a log-update baseline, not verification of this slice.
- Read `WORKING_RULES`, `docs/WORK_PROMPT.txt`, `docs/DOCUMENT_MAP.md`, `docs/WORK_STATE.md`, the connection/event/thread/cancellation/build/security/HTTP/reference/evidence rules and relevant current source/test files. Reviewed pinned NGINX 1.30.4 and Tomcat 11.0.25 timeout/body/keep-alive/terminal paths plus RFC 9112.
- The GitHub integration does not expose a local checkout or local working-tree status. No local cleanliness or local MSYS2 execution is claimed.

## Implementation

- Added managed caller-supplied policy for handshake, header, BODY_TOTAL, BODY_IDLE and keep-alive deadlines plus maximum decoded request-body bytes and explicit BODY_TOTAL/backpressure semantics.
- Added absolute `GetTickCount64()` deadlines, saturating arithmetic and a managed wait loop that drains first, waits only after NEED_INPUT, and preserves WAIT_FAILED Win32 diagnostics.
- Extended the transport manual-reset event with a one-shot handshake-complete signal, ensuring the header deadline begins even when no plaintext follows handshake completion.
- Added early Content-Length 413 and cumulative decoded chunked-body 413 outcomes; BODY spans remain borrowed until acknowledgement.
- Added an Interlocked 128 KiB per-owner reservation for the existing 64 KiB TLS plaintext ring and 64 KiB HTTP staging allocation. The reservation does not account for OpenSSL, connection/OVERLAPPED, metadata, future body buffers or total process RSS.
- Added a response-drained gate. Managed parser advancement is only permitted after the response owner confirms all bytes have drained; Connection: close, caller-denied keep-alive and terminal TLS state refuse reuse.
- Handshake-complete event notification is opt-in for managed ingress; legacy transport consumers preserve plaintext/terminal-only event semantics.
- Added nine scenarios to the existing `iocp-tls-transport` loopback and verified the test diff statically. No new test executable or product entry point was added.

## Documentation

Updated CONNECTION_OWNERSHIP, THREAD_MODEL, EVENT_BACKEND, HTTP_FRAMING_POLICY, SECURITY_BASELINE, CANCELLATION_MODEL, REFERENCE_SOURCES, BUILD_SYSTEM, WORK_STATE and WORK_LOG. DOCUMENT_MAP remains unchanged because the canonical owner and routing structure did not change.

## Verification

- Exact-head workflow #1510 initially passed CLANG64 ASan/UBSan (25 tests) but exposed a legacy TLS event-timing regression in UCRT64 `iocp-network-shutdown`. The handshake-complete notification was therefore scoped to managed ingress via explicit pre-start opt-in.
- Corrective commit: `6e7f49aea1963c818e550bfd593a62bf136ecbc2`.
- Exact-head workflow #1511 / ID 53234232468 completed with overall `success`. UCRT64/OpenJDK 21: environment verification, debug build/test, release build, PE mitigation/import audit and cleanup passed. All nine `CKARTA_IOCP_TLS_HTTP_MANAGED_OWNER_1..9_OK` markers were present, as were the existing network-shutdown compatibility markers.
- CLANG64 ASan/UBSan completed successfully: `CKARTA_CLANG64_ASAN_UBSAN_OK target=x86_64-w64-windows-gnu tests=25`. All nine managed loopbacks and the network-shutdown suite passed.
- The exact source/test tree verified by workflow #1511 was commit `6e7f49aea1963c818e550bfd593a62bf136ecbc2`. A subsequent documentation-only commit records the verification and does not change executable files. These are hosted Windows CI results; no local MSYS2 build/test is claimed.
- No fuzz campaign, TSan, Servlet 6.1 TCK, clean-machine deployment or reproducible benchmark is claimed.
## Remaining work

Production `main()` still does not assemble/start listeners. Response/status serialization (the current 408/413 values are event/status outcomes, not wire responses), request identity/Servlet dispatch, principal mapping, startup rollback, and full process-memory accounting remain open. Timeout durations, body ceiling, BODY_TOTAL/backpressure choice as product configuration and public defaults remain caller-supplied/unapproved. Production listener admission stays blocked; session resumption/tickets remain disabled pending host-bound session identity.
