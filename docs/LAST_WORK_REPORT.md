# Last Work Report — 2026-12-30

## Scope

Reviewed and implemented a focused HTTP/1.1 parser/chunked-framing hardening slice on UCRT64-dev. Read the extensionless WORKING_RULES first, then the startup and state documents, followed by the canonical HTTP/security policy and parser, chunked, input, and test sources.

## Assessment of the proposed changes

The core recommendations were relevant. Existing code already rejected whitespace before a field-name colon and obsolete folded headers, and the chunk decoder already had hexadecimal overflow and strict data-CRLF handling; those protections were preserved and covered by tests. The chunk extension grammar and immediate rejection of a wrong first data-terminator octet were incomplete and have been tightened.

The RFC interpretation was refined:
- RFC 9112 permits a recipient to reject a request containing both Content-Length and Transfer-Encoding. Ckarta chooses outright 400 rejection as its stricter anti-smuggling policy.
- A transfer-coding chain without final chunked is malformed request framing (400). A syntactically valid chain ending in chunked but containing an unsupported coding is distinguished as 501.
- An empty Host value is not rejected solely for being empty; RFC 9112 allows it where the target URI has no defined authority. Exactly one Host field remains required.

## Implementation

- Strict single-SP request-line parsing and request-target ASCII/URI-character validation; rejects controls, whitespace, DEL, obs-text, backslash, fragment markers, and malformed percent escapes. Request-target overflow has a distinct 414 parse/input result.
- Header parser rejects NUL, bare CR/LF, DEL, and controls other than HTAB; validates field values and retains existing strict field-name and obs-fold rejection.
- Requires exactly one syntactically valid Host field, including bracketed IPv6/IPvFuture literal and port validation.
- Content-Length requires non-empty ASCII decimal values with overflow protection; rejects empty list members, trailing commas and unequal values while retaining identical duplicate normalization.
- Transfer-Encoding parses token/parameter lists, rejects empty/trailing elements, duplicate or non-final chunked, and chunked parameters. CL+TE is rejected.
- Unsupported transfer-coding with final chunked maps to distinct 501 parse/input results.
- Chunked decoding enforces chunk extension token/quoted-string syntax and exact CRLF for data and final trailer termination. Tests cover malformed extensions, trailer controls and split input.
- Updated WORKING_RULES, HTTP_FRAMING_POLICY and SECURITY_BASELINE with incremental RFC 9112/network-security/memory-lifetime review guidance and Nginx advisory reference.

## Verification limits

No Windows UCRT64 build or workflow result is claimed yet for this code-bearing change. Prior successful IOCP workflow runs predate these HTTP changes and are not evidence for this work. The branch's new exact-HEAD Windows CI must pass before this slice is considered verified.

Remaining scope includes absolute-form target authority/Host equivalence, path canonicalization and filesystem containment, production HTTP response-status/connection-close integration, HTTP/Winsock state-machine integration, fuzzing, and more memory-lifetime/error-path tests.
