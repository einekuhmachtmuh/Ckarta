# Last work report

## Slice

HTTP/1.1 effective request authority parsing in the existing transport-independent C parser on `UCRT64-dev`.

## Baseline and startup

- Followed the mandatory startup sequence in root `WORKING_RULES`: `WORK_PROMPT.txt`, `DOCUMENT_MAP.md`, `WORK_STATE.md`, live branch/HEAD/tree/PR/CI, then the HTTP, security, reference-source, build and coding-rule owners selected for this slice.
- Pre-slice HEAD: `5096d78856299cdf8342bd4ae2b74e0fbbe82481`. There were no open PRs. Workflow #1393 / ID 53004094799 passed on the pre-slice HEAD on 2027-01-01: UCRT64/JDK verification, Debug build/test, Release build and clean.
- `log/debug.log` is absent on this branch; it was not represented as inspected.

## Implementation

- `c/http/ck_http_parser.h`: added `ck_http_authority_source_t`, `effective_authority` and `authority_source` to `ck_http_request_t`.
- `c/http/ck_http_parser.c`: the parser now selects Host for origin-form/asterisk-form, the request-target authority for absolute-form, and the authority-form request-target for CONNECT. It still requires and validates exactly one Host field for every HTTP/1.1 request. A syntactically valid Host mismatch does not replace or override the absolute-form authority.
- HTTP(S) absolute targets must contain a non-empty host and cannot contain userinfo. Other schemes without authority produce a null/zero-length effective-authority span; non-HTTP(S) authority userinfo is syntax-checked and preserved in the returned raw authority bytes.
- No DNS lookup, case folding, port defaulting, percent decoding, path canonicalization or virtual-host selection was added. The returned span borrows the parser's fixed header buffer. The current `ck_http_input_t` owns both parser and request state; request spans are invalid after its reset/recycle.
- JNI metadata/wire format, production request routing, TLS certificate/SNI policy, listener startup, Servlet behavior and response policy were intentionally left unchanged.

## Regression coverage

- Host-derived origin-form and asterisk-form authority.
- Absolute-form authority taking precedence over a different but valid Host field.
- Bracketed IPv6 authority and CONNECT target authority.
- Absolute URI with no authority; verifies no Host fallback.
- Non-HTTP(S) userinfo preservation.
- Rejection of HTTP(S) missing/empty authority, userinfo and malformed IP-literal.

## Normative and upstream review

- RFC 9112 §§3.2.2–3.3: absolute-form authority comes from request-target; origin servers ignore received Host for authority selection; CONNECT uses authority-form request-target.
- RFC 9110 §§4.2.1–4.2.2: HTTP(S) URIs require a non-empty host. §4.2.4 recommends rejecting HTTP(S) userinfo.
- Nginx 1.30.4 pinned source: request-line parsing captures absolute URI host/port; Host processing validates the field and does not overwrite an existing request-line host.
- Tomcat 11.0.25 pinned source: request preparation compares Host with absolute request-line authority and rejects a mismatch. That behavior is not copied because RFC 9112 states the origin-server recipient rule explicitly.
- Nginx security advisories were checked on 2027-01-01. Request-body-discard UAF, TLS 1.3 keepalive and underscore-header buffer-overflow advisories remain context-specific test prompts; no corresponding Ckarta vulnerability is asserted.
- No Java/JNI/JVM or Win32 API behavior changed; OpenJDK/HotSpot source tracing and new Windows API contract review were not applicable.

## Documentation and ownership

- Updated `HTTP_FRAMING_POLICY.md`, `SECURITY_BASELINE.md`, `REFERENCE_SOURCES.md`, `WORK_STATE.md`, `WORK_LOG.md` and this report.
- `DOCUMENT_MAP.md` remains unchanged: canonical owners and task routing did not move. `BUILD_SYSTEM.md` remains unchanged because the existing parser test binary/test command was extended in place.

## Verification and limitations

- Exact-head UCRT64 workflow for the source/test commit is pending; do not describe this slice as CI-verified until that run succeeds.
- No local Windows/MSYS2 UCRT64 build or test was executed in this environment.
- This is a parser-level authority result only. Production binding to listener, TLS/SNI, virtual-host selection and HTTP-to-Servlet dispatch remains a separate gate.

## Next gate

Use the exact-head UCRT64 workflow result to close or correct the slice. After a successful run, update this report and `WORK_STATE.md` with the verified source/test commit and workflow ID before selecting further work.
