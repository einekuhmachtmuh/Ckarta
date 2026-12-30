# Ckarta HTTP/1.1 Framing Policy

## 1. Authority and boundary

This document owns HTTP/1.1 request parsing and message framing. RFC 9112 is normative: https://www.rfc-editor.org/rfc/rfc9112.html.

The transport-independent implementation is:
- c/http/ck_http_parser.[ch]
- c/http/ck_http_chunked.[ch]
- c/http/ck_http_input.[ch]
- c/http/ck_http_request_body.[ch]

Parser APIs consume pointer-length spans; they do not own SOCKET, OVERLAPPED, IOCP, or a network reader. All dispatch and future proxy paths must use this one framing decision.

## 2. Request line and fields

- Request-line separators are exactly one SP. Method and HTTP-version syntax are checked; request-target is limited to ASCII URI characters and rejects controls, SP, DEL, obs-text, backslash, fragment markers, and malformed percent escapes. Over-limit targets produce a distinct URI-too-long result.
- HTTP/1.1 requires exactly one syntactically valid Host field. Reg-name, IPv6/IPvFuture literals, and numeric ports are checked. An empty Host value is not rejected solely for being empty; RFC 9112 permits it when the target URI has no defined authority. Target-authority/Host equivalence is a separate semantic check and remains pending.
- Field names are tokens; whitespace before colon and obs-fold are rejected. Field values reject bare CR/LF, NUL, DEL, and controls other than HTAB. The input scanner also rejects these octets before line parsing; field-value obs-text is not treated as a control byte.
- Parser errors are terminal for that parser instance; reinitialize it before parsing another request.

## 3. Content-Length

Only non-empty ASCII decimal digits are accepted, with checked uint64 overflow. Empty values, empty list elements, trailing commas, signs, non-digits, overflow, and unequal duplicate/list values are rejected. Repeated or comma-separated values that are all identical remain accepted and normalize to one length, as allowed by RFC 9112.

## 4. Transfer-Encoding and framing precedence

- Transfer-coding lists are parsed as token/parameter lists; empty elements and trailing commas are rejected.
- For requests, chunked must occur exactly once and be the final coding. Duplicate chunked, non-final chunked, chunked parameters, or a request coding list without final chunked are rejected as malformed framing.
- A syntactically valid coding chain that ends in chunked but contains an unsupported coding is distinguished as Not Implemented (501); a chain with no final chunked cannot be safely delimited and is rejected as Bad Request (400).
- Ckarta deliberately rejects any request containing both Content-Length and Transfer-Encoding with Bad Request (400). RFC 9112 requires recipients to treat the combination as an error and defines TE precedence; rejecting it outright is the stricter anti-smuggling policy selected here. Do not reinterpret it as “TE wins” in another layer.

## 5. Chunked body

The decoder requires a non-empty hexadecimal chunk-size with uint64 overflow checking. Chunk extensions follow token/quoted-string syntax; arbitrary extension text, malformed quoted strings, signs, and leading whitespace are rejected. Every chunk-data terminator and the last-chunk/trailer terminator require CRLF. Trailer field names/values are checked for token/control syntax and remain bounded by the decoder's line, count, and byte limits.

## 6. Input results and remaining transport work

ck_http_input preserves distinct Bad Request, header-too-large, URI-too-long (414), and Not Implemented (501) result categories at its transport-independent layer. Header-too-large corresponds to the planned 431 response. The production HTTP response writer/status mapping and connection-close behavior are not yet integrated because the Winsock connection owner is not connected to the HTTP state machines.

The parser does not normalize/decode paths or prove filesystem containment. Static-file routing must separately reject traversal after one canonical decoding/normalization policy. The decoded body cap and production trailer-forwarding policy remain pending.

## 7. Verification boundary

Unit tests cover parser syntax/framing, header controls, Host cardinality/syntax, CL/TE combinations, transfer-coding lists, request-target limits, chunk-size/extension grammar, exact CRLF, trailers, input status propagation, and fragmentation. Windows loopback integration with the production HTTP state machine remains pending until the HTTP transport is wired to Winsock.
