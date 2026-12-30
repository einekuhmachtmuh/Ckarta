# Last Work Report — 2026-12-30

## Scope and result

Read the extensionless `WORKING_RULES` first, then the startup/state documents, canonical HTTP/security documents, and the HTTP parser, chunked decoder, input, and corresponding tests. Implemented a focused HTTP/1.1 parser and chunked-framing hardening slice on `UCRT64-dev`.

**Windows UCRT64 verification passed.** Code commit: `9f2b4584b4aa68b449f287304dc5b08dac684ca7`. GitHub Actions run 986 (ID `52648898130`) passed on Windows Server 2022 / MSYS2 UCRT64 / JDK 21. Environment verification, complete Build and test, Release build and Clean generated build all succeeded. Debug and release PE import audits each reported `CKARTA_PE_IMPORT_CLOSURE_OK roots=2`; both builds reported `CKARTA_BUILD_OK`.

## Assessment of the proposal

The proposed areas were relevant, but some were already correctly handled:
- The parser already rejected whitespace before a field-name colon and obsolete folded headers.
- The chunk decoder already had hexadecimal overflow protection and strict chunk-data CRLF checks; the new work tightened extension grammar and immediate rejection when an available data terminator starts with a non-CR byte.
- Identical duplicate/comma-separated Content-Length values remain accepted and normalized, as RFC 9112 permits.

The RFC interpretation was refined:
- RFC 9112 allows a server to reject a request containing both Content-Length and Transfer-Encoding. Ckarta chooses outright 400 rejection as its stricter anti-smuggling policy. If a server instead processes such a request, TE controls framing and the connection must close after the response.
- A request transfer-coding chain without final chunked cannot be reliably delimited and receives the 400 category. A syntactically valid chain ending in chunked but containing an unsupported coding is distinguished as 501.
- HTTP/1.1 requires exactly one valid Host field. An empty Host value is not categorically invalid; it is required where the target URI has no defined authority.
- A request-target over the configured limit is separated as 414, not merged into generic 400.

## Implementation

- Exact single-SP request-line parsing; validates ASCII URI characters and rejects controls, SP, DEL, obs-text, raw backslash, fragment markers and malformed percent escapes.
- Header parser rejects NUL, bare CR/LF, DEL and controls other than HTAB. Existing strict field-name and obs-fold rejection is preserved.
- Enforces one syntactically valid Host field, including bracketed IPv6/IPvFuture literals and numeric ports.
- Content-Length accepts only non-empty ASCII decimal values, checks uint64 overflow, rejects empty/trailing list elements and unequal duplicates, and normalizes identical values.
- Transfer-Encoding list syntax is parsed; empty/trailing elements, duplicate/non-final chunked and chunked parameters are rejected. CL+TE is rejected.
- Unsupported transfer coding with final chunked yields a distinct 501 parser/input result; overlong target yields a distinct 414 parser/input result.
- Chunked decoding validates extension token/quoted-string grammar, chunk-size overflow, exact data/trailer CRLF, and trailer field syntax/control octets.
- Added parser, chunked and input-layer regression tests. Updated `WORKING_RULES`, `HTTP_FRAMING_POLICY`, and `SECURITY_BASELINE` with incremental RFC 9112, network-security, memory-lifetime/error-path review requirements and Nginx advisory reference.

## Commit sequence

- `c5908eeb694b4fa879642c399527dfa0cbdb0bf0`: parser/chunked/input implementation, tests and documentation.
- `b42d5858ef8d9411e0a34db2919e99830442b5f9`: restored `ctype.h` declaration used by the parser.
- `9761cc91e3cf68df9c7831f22d8362ea3bcfea03`: synchronized the renamed test entry point.
- `f9d62eb10c0dd8337780dfce60c9d708423a4db2`: corrected the duplicate-Content-Length fixture to contain one Host field.
- `9f2b4584b4aa68b449f287304dc5b08dac684ca7`: added required Host to the chunked input pipeline fixture; exact code commit verified by run 986.

## Remaining limits

The parser/input components do not yet serialize an actual HTTP 400/414/431/501 response or enforce connection closure on malformed requests in the production Winsock path. Absolute-form target authority handling, filesystem path canonicalization/traversal containment, body-size policy, production trailer forwarding, Winsock-to-HTTP state-machine integration, fuzzing and expanded memory-lifetime/error-path tests remain pending. Therefore, this is a verified parser/component hardening slice, not evidence that a complete HTTP server or end-to-end request-smuggling defense is already deployed.
