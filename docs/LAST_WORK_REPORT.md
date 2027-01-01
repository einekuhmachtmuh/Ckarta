# Last work report

## Slice

Added a standalone HTTP authority-to-TLS-selected-virtual-host validator and integrated it into the existing Winsock/IOCP/TLS loopback regression. The parser's authority source is checked against the successful TLS handshake's selected context-set host and listener. Production listener admission remains disabled, and production dispatch does not yet call the validator.

## Baseline and startup

- Executed the applicable MANDATORY STARTUP sequence on UCRT64-dev: root WORKING_RULES, WORK_PROMPT.txt, DOCUMENT_MAP.md, WORK_STATE.md, live branch/HEAD/tree/branches/open PRs/CI, task-routed canonical owners, compile/sanitizer logs, and relevant source/test/build/evidence/style rules.
- Pre-change HEAD: 3d1bbfceefa1b88d0ce5450d8826eb805c34c191; recursive Git tree was complete; no open PRs. Pre-slice exact-head workflow #1466 / ID 53137778885 passed UCRT64/OpenJDK 21 and CLANG64 ASan/UBSan. The source/test baseline was 619d316b48ac651277de5636ff505293fc7be76c / #1463.
- GitHub connector access exposed committed repository files and Git operations, not a local working tree or MSYS2 installation. No local UCRT64/CLANG64 run is claimed.

## Source and test changes

- Added c/http/ck_http_tls_authority.h/.c. The API verifies context-set ownership and successful handshake selection, reads ck_tls_session_get_virtual_host_index(), selects that host's listener and validates effective_authority synchronously. It does not retain any pointer into HTTP parser/input storage.
- Origin-form and asterisk-form use Host; absolute-form uses request-target authority and requires https on this TLS path; CONNECT returns 501 because Ckarta has no tunnel/proxy implementation. DNS values use the existing ASCII A-label policy, lowercasing and decoding only percent-encoded unreserved bytes. IPv4/IPv6 literals are parsed with InetPtonA and compared as binary address values. An omitted/empty port normalizes to 443; explicit decimal ports are range-checked to 0–65535 and must equal the listener's configured port; port zero cannot match a configured listener.
- Result mapping: malformed authority → 400; TLS scheme/selected-host/listener-port mismatch → 421; CONNECT/IPvFuture → 501; invalid session/context-set state → internal fail-closed; MATCH alone permits routing.
- Extended tests/net/ck_iocp_tls_transport_test.c without adding an executable. The loopback parses and validates the actual decrypted HTTP request before its plaintext buffer expires, then checks origin-form and OPTIONS asterisk-form Host selection, absolute-form Host precedence, DNS case and percent normalization, IPv4/IPv6 equivalence, mismatched authority/port, omitted/empty/leading-zero/zero ports, out-of-range port, non-HTTPS absolute scheme, CONNECT, valid-but-unsupported IPvFuture and foreign context-set ownership.
- Updated scripts/build.sh product/test source lists and scripts/build-clang64-sanitizers.sh test source list. Updated canonical owner/routing/state/build/reference/handoff documents in the same source/docs change.

## Research and contract decisions

- Normative basis: RFC 9112 §§3.2.2–3.2.3, RFC 9110 §§4.2.3, 4.3.1 and 15.5.20, RFC 3986 §§2.3 and 6.2.2.2, and Microsoft's InetPton API documentation. URLs are recorded in docs/REFERENCE_SOURCES.md.
- Pinned upstream review: NGINX 1.30.4 request-line parsing/SNI-to-HTTP virtual-server matching; Tomcat 11.0.25 request-line parsing and Http11Processor.prepareRequest(). Tomcat's absolute-form Host comparison was not copied because it does not match RFC 9112's origin-server authority selection rule.
- The helper is compiled into product sources but is not called by main() or a production HTTP consumer. The loopback establishes component behavior only, not production host authorization or an authenticated application principal. The selected TLS host index remains routing metadata, not user identity.

## Verification

- Exact source/test HEAD 81a537e8648de58b97fd4de171673ab4104ca354 passed exact-head workflow #1468 / ID 53140515276. UCRT64/OpenJDK 21 passed environment verification, Debug build/test, Release build and clean; the log contains CKARTA_HTTP_TLS_AUTHORITY_BINDING_OK, CKARTA_IOCP_TLS_TRANSPORT_VHOST_BINDING_OK and Debug/Release CKARTA_BUILD_OK. CLANG64 passed ASan/UBSan native tests and emitted the HTTP authority/TLS vhost markers plus CKARTA_CLANG64_ASAN_UBSAN_OK target=x86_64-w64-windows-gnu tests=25. This is hosted Windows CI evidence, not a local MSYS2 build.
- No local UCRT64/CLANG64 execution, fuzz campaign, TSan, Servlet 6.1 TCK or benchmark is claimed. The checked-in manual sanitizer log is not treated as evidence for this slice.

## Next gates

1. Implement the missing TLS-aware HTTP request owner described in docs/CONNECTION_OWNERSHIP.md. The existing plain ck_net_iocp_connection_consumer_entry owns raw WSARecv/ck_net_http_input_t and no TLS session; ck_net_iocp_tls_transport independently owns the lease, completion handler, session and decrypted-plaintext ring. Take the lease via ck_net_iocp_connection_consumer_take_next(), move it into the listener-aware TLS transport, and bridge copied plaintext through a bounded staging/FIFO into ck_http_input_t. Preserve body-span acknowledgements and pipelined bytes, invoke ck_http_tls_authority_validate() before routing while the TLS session/context-set is pinned, and extend shutdown ownership to wait for HTTP/parser borrowers before destroying the transport. Do not install a second WSARecv or completion handler. Then map 400/421/501/internal-fail-closed outcomes through the production response owner.
2. Assemble listener, router, consumer, TLS owners and network shutdown under one stage-aware process owner with reverse partial-startup rollback. Keep production listener admission blocked until the real request path and rollback have exact-head tests.
3. Keep session resumption/tickets disabled until selected-host identity and verification policy are bound to resumed sessions.
4. Complete production HTTP/Servlet request identity and response dispatch, certificate-to-principal mapping, OCSP/CRL refresh and operational key policy; then complete fuzz/negative/resource-exhaustion testing, Windows concurrency diagnostics, isolated-PATH/clean-machine deployment, Servlet 6.1 TCK and representative UCRT64 benchmarks.
