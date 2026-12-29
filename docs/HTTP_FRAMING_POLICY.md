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

These components do not own SOCKET, OVERLAPPED, IOCP or a network reader. Future Winsock receive completions must feed bounded spans into these interfaces without reintroducing POSIX descriptor/readiness APIs.

## 3. Content-Length

The parser validates missing/single/duplicate/conflicting values, numeric syntax and overflow. Identical repeated values may be normalized according to RFC 9112; conflicting values are rejected.

## 4. Transfer-Encoding and chunked

The current executable parser accepts chunked as the supported request transfer coding and rejects unsupported final transfer codings rather than guessing. If Transfer-Encoding and Content-Length are both present, Transfer-Encoding controls framing and the request requires a connection-close policy.

The chunked decoder is incremental and bounded: hexadecimal chunk size, chunk data span, trailing CRLF, last-chunk and trailer syntax. Decoded body limits and production trailer forwarding policy remain pending.

## 5. Input and body ownership

`ck_http_input` owns per-request framing progress and reports exactly how many bytes were consumed. Unconsumed bytes remain with the caller. `ck_http_request_body` is a bounded FIFO for already-framed body bytes; it is not a socket or completion source.

## 6. Current test boundary

Portable tests cover HTTP parser, chunked decoder, input framing and request-body FIFO, including fragmentation and consumed-byte boundaries. POSIX socketpair/epoll integration tests have been removed. Windows loopback/WSARecv integration tests remain pending until the Winsock network backend exists.

## 7. Security

HTTP request smuggling is a parser-consistency issue. Ckarta must maintain one canonical framing decision before application dispatch or future upstream forwarding. Never let independent layers reinterpret ambiguous framing differently.
