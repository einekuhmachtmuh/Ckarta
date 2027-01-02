# Latest Work Report — 2027-01-02

## Scope and baseline

Implemented the managed TLS HTTP ingress to `ck_request_t` provenance bridge on `UCRT64-dev`.

Task-start HEAD: `bd062637f19636176b2dcf807e27262e14a82bab`. The recursive tree contained 292 entries. No open PR targeted this branch. Baseline workflow #1565 / ID `53285259181` succeeded on that exact SHA; it is not evidence for this change.

## Implementation

- Managed ingress issues a nonzero monotonic per-request sequence once after TLS authority validation and before first request exposure. It never resets across keep-alive parser reuse and fails closed at sequence exhaustion.
- Added `ck_net_iocp_tls_http_ingress_bind_request()`. It obtains the parsed request internally and requires managed/started state, authority validation, exposed and complete request, response-pending state, no outstanding BODY borrow, an OPEN TLS transport and an exact active lease/handle/connection identity match.
- The bridge initializes fresh caller-owned `ck_request_t` storage, captures connection generation and ingress sequence in C-only fields, copies bounded request metadata, leaves the request PENDING and retains no request/parser pointer. Duplicate binding is rejected until the next permitted parser advance.
- Nonempty request-body storage must be application-owned and stable. The bridge rejects ranges overlapping reusable ingress staging.
- Added `ck_request_t.ingress_request_sequence`; descriptor v2, Java metadata and JNI method arguments remain unchanged.
- Extended managed loopback scenario 18 with POST body acknowledgement, binding precondition/negative tests for outstanding BODY borrow, pending BODY span and zero owner/lifetime tokens, duplicate rejection, same-parser-address pipeline reuse with distinct sequences and PENDING-state assertions. Added scenario 19 for sequence exhaustion. Both ingress-consuming test targets (`iocp-network-shutdown` and `iocp-tls-transport`) link real request/error code in the UCRT64 and CLANG64 sanitizer build scripts; no new executable was added.

## Documentation

Updated `HTTP_RESPONSE_STATE.md`, `REQUEST_HANDOFF.md`, `CONNECTION_OWNERSHIP.md`, `JNI_ABI.md`, `BUILD_SYSTEM.md`, `REFERENCE_SOURCES.md`, `WORK_STATE.md` and appended `WORK_LOG.md`. `DOCUMENT_MAP.md` remains unchanged because canonical ownership and routing did not change.

## Verification and limits

- Post-commit source/diff readback and cross-document consistency: PENDING.
- Exact-head UCRT64/OpenJDK 21 build/test and CLANG64 ASan/UBSan: PENDING.
- Local MSYS2/UCRT64 test: NOT RUN. GitHub connector access does not expose the user's local working tree or shell.
- No CI/sanitizer log was modified using unobserved output. Baseline workflow #1565 does not verify this slice.

## Next slice

Implement the caller-serialized request-bound TLS HTTP response owner using the new binding identity. Preserve request/owner/lifetime tuple, connection generation and ingress sequence through serialization, WANT retries and the matching outbound fence; call managed `response_drained()` exactly once only after local fence drain. Production request registration, Servlet dispatch and the RFC 9112 staged TCP close/read-drain decision remain separate gates. Production listener admission remains disabled.
