# Ckarta HTTP/1.1 Framing Policy

## 1. Purpose and normative source

This document owns Ckarta's HTTP/1.1 request framing and parser semantics. RFC 9112 is normative:

https://www.rfc-editor.org/rfc/rfc9112.html

All frontend, Servlet dispatch and future proxy/forwarding paths must consume the same normalized framing result. Ambiguous or invalid framing is rejected before application dispatch.

## 2. Parser boundary

Parser input is pointer + length. Output includes method, target, version, normalized headers, Content-Length semantics, Transfer-Encoding semantics, body framing state, consumed byte count and parse result.

Current transport-independent source:
- `c/http/ck_http_parser.[ch]`
- `c/http/ck_http_chunked.[ch]`
- `c/http/ck_http_input.[ch]`
- `c/http/ck_http_request_body.[ch]`

These components do not own SOCKET, OVERLAPPED, IOCP or a network reader. The standalone transport adapter `c/net/ck_iocp_http_input.[ch]` is a separate boundary: it accepts retired RECEIVE results and copies bytes into bounded adapter-owned storage before releasing the network result. Future production Winsock receive dispatch must feed bounded spans into these interfaces without reintroducing POSIX descriptor/readiness APIs.

## 3. Request line, Host and fields

- Request-line separators are exactly one SP. Method and HTTP-version syntax are checked. Only HTTP/1.1 request lines are supported: a request line without an explicit HTTP-version token (HTTP/0.9 form) is rejected before canonical request dispatch; this implementation does not attempt legacy HTTP/0.9 method handling. Request-target bytes are restricted to ASCII URI characters; controls, SP, DEL, obs-text, raw backslash, fragment markers and malformed percent escapes are rejected. The parser also enforces the basic request-target form/method association: origin-form starts with `/`; absolute-form has a URI scheme; authority-form is limited to CONNECT and requires a valid host plus non-empty decimal port in the Winsock 16-bit range (0–65535); `*` is limited to OPTIONS. Raw square brackets are rejected in origin-form. Targets over the configured 8192-octet limit receive a distinct URI-too-long parser/input result.
- HTTP/1.1 requires exactly one Host field. Syntax checks cover reg-name, bracketed IPv6/IPvFuture literals and numeric ports. An empty Host value is not rejected solely for being empty: RFC 9112 requires it when the target URI has no defined authority. Full absolute-URI authority parsing, target-authority/Host replacement or equivalence, and path canonicalization remain separate semantic gates; the current parser does not claim to implement proxy forwarding semantics. CONNECT's empty/invalid-port rejection follows RFC 9110 Section 9.3.6 in addition to RFC 9112's request-target form.
- Field names are tokens. Whitespace before colon and obsolete line folding (obs-fold) are rejected. Field values reject NUL, bare CR/LF, DEL and controls other than HTAB. Field-value obs-text is not treated as a control octet.
- HTTP/0.9 is outside the supported protocol set. The parser requires the exact HTTP/1.1 version token, so both legacy GET and non-GET versionless request lines are rejected. Regression tests cover GET and HEAD examples; no HTTP/0.9 canonical request is produced.
- Parser and chunked-decoder errors are terminal for their instances. The input layer may advance to another request only after the current message is complete; incomplete or rejected framing cannot be reset and reused on the same connection.

## 4. Content-Length

The parser accepts only non-empty ASCII decimal digits and checks uint64 overflow. Empty values, empty list elements, trailing commas, signs, non-digits, overflow and unequal duplicate/list values are rejected. Repeated or comma-separated values that are all identical are normalized to one value, as RFC 9112 permits.

## 5. Transfer-Encoding and chunked

- Transfer-coding lists are parsed as token/parameter lists. Empty elements and trailing commas are rejected.
- For requests, chunked must occur exactly once and be the final coding. Duplicate chunked, non-final chunked, chunked parameters, or a request coding list without final chunked are rejected as malformed framing.
- A syntactically valid chain ending in chunked but containing an unsupported coding is distinguished as Not Implemented (501). A request coding chain that does not end in chunked is rejected as Bad Request (400), because its body length cannot be reliably determined.
- Ckarta deliberately rejects any request containing both Content-Length and Transfer-Encoding with Bad Request (400). RFC 9112 permits rejection; this is Ckarta's stricter anti-smuggling policy. If another recipient elects to process such a request, RFC 9112 requires Transfer-Encoding to control framing and the connection to close after the response. No downstream layer may reinterpret this policy as “TE wins”.
- The chunked decoder is incremental and bounded. Chunk-size is non-empty hexadecimal with uint64 overflow checking. Chunk extensions follow token/quoted-string syntax, with bounded line length. Each chunk-data terminator and the last-chunk/trailer terminator require exact CRLF. Trailer field names/values are syntax-checked and bounded. A malformed or over-limit stream moves the decoder to a terminal failed state; subsequent feeds return the same failure until reinitialization.

## 6. Input and body ownership

`ck_http_input` owns per-request framing progress and reports exactly how many bytes were consumed. `ck_http_input_next_request` advances only after `message_complete`; it is a no-op for incomplete or rejected messages. Unconsumed bytes remain with the caller. Body spans are borrowed from the caller's input storage and that storage must remain valid until `ck_http_input_ack_body` acknowledges the span. `(NULL, 0)` is a valid empty feed while waiting for more body bytes; it must not advance parser state or produce a body span. `ck_http_request_body` is a bounded FIFO for already-framed body bytes; it is not a socket or completion source.

The standalone `ck_net_http_input_t` adapter copies each accepted receive span out of the move-only network result and releases that result immediately. Any returned BODY span then borrows the adapter's bounded buffer until `ck_net_http_input_ack_body` succeeds. Pipelined bytes remain buffered until `ck_net_http_input_next_request`; one trailing CR may be retained across receive results for chunked CRLF parsing. The adapter is single-consumer and does not itself post WSARecv or dispatch requests.

The input layer preserves distinct parser outcomes for Bad Request, header-too-large, URI-too-long (414), and Not Implemented (501). The standalone adapter exercises receive-to-input lifetime, but the production HTTP response writer/status mapping and connection-close behavior are not yet integrated into a production Winsock dispatch path. Header-too-large is the planned 431 response category, not yet an end-to-end response.

## 7. Current test and verification boundary

Tests cover HTTP parser, chunked decoder, input framing and request-body FIFO, including fragmentation and consumed-byte boundaries, request-target form/method association, terminal decoder failures, zero-length body feeds with a null data pointer, and rejection of next-request reuse after malformed framing. Added regressions cover field controls, bare CR/LF, Host cardinality/syntax, request-line separators and target limits, Content-Length lists/overflow, Transfer-Encoding list/framing, CL+TE, chunk extensions, data/trailer CRLF, and 414/501 input-result propagation.

Windows UCRT64 GitHub Actions run 986 passed on code commit `9f2b4584b4aa68b449f287304dc5b08dac684ca7`: UCRT64 environment verification, complete build/test, release build, and clean. Debug and release PE import audits each reported `CKARTA_PE_IMPORT_CLOSURE_OK roots=2`; both builds reported `CKARTA_BUILD_OK`.

Tests cover parser, chunked decoder, input framing and request-body FIFO. The standalone Windows loopback bridge additionally covers WSARecv-result copy/release, fragmented headers and Content-Length body, pipelined requests, split chunked CRLF and incomplete-request EOF; exact HEAD `04155aa275531e6f0f0b4c7479e5e7450e24a577` passed UCRT64 run [#1197](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/52677104166). POSIX socketpair/epoll integration tests have been removed. Production listener/worker dispatch and response output integration remain pending.

## 8. Security and remaining gates

HTTP request smuggling is a parser-consistency issue. Ckarta must maintain one canonical framing decision before application dispatch or future upstream forwarding. Never let independent layers reinterpret ambiguous framing differently.

This adapter does not provide production dispatch. This parser does not decode or canonicalize filesystem paths
