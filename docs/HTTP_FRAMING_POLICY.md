# Ckarta HTTP/1.1 Framing Policy

## 1. Purpose and normative source

This document owns Ckarta's HTTP/1.1 request framing and parser semantics. RFC 9112 is normative:

https://www.rfc-editor.org/rfc/rfc9112.html

All frontend, Servlet dispatch and future proxy/forwarding paths must consume the same normalized framing result. Ambiguous or invalid framing is rejected before application dispatch.

## 2. Parser boundary

Parser input is pointer + length. Output includes method, target, version, normalized headers, the raw `effective_authority` span and its `authority_source`, Content-Length semantics, Transfer-Encoding semantics, body framing state, consumed byte count and parse result. `effective_authority` is borrowed from the parser's fixed header buffer; its bytes are not normalized and remain valid only while that parser/input request remains alive.

Current transport-independent source:
- `c/http/ck_http_parser.[ch]`
- `c/http/ck_http_chunked.[ch]`
- `c/http/ck_http_input.[ch]`
- `c/http/ck_http_request_body.[ch]`

These components do not own SOCKET, OVERLAPPED, IOCP or a network reader. The standalone transport adapter `c/net/ck_iocp_http_input.[ch]` is a separate boundary: it accepts retired RECEIVE results and copies bytes into bounded adapter-owned storage before releasing the network result. Future production Winsock receive dispatch must feed bounded spans into these interfaces without reintroducing POSIX descriptor/readiness APIs.

## 3. Request line, Host and fields

- Request-line separators are exactly one SP. Method and HTTP-version syntax are checked. Only HTTP/1.1 request lines are supported: a request line without an explicit HTTP-version token (HTTP/0.9 form) is rejected before canonical request dispatch; this implementation does not attempt legacy HTTP/0.9 method handling. Request-target bytes are restricted to ASCII URI characters; controls, SP, DEL, obs-text, raw backslash, fragment markers and malformed percent escapes are rejected. The parser also enforces the basic request-target form/method association: origin-form starts with `/`; absolute-form has a URI scheme; authority-form is limited to CONNECT and requires a valid host plus non-empty decimal port in the Winsock 16-bit range (0–65535); `*` is limited to OPTIONS. Raw square brackets are rejected in origin-form. Targets over the configured 8192-octet limit receive a distinct URI-too-long parser/input result.
- HTTP/1.1 requires exactly one syntactically valid `Host` field, including for absolute-form and CONNECT. Syntax checks cover reg-name, bracketed IPv6/IPvFuture literals and numeric ports. An empty Host value is accepted when the target URI has no authority. The parser records the effective authority and source: origin-form and asterisk-form use the Host field; absolute-form uses the authority component from the request-target; CONNECT uses its authority-form request-target. For absolute-form, Host is still required and validated, but is ignored for authority selection even when it differs from the request-target. RFC 9112 requires a client to send a matching Host value when the target URI has an authority, but requires an origin server to ignore the received Host value and use the absolute-form request-target. An absolute-form URI without authority therefore produces an empty effective authority rather than falling back to Host. HTTP and HTTPS absolute targets without `//` authority or with an empty host are rejected; userinfo in HTTP(S) target URIs is rejected under RFC 9110 Section 4.2.4. For other schemes, syntactically valid userinfo remains part of the raw authority span. The parser preserves authority bytes exactly: it does not resolve names, normalize case, insert default ports, decode percent escapes or canonicalize paths. Full URI path/query validation, filesystem-path canonicalization, proxy forwarding and production request-dispatch integration remain separate gates. The standalone TLS authority validator is specified in §9. CONNECT's empty/invalid-port rejection follows RFC 9110 Section 9.3.6 in addition to RFC 9112's request-target form.
- Field names are tokens. Whitespace before colon and obsolete line folding (obs-fold) are rejected. Field values reject NUL, bare CR/LF, DEL and controls other than HTAB. Field-value obs-text is not treated as a control octet.
- HTTP/0.9 is outside the supported protocol set. The parser requires the exact HTTP/1.1 version token, so both legacy GET and non-GET versionless request lines are rejected. Regression tests cover GET and HEAD examples; no HTTP/0.9 canonical request is produced.
- Parser and chunked-decoder errors are terminal for their instances. The input layer may advance to another request only after the current message is complete; incomplete or rejected framing cannot be reset and reused on the same connection.

## 4. Content-Length

The parser accepts only non-empty ASCII decimal digits and checks uint64 overflow before each multiply/add. The maximum representable value (18446744073709551615) is syntactically valid; the next integer is rejected as malformed framing rather than wrapped. Empty values, empty list elements, trailing commas, signs, non-digits, overflow and unequal duplicate/list values are rejected. Repeated or comma-separated values that are all identical are normalized to one value, as RFC 9112 permits. The managed ingress applies its separately configured body ceiling after parsing: a syntactically valid uint64 value above that ceiling produces a 413 event before request headers/body are exposed, while an unrepresentable decimal value produces 400.

## 5. Transfer-Encoding and chunked

- Transfer-coding lists are parsed as token/parameter lists. Empty elements and trailing commas are rejected.
- For requests, chunked must occur exactly once and be the final coding. Duplicate chunked, non-final chunked, chunked parameters, or a request coding list without final chunked are rejected as malformed framing.
- A syntactically valid chain ending in chunked but containing an unsupported coding is distinguished as Not Implemented (501). A request coding chain that does not end in chunked is rejected as Bad Request (400), because its body length cannot be reliably determined.
- Ckarta deliberately rejects any request containing both Content-Length and Transfer-Encoding with Bad Request (400). RFC 9112 permits rejection; this is Ckarta's stricter anti-smuggling policy. If another recipient elects to process such a request, RFC 9112 requires Transfer-Encoding to control framing and the connection to close after the response. No downstream layer may reinterpret this policy as “TE wins”.
- The chunked decoder is incremental and bounded. Chunk-size is non-empty hexadecimal with uint64 overflow checking. Chunk extensions follow token/quoted-string syntax, with bounded line length. Each chunk-data terminator and the last-chunk/trailer terminator require exact CRLF. Trailer field names/values are syntax-checked and bounded; the aggregate trailer section, including each field-line CRLF and the terminating empty-line CRLF, is limited to 16,384 octets. Exactly 16,384 octets are accepted; the next octet is rejected as Too Large. A malformed or over-limit stream moves the decoder to a terminal failed state; subsequent feeds return the same failure until reinitialization.
- `Connection: close` is an independent connection-management directive, not a body-framing mode. The parser preserves `connection_close_required` for no-body, Content-Length and chunked requests alike. Chunk decoding must not erase the parsed close instruction. The production connection owner must apply this flag when deciding whether the connection may be reused; that wiring remains pending.

## 6. Input and body ownership

`ck_http_input` owns per-request framing progress and reports exactly how many bytes were consumed. `ck_http_input_next_request` advances only after `message_complete`; it is a no-op for incomplete or rejected messages. Unconsumed bytes remain with the caller. Body spans are borrowed from the caller's input storage and that storage must remain valid until `ck_http_input_ack_body` acknowledges the span. `(NULL, 0)` is a valid empty feed while waiting for more body bytes; it must not advance parser state or produce a body span. `ck_http_request_body` is a bounded FIFO for already-framed body bytes; it is not a socket or completion source.

The standalone `ck_net_http_input_t` adapter copies each accepted receive span out of the move-only network result and releases that result immediately. Any returned BODY span then borrows the adapter's bounded buffer until `ck_net_http_input_ack_body` succeeds. Pipelined bytes remain buffered until `ck_net_http_input_next_request`; one trailing CR may be retained across receive results for chunked CRLF parsing. The adapter is single-consumer and does not itself post WSARecv or dispatch requests. `effective_authority` has the same borrowed lifetime as the request spans and becomes invalid when `ck_http_input_next_request()` resets the input.

The TLS-aware `ck_net_iocp_tls_http_ingress_t` uses a separate 64 KiB owner staging buffer after copying plaintext from the TLS transport ring. It feeds `ck_http_input_t` directly and never enters the raw-socket WSARecv adapter. The parser's consumed count controls compaction; a BODY span remains backed by staging until `ck_net_iocp_tls_http_ingress_ack_body()` acknowledges it. For chunked input, the acknowledgement includes consumed chunk framing as reported by the input layer. Pipelined bytes remain in staging across body acknowledgement and `next_request()`; they are not discarded when the parser resets. Request metadata remains borrowed until `next_request()` or an explicit shutdown release. The owner applies backpressure by not reading more TLS plaintext while a BODY span is outstanding.

The owner validates TLS-selected host/listener authority before emitting its request-header event. It maps parser outcomes to 400/414/431/501 and authority outcomes to 400/421/501, but it does not serialize responses or create durable request error records. After authenticated TLS `close_notify`, it calls `ck_http_input_eof()`; an idle empty connection emits peer EOF, while incomplete HTTP input is a protocol error. Raw TCP EOF without `close_notify` remains a TLS transport failure.

The input layer preserves distinct parser outcomes for Bad Request, header-too-large, URI-too-long (414), and Not Implemented (501). The standalone adapter exercises receive-to-input lifetime, but the production HTTP response writer/status mapping and connection-close behavior are not yet integrated into a production Winsock dispatch path. Header-too-large is the planned 431 response category, not yet an end-to-end response.

## 7. Current test boundary

Tests cover the transport-independent parser, chunked decoder, input framing and request-body FIFO. Authority regressions cover Host-derived origin/asterisk forms, absolute-form authority precedence over a mismatched but syntactically valid Host, IPv6 literals, CONNECT target authority, absolute URIs without authority, non-HTTP userinfo preservation and rejection of HTTP(S) empty-host/userinfo targets. Regressions include fragmentation/consumed-byte boundaries, request-target form and method association, terminal decoder errors, empty feeds, malformed-message reuse rejection, field controls, Host cardinality/syntax, request-line separators/target limits, Content-Length lists and overflow, Transfer-Encoding framing, CL+TE rejection, chunk extensions, data/trailer CRLF and distinct 414/501 propagation.

The standalone Windows ingress adapter is separately tested for RECEIVE-result copy/release, fragmented headers and Content-Length bodies, pipelining, split chunked CRLF and incomplete-request EOF. The TLS-aware loopback additionally verifies fragmented decrypted headers and bodies, Content-Length and chunked body acknowledgements, three pipelined requests, authority rejection before request exposure, close_notify on incomplete HTTP input, and shutdown blocking while body/request spans remain borrowed. Managed-owner scenario 18 also sends two requests in one TLS plaintext sequence, verifies the first response-pending state blocks further event/parser advancement, and confirms that response_drained() is the only transition that exposes the preserved second request. This is not response-wire ordering or production serialization coverage. The TLS loopback also parses the exact decrypted request bytes while their plaintext buffer is live and synchronously validates the borrowed authority span against the session-selected host; additional parser cases cover authority normalization and rejection outcomes. The validator is not yet invoked by production dispatch. Production response status mapping, response-header collection/validation, connection-close policy, Servlet request/response integration and filesystem-path canonicalization are separate gates.

The canonical build test inventory and exact current verification are owned by [`BUILD_SYSTEM.md`](BUILD_SYSTEM.md) and [`WORK_STATE.md`](WORK_STATE.md); dated workflow details belong to [`WORK_LOG.md`](WORK_LOG.md).

## 8. Security and remaining gates

HTTP request smuggling is a parser-consistency issue. Ckarta must maintain one canonical framing decision before application dispatch or future upstream forwarding. Never let independent layers reinterpret ambiguous framing differently.

This adapter does not provide production dispatch. This parser does not decode or canonicalize filesystem paths

## 9. Standalone TLS authority binding

c/http/ck_http_tls_authority.[ch] is the HTTP/TLS boundary validator. It consumes a completed ck_http_request_t, the context set that owns the TLS session, and the live ck_tls_session_t. It accepts only a set-owned session whose handshake completed successfully and whose selected virtual-host index is available. The selected host's listener record supplies the expected listener address and port.

Authority-source rules:

- Origin-form and asterisk-form use the parser-selected Host authority.
- Absolute-form uses the authority in the request-target. The parser still requires and validates exactly one Host field, but the binding validator does not use Host to override the request-target authority. On this TLS path, the absolute URI scheme must be https.
- CONNECT's authority-form target is a tunnel destination rather than an HTTP origin. Ckarta has no proxy/tunnel implementation, so the validator returns Not Implemented (501); the request must not enter ordinary origin routing.

Normalization and comparison:

- DNS names are restricted to the existing configuration policy: ASCII A-label syntax, case-folded to lowercase. Percent-encoded octets are decoded only when they represent RFC 3986 unreserved characters; encoded reserved/non-ASCII bytes are rejected. This does not perform IDNA conversion or prove Punycode validity.
- IPv4 and bracketed IPv6 literals are parsed with InetPtonA and compared as address bytes. An IP literal matches only the selected listener's default virtual host and only when it equals that listener's configured address. A named virtual host cannot be selected by an IP literal. RFC 3986 IPvFuture literals are syntactically recognized but their address mechanism is not supported by this server; they return Not Implemented (501).
- For a TLS connection, an omitted or empty port normalizes to 443. Explicit decimal ports are range-checked to 0–65535; leading zeroes do not change the numeric value. Port zero is syntactically valid but cannot match a configured listener. The resulting port must equal the selected host's listener port. Thus an authority without a port does not silently inherit a non-443 listener port.

The result contract is: MATCH permits routing; malformed or unsupported authority syntax returns Bad Request (400); a scheme, host or port inconsistent with the TLS-selected host/listener returns Misdirected Request (421); CONNECT and valid-but-unsupported IPvFuture literals return Not Implemented (501); and an invalid/unowned/incomplete session is an internal fail-closed condition, never permission to dispatch. The result enum is an admission outcome, not a replacement for a durable request error record or the production response writer.

effective_authority is a borrowed span into parser/input storage. The validator reads it synchronously and retains no pointer or copied request object. A dispatch caller must invoke it before ck_http_input_next_request() or any input reset invalidates the span, and must keep the TLS transport/session and its context-set owner alive for the decision. The existing IOCP/TLS loopback exercises the validator after decrypting and parsing the received request, then runs isolated positive/negative request cases. No production connection consumer or Servlet dispatch path calls it yet; production listener admission remains disabled.

## TLS owner policy boundaries

The legacy TLS/HTTP ingress API remains a component parser adapter. The managed path adds caller-supplied phase deadlines, per-request decoded-body limits, fixed-buffer memory admission, BODY acknowledgement backpressure and response-drained reuse control. These controls do not create a public configuration contract: timeout durations, body ceilings and backpressure policy are supplied to the managed initializer; no product defaults or directives are selected.

## 10. Managed body quota and response-aware reuse

The implementation and loopback acceptance details are canonical in CONNECTION_OWNERSHIP.md. The parser/input layer remains transport-independent.

- Content-Length above the configured request ceiling is rejected with PROTOCOL_ERROR/413 before REQUEST_HEADERS exposure.
- Chunked input is limited by cumulative decoded BODY octets. Chunk-size lines, extensions, CRLF and trailers do not contribute. The exact ceiling is accepted; the first excess decoded span is rejected before it is exposed. The event/status result is not an HTTP response: the current owner does not serialize or send the 413. `tests/net/ck_iocp_tls_transport_test.c` now verifies a 3-byte BODY span followed by acknowledgement and a second span that raises the cumulative total to 5 bytes under a 4-byte ceiling (413 before exposing that second span), plus a 4-byte chunked entity accepted exactly at the ceiling (`CKARTA_IOCP_TLS_HTTP_MANAGED_OWNER_4_OK` and `_10_OK`).
- A BODY span remains borrowed until acknowledgement. No additional plaintext is read or staging compacted during that borrow. BODY_IDLE is suspended during downstream backpressure; BODY_TOTAL either continues or pauses according to the explicit policy flag.
- A MESSAGE_COMPLETE event must be followed by response-drained notification. Managed parser advancement is only permitted through that response-aware transition. `Connection: close`, caller-denied reuse or a terminal TLS transport close the owner; KEEP_ALIVE starts only after response drain and explicit permission.
- Managed memory admission reserves the fixed TLS plaintext ring plus HTTP staging allocation (128 KiB per owner) using atomic overflow-safe accounting. It is not a whole-process memory budget and excludes OpenSSL/runtime/operation/metadata allocations.
- Timeout/body configuration values remain caller-supplied. CORE_CONFIGURATION_CANDIDATES.md remains a candidate inventory; parser and ingress code do not invent defaults.
