# Ckarta implementation report — 2026-12-30

## Verified baseline before end-to-end follow-up

- Branch: UCRT64-dev.
- RT-2 exact-commit Windows UCRT64 run #1238 passed commit 4dcbf527b1700181eb45778af223d3ba3d67b08b.
- RT-6 exact-commit Windows UCRT64 run #1240 passed commit fcbb48e7da6c88ddce76232e50a9d70cbbc2d943; docs-only follow-up run #1241 passed commit dcc9ef5f022078b1dcb3531b0bafec0f16d168e1.
- JAVA-9 unit/C split tests passed exact commit ff2db88408c2ec6d4b99f873b7e0f4dea35fc60d in Windows UCRT64 run #1242. This first pass used a fake Java publisher and a synthetic native completion record.
- Product remains Windows x64 / MSYS2 UCRT64 JNI/software-completion smoke and standalone IPv4 IOCP components, not a production HTTP/Servlet server.

## Implemented

- Citation/evidence requirements were operationalized in docs/rules/EVIDENCE_AND_VERIFICATION.md, reached from WORKING_RULES and docs/WORK_PROMPT.txt.
- RT-2 native executor saturation integration checks FAILED / RESOURCE / RESOURCE_EXHAUSTED / HTTP 503 and no completion publication.
- RT-6 deterministic barrier regression verifies unreadable error record during FAILING and exclusive failure publication.
- JAVA-9 reflects the JNI entrypoint modifier/signature contract; task RuntimeException maps to APPLICATION, while task Error attempts INT32_MIN fatal publication and rethrows the same Error. Publisher failure is suppressed without replacing the original Error.
- Added a further end-to-end integration: accepted Java AssertionError task invokes the actual registered private native callback, native queue delivers the fatal record for a matching RUNNING request, C requests controlled shutdown, and the test verifies JVM/runtime teardown despite the expected fatal shutdown status.

## Verification status

- The split JAVA-9 unit/C tests passed run #1242. The new end-to-end callback integration is pending its exact-commit Windows UCRT64 workflow.
- No local MSYS2 UCRT64, Windows JVM or Windows command execution is claimed.

## Remaining

- Verify the end-to-end Java Error callback handoff in Windows UCRT64 CI; inspect marker, job logs, all steps and exact workflow HEAD SHA.
- Production listener/worker wiring, cross-layer network request identity, global network completion drain, HTTP/Servlet integration, TLS, Servlet TCK, fuzz/sanitizer, repeatable benchmarks and clean-machine deployment remain separate acceptance gates.

## User-side verification

After syncing the verified commit, run make clean && make test && make release && make clean in MSYS2 UCRT64 with Windows JDK 21. This environment did not execute those commands.
