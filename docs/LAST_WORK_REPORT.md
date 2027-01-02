# Last work report

## Slice

Implemented the TLS transport's serialized application plaintext-write operation and a single-active cumulative ciphertext outbound fence. The new path stays inside the existing per-connection TLS transport; it does not install a second socket reader, sender or IOCP completion handler.

## Baseline and mandatory startup

- Branch: `UCRT64-dev`; starting remote HEAD: `52b195ef6025fe5ab4c1adb0d1d18e06079b1f54`; recursive tree: 292 entries, not truncated.
- Completed MANDATORY STARTUP in order: no-extension root `WORKING_RULES`, `docs/WORK_PROMPT.txt`, `docs/DOCUMENT_MAP.md`, `docs/WORK_STATE.md`, live branch/tree/PR/CI checks, routed canonical owners, relevant source/tests and prior verification logs.
- No open PRs were returned. Workflow #1534 / ID 53251015565 passed on the starting HEAD. It predates this source/test change and is not evidence for the new code.
- The user's statement that Git Desktop/local clone was synchronized at task start is accepted. The GitHub connector does not expose the local checkout or Windows MSYS2 environment; no local status/build/test is claimed.

## Implementation

- Added `ck_net_iocp_tls_transport_write_plaintext()`, `ck_net_iocp_tls_transport_write_event()`, `ck_net_iocp_tls_transport_outbound_fence_drained()` and `ck_net_iocp_tls_transport_release_outbound_fence()`.
- One TLS application write and one unreleased fence are permitted per session. WANT_READ/WANT_WRITE requires the exact same immutable pointer, size and bytes; the separate write event signals retry progress. The transport suppresses interleaved SSL_read_ex while an application write retry is pending.
- The fence accounts for ciphertext already submitted plus the remaining TLS BIO bytes. The completed counter advances only when the connection owner retires the final whole logical SEND result, after any physical partial WSASend continuation. Overflow, mismatched byte count, synchronous submission failure and terminal I/O error fail the transport closed.
- Local fence drain means successful Winsock/IOCP logical SEND completion only. It does not prove peer receipt or peer-application processing. The source buffer is borrowed only while WANT retry is pending and is no longer needed after CK_TLS_OK.
- Moved the existing 16 MiB TLS write limit into the public engine header.

## Test coverage added

Extended the existing `iocp-tls-transport` loopback source:
- Two sequential HTTP response byte blocks are sent through TLS; the client verifies the exact decrypted bytes after each corresponding fence drains.
- Fences must increase monotonically. Overlapping writes, an unknown/stale token and early release are rejected.
- The TLS 1.2 path sends 128 KiB while the test sets a 1 KiB physical WSASend chunk cap; it requires at least one TLS write retry, records internal partial-send continuation and verifies the later fence is greater.

These tests have not yet been built or run. Even when they pass, they establish the transport primitive only, not request-bound response ordering or managed ingress `response_drained()`.

## Design and external-source review

- OpenSSL 4.1 `SSL_write` documentation: successful writes are all-or-nothing unless `SSL_MODE_ENABLE_PARTIAL_WRITE` is enabled; WANT_READ/WANT_WRITE retry requires the same arguments. The current Ckarta context does not enable partial-write mode.
- Microsoft Learn `WSASend`: overlapped operations may complete immediately or via `WSA_IO_PENDING`; send storage must remain valid; successful completion does not establish that the peer received the data.
- Rechecked pinned NGINX 1.30.4 TLS write/retry handling and Tomcat 11.0.25 output/finalization. The applicable lifecycle distinction is retained; no Linux event API or Tomcat Java buffer abstraction was copied.
- No Java/JNI/JVM behavior changed, so no OpenJDK/HotSpot trace was applicable.

## Documentation

Updated `HTTP_RESPONSE_STATE.md`, `CONNECTION_OWNERSHIP.md`, `EVENT_BACKEND.md`, `THREAD_MODEL.md`, `ERROR_STATE_MATRIX.md`, `REFERENCE_SOURCES.md`, `WORK_STATE.md` and `WORK_LOG.md`. `DOCUMENT_MAP.md` remains unchanged because routing/ownership did not change. Manual build/sanitizer logs remain unchanged because no new test result exists.

## Verification

- Source blobs were reviewed after creation; test-only instrumentation is guarded by `CKARTA_TEST_BUILD`, which `scripts/build.sh` supplies to each native test compile.
- Starting-head workflow #1534 passed before these changes; it does not verify this slice.
- No new compile, test, hosted CI, local UCRT64/CLANG64, sanitizer, fuzz, TSan, peer-delivery or benchmark result is claimed. Exact-head UCRT64 and CLANG64 verification is pending.
- Production listener admission remains disabled. The request-bound TLS HTTP response adapter, generation/request identity, managed pipeline release, 408/413 response-or-close policy, response headers, Servlet facade and production request dispatch remain unimplemented.

## Next work

First obtain exact-head UCRT64 Debug/test + Release/clean and CLANG64 ASan/UBSan results for this source/test slice and correct any failures. Then implement the TLS-aware response adapter that owns serialized response bytes, binds request/connection identity, waits for the matching local fence and calls managed ingress `response_drained()`. Add two-pipelined-request/two-response wire-order tests and the explicit 408/413 policy before integrating production request/Servlet dispatch.
