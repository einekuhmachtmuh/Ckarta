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

任何 academic source 必須確認作者、標題、出版資訊、venue、DOI 或 stable URL，以及可閱讀位置。優先 peer-reviewed publication；preprint 必須明確標記為 preprint，不得與 peer-reviewed evidence 混同。

引用原文時必須逐字核對；paraphrase 必須能指出所依據的 source passage。非中文原文若引用，必須同時提供核實過的翻譯。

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

CI environment 是工程 contract 的一部分。不得依賴 moving compiler default、moving Java default、moving OS image 或未固定 dependency 產生無法解釋的 semantics 差異。

workflow SHOULD 記錄 Windows runner image、java -version、javac -version、compiler version/target、Windows version/build 與 dependency/version information。

build flags 必須明確指定 language level；不得因 compiler upgrade 而依賴 implicit default dialect。

可重現建置需要的 dependency artifact 應使用版本固定與 checksum/hash verification；不得以未驗證下載內容替代已宣稱的版本。
