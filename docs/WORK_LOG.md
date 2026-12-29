# Ckarta Work Log

Append-only record. Add one concise entry per completed work session; keep technical detail in the owning specialist documents.

## 2026-12-29 — Work-document architecture restructuring

- Read the former long-form root rules, all 46 initial docs files, and the relevant Numanoit and Silk reference entry/index/status documents.
- Replaced the large root rules file with a concise plain-text startup entry and preserved all 25 original rule sections in four detailed files under docs/rules/.
- Added docs/WORK_PROMPT.txt and docs/DOCUMENT_MAP.md, and synchronized README, WORK_STATE, WORKING_TREE, and the handoff workflow.
- Scope: documentation/workflow structure only. No C/Java source, build scripts, tests, CI configuration, or runtime implementation changed.
- No build or executable tests were run for that documentation-only task.

## 2026-12-29 — Root rules rename and authoring standards

- Replaced the root rules entry with extensionless WORKING_RULES, written fully in English as plain text.
- Added docs/MARKDOWN_LATEX_RULES.txt and docs/NAMING_CONVENTIONS.txt as the canonical plain-text standards for Markdown/LaTeX and Ckarta naming/formatting.
- Adapted naming rules to the existing ck_/CK_/CKARTA_ and Java org.ckarta conventions; no source identifiers were mass-renamed.
- Updated the document map, startup prompt, README, state, references, detailed rule ownership, and every current document path reference found in the repository search review.
- Fixed a malformed DOCUMENT_MAP table row and kept a single owner for naming rules by delegating from PROJECT_CONTRACTS.
- Verified that the former extension-bearing root path is absent from the live tree and fetches as 404; the extensionless file and both new standards are present.
- Read back the root entry and both new standards; all are English-only and use plain-text structure. Verified both standards are indexed in DOCUMENT_MAP and WORK_PROMPT.
- Compared the task-start and final path/doc commit: changed paths are limited to WORKING_RULES rename, README, and docs. No C/Java source, tests, Makefile, build scripts, or CI files changed.
- No build or executable tests were run because no executable input changed. GitHub code-search snippets remained tied to an older commit snapshot and were not treated as current content.

## 2026-12-29 — UCRT64 portability preflight

- Re-read the mandatory startup documents and routed the task through the Win32/Linux platform, event backend, connection ownership, thread model, and toolchain contracts.
- Verified live `main` baseline `af29b873c567456f500481c6bcd5c8109178d232`; no open PRs were present. The `build-smoke` run for that exact HEAD (`52499953689`) was still `in_progress`, so the Linux verification gate was not marked passed.
- Performed a targeted, not repository-wide, source review of the socket boundary, listener, connection, registry, HTTP reader, output writer, event loop, and their related tests. Confirmed that the shared socket contract still exposes POSIX `int` handles/`ssize_t` and that reader/writer code interprets `errno` directly.
- Confirmed that registry implementation uses pthread mutex APIs, the connection race test uses pthread create/join, and the Makefile applies `-pthread` through shared build flags. Corrected the obsolete contrary statement in `PTHREAD_COMPATIBILITY_RESEARCH.md`; the UCRT64 PE import result remains unverified.
- No C/Java source, tests, Makefile, build script, or CI configuration was changed. No UCRT64 build, Windows runtime test, dependency/import audit, or new Linux test run was performed. The socket-handle migration remains gated on a passing current-HEAD CI run and the subsequent complete source rescan.

## 2026-12-29 — Preserve UCRT64 preflight on UCRT64-dev

- Created `UCRT64-dev` from the then-current main HEAD `abca5c2c31478e223aa246a3579d380a996029ed`, preserving the previous UCRT64 portability preflight commit and its three documentation changes.
- This branch is the active workspace for subsequent UCRT64 work. No source/build/test/CI implementation is implied by the branch creation.
- No pull request has been opened.

## 2026-12-29 — UCRT64 and build-system documentation contract

- Read the UCRT64-dev startup/routing documents, current Makefile, Linux CI workflow, platform/socket/event/thread/pthread research, project/runtime/evidence rules, naming and Markdown rules.
- Verified this branch has no `scripts/` directory or `scripts/build.sh`; root Makefile uses Linux JNI paths, ELF rpath, colon Java classpaths and shared `-pthread` flags. Existing workflow configures Ubuntu 24.04/OpenJDK 21 only; no UCRT64 branch run existed at task start.
- Added `docs/BUILD_SYSTEM.md` as canonical owner for `scripts/build.sh debug|release|clean`, C preprocessor compile-out, Java build-time source generation, test isolation, UCRT64 preflight, JNI link/load, runtime DLL dependency policy and verification.
- Expanded Win32/Linux platform policy to distinguish MSYS2 build tools, UCRT, MinGW support DLLs and forbidden MSYS/Cygwin runtime dependency; documented preferred native Win32/Winsock APIs, distinct handles/errors and QueryPerformanceCounter-based interval timing.
- Specified Java debug source markers and their debug/release/test generation rules; the generator remains unimplemented.
- Synchronized project compiler/platform contracts, pthread and thread implementation guidance, event/completion backend routing, WORK_STATE gates, DOCUMENT_MAP and README status.
- Documentation only: no C/Java source, Makefile, build script, tests or CI workflow changed. No Linux build/test, UCRT64 compile, PE import audit or clean Windows runtime test was performed.
- UCRT64 runtime independence and Windows build remain unverified; these docs define acceptance criteria rather than report implementation completion.

## 2026-12-29 — Index BUILD_SYSTEM in canonical document map

- Re-read branch \`WORKING_RULES\`, startup/workflow instructions, DOCUMENT_MAP, WORK_STATE, DOCUMENT_CONTROL, Markdown rules, and BUILD_SYSTEM.
- Found BUILD_SYSTEM was already listed in task routing but its separate ownership section had been appended after the document-change rules as section 11.
- Moved the Build system and toolchain owner entry before task routing, renumbered subsequent sections, and retained the existing build task route.
- Added BUILD_SYSTEM to WORK_STATE's authority-entry list; no new procedure or technical contract was duplicated.
- Documentation/index-only change. No source, build, test, or CI files changed; no build or executable tests were run.


## 2026-12-29 — UCRT64 readiness and response-workflow review

- Re-read the branch startup rules, work prompt, document map, work state, build contract, Win32/Linux platform research, event backend, pthread/thread contracts, and naming rules.
- Added the concise user-facing response and UCRT64 local-test handoff rule to the canonical `docs/WORK_PROMPT.txt`; did not duplicate it in the compatibility-only CODEX prompt.
- Reorganized WORK_STATE's next-gate sequence, removed duplicated stale Linux follow-up numbering, and made the still-pending main Linux CI prerequisite explicit.
- Clarified that BUILD_SYSTEM section 9 records a historical source baseline, not live branch state.
- Confirmed `scripts/build.sh` is absent; root Makefile remains Linux-oriented; current socket/event/notification implementation still contains POSIX/Linux assumptions; Windows IOCP/thread/JNI implementation and UCRT64 execution verification remain incomplete.
- The current main HEAD's `build-smoke` run was still queued at review. Per the existing WORK_STATE readiness gate, no source/build implementation was started before that Linux baseline was verified.
- No C/Java source, tests, Makefile, build script, or CI workflow changed. No build or executable tests were run. Existing Linux backend sources were retained because they remain the Linux executable baseline and regression reference.


## 2026-12-29 — UCRT64 specialist-document consistency pass

- Read the completion-notification research, historical Win32 source audit, connection-ownership contract, README, document-control rules, and Markdown authoring standard against the current UCRT64 source baseline.
- Corrected the duplicated/out-of-order section numbers in `docs/COMPLETION_NOTIFICATION_RESEARCH.md`; the Linux eventfd decision and future Windows IOCP boundary remain separately described.
- Kept `docs/WIN32_SOURCE_AUDIT_2026-09-10.md` as a dated historical audit, not current status. No Linux backend source was deleted because the Linux socket/event implementation and tests remain the active executable backend and regression reference.
- Reconfirmed that the current `main` root WORKING_RULES is the authoritative work-rule entry and that main's latest `build-smoke` run was still pending at the final review.
- Documentation only; no C/Java source, tests, build scripts, Makefile, or CI workflow changed. No build or executable tests were run.
