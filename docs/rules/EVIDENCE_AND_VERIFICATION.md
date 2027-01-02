RESEARCH, EVIDENCE AND VERIFICATION

Purpose: Detailed mandatory rules split from the former WORKING_RULES. This file is subordinate to the quick entry at repository root; it preserves the complete topic rules. The section numbers are retained for traceability.

## 20. Research、evidence 與學術來源

任何研究結論必須區分：

- normative requirement
- verified implementation fact
- measured result
- design inference
- hypothesis/open question

不得把 inference 寫成 verified fact，也不得把 benchmark result 外推成未測 workload。

任何被當作學術證據引用的著作 MUST 已經過同儕審查（peer review）。引用前必須確認作者、標題、出版資訊、venue、peer-review status、DOI 或 stable URL，以及實際可閱讀位置；不得僅憑期刊／會議名稱或搜尋摘要推定該篇著作已受審查。Preprint、未審稿稿件、學位論文或其他未能確認 peer-review status 的材料，不得冒充 peer-reviewed academic evidence；若為交代研究線索而必須提及，須明確標示其非同儕審查性質，且不得用它滿足學術證據要求。

引用任何來源前，必須逐字核對標題、作者／發布機構、出版或發布日期及來源 URL；確認 URL 可到達實際來源，並列出該 URL。原文引句必須逐字核實且不得改寫成引號內文字；paraphrase 必須能指出支持該敘述的 source passage。引用非中文原文時，必須同時提供原文及經核實的中文翻譯，並將原文、翻譯與自己的解釋清楚區分。

重大 architecture/performance/safety decision SHOULD 交叉比對適用規格、官方 source、固定 Nginx/Tomcat/OpenJDK references 與相關 academic evidence；不能由單一 secondary source 推導結論。

## 21. Testing、verification gates 與 compatibility claims

測試必須依修改風險選擇合適 gate，而不是只追求測試數量。

最低驗證層級：

1. compile/build
2. unit
3. integration
4. concurrency/race/lifecycle
5. sanitizer
6. fuzz/negative/resource-exhaustion
7. TCK/compatibility
8. reproducible benchmark

不同變更至少應達到與其風險相符的 gate，例如 parser 變更需包含 negative/fuzz；ownership/JNI/lifecycle 變更需包含 lifetime/concurrency/cleanup coverage；backend 變更需有等價 workload integration；performance claim 必須有 benchmark。

GitHub Actions 是最新 CI truth source。CI 未完成、被取消或存在不確定結果時，不得標示該 gate 已通過。

compatibility claim 必須以正式 compatibility test/TCK 或明確規範允許的驗證方式為準；smoke test 不等於 compatibility certification。

若 verification environment 未固定，結果只能稱為該環境的 measurement；重要 benchmark evidence 必須記錄 Ckarta commit、Windows version/build、CPU、compiler exact version/target、JDK version、TLS、concurrency、workload、request/response size、keep-alive、cache state、build flags 與 Winsock/IOCP configuration。

Linux epoll/io_uring 歷史比較不是 UCRT64 product benchmark gate。UCRT64 comparisons 記錄 Windows build、Winsock/IOCP operation policy、completion batch size、worker count/affinity、outstanding operation limits、buffer strategy、cancellation/shutdown policy 與 fallback path。

## 22. CI 與 reproducibility policy

Documentation-only changes MUST NOT trigger or manually dispatch/re-run build workflows when no program source, tests, build scripts, workflow/build configuration, or other build-affecting inputs changed. Configure `push` and `pull_request` workflows with `paths-ignore` for documentation and generated logs; retain `workflow_dispatch` for deliberate verification. Mixed documentation and build-affecting changes still run the normal gates. Path-filtered workflows do not create check runs; before making CI a required branch-protection check, provide a separately successful neutral check or revise the requirement so documentation-only changes are not left pending.

CI environment 是工程 contract 的一部分。不得依賴 moving compiler default、moving Java default、moving OS image 或未固定 dependency 產生無法解釋的 semantics 差異。

workflow SHOULD 記錄 Windows runner image、java -version、javac -version、compiler version/target、Windows version/build 與 dependency/version information。

build flags 必須明確指定 language level；不得因 compiler upgrade 而依賴 implicit default dialect。

可重現建置需要的 dependency artifact 應使用版本固定與 checksum/hash verification；不得以未驗證下載內容替代已宣稱的版本。

## 23. Citation integrity and premise review

### 23.1 Source existence, identity and URL

- Every external source cited MUST be opened or otherwise directly verified to exist. Verify the exact title, named author or issuing organization, publication venue, publication date, and the source's own URL against the source itself; provide the URL with the citation.
- Do not infer a source's title, author, date, peer-review status, or contents from a search-result snippet, a secondary citation, a filename, or an unverified bibliography. A DOI or repository record is useful for identity, but it does not by itself prove that the cited text or quotation is present in the source.
- For a dynamic source, record the access date when it matters. For events and current affairs, distinguish the publication date from the date the reported event occurred.

### 23.2 Academic and non-academic source quality

- Any work cited as academic evidence MUST be peer-reviewed, and that status MUST be checked. Do not treat preprints, theses, unreviewed manuscripts, or repository deposits as peer-reviewed publications.
- A non-academic citation MUST be a reliable public source relevant to the claim, such as an authoritative primary public dataset/document, an official specification or institutional publication within its remit, or a reputable media report with verifiable publication details. Check provenance, methods or editorial accountability, date, and whether the source has first-hand access to the fact asserted. Do not treat every official or media source as authoritative for every subject.
- Separate primary evidence, official documentation, peer-reviewed research, reference implementations, and media reporting. They have different authority; one category does not silently substitute for another.

### 23.3 Exact quotations, paraphrases and translations

- Verify every quoted passage word-for-word against the cited source. Preserve spelling, punctuation, omissions, and context; use ellipses or brackets only when they accurately disclose an omission or editorial insertion. Identify a stable page, section, paragraph, table, figure, or source location when available.
- A paraphrase MUST be supported by a specific passage or identifiable data in the cited source. Do not put paraphrase, reconstruction, or translation inside quotation marks as though it were source wording.
- When quoting a non-Chinese source, provide the original text and a checked Traditional Chinese translation. Identify whether the translation is the source's own translation or the answer's translation; do not imply that a self-produced translation appears in the source.

### 23.4 Critical review of the question's premises

- Before answering, identify material explicit and implicit premises in the question: definitions, scope, dates, quantities, causal assumptions, comparisons, and implied factual claims.
- Check those premises against sources meeting the same rules in this document. Classify each material premise as supported, contradicted, partly supported, ambiguous, unsupported, or unknown; explain only the material correction needed to answer accurately. Do not silently adopt a false or unverified premise.
- Keep normative requirements, observed facts, measurements, inferences, and hypotheses distinct. Neutrality requires representing material contrary evidence and uncertainty, not giving unsupported claims equal weight with stronger evidence.

### 23.5 Cross-verification and reporting limits

- Where feasible, use peer-reviewed academic research to independently assess material conclusions drawn from non-academic sources. Prefer primary sources for facts they directly establish (for example, an official dataset for its own published observations); academic research is corroboration, not an automatic substitute for the primary record.
- If a source, quotation, author, URL, peer-review status, translation, test, or other requested condition cannot be verified or fulfilled, state the precise limitation and its effect. Mark the unresolved item UNKNOWN, PENDING, or BLOCKED as appropriate. Do not fabricate a substitute, imply that an unperformed check passed, or claim full compliance from partial evidence.
- Keep the answer academically rigorous, neutral, concise, systematic, and non-repetitive. Include only sources that materially support the claims, and make the evidence chain inspectable.
