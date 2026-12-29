DOCUMENT CONTROL

Purpose: Detailed mandatory rules split from the former WORKING_RULES. This file is subordinate to the quick entry at repository root; it preserves the complete topic rules. The section numbers are retained for traceability.

## 1. 規範性用語與規則層級

本文件使用以下規範強度：

- **MUST／必須**：除非本文件明確定義的例外成立，否則不得偏離。
- **MUST NOT／不得**：禁止。
- **SHOULD／應**：一般應遵循；偏離時必須具有可說明的工程理由，且不得破壞 MUST/MUST NOT。
- **SHOULD NOT／不應**：一般不採用；偏離時必須有工程理由。
- **MAY／可以**：允許，但不構成要求。

每條規則應屬於下列至少一種性質：**normative requirement（規範要求）**、**architecture invariant（架構不變條件）**、**engineering policy（工程政策）**、**preference（偏好）**或**procedure（工作程序）**。偏好不得偽裝成規範要求；目前狀態不得偽裝成永久 invariant。

新增規則前必須先檢查能否由既有規則整併；不得因單一偶發錯誤建立只描述該事件的過度具體規則。

## 2. Authority、適用範圍與 Single Source of Truth

發生衝突時，先依「問題所屬領域」選擇適用的 normative authority，而不是把所有來源視為單一全球 total ordering。

目前 repository-local canonical authority 如下：

| 領域 | Canonical authority |
| --- | --- |
| 工作程序與規則 | `WORKING_RULES`、`docs/rules/` |
| Markdown／LaTeX authoring | `docs/MARKDOWN_LATEX_RULES.txt` |
| C／Java naming and C formatting | `docs/NAMING_CONVENTIONS.txt` |
| 目前工程狀態 | `docs/WORK_STATE.md` |
| overall architecture | `docs/ARCHITECTURE.md` |
| connection／memory ownership | `docs/CONNECTION_OWNERSHIP.md` |
| concurrency／thread roles | `docs/CONCURRENCY_MODEL.md`、`docs/THREAD_MODEL.md` |
| JNI ABI | `docs/JNI_ABI.md` |
| cancellation | `docs/CANCELLATION_MODEL.md` |
| error/state transition | `docs/ERROR_STATE_MATRIX.md`、`docs/EXCEPTION_HANDLING_RESEARCH.md` |
| security | `docs/SECURITY_BASELINE.md` |
| HTTP semantics | 適用 RFC 與 `docs/HTTP_FRAMING_POLICY.md` |
| Servlet semantics | Jakarta Servlet 6.1 specification/API |
| Java language semantics | 對應 JLS |
| JVM semantics | 對應 JVMS |
| JNI semantics | 對應版本的 JNI Specification |
| C language semantics | 本文件指定的 ISO C baseline |
| platform API | 對應 OS／platform 官方文件與正式標頭/UAPI |
| Nginx reference | `docs/REFERENCE_SOURCES.md` 固定 revision |
| Tomcat reference | `docs/REFERENCE_SOURCES.md` 固定 revision |
| academic evidence | 各專題唯一的 canonical research document |

同一工程問題不得在多份 repository 文件建立互相獨立、可能分叉的第二套完整規則。其他文件只保留必要結論、限制、適用範圍與 canonical reference。

「規格」「官方 API」「reference implementation」「學術證據」「目前實作」的性質不得混淆。reference implementation 不得取代 normative specification；研究結果不得自動變成架構 invariant；目前實作狀態不得當成規格要求。

## 3. 文件修改、精簡、衝突與追溯

文件修改必須採「保留後整合」原則：先保留所有仍有效的規範、證據、限制、來源與決策，再做增補或受控整併。

每次修訂工作準則、程式碼或文件時，必須進行精簡與整合檢查：辨識重複、冗餘、過時、被更高優先規格取代或可由同一權威來源統一表述的內容；能安全合併就合併、能安全移出就移出、能安全刪除才刪除。不得為縮短文字犧牲有效規範、證據鏈、限制、可追溯性或實作語意。

把目前狀態、版本、branch registry、gate status 或研究細節移出本文件時，必須先確認其 canonical destination 存在且內容可供後續工作取得；不得以「精簡」為由造成資訊遺失。

任何新增或整併規則若產生邏輯衝突，必須先依優先順序、適用範圍與目的嘗試合併。若無法在不造成歧義、互斥或破壞既有高優先要求的情況下解決，不得強行選擇任一版本，必須停止該規則變更並說明衝突雙方、嘗試方式、原因與影響範圍。

刪除或合併重要內容時，必須在 commit message 或受影響文件中留下可追溯理由；完整歷史由 Git commit／PR／branch provenance 保存，不得在 WORK_STATE 重複建立 Git changelog。

## 4. 工作前後同步與持久化

預設後續 Codex 工作可能不了解上一工作階段的未持久化狀態，因此新的工作階段 MUST 以 repository 中現有的規則、canonical 文件、程式碼、測試、Git provenance 與研究紀錄重新建立現況，不得假設對話記憶是權威來源。

每次寫入任何 repository 檔案前，必須重新取得目標檔案最新內容及版本識別；檢查同一路徑、相關文件、branch／PR、CI 與 upstream reference 是否已有更新。若版本不一致、發現未知變更、無法確認寫入基礎或存在競合，不得直接覆蓋，必須重新同步後整合。

每次寫入後必須檢查實際 diff、commit 結果與受影響文件一致性；多檔案變更必須檢查彼此的引用、規則、索引、ABI、lifecycle 與 implementation description。

若工作結果或研究可能改變任何 MD 的規範、證據、限制、決策、流程、索引或實作一致性描述，必須檢查所有受影響的 canonical MD，必要時同步更新；不得因工作表面上只是程式碼修改而跳過文件一致性檢查。

尚未落實成程式碼、測試或正式 MD 的重要研究結果、決策、待辦、限制、驗證狀態或中間成果，應及時以適當且可追溯的形式持久化到 repository。不能證明已持久化的資訊不得被當成跨對話現況。

若本機環境無法網路連線，必須先嘗試本機來源、已下載 source/dependency、Git metadata、既有測試資產、快取或其他不依賴即時網路的方法；若仍無法完成，必須說明實際限制，不得以推測冒充已驗證結果。

## 23. Branch、main、PR 與工作守則來源

若使用者或 task 明確指定既有 branch，或該 branch 被定義為獨立產品線，必須在指定 branch 工作；不得因一般偏好而把工作改寫到 main。

若必須建立 branch，建立前必須盤點 active branch/PR，檢查其 WORK_STATE、程式碼、研究、測試、CI、設定與其他相關 repository 內容，並以此作為 diff、精簡與整併 baseline。

`WORKING_RULES` at the explicitly selected working ref is the mandatory entry point for that work session. `main/WORKING_RULES` governs work on main; an independent branch with its own WORKING_RULES governs that branch unless integration into main is explicitly required.

非 main branch 的 WORK_STATE 只代表該 branch 自身狀態，不得覆蓋 main canonical state。branch 整併時只能抽取仍有效且尚未存在於 main canonical docs 的事實、決策與限制。

只有 task 明確要求 repo-wide branch registry 時，才更新 main docs/WORK_STATE.md。獨立產品 branch 必須維護自己的 WORK_STATE，不得將其產品狀態寫成 main 的產品現況。文件與 Git 實際狀態不一致時，先查 Git，再修文件。

branch 結束、merged、superseded 或不再需要時，應刪除／關閉；若權限不允許刪除，至少關閉待合併狀態並記錄 superseded/merged reason。

若 `main` 因本次變更而變紅，不得繼續無關堆疊功能；應優先恢復最新 verification gate，除非有明確安全事件或其他更高優先工作。

## 24. Rule-change control、例外與 emergency path

工作過程若發現 bug、缺陷、未定義行為、不安全行為、lifecycle 漏洞或設計矛盾，先分析實際原因與影響，確認現有規則是否已適用；能由現有規則處理就修正實作，不因單一事件新增規則。

若現有規則不足，新增規則前必須回答：

1. 防止哪一類可泛化風險？
2. 現有規則為何不足？
3. 為何不能合併到既有規則？
4. 能否透過 code/test/CI 機械驗證？
5. 是否應下放至專題 canonical document？

規則不得因一次偶發 failure 而過度具體化，除非該事件揭示可普遍預防的工程風險。

任何規則例外必須是 explicit、bounded、traceable 的 temporary deviation；至少記錄理由、範圍、owner、有效條件、補償性驗證、移除條件與追蹤位置。例外不得偷偷變成新的永久 authority。

若工作本身正是修訂 `WORKING_RULES`，仍必須先遵守修訂前版本的保留後整合、衝突處理、最新內容同步、來源核對與寫後一致性檢查；新版本只有在正式 commit 後才成為後續工作準則。

## 25. 文件索引與 canonical routing

長篇研究只保留一個 canonical version。工作守則只保存跨專題且長期有效的工作政策與 invariants；研究細節、版本清單、目前 gate、state machine、benchmark protocol 與 implementation status 應路由到對應 canonical docs。

核心 canonical 文件至少包括：

- `docs/ARCHITECTURE.md`
- `docs/HOT_PATH_REVIEW.md`
- `docs/FUNCTION_TRACE.md`
- `docs/CONNECTION_OWNERSHIP.md`
- `docs/CONCURRENCY_MODEL.md`
- `docs/THREAD_MODEL.md`
- `docs/JNI_ABI.md`
- `docs/JNI_COST_MODEL.md`
- `docs/CANCELLATION_MODEL.md`
- `docs/ERROR_STATE_MATRIX.md`
- `docs/EXCEPTION_HANDLING_RESEARCH.md`
- `docs/HTTP_FRAMING_POLICY.md`
- `docs/SECURITY_BASELINE.md`
- `docs/REFERENCE_SOURCES.md`
- `docs/MARKDOWN_LATEX_RULES.txt`
- `docs/NAMING_CONVENTIONS.txt`
- `docs/WORK_STATE.md`

修改本文件後，必須再次檢查 README、architecture、hot path、JNI、lifecycle、HTTP、concurrency、security、test、reference source 與 WORK_STATE 文件的一致性，並確認沒有因精簡而刪掉仍有效的規範、證據或限制。
