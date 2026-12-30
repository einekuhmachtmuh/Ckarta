# Last Work Report — 2026-12-30

## Scope and assessment

Read the extensionless root `WORKING_RULES` first, then the repository task/document routing, current work state, HTTP framing/security policy, and the parser, chunked decoder, input layer, headers and tests.

The proposed audit areas were relevant, but several controls were already present: whitespace before a field-name colon and obs-fold were rejected; Content-Length used checked ASCII decimal parsing and normalized identical duplicates; chunk-size overflow and exact data CRLF were already checked. I preserved these rules and added missing coverage or stricter handling rather than duplicating or weakening existing behavior.

The requested incremental security principle already existed in root `WORKING_RULES` rule 07. It requires ongoing RFC 9112, network-security and memory-lifetime/error-path review, using Nginx security advisories to derive Ckarta-specific review ideas. `docs/HTTP_FRAMING_POLICY.md` and `docs/SECURITY_BASELINE.md` already own the relevant policies, so no duplicate document or redundant root rule was added.

## RFC interpretation

- RFC 9112 permits a server to reject a request containing both Content-Length and Transfer-Encoding. Ckarta chooses 400 rejection as its stricter anti-smuggling policy. If another recipient processes such a request, RFC 9112 gives Transfer-Encoding precedence and requires the connection to close after the response.
- RFC 9112 allows identical comma-separated or repeated Content-Length values to be normalized as one value. Rejecting all repeated Content-Length fields would be unnecessarily strict; conflicting or empty elements remain invalid.
- A request transfer-coding chain must end in chunked. Unsupported but syntactically valid codings with final chunked are surfaced as a distinct 501 result; malformed or non-final chunked framing is rejected.
- HTTP/1.1 requires one Host field. An empty Host value is not categorically invalid: RFC 9112 requires it when the target URI has no defined authority.
- RFC 9112 defines four request-target forms and their method associations. RFC 9110 §9.3.6 additionally requires CONNECT to carry a non-empty, valid port number.

## Implementation

- Request line: retain exact single-SP parsing, ASCII URI-character allowlist, and rejection of controls, SP, DEL, obs-text, raw backslash, fragment marker and malformed percent escapes. Add basic form/method validation: origin-form begins with `/`; absolute-form requires a URI scheme; CONNECT uses authority-form with a valid host and non-empty decimal port; `*` is accepted only for OPTIONS. CONNECT port accumulation is bounded to 0–65535 to prevent numeric overflow or later 16-bit truncation.
- Header fields: retain field-name token validation, reject whitespace before colon and obs-fold, and reject NUL, bare CR/LF, DEL and control octets except HTAB in field values.
- Host: require exactly one syntactically valid Host field and retain reg-name / IPv6 / IPvFuture / numeric-port checks.
- Content-Length: require non-empty ASCII digits, reject signs, empty items, trailing commas, conflicts and uint64 overflow; identical duplicates remain normalized.
- Transfer-Encoding: reject empty/trailing list items, repeated or non-final chunked and chunked parameters; reject CL+TE outright.
- Chunked decoder: retain bounded size/extension/trailer parsing and strict CRLF; malformed or over-limit input now moves the decoder into a terminal failed state and preserves the failure result until reinitialization.
- Input layer: avoid NULL pointer arithmetic for valid `(NULL, 0)` feeds in Content-Length and chunked body modes. Body spans are explicitly borrowed from caller storage until acknowledgement. `ck_http_input_next_request` now advances only after `message_complete`; malformed or incomplete framing cannot be reset and reused on that connection.
- Regression tests cover malformed fields, Host cardinality/syntax, request-line delimiters/targets, target forms and method association, Content-Length/Transfer-Encoding edge cases, chunk extension and CRLF cases, terminal decoder errors, zero-length feeds and rejected-message reuse.

## Windows UCRT64 verification

| GitHub Actions run | Code commit | Result | Verified scope |
| --- | --- | --- | --- |
| [#986](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/52648898130) | `9f2b4584b4aa68b449f287304dc5b08dac684ca7` | Passed | Core HTTP parser/chunked/input tests, release build and clean |
| [#1003](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/52650530588) | `5031d10f96a879a185870e7186c9aea72e3b5412` | Passed | Null zero-length input, terminal decoder failure and borrowed-span contract |
| [#1011](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/52650943046) | `b720d1d7cd4b8a900419d57ebb8eaa358271227c` | Passed | Input reset guard after complete message only |
| [#1017](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/52651811710) | `2a84f24584053540f5979cf252f526779419acb3` | Passed | Request-target basic forms/method association and previous HTTP input guards |
| [#1019](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/52651970888) | `22566efa8db23b80c07113a47d5da17848e1e1af` | Passed | CONNECT port upper-bound check and regression |

Each listed passed run completed the Windows Server 2022 / MSYS2 UCRT64 environment step, debug Build and test, Release build and Clean generated build. Run #986's debug/release PE audits reported `CKARTA_PE_IMPORT_CLOSURE_OK roots=2`. Runs #1003, #1011 and #1017 additionally provide evidence for their respective follow-up changes. Run #1013 failed because the newly added test fixture encoded literal backslash-r/backslash-n characters instead of CRLF; this was a test-fixture defect, corrected before run #1017 passed. Do not count #1013 as a code pass. The latest source/test commit in this work slice is `22566efa8db23b80c07113a47d5da17848e1e1af`, verified by run #1019. Commits after it only update documentation; exact latest documentation HEAD run #1023 remains in progress.

## Documentation changes

Updated the existing canonical documents:
- `docs/HTTP_FRAMING_POLICY.md`: framing choices, request-target form policy, input/body borrowed-span lifetime, terminal errors and verification limits.
- `docs/SECURITY_BASELINE.md`: incremental RFC/security review, parser failure-state and memory-lifetime requirements, and Nginx advisory use as a source of test ideas rather than evidence of Ckarta vulnerabilities.
- `docs/WORK_STATE.md`, `docs/WORK_LOG.md` and this report: implementation boundaries, test/CI evidence and pending gates.
- `docs/REFERENCE_SOURCES.md`: verified official RFC 9112 (HTTP/1.1) and RFC 9110 (HTTP Semantics) references.

The official Nginx advisory page is referenced only as a source of vulnerability classes for Ckarta-specific checks. It does not prove that Ckarta contains the same defects.

## Remaining limits

This is component-level parser/framing hardening, not evidence of a complete HTTP server or end-to-end request-smuggling defense. The following remain outside the completed scope:
- Full absolute-URI parsing and absolute-form authority handling, including the prescribed Host ignore/replacement semantics.
- Production integration of the HTTP input state machine with the Winsock connection owner; actual 400/414/431/501 response serialization and connection-close behavior.
- Filesystem path canonicalization and traversal containment after percent decoding.
- Production trailer policy/forwarding and an explicit decoded-body cap.
- Fuzzing, sanitizers, broader memory-lifetime/error-path tests and transport-level framing/pipelining/backpressure tests.

The CONNECT port upper-bound source/test changes passed run #1019. Subsequent changes were documentation-only; the latest documentation HEAD is still undergoing Windows UCRT64 workflow verification.
