# Last work report

## Slice

Implemented a standalone per-connection TLS-decrypted HTTP/1.1 ingress owner. It consumes listener provenance with the queued connection lease, owns bounded plaintext staging and `ck_http_input_t`, validates the parsed request authority against the TLS-selected host before exposing request headers, and keeps body/request storage alive until explicit acknowledgement/release.

This is a component-level owner only. It is not registered with the process-level network shutdown coordinator, is not wired to production `main()`, and does not serialize HTTP error responses or dispatch Servlet requests. Production listener admission remains fail-closed.

## Baseline and startup

- Completed the applicable `WORKING_RULES` MANDATORY STARTUP sequence: root rules, `docs/WORK_PROMPT.txt`, `DOCUMENT_MAP.md`, `WORK_STATE.md`, live `UCRT64-dev` HEAD/tree/branches/open PRs/CI, routed canonical owners, relevant source/test/build files, prior compile/sanitizer logs, and Markdown/naming rules.
- Pre-change HEAD: `6c09dbaa603a9b168e74601c01fe1765979212ae`; parent: `6b5783a2df129cc9112d1f18209d0cfea0b130a6`. The recursive tree was complete, the branch was unprotected, and no open PR existed. Workflow #1474 / ID 53149328649 was `in_progress` at inspection time and is not verification for this slice.
- The GitHub connector provides committed repository files and Git operations, not a local working tree or MSYS2 shell. No local UCRT64/CLANG64 build or test is claimed.

## Source and test changes

- Added `c/net/ck_iocp_tls_http_ingress.h` and `.c`. Initialization consumes `ck_net_iocp_connection_consumer_take_next_for_listener()`, checks listener index against the TLS context-set listener order, initializes the listener-aware TLS transport with the moved lease, and preserves a retryable rollback owner after post-handoff initialization failure.
- Added a fixed 64 KiB staging bridge. It copies TLS plaintext into owner-controlled storage, uses `ck_http_input_feed()` consumed counts to preserve unconsumed bytes, keeps BODY spans stable until `ack_body()`, includes chunked framing progress in the ack compaction, and retains pipelined bytes across `next_request()`.
- The owner calls `ck_http_tls_authority_validate()` after headers are parsed and before it emits `REQUEST_HEADERS`. A mismatched authority produces 421 without exposing a request pointer; malformed/unsupported authority maps to adapter outcomes 400/501, and invalid session state is an internal fail-closed event.
- On TLS `close_notify`, after plaintext is drained, the owner calls `ck_http_input_eof()`; idle empty input is peer EOF and incomplete HTTP input is 400. Abrupt TCP EOF remains a TLS transport error.
- Shutdown is serialized and retryable. It refuses reclamation while a body or request span is borrowed; after the caller acknowledges/releases those spans, it drains/destroys the TLS transport while workers remain live, releases the lease, retires the registry handle, destroys/frees the connection, and releases staging.
- Reworked `tests/net/ck_iocp_tls_transport_test.c` to obtain its TLS transport through the new owner. The loopback retains TLS 1.2 localhost SNI and TLS 1.3 no-SNI IPv4/IPv6 plus wildcard-vhost cases, and adds fragmented headers/body, Content-Length and chunked body with trailers whose data-terminating CR/LF is split across TLS plaintext deliveries, three pipelined requests, 421 reject-before-exposure, incomplete-header close_notify → 400, and shutdown while a BODY/request borrow remains active. The test explicitly drives the chunk decoder with a lone data-terminating CR, requires NEED_INPUT without losing that byte, then supplies LF and the trailers; marker `CKARTA_IOCP_TLS_HTTP_CHUNK_CRLF_SPLIT_OK` records the case.
- Added the implementation to `scripts/build.sh`'s product source set and to the existing `iocp-tls-transport` compile target in `scripts/build.sh` and `scripts/build-clang64-sanitizers.sh`. No test executable was added; the sanitizer executable count stays 25.

## Contract and research decisions

- `ck_net_iocp_tls_http_ingress_t` is a single-consumer owner. The context set and consumer are borrowed. Request/body pointers are borrowed until `next_request()`/shutdown release and `ack_body()`, respectively. Calls must be externally serialized; event waiters and API entrants must be excluded before final reclamation.
- The TLS transport remains the only socket I/O and completion-handler owner. The new owner does not attach the plain-socket HTTP adapter, post another WSARecv, or claim ownership in `ck_net_iocp_network_shutdown_t`.
- The existing process-level shutdown coordinator still tracks TLS transports only. Before production use, it must gain protocol-owner registration or equivalent coordination so HTTP borrowers quiesce before TLS/session/lease/connection reclamation.
- Bounded upstream review used pinned NGINX 1.30.4 request-line/header and request-body filter/pipelined-header paths, and Tomcat 11.0.25 `Http11InputBuffer` incremental fill/parse/endRequest/available paths. Only byte-buffer lifetime and pipeline preservation principles were adopted; no upstream source was copied. No Java/JNI/JVM path changed, so OpenJDK review was unnecessary for this slice.
- Updated `CONNECTION_OWNERSHIP.md`, `HTTP_FRAMING_POLICY.md`, `SECURITY_BASELINE.md`, `ERROR_STATE_MATRIX.md`, `THREAD_MODEL.md`, `BUILD_SYSTEM.md`, `REFERENCE_SOURCES.md`, `WORK_STATE.md` and `WORK_LOG.md`. `DOCUMENT_MAP.md` remains unchanged because its existing canonical owners and routing rows remain correct.

## Verification

- Source/static review and documentation cross-read completed before commit. The seven header declarations match their C definitions; source/header/test delimiters balance; authority validation precedes request exposure; body acknowledgement controls staging compaction; shutdown refuses outstanding borrows; and both build scripts reference the new source in the intended existing targets. These are static checks, not compilation or runtime-test results.
- Initial exact-head workflow #1475 for commit `cafb38a2520dd33e910a404e08397a8ede27821b` failed both CLANG64 and UCRT64 at line 699 because the second chunk-tail `strstr()` C literal was double-escaped. This was a test assertion failure, not an ASan/UBSan finding or build error. Follow-up HEAD `5da7ae3a8b5756197b8e983d4b6333c01a05ee15` corrected the literal and passed exact-head workflow [#1476 / ID 53152760122](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/53152760122): the UCRT64/OpenJDK 21 job passed environment verification, Debug build/test, Release build, clean and post-job cleanup; the CLANG64 ASan/UBSan job passed all 25 test executables and emitted `CKARTA_CLANG64_ASAN_UBSAN_OK target=x86_64-w64-windows-gnu tests=25`. The new TLS/HTTP loopback emitted the chunk-CRLF-split, authority-rejection, fragmented-body, incomplete close_notify and borrowed-shutdown markers. This is hosted exact-head Windows CI; no local MSYS2 execution is claimed.
- No local UCRT64/CLANG64 build, fuzz campaign, TSan run, Servlet 6.1 TCK run or benchmark is claimed. Checked-in compile/sanitizer logs are prior manual artifacts, not evidence for this new slice.

## Next gates

1. Register the combined TLS/HTTP owner with the process-level shutdown coordinator (or an equivalent protocol-owner table), close protocol admission first, drain request/body borrowers, then drain TLS I/O/callbacks while workers remain live before registry retirement.
2. Define the production event/wakeup loop that serially drives each TLS/HTTP owner's event API and routes only authority-matched requests.
3. Add production response/error mapping, request identity propagation, Servlet routing/security integration, and stage-aware listener/router/consumer startup with reverse partial-failure rollback. Keep production listener admission disabled until these exact-head tests pass.
4. Complete fuzz/negative/resource-exhaustion testing, an appropriate Windows concurrency-diagnostic strategy, clean-machine deployment, Servlet 6.1 TCK and reproducible UCRT64 benchmarks.


## Additional production policy gates

The TLS/HTTP owner does not implement per-connection deadlines or aggregate request-body quotas. Production integration must own TLS handshake, request-header, body-progress/idle and keep-alive deadlines; enforce declared Content-Length and cumulative decoded chunked-body limits plus per-request/global resource budgets; stop BODY acknowledgements under downstream backpressure; and honor HTTP version and Connection: close/keep-alive policy before calling next_request(). The 64 KiB staging buffer only bounds transient plaintext staging. Pinned NGINX/Tomcat timeout paths are recorded in REFERENCE_SOURCES.md.
