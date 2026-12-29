# Last Work Report — 2026-12-29

## Scope and baseline

Renamed the repository-root work entry point and added two plain-text documentation standards. Task-start Ckarta main HEAD: `1e18585e6f59408b71e83adfa268d2c79eb18f9e`. Final main commit for the atomic path/doc update: `66f15e341d1e55d90b1939736557c1866d480992`.

Reference sources inspected:
- Numanoit startup and document-index model.
- Silk `native-armv8-dev` branch at `ddb238d3ae8a5d551f9efb585e422c0ffed51e72`.
- Silk `docs/GITHUB_MARKDOWN_LATEX_RULES.txt`.
- Silk `docs/android/NAMING_CONVENTIONS.md`. The branch-root `docs/NAMING_CONVENTIONS.md` is only a migration notice, not the canonical rule body.

## Changes

1. Renamed the root entry point to extensionless `WORKING_RULES`. It is English-only plain text with no Markdown structure and contains the mandatory startup order, project-wide constraints, document standards, and canonical-owner index.
2. Added `docs/MARKDOWN_LATEX_RULES.txt`, a plain-text standard for GitHub Markdown structure, LaTeX delimiters, MathJax scope, parser safety, and review.
3. Added `docs/NAMING_CONVENTIONS.txt`, a Ckarta-specific plain-text standard for C, Java, JNI, tests, directories, and documentation names. It follows existing `ck_`, `CK_`, `CKARTA_`, `ck_*_t`, Java package/type, Tab, and Allman conventions; it does not copy Silk's project prefix.
4. Updated README, WORK_PROMPT, DOCUMENT_MAP, WORK_STATE, WORKING_TREE, CODEX_PROMPT, REFERENCE_SOURCES, and affected rule/specialist documents. DOCUMENT_MAP indexes both new standards and routes the relevant tasks to them.
5. Updated every current document reference to the old root filename. Delegated C/Java naming and C formatting authority from PROJECT_CONTRACTS to NAMING_CONVENTIONS.txt.
6. Corrected the malformed WORK_LOG row in DOCUMENT_MAP.
7. Replaced this handoff and appended the final verification result to WORK_LOG.

## Repository impact review and verification

- Task-start recursive tree: 227 entries, 165 blobs; 54 existing files under docs were inspected for path and style-rule impact.
- Repository code search identified 21 files containing the former root filename. Each corresponding current document was updated; the direct live-content readback found no remaining occurrence in those files after the handoff/log wording was normalized.
- The old root path is absent from the live tree; fetching that path returns 404. The extensionless root file and both new text rules exist in the live tree.
- The new WORKING_RULES, MARKDOWN_LATEX_RULES.txt, and NAMING_CONVENTIONS.txt were read back. Each is English-only and contains no Markdown heading, list, or fenced-code structure.
- DOCUMENT_MAP and WORK_PROMPT both reference the new rule files. The malformed table row is absent.
- Compared task-start main with the final path/doc commit: every changed path is the root rules rename or a README/docs file. No C/Java source, tests, Makefile, build script, or CI path changed.
- No build or executable tests were run because no executable input changed. This is not a build/test pass claim.
- GitHub code search still returned snippets linked to an older commit snapshot; those snippets were not treated as live content. Current tree, current file readback, and the old-path 404 were used for verification.

## Next-session entry

Read in this order:
1. `WORKING_RULES`
2. `docs/WORK_PROMPT.txt`
3. `docs/DOCUMENT_MAP.md`
4. `docs/WORK_STATE.md`

Then follow the relevant canonical owner in DOCUMENT_MAP. Apply MARKDOWN_LATEX_RULES.txt when editing Markdown and NAMING_CONVENTIONS.txt when changing project-owned identifiers or file names.
