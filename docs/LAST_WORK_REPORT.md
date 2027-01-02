# Last work report

## Slice

Added managed-owner scenario 18 to the existing \`iocp-tls-transport\` loopback test executable. No product source, public API/ABI, listener startup, response writer, build target or executable was changed.

- The client writes two complete HTTP/1.1 GET requests in one TLS plaintext sequence.
- The managed owner exposes \`/first\` and then \`MESSAGE_COMPLETE\`; the test verifies that \`/second\` remains in the bounded staging tail while \`response_pending\` is set.
- A direct \`next_event_wait()\` call during \`response_pending\` must return \`-ERROR_BUSY\` and reset all output parameters to their documented empty values.
- After \`response_drained(..., 1)\`, the parser advances and exposes \`/second\`; its completion is then closed using the existing deny-keep-alive transition.
- This tests parser/owner lifecycle and buffered pipeline preservation only. It does not exercise a production response writer, serialize response bytes, or establish wire-level response ordering.

## Baseline and mandatory startup

- Branch: \`UCRT64-dev\`.
- Task-start HEAD: \`1bc7723207d3a6309eec875afd43b096eca71a65\`; recursive tree: 292 entries, not truncated; no open PRs.
- Completed MANDATORY STARTUP in order: the no-extension \`WORKING_RULES\`, \`docs/WORK_PROMPT.txt\`, \`docs/DOCUMENT_MAP.md\`, \`docs/WORK_STATE.md\), live branch/tree/PR/CI checks, specialist owner documents and both existing build/sanitizer logs.
- Compared the executable tree at task start with previously verified source/test commit \`7b1cb135349784b61a2cafba965d9d1084a11231\`; the intervening commits changed documentation and filtered logs only. The prior source/test commit passed workflow #1527 / ID 53245202211, but that baseline does not verify scenario 18.
- The GitHub integration does not expose a local checkout or local working-tree status; neither is claimed.

## Design and source review

- Normative HTTP basis: RFC 9112 §§9.3 and 9.3.2 (persistent connections and pipelining response order): https://www.rfc-editor.org/rfc/rfc9112.html#section-9.3.2
- Re-read pinned Nginx 1.30.4 request execution/finalization/keep-alive paths (\`ngx_http_process_request()\`, \`ngx_http_finalize_request()\`, \`ngx_http_set_keepalive()\`, \`ngx_http_keepalive_handler()\`) and \`ngx_http_copy_pipelined_header()\`.
- Re-read pinned Tomcat 11.0.25 \`Http11Processor.service()\`, \`dispatchEndRequest()\`, \`endRequest()\` and \`Http11InputBuffer.nextRequest()\`. These implementations tie request completion, input-buffer reuse and persistence together; no Nginx event API or Tomcat Java buffer model was copied.
- Static readback of \`ck_net_iocp_tls_http_ingress_next_event_wait()\` confirms outputs are initialized before the \`response_pending\` early return. \`response_drained()\` is the parser-advance boundary. The test waits for both requests to reach the TLS plaintext ring before draining, then checks the retained staging tail.

## Documentation

Updated \`CONNECTION_OWNERSHIP.md\`, \`HTTP_FRAMING_POLICY.md\`, \`REFERENCE_SOURCES.md\`, \`BUILD_SYSTEM.md\`, \`WORK_STATE.md\`, \`WORK_LOG.md\` and \`log/sanitizer.log\`. Replaced this report. \`DOCUMENT_MAP.md\` remains unchanged because canonical ownership and routing did not change. \`log/compile.log\` is not replaced while the new exact-head UCRT64 job is still running.

## Verification

- Source/test commit: \`ecb9a4886f9c483ba15f9fec046fa7d9bebfcf94\`.
- Exact-head workflow #1531 / ID 53248213540: CLANG64 ASan/UBSan job 164899159602 completed successfully. Its log contains \`CKARTA_IOCP_TLS_HTTP_MANAGED_OWNER_18_OK\` and \`CKARTA_CLANG64_ASAN_UBSAN_OK target=x86_64-w64-windows-gnu tests=25\` (25 instrumented native/JNI integration tests).
- At the latest check, UCRT64/OpenJDK 21 job 164899159877 had passed environment verification and was running its Release build. The overall workflow remained \`in_progress\`; exact-head UCRT64 success is not claimed. Status: https://github.com/einekuhmachtmuh/Ckarta/actions/runs/53248213540
- \`log/sanitizer.log\` now contains filtered output from the exact CLANG64 job. \`log/compile.log\` still records the prior successful UCRT64 source/test commit \`7b1cb135349784b61a2cafba965d9d1084a11231\` and scenarios 1–17 only; it is not evidence for scenario 18.
- No local UCRT64/CLANG64 build or test is claimed. Leak detection is disabled in the CLANG64 diagnostic profile; TSan, fuzzing, Servlet 6.1 TCK, clean-machine deployment and benchmark are not claimed.

## Remaining work

The next acceptance boundary is the exact-head UCRT64 job for commit \`ecb9a488...\`. Beyond that, the managed owner still needs a production response writer and HTTP response serialization/status mapping, verified wire-level response ordering and an explicit 408/413 serialization-or-close policy. Other open gates remain in \`CONNECTION_OWNERSHIP.md\`: deadline/acknowledgement/cancellation races, exactly-once decoded-byte retry/ack accounting, concurrent memory reservation and rollback, broader producer/read/reset schedules, and coordinator/event-loop quiescence. Production listener admission remains blocked; Servlet dispatch, request identity/BodySource lifetime, principal mapping and startup partial-failure rollback are not complete.
