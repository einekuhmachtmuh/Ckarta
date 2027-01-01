# Last work report

## Slice

Preserved the AcceptEx listener route index from each listener-specific dispatcher through connection-registry publication and the downstream queued-lease handoff. Added `ck_net_iocp_connection_consumer_take_next_for_listener()` so the future TLS-aware protocol owner receives the route index with the moved handle/lease, without constructing plain HTTP input or posting raw WSARecv.

This is a prerequisite slice only. The combined TLS-decrypted HTTP request owner, production request dispatch and listener startup remain unimplemented; production `main()` remains fail-closed.

## Baseline and startup

- Executed the applicable MANDATORY STARTUP sequence on `UCRT64-dev`: root `WORKING_RULES`, `docs/WORK_PROMPT.txt`, `DOCUMENT_MAP.md`, `WORK_STATE.md`, live branch/HEAD/tree/relevant branches/open PRs/CI, canonical connection/HTTP/security/error/build/evidence documents, prior compile/sanitizer logs, and affected source/test/build/style contracts.
- Pre-change HEAD: `5d935dfb97e71cfd9ef726ec9f078ce778ab098a`; the recursive Git tree was complete, `UCRT64-dev` was the only matching UCRT64 branch, and there were no open PRs. Baseline workflow #1470 / ID 53143258027 completed successfully on this exact pre-change HEAD: https://github.com/einekuhmachtmuh/Ckarta/actions/runs/53143258027.
- The GitHub connector provides committed repository files and Git operations, not a local working tree or MSYS2 shell. No local UCRT64/CLANG64 execution is claimed.

## Source and test changes

- Added `listener_index` to `ck_net_connection_t`. Each `ck_net_iocp_accept_dispatch_t` can set it only while READY; the value becomes immutable after `start()`. The accept path copies it onto the new connection before registry publication.
- Added `ck_net_iocp_connection_consumer_take_next_for_listener()`, returning the queued handle, moved registry lease and exact AcceptEx route index as one handoff. The legacy `take_next()` is preserved as a compatibility wrapper but discards this metadata; listener-aware TLS owners must use the new API.
- Extended the existing accept-dispatch test to check explicit index assignment and post-start mutation rejection; extended the shared router test to verify indices 0 and 1 survive two listener routes; added a consumer lease-handoff test verifying index 9 is returned with the active lease and that the handoff does not start the plain HTTP/WSARecv path.
- No new source file, test executable or build command was added. The existing UCRT64 and CLANG64 build commands already compile the modified sources and affected test executables; `BUILD_SYSTEM.md` now describes the additional coverage in those existing targets.

## Contract and research decisions

- The route index is server-assigned from the specific AcceptEx dispatcher. It is separate from registry slot/generation and connection generation. It must not be derived from peer-controlled SNI/Host or a socket address. The future TLS-aware owner must range-check it against the exact context-set listener ordering; invalid indices fail closed.
- The new handoff is still a low-level component contract. It does not initialize TLS, HTTP parsing, production admission or request dispatch, and it does not authorize an application principal.
- `CONNECTION_OWNERSHIP.md` now records the next owner design: one TLS/HTTP owner, TLS transport as sole encrypted-socket completion/WSARecv/WSASend owner, explicit bounded decrypted-plaintext staging, body/request borrowed-span lifetime, synchronous authority validation before request exposure, and shutdown waiting for borrowers before TLS/session/lease reclamation.
- Bounded pinned-source review used NGINX 1.30.4 request-line/SNI/virtual-server handling and Tomcat 11.0.25 input-buffer/request-reset paths already indexed in `REFERENCE_SOURCES.md`. No Java/JNI/JVM or HTTP parser semantics were changed. `DOCUMENT_MAP.md` remains unchanged because the existing canonical ownership and task-routing rows still apply.

## Verification

- Exact-head UCRT64 and CLANG64 workflows for this source/test/docs commit are pending; no test success is claimed yet.
- No local UCRT64/CLANG64 build, fuzz campaign, TSan run, Servlet 6.1 TCK run or benchmark is claimed. The checked-in `log/sanitizer.log` is historical baseline evidence, not evidence for this slice.

## Next gates

1. Implement the TLS-aware HTTP request owner using `take_next_for_listener()`; range-check listener provenance against the context set, move the lease into the listener-aware TLS transport, and feed copied decrypted plaintext through bounded staging/FIFO into `ck_http_input_t`. Preserve pipeline leftovers and body spans until explicit acknowledgement; run `ck_http_tls_authority_validate()` before request exposure while the selected TLS session/context-set remains pinned.
2. Extend shutdown ownership so new request admission is closed first, existing request/body borrowers can release or acknowledge spans, and transport/session/lease/registry resources are reclaimed only after all HTTP borrowers and TLS callbacks/I/O have quiesced.
3. Add multi-listener TLS-to-HTTP loopback coverage for fragmented headers/body, Content-Length/chunked framing, pipelining, authority errors, EOF/close_notify/truncated streams and shutdown-with-borrowed-span retry. Keep production listener admission blocked until combined-owner and reverse partial-startup cleanup tests pass.
4. Map authority outcomes through the response owner, then assemble production listener/router/consumer/protocol owners under stage-aware startup/rollback. Keep session resumption/tickets disabled until selected-host identity and verification policy are bound to resumed sessions.
5. Complete remaining production request/Servlet dispatch, certificate principal mapping, OCSP/CRL refresh and key-file ACL/renewal, fuzz/resource-exhaustion tests, Windows concurrency diagnostics, clean-machine deployment, Servlet 6.1 TCK and reproducible UCRT64 benchmarks.
