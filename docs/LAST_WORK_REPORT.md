# Ckarta documentation report — JNI network-boundary rules — 2026-12-30

## Scope and baseline

- Branch: `UCRT64-dev`.
- Starting HEAD: `51ab4199e0a7f52b20016bb0d54b28b5edcf5fec`.
- Root `WORKING_RULES`, `docs/WORK_PROMPT.txt`, `docs/DOCUMENT_MAP.md`, and `docs/WORK_STATE.md` were read before editing.
- The starting HEAD had passed Windows UCRT64 Actions run #1293 / ID 52785424436. This is baseline evidence only; this report's documentation commit requires its own exact-HEAD CI result.

## Assessment and owner routing

The proposal was directionally useful but its routing needed one correction: `DOCUMENT_MAP.md` already assigns `docs/JNI_ABI.md` as the canonical owner for JNI ABI, descriptor, buffer and exception contracts. No document-map change or new parallel document was needed.

Existing rules already covered general signedness/range validation, DirectByteBuffer borrow lifetime, local-reference cleanup and pending exceptions. Those were refined for searchability rather than duplicated. Explicit Modified UTF-8/`NewStringUTF` behavior, GlobalRef disposal and bounded retention, direct-buffer capability mismatch handling, and the four independent review dimensions were not found as equivalent explicit rules.

The suggested `hasMemoryAddress` wording was corrected: it is not a Java SE 21 JNI capability query. The relevant JNI results are `GetDirectBufferAddress` and `GetDirectBufferCapacity`.

## Files changed

- `docs/rules/RUNTIME_ENGINEERING.md`: explicit signed `jint`/`jsize` range checks before unsigned conversion/copy/pointer arithmetic; paired GlobalRef ownership/release and bounded reference counts; independent Type/String/Lifetime/Memory-model checklist.
- `docs/JNI_ABI.md`: Modified UTF-8 and network string conversion rules; DirectByteBuffer capacity, address/capability checks, mismatch fallback/rejection and borrow lifetime.
- `docs/ARCHITECTURE.md`: C-owned native storage and Java borrow-only boundary; capability mismatch routes to fail-closed or bounded copy.
- `docs/REFERENCE_SOURCES.md`: Java SE 21 JNI type/Modified UTF-8 specification URL.
- `docs/WORK_STATE.md`: pre/post search scope, owner assessment, work performed and verification limits.
- `docs/WORK_LOG.md`: append-only record.
- `docs/LAST_WORK_REPORT.md`: replaced with this handoff.

`DOCUMENT_MAP.md` and root `WORKING_RULES` were left unchanged because the existing owner map already covered the affected topics.

## Code-review observation not fixed in this docs-only task

`bench/jni/jni_thread_benchmark.c` creates a GlobalRef and later deletes it, but the inspected `NewGlobalRef` result/pending exception is not checked before the subsequent `GetStaticMethodID` call. This is a static source-review follow-up only; no benchmark/source code was modified and no runtime exploitability is claimed.

The historical root `secure_advice.txt` is based on commit `102ba9e`; its findings were not re-reproduced or reclassified as current vulnerabilities by this work.

## Verification boundary

- Post-edit keyword search, owner-routing review, cross-reference checks and raw diff inspection: PENDING until commit readback.
- Windows UCRT64 Actions for the exact documentation commit: PENDING.
- No local MSYS2 UCRT64 build/test, JNI runtime test, fuzz test or sanitizer run was performed.
- The final `NewDirectByteBuffer` precondition was checked against the Java SE 21 JNI function declaration: `address` must be non-NULL even when capacity is zero. The follow-up documentation commit corrects this detail.

The rules being explicit and searchable is documentation verification only; it does not establish that current code is free of JNI/security defects or that the described runtime behavior has been tested.
