CKARTA WORKING RULES
Quick entry — mandatory for every human or automated work session.

PURPOSE
These rules are the repository-wide engineering baseline. They define how to work, decide, verify, and preserve project state. Topic-specific canonical documents remain the authority for their own contracts.

START EVERY TASK IN THIS ORDER
1. Read this file.
2. Read docs/WORK_PROMPT.txt.
3. Read docs/DOCUMENT_MAP.md.
4. Read docs/WORK_STATE.md.
5. Read only the canonical documents routed by DOCUMENT_MAP for the task.

LIVE BASELINE
- Check the live branch, HEAD, working tree, relevant commits/PRs, CI, and external source pins before relying on a saved status.
- Current source and reproducible evidence outrank conversation history, old reports, and assumptions.
- Never treat a plan, proposal, source inspection, smoke test, or partial result as proof of a stronger implementation or compatibility claim.

ENGINEERING RULES
- Preserve the approved C/Java/JNI/Servlet boundaries and all applicable standards, ownership, lifetime, concurrency, security, ABI, and platform contracts.
- Do not implement a feature by bypassing its canonical design, evidence, or readiness gates.
- Before changing code or documents, inspect affected callers, dependencies, tests, and canonical owners. After changing them, verify the diff and all affected references.
- Never invent facts, sources, quotations, authors, versions, test results, benchmarks, or completion status. Mark uncertainty UNKNOWN, PENDING, or BLOCKED.
- Keep one canonical owner for each lasting rule, design, research result, or status. Cross-reference rather than duplicate.

DOCUMENT POLICY
- Any document edit or addition MUST be concise, non-duplicative, logically clear, and optimized for long-term maintenance.
- Replies and documents MAY use English to save the compute otherwise spent translating technical material. Preserve source identifiers and official terminology.
- Update DOCUMENT_MAP whenever document ownership, routing, or structure changes. Keep WORK_STATE current; WORK_LOG append-only; LAST_WORK_REPORT is replaced at each handoff.

REQUIRED USER-REQUESTED PRINCIPLES
- 「回答和選寫文件可以為了節省翻譯所需的算力而使用英文。」
- 「任何文件的修改跟新增都須秉持著精簡不重複且邏輯清晰的最優化原則。」

DETAILED RULES
- docs/rules/DOCUMENT_CONTROL.md
- docs/rules/PROJECT_CONTRACTS.md
- docs/rules/RUNTIME_ENGINEERING.md
- docs/rules/EVIDENCE_AND_VERIFICATION.md

DOCUMENT ROUTING AND TASK PROCEDURE
Follow docs/DOCUMENT_MAP.md and docs/WORK_PROMPT.txt. If rules or documents conflict, identify their scope and authority, inspect the underlying source/specification, and resolve the conflict explicitly; never silently discard an unresolved requirement.
