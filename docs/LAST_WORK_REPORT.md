# Last Work Report — 2026-12-30

## Scope and baseline

Reviewed the uploaded “CKARTA SECURITY REVIEW RULES — CONSOLIDATED” (R1–R14) against the live UCRT64-dev branch, after reading the extensionless root WORKING_RULES first. Followed WORK_PROMPT, DOCUMENT_MAP, WORK_STATE, naming/Markdown rules and the specialist owners for JNI, errors, HTTP framing, connection ownership, cancellation, security and build configuration.

The current product build is still a Windows x64 / MSYS2 UCRT64 / OpenJDK 21 smoke executable plus transport-independent HTTP core and standalone IPv4 Winsock listener/connection tests. It is not yet a production HTTP server: Winsock connection ownership is not integrated with the HTTP state machines or production worker pool.

The pre-review exact-HEAD Windows CI baseline is run 1026 (ID 52652446335, commit f9d9ab55b99573294798498f2850dba44c5fbe39). It passed environment verification, debug Build and test, Release build and Clean generated build. That run predates every source/test/build change in this report.

## Assessment and implementation

| Attachment rule | Review result and action |
|---|---|
| R1 Numeric validation before casts | Request descriptor validation already bounds metadata/body lengths to INT32_MAX and request/owner/lifetime values to INT64_MAX. The callback validates positive/nonnegative signed arguments before converting them. Further review remains required for each future Java-to-C entry point. |
| R2 Pointer/length boundary | Found an actual issue: the native completion queue address was encoded as jlong and passed to Java. Removed this argument. Java now publishes only value fields; C resolves the queue through an explicit process-singleton binding protected by SRWLOCK. |
| R3 Local references | The asserted missing-cleanup gap was not confirmed. Inspected every current c/jni C/H file: no GetObjectArrayElement loop exists, and the existing runtime-class and DirectByteBuffer local refs are deleted along success and error paths. Added a general loop rule requiring DeleteLocalRef per iteration or bounded PushLocalFrame/PopLocalFrame. Android ART's default 512-entry detail is not assumed to apply to Windows OpenJDK 21. |
| R4 Pending exceptions | Existing checked-call helper detects pending exceptions. ExceptionDescribe is now debug-only; ExceptionClear remains conditional on explicit detection and translation. Future JNI additions must preserve callsite checks. |
| R5 Fatal vs request failure | FATAL category and controlled-shutdown principles already existed in the error research/matrix. Found unknown private JNI completion status was incorrectly mapped to request-level INTERNAL/500. It now emits a fatal diagnostic, requests controlled shutdown and returns CK_RUNTIME_COMPLETION_FATAL without publishing an ordinary request failure. Tests preserve APPLICATION (-1), RESOURCE (-2) and unknown fatal status classifications; run 1063 additionally asserts the request remains RUNNING with no request error and that shutdown_requested/shutdown_status are set. This does not claim arbitrary memory corruption is detectable. |
| R6 Chunk framing | Existing chunk decoder already has bounded extension grammar, exact CRLF checks for chunk data/trailers and terminal failed state. Existing tests cover malformed extensions/CRLF and reuse after failure; no redundant parser was added. |
| R7 HTTP/0.9 | Parser already accepts only explicit HTTP/1.1. Added explicit versionless GET and HEAD rejection tests and documented HTTP/0.9 as unsupported. |
| R8 Servlet security rules | Added Servlet 6.1 normative rule for security-constraint combination, best url-pattern matching, mixed annotations/descriptors, http-method-omission and uncovered methods. No corresponding security-constraint implementation is in the current build scope. |
| R9/R10 Ownership and generations | Standalone connection owner retains operation/OVERLAPPED/buffer lifetime through retirement and validates runtime completion key/connection generation. Added normal concurrent receive+send completion plus one same-connection close test with both operations outstanding; both completions must retire exactly once, with receive canceled and send allowed to win or be canceled. This passed run 1061. Request/owner/lifetime token integration, broader close-vs-success schedules, peer disconnect and global drain remain pending. |
| R11 Upgrade lifecycle | Added future requirement for new protocol state and retirement/cancellation of all old-state I/O, timers and references, including partial/failed upgrade paths. No upgrade path is implemented. |
| R12 TLS identity binding | Added requirement to bind validated SNI, effective HTTP Host/authority and client-certificate state into one request context before authorization. TLS remains unimplemented. |
| R13 SecurityManager | Added rule not to rely on SecurityManager as isolation/authorization. Secure-protocol/cipher/session attributes must reflect an actual negotiated TLS connection; they must not be fabricated before TLS exists. |
| R14 Build mitigation | Added -fstack-protector-strong and explicit PE --dynamicbase, --high-entropy-va and --nxcompat linker flags, plus DllCharacteristics bit checks. ELF PIE/Full RELRO labels are not claimed for PE. ASan/UBSan remain pending a separately verified Clang/LLVM profile and are not enabled or claimed in the UCRT64 GCC profile. |

The JNI shutdown path also changed: close the native completion queue first to wake blocked publishers, but unbind/free it only after DestroyJavaVM succeeds. If JVM destruction fails, keep the closed queue and JVM module pinned; ck_runtime_destroy refuses to free possibly referenced storage. This intentionally prefers retaining resources over a late-publisher use-after-free.

## Canonical documents updated

- docs/rules/RUNTIME_ENGINEERING.md — JNI numeric checks, local-reference release, checked exception boundary and protocol-upgrade lifecycle.
- docs/rules/PROJECT_CONTRACTS.md — Servlet 6.1 security semantics and JNI ABI rules.
- docs/JNI_ABI.md — pointer-free completion callback, singleton queue lifetime and fatal completion status.
- docs/EXCEPTION_HANDLING_RESEARCH.md and docs/ERROR_STATE_MATRIX.md — unknown completion status is fatal, not an ordinary 500.
- docs/HTTP_FRAMING_POLICY.md — HTTP/0.9 unsupported.
- docs/CONNECTION_OWNERSHIP.md and docs/CANCELLATION_MODEL.md — generation-vs-request token boundary, concurrent I/O coverage and upgrade teardown rule.
- docs/SECURITY_BASELINE.md — TLS identity co-binding, truthful Servlet TLS attributes and no SecurityManager reliance.
- docs/BUILD_SYSTEM.md — stack protection, Windows PE hardening/audit and sanitizer gate.
- docs/REFERENCE_SOURCES.md — OpenJDK JNI 21, Jakarta Servlet 6.1, official CVE/security advisories, Microsoft PE, GNU ld and MSYS2 sanitizer evidence.
- docs/WORK_STATE.md and docs/WORK_LOG.md — current status, findings and verification limits.

No new specialist document or redundant root rule was added; DOCUMENT_MAP ownership routing did not change.

## Verification status

<badge color="success">Source/test/build verified on Windows UCRT64</badge>

- Run [#1059](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/52657364472), commit `1a1360875d18ffc39f495518e4f4a23e0b585415`: environment verification, Debug Build and test, Release build and Clean all passed. This covered the native queue pointer removal, fatal completion-status test, HTTP/0.9 rejection tests, stack protector and PE mitigation audit.
- Run [#1061](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/52657987940), commit `d8f3319b456c8b1447b58d4208c2778a659f93e0`: all workflow steps passed, including the later same-connection simultaneous receive/send cancellation test.
- Run [#1063](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/52658710347), commit `138e4c67664f739c31bdbf06953f3a31d76a3c4c`: all workflow steps passed with the strengthened fatal test asserting runtime shutdown state as well as preservation of the request state.
- All three runs reported `CKARTA_PE_MITIGATIONS_OK flags=00000160` for debug and release (HIGH_ENTROPY_VA, DYNAMIC_BASE, NX_COMPAT) and `CKARTA_PE_IMPORT_CLOSURE_OK roots=2`. Run #1061 exercised the fatal-status regression (expected diagnostic for status 7), `CKARTA_SMOKE_OK`, and both `CKARTA_BUILD_OK` modes; run #1063 repeated the suite with the additional controlled-shutdown flag assertions.

These runs verify the changed source/test/build state at their exact commits. This report/work-state update is documentation-only and does not change the tested source. The remaining gates below are still unverified.

## Remaining gates

1. Review and resolve any new Windows CI failure; record the exact run and toolchain output.
2. Add broader close-vs-success schedules, peer-reset and multi-connection/global-shutdown drain tests. One same-connection simultaneous receive/send cancellation case is now covered by run #1061.
3. Integrate request/owner/lifetime token validation into production connection completion handlers; current standalone owner only validates runtime key/generation.
4. Integrate Winsock receives/sends with HTTP input/output state machines and add transport framing, pipelining, backpressure and connection-close tests.
5. Implement TLS, SNI/Host/certificate binding and Servlet routing/security constraints only after their owning designs are complete.
6. Verify a separate Windows Clang/LLVM ASan/UBSan profile; do not treat this as UCRT64 GCC coverage.
7. PowerShell isolated-PATH runtime smoke, independent clean-machine launch, fuzzing and reproducible performance benchmarks remain unverified.

## Verified external authority

Normative/API sources recorded in docs/REFERENCE_SOURCES.md include Oracle's Java SE 21 JNI Specification, the Jakarta Servlet Team's Servlet 6.1 specification, Microsoft's PE Format documentation and GNU ld's PE-target options. Apache Tomcat and Debian security advisories are used only to derive Ckarta-specific test ideas, not as proof that Ckarta has the same defects.