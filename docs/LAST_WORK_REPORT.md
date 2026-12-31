# Ckarta documentation consolidation — 2026-12-31

## Scope

Documentation-only cleanup of `UCRT64-dev`. No native/Java source, tests, build scripts, product behavior or public ABI were changed.

## Baseline and mandatory startup

- Baseline HEAD: `d9ed8754289c563f944febb8c8c675727717fe88`.
- Re-read root `WORKING_RULES`, `docs/WORK_PROMPT.txt`, `docs/DOCUMENT_MAP.md`, `docs/WORK_STATE.md`, live branch/tree/PR/CI, latest handoff and the complete documentation tree by headings.
- Exact source/test baseline Actions run #1335 / ID `52916411532` passed on the baseline HEAD: UCRT64/JDK 21 setup, environment verification, Debug Build/test, Release build, Clean and post-job cleanup. This run verifies the baseline source/test commit, not the subsequent documentation-only commit.

## Changes

- Shortened and reconciled README, ARCHITECTURE, HOT_PATH_REVIEW and WORKING_TREE around the actual boundary: JNI/software-completion executable smoke versus standalone tested Winsock/IOCP/HTTP/TLS components that are not started by production `main()`.
- Replaced the 40-section WORK_STATE chronology with a current snapshot of product/build state, component boundaries, verified source/test baseline and pending gates. Historical detail remains in append-only WORK_LOG.
- Simplified CONCURRENCY_MODEL into a high-level map that routes lock/thread details to THREAD_MODEL, CONNECTION_OWNERSHIP and EVENT_BACKEND. Removed dated CI run details from specialist contracts while preserving technical invariants and test scope.
- Updated BUILD_SYSTEM, HTTP_FRAMING_POLICY, HTTP_RESPONSE_STATE, SECURITY_BASELINE and JNI_ABI to remove stale/duplicated status statements and retain current limitations. Updated REFERENCE_SOURCES, DOCUMENT_CONTROL and DOCUMENT_MAP so document ownership and external-source evidence have a single routing authority.
- Retired `docs/COMPLETION_NOTIFICATION_RESEARCH.md`; its software queue contract already belongs to THREAD_MODEL and network IOCP contract to EVENT_BACKEND.
- Retired `docs/CONSISTENCY_AUDIT_2026-09-10.md`, `docs/CONSISTENCY_AUDIT_2026-09-10_FOLLOWUP.md` and `docs/WIN32_SOURCE_AUDIT_2026-09-10.md`. Their old Linux/main-era source paths and implementation status are no longer current; valid platform principles are in PROJECT_CONTRACTS/REFERENCE_SOURCES and commit history retains the original audits.
- Kept `secure_advice.txt` as a historical source review. SECURITY_BASELINE now warns that its old 32-finding count is not a current vulnerability count; current disposition is determined from the present source/tests and canonical owners.
- Appended this session to WORK_LOG and updated DOCUMENT_MAP/WORK_STATE.

## Files changed

See the commit diff and the updated DOCUMENT_MAP. Key affected owners: README; DOCUMENT_MAP; REFERENCE_SOURCES; WORK_STATE; WORK_LOG; LAST_WORK_REPORT; WORKING_TREE; ARCHITECTURE; HOT_PATH_REVIEW; CONCURRENCY_MODEL; CANCELLATION_MODEL; CONNECTION_OWNERSHIP; EVENT_BACKEND; JNI_ABI; HTTP_FRAMING_POLICY; HTTP_RESPONSE_STATE; BUILD_SYSTEM; SECURITY_BASELINE; DOCUMENT_CONTROL.

## Verification

- Re-read changed documents against the source/current state and cross-checked their references, indexes and local links.
- Confirmed the retired files are no longer referenced by active indexes or current documents; historical references in append-only WORK_LOG are intentional provenance.
- No product build/test was run because this change does not alter source, tests or build inputs. The last exact source/test baseline CI result is run #1335 above.


## Final readback corrections

A final cross-document readback corrected remaining stale run numbers and pre-implementation wording in EVENT_BACKEND/THREAD_MODEL, and explicitly distinguished socket I/O completion routing from application request-level completion routing in JNI_ABI. The component-level process network shutdown coordinator is implemented/tested (including registered TLS owners); production main() startup and Java/JNI/JVM-coordinated shutdown remain pending. SECURITY_BASELINE heading numbering and the DOCUMENT_MAP evidence section title were also corrected. These follow-ups remain documentation-only.
