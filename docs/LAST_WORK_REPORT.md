# Latest Work Report — 2027-01-02

## Scope and baseline

Investigated the response-owner exact-head CI failures on `UCRT64-dev`, starting from branch HEAD `ac2cdb9c85e92c177b88abfa1e7fe8dfa5bb5b92`. The Scenario 19 correction at `c34fdd5ac53af4af7ba6967b1b4d21cd04bc2d20` remains verified by workflow #1570 / ID 53289884437 in UCRT64/OpenJDK 21 and CLANG64 ASan/UBSan.

## CI failure diagnosis and corrections

- #1578 / ID 53293609672 compiled both Windows profiles and failed scenario 20 at line 2140: terminal ingress `response_drained()` cleared `request_exposed` but left the one-current-request `request_bound` gate set. Commit `ac2cdb9c85e92c177b88abfa1e7fe8dfa5bb5b92` clears both flags in the terminal branch.
- #1579 / ID 53294316132 tested that fix. UCRT64 passed toolchain setup and compilation, then reached scenario 20 and failed at line 2144. The test expected the ingress-only memory reservation while the response owner remained initialized. The owner contract keeps its fixed-buffer reservation until successful owner destroy. The test now checks ingress + response-owner reservation before destroy and ingress-only reservation after destroy. No production memory lifetime was shortened.
- #1579 CLANG64 status at this handoff: PENDING; its native test step was still running when the UCRT64 failure was retrieved. Corrected exact-head CI remains PENDING.

## Current component boundary

The managed TLS request bridge and component response owner remain standalone. Scenario 20 covers pipelined HEAD then GET wire responses, immutable response snapshot, identity/generation/sequence checks, WANT/fence gating and terminal close-required behavior. The response owner does not initiate TLS/TCP close. Production request registry/token issuance, worker/Servlet dispatch, startup rollback, complete 204/205/304 wire coverage, cancellation/terminal SEND failures and RFC 9112 §9.6 staged TCP read-drain remain open.

## Next research slice

The staged close design must use one existing transport/IOCP owner, preserve the TLS close-notify/write-fence ordering, then half-close only the TCP send direction and continue bounded receive-side draining without parsing or admitting further HTTP requests. The exact read-drain timeout/byte ceiling and behavior on peer EOF, reset, TLS close_notify, receive error and deadline expiry must be specified before code; do not invent product configuration defaults. Production listener admission remains disabled.

## Verification limits

- Exact-head #1578 failed only after both profiles compiled; see scenario 20 assertion above.
- Exact-head #1579 UCRT64 failed at the response-owner reservation-lifetime assertion; CLANG64 remained PENDING at diagnosis.
- Local MSYS2/UCRT64 build/test: NOT RUN. The GitHub integration cannot inspect or execute the user's local checkout.
- `log/compile.log` and `log/sanitizer.log` were read. They contain older hosted output and were not changed or represented as evidence for the latest HEAD.
