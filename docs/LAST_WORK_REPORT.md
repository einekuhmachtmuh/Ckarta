# Last Work Report — 2026-12-29

## Scope and baseline

Renamed the repository-root work entry point and added two plain-text documentation standards. The task-start Ckarta main HEAD was `1e18585e6f59408b71e83adfa268d2c79eb18f9e`.

Reference sources inspected:
- Numanoit startup and document-index model.
- Silk `native-armv8-dev` branch at `ddb238d3ae8a5d551f9efb585e422c0ffed51e72`.
- Silk `docs/GITHUB_MARKDOWN_LATEX_RULES.txt`.
- Silk `docs/android/NAMING_CONVENTIONS.md`. The root `docs/NAMING_CONVENTIONS.md` is only a migration notice, not the canonical rule body.

## Changes prepared

1. Rename `WORKING_RULES.md` to extensionless `WORKING_RULES`. The replacement is English-only plain text with no Markdown structure and remains the mandatory quick startup/index file.
2. Add `docs/MARKDOWN_LATEX_RULES.txt`, a concise plain-text rule for GitHub Markdown, parser-safe LaTeX, MathJax delimiters, source review, and authoritative references.
3. Add `docs/NAMING_CONVENTIONS.txt`, a Ckarta-specific plain-text rule for C, Java, JNI, tests, directories, and documentation names. It follows existing `ck_`, `CK_`, `CKARTA_`, `ck_*_t`, Java package/type, Tab, and Allman conventions rather than importing Silk's `silk_` namespace.
4. Update README, WORK_PROMPT, DOCUMENT_MAP, WORK_STATE, WORKING_TREE, CODEX_PROMPT, REFERENCE_SOURCES, and detailed rule ownership. PROJECT_CONTRACTS delegates naming and C formatting to the new naming standard.
5. Update all repository search hits for the old root path, including historical audit documents, without changing their technical conclusions. Repair the malformed WORK_STATE/WORK_LOG row in DOCUMENT_MAP.
6. Update WORK_LOG and replace this LAST_WORK_REPORT.

## Repository impact review

The recursive tree at task start contained 227 entries and 165 blobs. The docs subtree contained 54 files plus the rules directory. All docs files were fetched and scanned for the old root filename, existing naming/style references, and LaTeX delimiter patterns. Repository search returned 21 files containing the old root filename; those references were included in the change set. No source, test, build, or CI file contained a required WORKING_RULES path update.

Existing C/Java source examples were inspected to ensure the new naming rule reflects Ckarta rather than copying Silk's conventions. Existing identifiers were not renamed. The current docs contain no broad body of LaTeX expressions requiring migration; no blanket rewrite of existing Markdown content was made. The malformed document-map table row found during inspection was corrected.

## Verification limits

- Prepared changes are documentation/path/index changes only.
- No C/Java source, tests, Makefile, build scripts, CI workflows, or runtime files were modified.
- No build or executable test was run. This is not a build/test pass claim.
- The final tree/ref update and post-commit path/index checks must be completed before treating the rename as committed.

## Next-session entry

Read in this order:
1. `WORKING_RULES`
2. `docs/WORK_PROMPT.txt`
3. `docs/DOCUMENT_MAP.md`
4. `docs/WORK_STATE.md`

Then follow the relevant canonical owner in DOCUMENT_MAP. Apply MARKDOWN_LATEX_RULES.txt when editing Markdown and NAMING_CONVENTIONS.txt when changing project-owned identifiers or file names.
