# Last work report

## Slice

Integrated the standalone TLS-decrypted HTTP/1.1 ingress owner with the process-level IOCP shutdown coordinator. Registered protocol owners are closed and drained before generic TLS transports and ordinary consumer entries, preserving request/body borrow release and exactly-once transport/lease/registry-connection retirement.

## Baseline and startup

- Followed `WORKING_RULES` MANDATORY STARTUP: read root rules, WORK_PROMPT, DOCUMENT_MAP and WORK_STATE; queried live branch/commits, open PRs and CI; routed the task to connection ownership, event backend, thread model, build system, project contracts and evidence rules; read the prior sanitizer log and relevant source/test/build files.
- Branch: `UCRT64-dev`. No open PRs were returned. The prior verified source baseline was `5da7ae3a8b5756197b8e983d4b6333c01a05ee15`; branch comparison showed two documentation/log-only commits beyond that baseline before this slice. The GitHub connector did not expose a recursive repository tree or direct branch-head SHA, so those facts are not claimed.
- The prior `log/sanitizer.log` was read. It records the preceding 25-executable CLANG64 ASan/UBSan run and is not evidence for this slice.
- The GitHub connector provides repository file and Git operations, not a local working tree or MSYS2 shell. No local build/test is claimed.

## Implementation

- Added `ck_net_iocp_network_shutdown_protocol_owner_t` storage, bounded by registry capacity, plus `ck_net_iocp_network_shutdown_register_tls_http_ingress()`.
- Registration validates the ingress owner's active registry lease, exact handle/generation, runtime, TLS session and completion-handler/context pair. It rejects duplicate protocol owners and rejects registering an embedded TLS transport separately from its protocol owner; generic TLS registration performs the reciprocal duplicate check.
- Added retryable protocol-owner draining before generic TLS transport draining and consumer drain. The coordinator invokes ingress shutdown, which closes protocol admission and returns BUSY while request/body borrows remain. After explicit borrow release/acknowledgement, retries abort/drain TLS while workers remain live and allow the ingress owner to release the lease, retire the registry handle, destroy/free the connection and release staging.
- Extended `tests/net/ck_iocp_network_shutdown_test.c` to create a protocol-owner state around a started TLS transport, hold an exposed request borrow, verify the coordinator closes the owner and returns BUSY, release the borrow, and verify protocol-owner drain completes before generic TLS/consumer drain.
- Updated `scripts/build.sh` and `scripts/build-clang64-sanitizers.sh` so the existing `iocp-network-shutdown` target links `ck_net_iocp_tls_http_ingress.c` and `ck_http_tls_authority.c`. No new executable was added.

## Contract and research decisions

- The TLS/HTTP owner is registered through the protocol-owner API only; its embedded TLS transport must not also be registered. A single connection identity cannot occur in both owner tables.
- The coordinator's active-call gate serializes coordinator operations, not ingress API calls. The caller must externally serialize `run()` with ingress operations and exclude event waiters/other API entrants before final reclamation. Existing borrowers may release/ack after the first shutdown attempt marks the owner closing.
- Protocol-owner shutdown precedes generic TLS shutdown and consumer drain; IOCP workers remain active until all protocol and transport completions/callback pins have quiesced. No second WSARecv or completion handler is installed.
- The existing pinned NGINX 1.30.4/Tomcat 11.0.25 request-input, body-consumption, pipeline-preservation, timeout and connection-lifecycle reviews remain applicable. This slice changes only Windows process-level owner registration/drain; no Java/JNI/JVM behavior changed, so no OpenJDK source trace was required. No upstream implementation code was copied.
- `DOCUMENT_MAP.md` remains unchanged because CONNECTION_OWNERSHIP, EVENT_BACKEND, THREAD_MODEL and BUILD_SYSTEM already own the affected contracts and test routing.

## Verification

- The current source/header/test/build-script files were fetched before modification; GitHub update operations returned commit/blob SHAs for each changed path.
- Static checks performed by transformation: registration/drain declarations and definitions were added; test includes the ingress API; both build profiles link ingress and authority-validator sources; documentation records protocol-before-TLS-before-consumer ordering. A full post-edit diff and compiler validation remain pending.
- Exact-head Windows UCRT64 and CLANG64 CI for the final slice is pending. No local MSYS2 execution, sanitizer pass, fuzz campaign, TSan run, Servlet 6.1 TCK, clean-machine deployment or benchmark is claimed.

## Next slice

Implement the serialized TLS/HTTP event owner and its deadline/resource policy: handshake/header/body-progress/body-idle/keep-alive deadlines, declared and decoded body quotas, per-request/global memory budgets, downstream backpressure and HTTP connection reuse decisions. Keep production listener admission fail-closed until those policies and production response/Servlet integration are tested.
