# Latest Work Report — 2027-01-02

## Scope and baseline

Implemented the managed TLS HTTP ingress to \x60ck_request_t\x60 provenance bridge on \x60UCRT64-dev\x60.

Task-start HEAD: \x60bd062637f19636176b2dcf807e27262e14a82bab\x60. The recursive tree contained 292 entries. No open PR targeted this branch. Baseline workflow #1565 / ID \x6053285259181\x60 succeeded on that exact SHA; it is not evidence for this change.

## Implementation

- Managed ingress issues a nonzero monotonic per-request sequence once after TLS authority validation and before first request exposure. It never resets across keep-alive parser reuse and fails closed at sequence exhaustion.
- Added \x60ck_net_iocp_tls_http_ingress_bind_request()\x60. It obtains the parsed request internally and requires managed/started state, authority validation, exposed and complete request, response-pending state, no outstanding BODY borrow, an OPEN TLS transport and an exact active lease/handle/connection identity match.
- The bridge initializes fresh caller-owned \x60ck_request_t\x60 storage, captures connection generation and ingress sequence in C-only fields, copies bounded request metadata, leaves the request PENDING and retains no request/parser pointer. Duplicate binding is rejected until the next permitted parser advance.
- Nonempty request-body storage must be application-owned and stable. The bridge rejects ranges overlapping reusable ingress staging.
- Added \x60ck_request_t.ingress_request_sequence\x60; descriptor v2, Java metadata and JNI method arguments remain unchanged.
- Extended managed loopback scenario 18 with POST body acknowledgement, binding precondition/negative tests, duplicate rejection, same-parser-address pipeline reuse with distinct sequences and PENDING-state assertions. Added scenario 19 for sequence exhaustion. The existing TLS test target links real request/error code; no new executable was added.

## Documentation

Updated \x60HTTP_RESPONSE_STATE.md\x60, \x60REQUEST_HANDOFF.md\x60, \x60CONNECTION_OWNERSHIP.md\x60, \x60JNI_ABI.md\x60, \x60BUILD_SYSTEM.md\x60, \x60REFERENCE_SOURCES.md\x60, \x60WORK_STATE.md\x60 and appended \x60WORK_LOG.md\x60. \x60DOCUMENT_MAP.md\x60 remains unchanged because canonical ownership and routing did not change.

## Verification and limits

- Post-commit source/diff readback and cross-document consistency: PENDING.
- Exact-head UCRT64/OpenJDK 21 build/test and CLANG64 ASan/UBSan: PENDING.
- Local MSYS2/UCRT64 test: NOT RUN. GitHub connector access does not expose the user's local working tree or shell.
- No CI/sanitizer log was modified using unobserved output. Baseline workflow #1565 does not verify this slice.

## Next slice

Implement the caller-serialized request-bound TLS HTTP response owner using the new binding identity. Preserve request/owner/lifetime tuple, connection generation and ingress sequence through serialization, WANT retries and the matching outbound fence; call managed \x60response_drained()\x60 exactly once only after local fence drain. Production request registration, Servlet dispatch and the RFC 9112 staged TCP close/read-drain decision remain separate gates. Production listener admission remains disabled.
