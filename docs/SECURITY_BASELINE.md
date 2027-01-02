# Ckarta 安全基線

## 1. 安全目標

Ckarta 的安全目標不是「參考 Nginx 與 Tomcat，所以一定同樣安全」。

目標是建立可測試、可審計、可拒絕不安全輸入的安全邊界。

## 2. 威脅模型

至少考慮：

- 惡意 HTTP client（客戶端）
- 惡意或失陷 upstream（上游）
- 超大標頭
- 超大本文
- 慢速傳輸
- 連線耗盡
- parser differential（解析器差異）
- request smuggling
- path traversal
- TLS 資源耗盡
- C memory corruption（C 記憶體毀損）
- Java application exception（Java 應用程式例外）
- upstream timeout
- queue exhaustion（佇列耗盡）
- privilege escalation（權限提升）

## 3. Request smuggling

HTTP request framing 必須只有一個權威語意來源。

特別檢查：

Content-Length
Transfer-Encoding
duplicate Content-Length
invalid chunk syntax
unexpected bytes after message body

代理轉送前應根據既定規則重新建立有效訊息框架。

RFC 9112 應隨 parser、input、body 與 proxy implementation 的進度逐步複核，而非只在初次實作時檢查。最少逐步核對 request-line、Host、field-value octets、obs-fold、Content-Length、Transfer-Encoding、chunk extensions、chunk-data CRLF 與 trailers；Ckarta 的具體拒絕政策以 docs/HTTP_FRAMING_POLICY.md 為準。

RFC 9112：
https://www.rfc-editor.org/rfc/rfc9112.html

## 4. Slowloris

必須設定有界：

header timeout
body timeout
keep-alive timeout
TLS handshake timeout

此外應考慮：

per-connection buffer cap（每連線緩衝上限）
global connection cap（全域連線上限）
per-client limit（每客戶端限制）

### HTTP parser 與記憶體生命週期補充

每次修改網路解析路徑時，除語法與 framing 外，還要追蹤 incomplete input、malformed input、size-limit、EOF、peer reset、timeout、cancellation、retry 與 destroy 路徑的 allocation/ownership/retirement。檢查錯誤分支是否釋放資源且只釋放一次，borrowed span 是否可能超過 backing buffer lifetime，以及錯誤後的 parser/decoder 是否仍可被誤用。

`ck_http_request_t.effective_authority` is a borrowed span into the fixed parser buffer, not an owned copy. Its backing bytes remain valid only until the corresponding parser/input state is reset or recycled. Authority selection is form-dependent: absolute-form and CONNECT take the request-target; origin-form and asterisk-form take Host. For absolute-form, a syntactically valid Host value does not override the request-target authority. This parser result is not yet bound to listener selection, TLS certificate/SNI policy or production request dispatch.

Nginx 歷年公開 security advisories 可作為漏洞類型與 regression-test 設計參考（例如 request-body discard、buffer bounds、use-after-free、memory disclosure）：https://nginx.org/en/security_advisories.html。這些公告不是 Ckarta 存在同一漏洞的證據，也不能取代對 Ckarta 自身 source、ownership 與測試的驗證。

## 5. C parser security

每個 parser 必須：

- 使用輸入長度。
- 檢查每次 pointer advance。
- 檢查整數加法／乘法溢位。
- 不依賴 NUL termination（NUL 結尾）作為邊界。
- parser/decoder 發生 framing error 或 size-limit error 後，狀態必須保持 terminal；input layer 不得在訊息完整前呼叫 reset 以重新解析同一連線上的後續 bytes。
- borrowed body span 的 backing storage 必須存活至 consumer acknowledgement；ack 前不得移動、重用或釋放該 storage。
- 對允許 `(NULL, 0)` 的 incremental API，必須避免 NULL pointer arithmetic，且確認空 feed 不建立假的 body span 或改變 framing progress。
- 失敗後不可繼續解析未知狀態。

### Format-string safety

Every format parameter passed to a printf-style or logging API (including `printf`, `fprintf`, `snprintf`, `vsnprintf`, `syslog` when present, and Ckarta/third-party logging wrappers) MUST be a source-level string literal or a macro that expands to a string literal. Network data MUST NOT flow into a format parameter directly, indirectly, through concatenation, localization, wrapper forwarding, or another derived value. Untrusted text may only be supplied as a separately typed data argument to a fixed format string, with the relevant output-length and encoding checks.

The `%n` conversion MUST NOT appear in any network-reachable format string. Any proposed exception requires an explicit security review and a documented proof that the format and destination are fixed, internal, and not influenced by any untrusted input. Length checks do not mitigate format-string interpretation: the weakness is the interpretation of attacker-controlled directives and can include unintended memory writes. This is a separate security class from the length and integer-overflow rules above.

CWE-134, Use of Externally-Controlled Format String:
https://cwe.mitre.org/data/definitions/134.html

### Protocol semantic validation

After structural decoding, every network message MUST be checked against the applicable protocol semantics before it changes connection/session state, reaches an application, or causes an external side effect. Validation MUST include cross-field constraints and relationships, role/direction, negotiated capabilities, state-dependent field meanings, and any protocol-defined ordering or combination rules. Individually well-formed fields do not make a message valid when their combination violates the protocol.

A semantically invalid message MUST be rejected before dispatch or side effects, leave the protocol in a defined fail-closed state, and produce a bounded security diagnostic that records the failure category without reflecting untrusted data into a format parameter. This is an independent validation class: it cannot be reduced to message-length inconsistency, pointer bounds, or integer overflow. HTTP framing and syntax details remain owned by `docs/HTTP_FRAMING_POLICY.md`; this rule covers the higher-level semantic relationships and state-dependent validity.

CWE-20, Improper Input Validation, is a broad taxonomy reference only. MITRE marks vulnerability mapping for CWE-20 as DISCOURAGED because the category is often overused and more specific root causes should be identified where possible. Do not use CWE-20 alone to classify a particular Ckarta finding:
https://cwe.mitre.org/data/definitions/20.html

### Composite protocol state-machine composition

Any implementation that composes multiple protocol state machines or protocol modes (including TLS versions/extensions/authentication modes, SCTP associations/streams, HTTP/2 connection and stream state, and protocol upgrades) MUST define the composition logic explicitly. The implementation MUST validate the combined transition relation, not infer correctness from tests of each component state machine in isolation. In particular, it MUST test that individually legal transitions cannot be interleaved into a combined sequence that violates the composed protocol, role, stream, negotiation, or lifecycle rules.

The TLS-specific research basis is Beurdouche et al., *A Messy State of the Union: Taming the Composite State Machines of TLS* (2015 IEEE Symposium on Security and Privacy). The paper studies TLS combinations of versions, extensions, authentication modes and key exchanges, and reports state-machine bugs caused by incorrect composition of individually understood protocol mechanisms. Extending this review requirement to SCTP, HTTP/2 and other compound protocols is Ckarta engineering policy; the cited paper is not being represented as an empirical study of those protocols. Full bibliographic information and the proceedings source are recorded in [REFERENCE_SOURCES.md](REFERENCE_SOURCES.md#composite-protocol-state-machines).


## 6. Native memory

禁止：

- use-after-free
- double free
- buffer overflow
- out-of-bounds read/write（邊界外讀寫）
- integer overflow leading to undersized allocation（整數溢位導致配置不足）

已建立獨立的 MSYS2 CLANG64 ASan/UBSan 診斷 gate：先以預期失敗的 runtime probe 驗證兩種 runtime，再編譯及執行 23 個 standalone native C tests，以及一個 instrumented native JNI integration executable。後者以 Windows OpenJDK 21 編譯所需的 Java bridge/test-fixture classes，由 native test 啟動真實 `jvm.dll`，覆蓋 executor saturation/rejection、RESOURCE/503 mapping、registered JNI fatal-completion callback 與 runtime cleanup。ASan/UBSan 只 instrumentation native C executables；Java bytecode、HotSpot/JVM、OpenSSL 與 Windows system DLLs 不受 instrumentation。此 profile 不替代 UCRT64/GCC product build，也不等同完整 Java unit suite 或 process-wide JVM instrumentation；Windows profile 關閉 leak detection，且未執行 TSan。工具鏈、精確 flags、scope 與 CI provenance 由 [`BUILD_SYSTEM.md`](BUILD_SYSTEM.md)、[`WORK_STATE.md`](WORK_STATE.md) 和 [`REFERENCE_SOURCES.md`](REFERENCE_SOURCES.md) 擁有。

Allocator API 或 memory pool 本身不是 memory-safety control；bounds、integer arithmetic、ownership、asynchronous lifetime、exactly-once retirement、resource budget 與 failure-path coverage 才是主要控制。UCRT allocator、pool/cache 候選、NGINX/Tomcat/JNI 比較及診斷工具的研究由 [`MEMORY_ALLOCATION_RESEARCH.md`](MEMORY_ALLOCATION_RESEARCH.md) 擁有；C ownership 與 JNI normative rules 分別由 [`rules/RUNTIME_ENGINEERING.md`](rules/RUNTIME_ENGINEERING.md) §8、[`JNI_ABI.md`](JNI_ABI.md) §13 擁有。

## 7. Static file security

路徑處理必須防止：

- ../ 穿越
- encoded traversal
- symlink escape
- mount boundary escape（適用時）
- canonicalization mismatch

## 8. TLS

TLS is a core component of the C data plane. The default product configuration MUST enable a TLS listener. Missing/invalid certificate or key material must fail configuration validation or startup; it must not silently turn the default listener into plaintext HTTP. A plaintext endpoint, if explicitly supported, must be separately configured and must not be treated as a secure connection.

A standalone TLS server-session engine now exists at `c/tls/ck_tls_engine.[ch]`. It uses OpenSSL through the UCRT64 external shared DLLs and a bounded `BIO_new_bio_pair()` rather than a socket BIO. The engine requires TLS 1.2 or later, negotiates only HTTP/1.1 when ALPN is offered, rejects an offered ALPN list with no overlap, disables compression, renegotiation, session resumption/tickets and TLS early data, and accepts an omitted ALPN value for the future HTTP/1.1 default policy. Client authentication is opt-in: `tls_client_auth "none"` is the default, while `tls_client_auth "required"` requires a configured PEM trust bundle through `tls_client_ca`.

The current engine loads a PEM server certificate-chain file and an unencrypted PEM private-key file, checks that the leaf certificate and private key match, and rejects encrypted private keys rather than prompting. During server-context initialization it also calls OpenSSL 4.1's `X509_check_certificate_times()` on the configured local leaf certificate and fails closed when its `notBefore`/`notAfter` interval is invalid at the current system time. After the certificate/key match, it also calls `X509_check_purpose()` with `X509_PURPOSE_SSL_SERVER` for the local leaf and fails context initialization unless OpenSSL returns 1; this checks the leaf's `keyUsage`, `extendedKeyUsage` and `basicConstraints` for the server role, and rejects a client-auth-only certificate used as a server credential. The role-purpose check itself is not SAN/name verification, chain-to-trust validation or revocation checking. The optional tls_server_dns_name directive adds a separate local-leaf DNS-ID preflight: a short-lived X509_STORE_CTX installs the configured ASCII DNS name through X509_VERIFY_PARAM_set1_host() and uses X509_VERIFY_PARAM_set_hostflags() during X509_verify_cert(). The flags explicitly prohibit subject-DN/CN matching and partial-label wildcards. The temporary trust store contains only the configured leaf and enables X509_V_FLAG_PARTIAL_CHAIN, so the check terminates at that leaf and does not assert trust in its issuer chain. The input accepts one DNS name in A-label form; the parser performs no IDNA conversion or Punycode validation and rejects wildcard values and dotted-quad IPv4 literals. Certificate SAN wildcard matching remains limited to a complete leftmost label matching one label. The optional `tls_server_ip_address` directive independently accepts one dotted-decimal IPv4 or colon-separated IPv6 literal (without a zone identifier) and requires an exact byte-level match against a `subjectAltName:iPAddress` entry through `X509_VERIFY_PARAM_set1_ip_asc()`. It does not resolve names, use reverse DNS, treat an IP literal as a DNS-ID, or consult the subject CN. If DNS-ID and IP-ID are both configured, OpenSSL checks both identifier types against the same local leaf. This does not perform peer reference-identity verification, select a certificate based on SNI, bind a certificate to HTTP authority, or establish issuer-chain trust or revocation status. This is a local leaf-time check only and relies on the Windows system clock being accurate; clock synchronization/rollback protection remains a deployment responsibility. In `required` client-auth mode the engine separately loads `tls_client_ca` as explicit trust anchors and extracts the acceptable issuer-name list sent to clients. OpenSSL's normal peer path verification checks the presented client chain and certificate validity; the engine additionally requires a peer certificate object and `SSL_get_verify_result() == X509_V_OK` before reporting handshake completion. In default `none` mode no peer certificate is requested or verified. Required mode can additionally opt into CRL checking by setting `tls_client_crl` to a PEM CRL bundle; this directive is valid only with `tls_client_auth "required"`. The engine loads the CRL bundle into the context-owned `X509_STORE` at initialization and enables `X509_V_FLAG_CRL_CHECK | X509_V_FLAG_CRL_CHECK_ALL`. A revoked certificate, expired CRL or missing applicable CRL therefore makes path verification fail. With no CRL configured, the pre-existing required-mode chain-verification behavior is unchanged. CRLs are not automatically refreshed; deployments must replace the bundle and recreate the context to apply updates. Optional `tls_client_verify_depth` is also restricted to required client auth; its strict decimal range is 0–100 intermediate CA certificates. If absent, Ckarta does not call an OpenSSL depth setter, preserving OpenSSL's default of 100. Explicit zero permits a leaf directly signed by the trust anchor; one permits one intermediate CA. The TLS regression suite now also presents a real leaf-plus-one-intermediate client chain during a TLS 1.3 handshake: depth 0 must fail with `X509_V_ERR_CERT_CHAIN_TOO_LONG`, and depth 1 must succeed with `X509_V_OK`. This verifies the configured depth on the standalone engine path; it does not create an application principal. OCSP and application-principal mapping remain unimplemented.

The startup configuration requires both `tls_certificate_chain` and `tls_private_key`. It also accepts `tls_client_auth "none"|"required"` (default `none`) and requires `tls_client_ca` exactly when mode is `required`; optional `tls_client_crl` and `tls_client_verify_depth` are accepted only with required auth. The depth directive is parsed as a strict decimal integer in the range 0–100; its value and explicit-presence flag are part of the transactional `ck_config_t` snapshot. The snapshot owns the server chain, server key, optional `tls_server_dns_name` and `tls_server_ip_address`, client CA and client CRL path strings (not the private-key bytes or PEM contents), copies them through clone/rollback, and rejects inconsistent cross-field combinations before committing. The optional DNS/IP identity values are included in `-T` output and are not secret key material. Before JVM bootstrap—and for both `-t` and `-T`—`main()` prepares an `SSL_CTX` through `ck_tls_server_init_with_options()`. In required mode it configures a trust store, a separate acceptable-client-CA-name list, `SSL_VERIFY_PEER | SSL_VERIFY_FAIL_IF_NO_PEER_CERT`, and a post-handshake peer-presence/`X509_V_OK` guard; when `tls_client_crl` is set, the engine also loads the PEM CRL bundle and enables full-chain CRL checking. When `tls_client_verify_depth` is explicit, `main()` passes its value and presence flag to the TLS engine, which applies it to the context's `X509_VERIFY_PARAM` and verifies the value by reading it back. When absent, the OpenSSL default remains unchanged. The context is retained through the current JNI/software-completion smoke lifetime and destroyed during cleanup. `-T` continues to redact the server private-key path; the client CA path and auth mode are configuration metadata, not secret key material. This remains SSL_CTX/resource preparation only: `main()` does not start the production listener, and no production request dispatch, certificate-to-principal mapping, OCSP policy, CRL refresh/reload policy, client reference-identity policy, SNI selection or HTTP authority binding is implied. The standalone TLS engine currently has one configured SSL_CTX certificate and no SNI certificate-selection callback. Its regression suite now performs TLS 1.3 handshakes with no server_name extension for IPv4 and IPv6, retrieves the leaf certificate actually presented to the client, and checks the corresponding iPAddress SAN through X509_VERIFY_PARAM_set1_ip_asc() in a leaf-only verification context. A separate shared-router Winsock/IOCP loopback now adds the TLS 1.3 IPv4 no-SNI transport case: after encrypted application data reaches the adapter, the test requires empty server-session SNI metadata and checks the actual leaf received by the client against IP SAN `127.0.0.1` in a leaf-only test store. This extends the observed default-certificate check through the standalone encrypted-socket transport, but neither test establishes issuer-chain trust, implements multi-host SNI selection, authenticates a remote server identity for production clients, or verifies a production listener's default-certificate policy. RFC 9525 notes that SNI carries domain names only, so an IP-ID service must present the corresponding IP identity when a connection arrives without SNI. The optional tls_server_dns_name preflight validates one configured DNS-ID against the local server leaf only; it does not derive a name from incoming SNI or authenticate an HTTP authority. HTTP authority remains a separate HTTP-layer value: under RFC 9112 §3.2.2 an origin server receiving absolute-form uses the request-target authority rather than the Host field, and §3.3 defines reconstruction of the effective target URI. The TLS preflight cannot replace those parser/routing checks. Missing/invalid required trust material fails closed; there is no plaintext fallback.

### Required peer-certificate verification and identity binding

**Status: PARTIAL — standalone required client-certificate chain verification is implemented and exact-head UCRT64 CI-tested; production identity binding remains BLOCKED.** With `tls_client_auth "required"`, the TLS server requests and requires a client certificate, validates its chain against the configured `tls_client_ca` trust store, and rejects a missing or untrusted certificate before the engine reports handshake completion. This is not a complete peer-identity or authorization implementation: CRL checking is an opt-in component policy, not an automatic production deployment policy; CRL refresh/reload, OCSP, certificate-to-application-principal mapping, SNI/certificate-policy co-binding, HTTP Host/authority binding, and production listener/request-dispatch integration remain absent. Do not publish an authenticated application identity, authorize from certificate attributes, or expose secure-transport request attributes based only on this component-level handshake.

Whenever a TLS client or server authenticates its peer using an X.509 certificate, the implementation MUST:

1. Explicitly enable peer-certificate verification and configure the intended trust anchors/trust store. Do not rely on a library default; for OpenSSL the default verification mode is `SSL_VERIFY_NONE`. **Implemented for the server-side `required` mTLS component path only:** `SSL_CTX_load_verify_locations()` loads the configured trust bundle, separately from the acceptable issuer-name list.
2. Invoke the appropriate certificate/path verification procedure and inspect its success result. For OpenSSL, require the verification result to equal `X509_V_OK` after the handshake, and check that the expected peer certificate is actually present when certificate authentication is required. `X509_V_OK` alone is insufficient when no certificate was presented. **Implemented:** required mode uses `SSL_VERIFY_PEER | SSL_VERIFY_FAIL_IF_NO_PEER_CERT`, then checks `SSL_get1_peer_certificate()` and `SSL_get_verify_result() == X509_V_OK` before setting the engine's handshake-complete state.
3. Verify certificate validity time and the complete chain to an explicitly trusted anchor. Apply the configured revocation policy (such as a properly provisioned CRL or OCSP check); when revocation checking is required but cannot be completed, fail closed rather than silently treating the certificate as valid. **Implemented when `tls_client_crl` is configured:** OpenSSL path verification checks the leaf and full chain against the loaded CRLs; a revoked certificate, expired CRL or missing applicable CRL fails closed. Without the directive, the prior chain/time verification behavior is unchanged. CRL refresh/reload and OCSP remain unimplemented.
4. On a TLS client, configure the expected destination DNS name or IP address as a certificate reference identity before the handshake, check the name-verification API's return value, and require the certificate SAN to match that expected identity. SNI selection is not hostname verification. For OpenSSL 4.1, use `SSL_set1_dnsname()` or `SSL_set1_ipaddr()` as appropriate and check for a success return; `SSL_set1_host()` is deprecated as of OpenSSL 4.0.
5. On a TLS server that enables mutual TLS, require a client certificate when the policy requires one, verify its chain/time/revocation status, and map its verified identity to an explicit application principal before authorization. **Partially implemented:** required certificate presence and chain/time verification are covered by the standalone TLS engine; optional CRL verification is also covered when `tls_client_crl` is configured. CRLs are loaded only at context initialization and are not automatically refreshed. OCSP and identity-to-principal mapping remain unimplemented. The optional explicit verification-depth policy is implemented in the standalone engine but does not create an application identity. Do not apply the TLS-client DNS/IP destination check as a substitute for client-certificate principal validation.
6. Bind the verified TLS peer identity to the selected SNI/certificate policy and the effective HTTP Host/authority before HTTP/Servlet authorization. SNI is client-provided routing input; it does not by itself authenticate a host or client. The server's configured certificate must also be valid for the names it is configured to serve.

Handshake completion MUST NOT by itself be treated as proof that a peer certificate was trusted or that the peer's intended hostname matched. If any required verification step fails, or the required peer credential is absent, reject the connection before request dispatch and do not publish an authenticated identity or secure-transport attributes.

Relevant weakness classifications (use the most specific applicable root cause rather than assigning every case to the parent CWE):

- CWE-295, Improper Certificate Validation: https://cwe.mitre.org/data/definitions/295.html
- CWE-296, Improper Following of a Certificate's Chain of Trust: https://cwe.mitre.org/data/definitions/296.html
- CWE-297, Improper Validation of Certificate with Host Mismatch: https://cwe.mitre.org/data/definitions/297.html
- CWE-298, Improper Validation of Certificate Expiration: https://cwe.mitre.org/data/definitions/298.html
- CWE-299, Improper Check for Certificate Revocation: https://cwe.mitre.org/data/definitions/299.html

Certificate renewal and production key-file ACL policy remain separate configuration/deployment gates. Do not describe successful PEM loading or a key-pair match as evidence that a certificate is trusted, current, unrevoked, or valid for a production hostname.

The TLS session engine itself owns no SOCKET. `c/net/ck_iocp_tls_transport.[ch]` adapts one already-accepted registry handle to one TLS session: its per-connection IOCP callback retires tracked RECEIVE/SEND results, feeds and pulls bounded ciphertext, and exposes a bounded plaintext queue plus `close_notify` completion. This adapter registers its per-connection RECEIVE/SEND callback with the connection owner before its first I/O, and the shared completion router selects it under a callback-lifetime pin. It does not own certificate configuration/listener startup and is not invoked by production `main()`. The process-level network shutdown coordinator can explicitly own a started transport after registration and will cancel/drain it before releasing the TLS session and connection; component tests do not make that path part of production startup. The TLS engine uses the verification mode of its configured `SSL_CTX`: default mode does not authenticate a client, while required mode rejects missing or untrusted client certificates. The adapter still does not map a certificate to an application principal or bind it to an authenticated SNI/HTTP authority. Its SNI value remains client-supplied connection metadata only, not an authenticated or authorized virtual-host identity.

TLS private key 必須：
- 最小檔案權限
- 最小程序權限
- 不進入一般日誌
- 不進入 debug dump

The TLS engine regression additionally asserts that both the server `SSL_CTX` and a newly created per-connection `SSL` report a maximum early-data allowance of zero, that the session-ticket count is zero, that the session cache is `SSL_SESS_CACHE_OFF`, and that the no-compression/no-renegotiation/no-ticket options remain set (`CKARTA_TLS_EARLY_DATA_DISABLED_OK`). This is a configuration regression test; it is not a client-side PSK/0-RTT interoperability test, because session resumption and early-data processing are intentionally not implemented. The TLS engine regression covers TLS 1.2/1.3 handshakes, rejection below TLS 1.2, valid/mismatched/encrypted key loading, rejection of expired and not-yet-valid local leaf certificates, optional DNS-ID matching/mismatch, local IP-ID preflight, IPv4/IPv6 no-SNI presented-leaf IP SAN verification, CN-only rejection, full-leftmost wildcard one-label matching, multi-label and partial-wildcard rejection (CKARTA_TLS_SERVER_DNS_NAME_PREFLIGHT_OK), ALPN selection/rejection, SNI metadata, encrypted application data round-trip, bounded BIO backpressure, both-direction `close_notify`, malformed/truncated handshake input and unexpected transport EOF. Its required-client-auth subtest verifies a trusted client certificate succeeds with a present peer certificate and `X509_V_OK`, and verifies both absent and untrusted client certificates are rejected. The config regression also rejects a required mode without a CA bundle and a CA bundle supplied while mode is `none`, preserving the prior transactional snapshot. The standalone IOCP TLS transport loopback additionally exercises one accepted Winsock connection, ACCEPT routing through the accept dispatcher, encrypted RECEIVE/SEND dispatch through the shared completion router and worker pool, client handshake/data, plaintext extraction and reciprocal `close_notify`. The process-shutdown loopback additionally verifies queued-lease transfer, coordinator TLS-owner registration, forced socket cancellation, worker-live completion drain, handler/session/lease teardown and registry/connection retirement. Session resumption is intentionally disabled; optional CRL checking is implemented only when `tls_client_crl` is configured with required client auth. CRL refresh/reload, OCSP, certificate-to-principal mapping, client reference-identity policy, SNI/HTTP authority binding and production listener/request-dispatch integration remain future work.

For established TLS, a raw TCP EOF without authenticated TLS `close_notify` is not a clean end of the application byte stream. The transport owner must retain all IOCP operation buffers until their completions retire, drain ciphertext produced by handshake/read/write/shutdown even when OpenSSL reports WANT_READ, and only reclaim the session after transport operations and application-buffer borrows have ended. A completed engine-level TLS shutdown does not itself close the caller-owned SOCKET; the IOCP ingress adapter closes it after the final encrypted SEND completion.

Nginx TLS 模組文件：
https://nginx.org/en/docs/http/ngx_http_ssl_module.html

TLS identity binding is a precondition for virtual-host selection and authorization: the negotiated SNI, effective HTTP Host/authority and any future client-certificate authentication result must be bound into one request context before Servlet security constraints are evaluated. No layer may authorize from an incomplete identity supplied only by that layer.

NGINX's security-advisory index lists CVE-2026-132779 (excessive CPU use in TLS 1.3 when `ssl_early_data` is enabled), CVE-2026-120967 (SNI bypass with client-certificate validation in the stream module), and CVE-2026-141128 (segmentation fault in TLS 1.3 keepalive connections). The pinned Nginx 1.30.4 reference lies within the affected version ranges listed by that index. This does not establish Ckarta exposure. Ckarta now has an opt-in standalone required-client-certificate mode, but it does not implement SNI-based certificate selection or co-bind that policy to HTTP authority; no production listener uses this path. The advisories therefore remain regression prompts: keep early data disabled, and before production mTLS verify absent/unknown SNI, certificate/client-auth policy and effective HTTP Host/authority are co-bound. NGINX's HTTPS documentation also warns that, without SNI, the default server's SSL configuration may establish the TLS connection before HTTP virtual-server selection changes; Ckarta must not split the selected certificate/client-auth policy from the eventual HTTP authority. See [REFERENCE_SOURCES.md](REFERENCE_SOURCES.md#nginx-tls-security-advisory-regression-prompts).

Until the TLS transport is connected to production request dispatch and its negotiated identity is validated, the runtime must not claim a request is secure or fabricate Jakarta Servlet secure-transport attributes such as `jakarta.servlet.request.secure_protocol`, cipher suite, key size or SSL session id. Populate those attributes only from the actual negotiated TLS connection and its validated request context.

### Production SNI, virtual-host and HTTP authority requirements

Production multi-host TLS MUST select the complete virtual-host security policy before client-certificate verification, not merely replace the server certificate. The selected policy includes client-auth mode, trust anchors/acceptable CA names, verification depth and revocation settings. The policy must be correct for both a handshake completed in the first call and a handshake resumed across asynchronous IOCP completions. NGINX CVE-2026-120967 is a relevant regression-design warning: its stream TLS path could verify a client certificate using the default server configuration after a synchronous handshake even though SNI selected another virtual server. This is not evidence of a Ckarta vulnerability.

A listener MUST have an explicit no-SNI default virtual host whose certificate covers every configured listener IP address with SAN iPAddress entries. A supplied but unknown SNI name MUST fail closed; it must not silently select a different tenant's default certificate or client-auth policy. The selected TLS-host identity must remain pinned through HTTP parsing and routing. Production HTTP routing MUST use `effective_authority` and `authority_source` from the HTTP parser and compare the request authority with the TLS-selected host under one documented normalization policy before dispatch. The current parser's borrowed authority span must not outlive its backing parser/input storage.

The configuration parser stores bounded listener and virtual-host declarations: concrete numeric IPv4/IPv6 endpoints, one explicit default per listener, unique normalized DNS names per listener, no wildcard/trailing-dot names, and a declared certificate/key pair per host. Client-auth CA/CRL/depth relationships are checked before commit. The separate TLS preparation phase now loads PEM material, checks key matching, server-certificate purpose/validity, every configured DNS SAN and each default listener IP SAN, and constructs one SSL_CTX per host.

The standalone context-set API now selects a listener-scoped host from the raw ClientHello SNI extension, rejects malformed/unknown supplied names, and applies that host's per-SSL verification parameters, callback, depth and SSL options. Set-level session ownership pins the routing snapshot, callback arguments and every host context until session retirement. It remains a component API: production main() still refuses listener/vhost mode before socket admission. No production Host/SNI binding or application-principal mapping is implemented. Full IDNA/Punycode validity, HTTP authority normalization, port matching, Host-to-SNI comparison and the exact unknown-host HTTP response remain pending.
## 9. HTTP security headers

可由 C output filter（輸出過濾器）提供設定化安全標頭。

可考慮：

Strict-Transport-Security
X-Content-Type-Options
Content-Security-Policy
Referrer-Policy

但不能假設所有網站都適合相同政策；設定應由部署者明確控制。

Tomcat HttpHeaderSecurityFilter：
https://tomcat.apache.org/tomcat-11.0-doc/api/org/apache/catalina/filters/HttpHeaderSecurityFilter.html

## 10. Access control

Ckarta must not rely on Java SecurityManager as a sandbox or authorization boundary. Servlet 6.1 no longer references SecurityManager APIs; isolation and authorization must be explicit in the OS deployment boundary, native capability/ownership validation, and Servlet-defined security constraints.

C：

IP/CIDR access control
rate limiting
connection limiting
route policy

Java：

Servlet/application authorization semantics

Nginx access module：
https://nginx.org/en/docs/http/ngx_http_access_module.html

## 11. Least privilege

公開服務不能長期以 root 執行。

master 與 worker 權限應可分離。

管理平面應與公開 HTTP listener 分離。

## 12. Error handling security

例外與錯誤回應本身是 attack surface，必須防止 stack trace/version/path 洩漏、log injection、retry amplification、error-path memory leak、double completion 與 cancellation 後 use-after-free。完整錯誤架構與 disclosure policy 見 `docs/EXCEPTION_HANDLING_RESEARCH.md`。

### Concurrent request isolation and object lifetime

Treat cross-request and cross-stream state confusion as a security issue, not merely a data-corruption defect. Authentication/tenant/session data and request/response/parser state must remain bound to an explicit request or stream identity. Shared-resource checks and use must be serialized under the same normalized resource identity. Pooled request/response objects, callback contexts, operation records, and buffers must not be recycled until all concurrent processing and asynchronous references have retired, and must have one exactly-once retirement owner.

Any check-then-act sequence over cross-thread shared connection state, TLS/session data, routing or runtime configuration, and configuration/connection/session counters MUST be one synchronized transition. Use a `CRITICAL_SECTION`, `SRWLOCK`, or an atomic read-modify-write/compare-and-swap operation whose atomic scope covers the complete decision and update. A separate atomic load/check followed later by an independent store is not sufficient. No unsynchronized check-then-act sequence may remain on a network request, connection completion, authentication, quota, admission, or shutdown path. This requirement extends the existing check/use invariant; the canonical detailed review is docs/THREAD_MODEL.md §71 (items 1 and 3). Do not duplicate its lock-order, ownership, and interleaving checklist here.

CWE-362, Concurrent Execution using Shared Resource with Improper Synchronization:
https://cwe.mitre.org/data/definitions/362.html

CWE-367, Time-of-check Time-of-use (TOCTOU) Race Condition:
https://cwe.mitre.org/data/definitions/367.html

C/CRT signal-handler code MUST follow the stricter handler contract in docs/rules/PROJECT_CONTRACTS.md §7.3: the handler may only assign a notification value to a `volatile sig_atomic_t` object and return. It MUST NOT call `malloc`, `free`, `printf`, `fprintf`, `syslog`, other logging/stdio/heap routines, blocking synchronization, or APIs that perform system calls; it MUST NOT read or write other shared application state. The UCRT `signal` handler contract and a Win32 console-control callback are different platform interfaces; do not substitute a POSIX async-signal-safe list for the UCRT/Win32 contract.

CWE-479, Signal Handler Use of a Non-reentrant Function:
https://cwe.mitre.org/data/definitions/479.html

The mandatory concurrency review checklist and version-scoped Apache httpd/Tomcat case studies are maintained in `docs/THREAD_MODEL.md` and `docs/REFERENCE_SOURCES.md`. The cited CVEs are regression-test prompts, not evidence that Ckarta is affected. Current IOCP connection and worker tests are standalone slices; production request/Servlet dispatch and cross-layer identity validation remain pending.

## 13. Security testing

必須逐步建立：

- parser fuzzing
- request smuggling test corpus
- Slowloris test
- header bomb test
- body bomb test
- path traversal corpus
- TLS malformed input
- connection exhaustion
- worker queue exhaustion
- upstream timeout／disconnect
- JNI lifetime race

### 安全成熟度判定

「網路安全性不得低於 Nginx 與 Tomcat」不能用功能清單直接證明。

Ckarta 只有在以下證據完成後，才能對外宣稱達到相應安全基準：

1. 功能對標。
2. 安全測試通過。
3. fuzzing 結果。
4. memory sanitizer 結果。
5. dependency vulnerability review（相依套件弱點審查）。
6. protocol interoperability（協定互通）。
7. 長時間壓力測試。
8. 針對已知漏洞類型的 regression test（回歸測試）。

未達成前只能稱為「安全設計目標」，不能稱為「已達成」。

## 14. CGI/FastCGI optional-module security

CGI/FastCGI is optional and is not part of the core security boundary by default. If enabled, require executable/upstream allowlists, bounded child-process counts and stdin/stdout/stderr buffers, CPU/wall-clock limits, controlled environment and working directory, client-disconnect cancellation, and reliable child reaping. Never pass a request URI or query string to a shell interpreter. When the module is disabled, the core must not initialize its execution state. The module design and threat model belong to [`CGI_FASTCGI_RESEARCH.md`](CGI_FASTCGI_RESEARCH.md).


## 15. Response splitting and future response-header APIs

The current response serializer emits only core-generated status/framing fields and has no arbitrary application-controlled response-header setter. The reviewed source does not establish a current response-splitting vulnerability. Treat every future response-header, reason-phrase or redirect-header API as a security boundary:

- Only the core serializer may emit HTTP status-line/header-line syntax; do not expose raw header-block concatenation to applications.
- Validate field names and values using RFC 9110 §§5.1 and 5.5. Reject CR, LF, NUL and prohibited control octets after all application transformations/decoding; do not emit obsolete folded lines.
- Validate the complete header set before committing or submitting any header bytes. Invalid metadata must fail the response transaction without emitting a partial response.
- Add wire-level regression tests for literal/percent-decoded CR/LF, NUL/control octets, malformed field names/values and attempted injected status/header lines.

RFC 9112 §11.1 discusses response splitting/CRLF injection and recommends limiting CR/LF emission in the header section to the core protocol implementation. See docs/HTTP_RESPONSE_STATE.md and the verified specifications in docs/REFERENCE_SOURCES.md:
https://www.rfc-editor.org/rfc/rfc9112.html
https://www.rfc-editor.org/rfc/rfc9110.html


## 16. Historical security review input

The root-level [`secure_advice.txt`](../secure_advice.txt) is a historical source review at commit `102ba9e`. That report states 32 findings (High 13 / Medium 14 / Low 5) and 16 native PoC reproductions at its own baseline. Those are the report's historical claims, not a verified count of current vulnerabilities or current unresolved issues.

Do not mark a finding resolved merely because a similar recommendation appears in a canonical contract. Reassess any reused finding against current source reachability, callers, ownership, tests and Windows UCRT64 behavior. Current security requirements remain in this document and its specialist owners; current implementation state is in `WORK_STATE.md`; dated review/verification history is in `WORK_LOG.md`. The original report is retained as historical input, not as a second live security checklist.


## 17. Review of `sr28Lucas_advice.md` (2027-01-01)

The report `../sr28Lucas_advice.md` is retained as historical review input, not as an authoritative current finding list. Its stated source baseline is `5096d78`; the current review baseline for this assessment was `12d2ba21554129aa009e2bf5064981b541536341`. Report line numbers, severity labels and claims of reproduction were independently checked against the later source, tests, API contracts and Windows UCRT64 CI evidence. The report explicitly states that it did not execute the Windows UCRT64 Winsock/IOCP/JNI binaries, libFuzzer or TSan. Its Linux ASan/UBSan observations are not Windows product acceptance evidence.

### Confirmed and corrected in this slice

- The HTTP parser discarded the parsed `Connection: close` flag when the request used chunked framing. The flag is now preserved independently of the body mode; a parser regression covers chunked plus close.
- The chunked decoder could count a trailer CR and LF without rechecking the aggregate limit before accepting LF. The aggregate limit is now enforced on both octets; tests cover exactly 16,384 trailer-section octets and rejection at 16,385.
- The response transaction previously accepted bodies for 204 and 304. It now rejects body writes for 204, 205 and 304; 204 also rejects Content-Length, 205 emits an explicit zero length for its empty response, and 304 does not auto-generate Content-Length while retaining a caller-supplied hypothetical-200 representation length.
- The duplicate `tls_server_ip_address` fixture test ran after `incomplete_config` had been destroyed, so it tested the uninitialized-object guard rather than duplicate parsing. It now runs against a live initialized configuration and asserts transactional rollback.

### Findings not accepted as current vulnerabilities

- The reported `valid_host()` port-bound concern was rechecked against the later parser and regressions; it is not carried forward as a current finding. HTTP/0.9 rejection is an intentional supported-protocol policy in `HTTP_FRAMING_POLICY.md`, not a bug.
- The recommendation to reject every wildcard certificate identity is incompatible with the current explicit TLS identity contract: complete leftmost-label wildcards are permitted, partial-label wildcards and subject-CN fallback are not. The contract was not weakened or broadened.
- The TLS server IP setting's textual form is ultimately checked by OpenSSL's IP verification-parameter API during SSL_CTX preparation before JVM bootstrap. Earlier rejection during configuration parsing would improve diagnostics, but the report did not establish an identity-verification bypass.
- The completion queue destroy API explicitly requires callers to stop/join publishers and externally exclude new API entrants. A failed close notification leaves the queue object available for retry; destroy reports failure rather than reclaiming a queue with active waiters. This is a strict caller precondition and retry contract, not the unconditional use-after-free/permanent deadlock asserted by the report.
- Router destruction requires external worker/API quiescence; its global-lock hot path and the registry/consumer linear scans are contention/scalability concerns, not demonstrated security defects. The TLS pump limit, retry-after-partial-destroy, JNI shared-lock duration, Servlet ByteBuffer position/limit behavior, AsyncContext timeout/listener behavior, stack use, NativeRequest non-zero-position handling, configuration dump escaping, embedded-NUL handling, generation overflow and PE/dependency audit coverage remain separate evidence or hardening tasks. They are not marked fixed by this review.
- The consumer notifier's `TryEnterCriticalSection` can return `ERROR_BUSY`, but the accept dispatcher no longer rejects the accepted connection solely for this transient contention. It retains at most one generation handle per listener and retries through a one-shot timer with bounded 1–64 ms exponential backoff; each attempt holds only a fresh short runtime submission reservation and never blocks on the consumer/registry lock. Windows regressions cover both lock sources, backoff saturation, exact one-time transfer and STOPPING timer quiescence. This resolves the component-level contention handoff gap, not production listener integration or queue-capacity/resource-exhaustion policy. Do not replace the try-lock with a blocking lock under runtime admission.
- The report's statement that the production executable is still a smoke path is accurate and remains an integration gate, not evidence that the standalone listener/TLS components are already production-wired. CI action pinning, Windows runtime DLL closure, TLS 1.2 cipher policy and the tracked compile log also remain independent supply-chain/operational hardening reviews.

### Scope and evidence boundary

This assessment does not claim an exhaustive audit, fuzzing, sanitizer coverage, TSan coverage, Servlet 6.1 TCK compliance or production network-server security. No Java/JNI implementation was changed; OpenJDK/HotSpot source tracing therefore was not applicable to this slice. No Nginx implementation or advisory is treated as proof of equivalent Ckarta exposure. Canonical HTTP semantics live in `HTTP_FRAMING_POLICY.md` and `HTTP_RESPONSE_STATE.md`; current work status and remaining gates live in `WORK_STATE.md`; pinned normative/upstream references live in `REFERENCE_SOURCES.md`. The historical report itself is not edited and is not a second live issue tracker.


## 18. Multi-host TLS selection and HTTP authority admission

The listener/vhost prepare path creates one SSL_CTX-backed server context per virtual host and validates each certificate/key pair, server-certificate purpose, declared DNS SANs, default-host listener IP SAN, and per-host client-auth/CA/CRL/depth policy before any listener is bound. The context set installs an early ClientHello callback, performs exact listener-scoped SNI selection, chooses the listener's explicit default only when SNI is absent, and rejects malformed or unknown supplied SNI. The callback reapplies the selected verification parameters, non-NULL verification callback, depth and SSL options. A set-level session pin keeps the immutable listener/vhost routing records, callback arguments and contexts alive through TLS session destruction. TLS 1.2+ is required; resumption, tickets and early data remain disabled.

The selected virtual-host index exposed by ck_tls_session_get_virtual_host_index() is connection-level TLS routing metadata. It is not an authenticated application principal and does not by itself authorize HTTP routing. Every HTTP request on this connection must have its effective authority checked against that selected host and its listener before routing or Servlet security.

The standalone validator ck_http_tls_authority_validate() implements this check:

- For origin-form and asterisk-form, it uses the parser's Host-derived authority. For absolute-form, it uses the request-target authority and requires an https scheme; Host remains syntactically required by the parser but is not used to override the target authority.
- DNS authorities follow the existing ASCII A-label configuration policy and are lowercased; only percent-encoded RFC 3986 unreserved octets are decoded. IP literals are parsed with InetPtonA and compared as binary addresses. An IP literal can match only the selected default virtual host and its listener's configured address; DNS names must match one of the selected host's configured names. RFC 3986 IPvFuture literals are syntactically recognized but unsupported by the address model and map to 501.
- An omitted or empty port means HTTPS port 443. An explicit decimal port is checked in the range 0–65535, normalized numerically (including leading zeroes), and must equal the selected listener's configured port. Port zero is syntactically valid but cannot match a configured listener.
- A malformed authority maps to 400; a scheme/host/port mismatch maps to 421; CONNECT and valid-but-unsupported IPvFuture literals map to 501; an invalid session/context-set association is an internal fail-closed condition. A non-MATCH result must not reach application routing.

The validator reads the parser's borrowed effective_authority span synchronously and does not retain it. Its caller must complete the decision before the HTTP input/request is advanced or reset, while the transport-owned TLS session and context-set pin are still alive. The existing shared-router TLS loopback now parses the actual decrypted request and tests the binding result, plus mismatched authority/port, malformed port, absolute-form Host precedence, CONNECT and invalid-session cases. The helper is compiled into the product source set but is not yet called by production dispatch; main() still fails closed before production listener admission. The tests do not establish production HTTP authorization, an authenticated user identity, or Servlet security integration.

OCSP policy, CRL refresh/reload orchestration, certificate-to-principal mapping, client reference-identity policy, key-file ACL/renewal, production process startup/rollback, production invocation of the authority gate, and host-bound session resumption remain separate gates.


### TLS-decrypted HTTP request admission

The standalone `ck_net_iocp_tls_http_ingress_t` calls the TLS-authority validator after header parsing and before returning the request-header event. Only MATCH exposes a request pointer to the caller. A TLS-selected host/listener mismatch is returned as 421; malformed authority as 400; supported syntax outside the implemented authority model as 501; an invalid session is an internal fail-closed event with no client status. This prevents the component caller from routing a mismatched request, but it is not a production response writer or a durable `ck_error_t` mapping.

The owner copies TLS plaintext into a fixed 64 KiB staging buffer. Parser/body pointers are borrowed: body storage remains stable until explicit acknowledgement, and request metadata remains stable until next-request advancement or shutdown release. The owner refuses shutdown with `ERROR_BUSY` while either borrow is outstanding; the caller must release them before transport/session/registry reclamation. The current process-level coordinator can register and unregister this combined TLS/HTTP owner; unregister preserves the pointer on BUSY/error and clears it only after owner shutdown succeeds. The caller must still stop its protocol loop and quiesce event waiters/API entrants before reclaiming owner storage. The coordinator registration is implemented and tested as a component boundary; production `main()` still does not assemble or start the network stack.

The loopback now exercises a matching request path, 421 rejection before request exposure, fragmented body acknowledgements, pipelined requests and incomplete HTTP input on TLS `close_notify`. No production listener is enabled; no response is serialized by this owner; SNI/authority binding still does not authenticate an application user or replace Servlet security.

The legacy unmanaged initializer/API does not apply managed deadline or body-quota policy. The managed initializer requires caller-supplied handshake/header/body-total/body-idle/keep-alive durations and maximum body bytes; its wait API enforces monotonic phase deadlines and Content-Length/cumulative decoded-chunked quotas before exposing over-limit body spans. Neither path by itself supplies a reviewed public default, active-connection limit, full process-wide memory cap or production response writer. Managed 408/413 outcomes are component events, not wire responses. A 64 KiB staging cap alone is not a substitute for aggregate resource limits. The caller must also stop BODY acknowledgement while downstream processing is blocked and close rather than advance the parser when HTTP connection semantics require closure.

## TLS/HTTP event, deadline and memory-admission gate

The managed TLS/HTTP event owner is implemented in `c/net/ck_iocp_tls_http_ingress.[ch]`. It uses one single-consumer state machine, a borrowed manual-reset event (including handshake-complete notification), monotonic phase deadlines, Content-Length and cumulative decoded-chunked-body limits, acknowledgement-based backpressure and a response-drained reuse gate. Exact API/state transitions and regression scope are canonical in CONNECTION_OWNERSHIP.md.

The managed memory reservation covers only the two current fixed buffers: 64 KiB TLS plaintext ring plus 64 KiB HTTP staging (128 KiB per admitted owner). It reserves before queue handoff/allocation and releases after transport and staging reclamation. It does not account for OpenSSL allocations, connection/OVERLAPPED objects, parser metadata, future body buffers or total process RSS; do not describe it as a complete process-wide memory ceiling.

Timeout durations, maximum body bytes and whether BODY_TOTAL counts time under downstream backpressure remain caller-supplied policy, not approved product defaults. Header/body timeout events expose a 408 mapping and phase but the owner aborts rather than serializing a response; 413 is likewise an event/status outcome without a wire response. Production response serialization/dispatch, listener startup, rollback and full resource accounting remain gates. Production listener admission stays blocked until these are integrated and exact-head UCRT64 tests pass.

## 19. Dated Nginx advisory sweep (2027-01-02)

The official Nginx security-advisory index was reviewed on 2027-01-02:
https://nginx.org/en/security_advisories.html

This is a bounded regression-prompt review, not an assertion that Ckarta shares Nginx's implementation or is affected by the listed CVEs.

- CVE-2026-137663 (request-body discard/use-after-free), CVE-2026-118899 (TLS 1.3 request-body read loop), and CVE-2026-141128 (TLS 1.3 keep-alive failure) remain relevant prompts for Ckarta's borrowed-body cancellation, bounded TLS progress, and keep-alive/terminal lifecycle tests.
- CVE-2026-97629 (TLS session-ticket forgery) reinforces the existing gate: session resumption/tickets remain disabled until host identity and policy are bound to resumed sessions.
- CVE-2026-141132 (header buffer overflow with Nginx's `underscores_in_headers` configuration) is a hostile header-name bounds/fuzzing prompt. Ckarta does not expose that configuration option; no equivalent code path or vulnerability is inferred.
- CVE-2026-132779 concerns TLS 1.3 early-data processing. The inspected Ckarta TLS context sets the maximum early data to zero with `SSL_CTX_set_max_early_data(context, 0)` in `c/tls/ck_tls_engine.c`; early data is therefore disabled in this code path.
- CVE-2026-141133 (`$document_root` memory disclosure), CVE-2026-141135 (HTTP/3/OCSP), and CVE-2026-141138 (the MP4 module) concern features not present in the reviewed Ckarta network/TLS components and are not current Ckarta exposure claims.

The remaining independent gates include parser fuzzing/header-name boundary corpus, deadline and body cancellation races, response-pending/pipeline ordering, memory-reservation concurrency, and production request/Servlet integration. Nginx advisories do not replace direct Ckarta source review or exact-head Windows tests.
