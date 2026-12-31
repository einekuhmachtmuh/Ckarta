# Ckarta process-level IOCP TLS shutdown ownership — 2026-12-31

## Slice

Integrate detached per-connection TLS transports into the existing retryable process-level IOCP network shutdown coordinator. This does not wire the network stack into production `main()`, add listener/TLS configuration, or lift the peer-authentication gate.

## Baseline and startup

- Repository: `einekuhmachtmuh/Ckarta`, branch `UCRT64-dev`.
- Baseline HEAD: `5611a56a62b14a3026d231dca5f0242a0e8fb79d`.
- The exact baseline Windows UCRT64 Actions run #1330 passed; it is not verification of the new slice.
- Completed the mandatory repository startup: root `WORKING_RULES`, `docs/WORK_PROMPT.txt`, `docs/DOCUMENT_MAP.md`, `docs/WORK_STATE.md`, recent commit/branch/tree/PR/CI review, and the applicable event, ownership, cancellation, thread, security, build and reference owners.
- No open PR was found. This editing environment cannot run the Windows MSYS2 UCRT64 toolchain or Winsock tests locally.

## Implementation

- Added consumer queued-lease handoff without HTTP input initialization or first WSARecv. The operation checks registry/handle identity and requires an open, idle connection with no handler, operation, result or callback pin.
- Added TLS transport initialization from a transferred lease. Ownership moves only after session initialization and exact completion-handler installation succeed; on failure the caller retains the lease.
- Extended the process shutdown coordinator with a registry-capacity-bounded TLS-owner table and an explicit registration API. It validates the runtime/registry, exact handler/context and unique generation handle. A persistent first-run barrier rejects registration after shutdown has begun, even when a run must be retried. Successful registration transfers exclusive teardown responsibility.
- Added a retryable TLS drain phase after acceptors stop and before ordinary consumer drain: retry abort initiation until socket close starts; then keep workers alive for cancellation completions; wait for result/operation/dispatch/callback references; clear the handler; destroy the TLS session; release the lease; retire the saved registry handle; destroy/free the connection. Busy owner phases remain recorded for safe retry.
- Extended the Windows loopback test with a real TLS 1.2 handshake and encrypted request-data decryption, followed by coordinator-triggered abort, while one HTTP body borrow, another pending RECEIVE and a fourth queued connection exercise the existing consumer drain.

## Files

Native: `ck_iocp_connection_consumer.[ch]`, `ck_iocp_tls_transport.[ch]`, `ck_iocp_network_shutdown.[ch]`, `tests/net/ck_iocp_network_shutdown_test.c`, `scripts/build.sh`.

Docs: `WORKING_TREE.md`, `CKARTA_FUNCTION_FLOW.md`, `EVENT_BACKEND.md`, `CONNECTION_OWNERSHIP.md`, `CANCELLATION_MODEL.md`, `THREAD_MODEL.md`, `SECURITY_BASELINE.md`, `BUILD_SYSTEM.md`, `WORK_STATE.md`, `WORK_LOG.md`, this report.

## Contracts retained

- Workers remain alive until TLS cancellation completions, callback pins, operations and results are drained.
- A TLS transport moved from the consumer queue must be registered before the first shutdown run; otherwise it remains an external owner and the active-connection gate blocks completion.
- No connection/lease/session is reclaimed by guessing. The TLS session/handler and lease are released before registry retirement and connection destruction.
- RFC 9112 HTTP framing, production main wiring, peer trust/time/revocation/reference-identity/SNI-Host/mTLS policy, and Java/JNI/JVM lifetime contracts are unchanged.
- Existing pinned Nginx 1.30.4 and Tomcat 11.0.25 TLS pump/endpoint-shutdown references remain the bounded upstream baseline. No upstream source was copied. DOCUMENT_MAP remains unchanged because ownership stays within existing canonical domains.

## Verification

**Exact-head Windows UCRT64 CI passed**

GitHub Actions run #1331 (ID `52912278433`) completed successfully on exact implementation commit `70bae5110a666754803f2d061ec37920567d2cdb`. The new `CKARTA_IOCP_NETWORK_SHUTDOWN_TLS_TRANSPORT_DRAIN_OK` marker and the existing ACTIVE_DRAIN_RETRY/GLOBAL_DRAIN markers each appeared exactly once. Debug `Build and test`, Release build, PE import-closure audits, app-local OpenSSL load probe, Clean generated build and post-job cleanup all passed. No local MSYS2/Winsock execution, sanitizer run or fuzz run is claimed.