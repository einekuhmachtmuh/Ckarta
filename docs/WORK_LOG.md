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

## 2026-12-29 — Split UCRT64 preflight from main

- Created `UCRT64-dev` from the pre-rollback main state `abca5c2c31478e223aa246a3579d380a996029ed`; the branch retains the prior UCRT64 preflight and its pthread research correction.
- Reverted `abca5c2c31478e223aa246a3579d380a996029ed` on `main` with commit `06ac80ad9ca6291670c189ecb336faafdbad6e4c`, restoring the three files changed by that preflight commit to their parent versions.
- Repository tree inspection found no `scripts/build.sh` and no UCRT64-specific build-script commit on the inspected main history; therefore there was no build-script file/change to revert.
- Older Win32/socket research and migration experiments were not reverted: they predate this UCRT64 task and include their own historical revert commits.
- Registered `UCRT64-dev` as the active work branch in main's WORK_STATE. No source, tests, Makefile, build script, or CI configuration was changed.
