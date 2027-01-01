# Ckarta Document Map

Status: canonical document ownership, startup order, authority boundaries, and task routing.
This index does not duplicate technical specifications. Each row names one primary owner.

## 1. Mandatory startup order

1. Repository root: `WORKING_RULES` — quick, plain-text global rules.
2. `docs/WORK_PROMPT.txt` — session recovery, task procedure, and handoff.
3. This file — canonical owners and task routing.
4. `docs/WORK_STATE.md` — current verifiable state and active gates.
5. Read only the specialist documents selected below for the task.

At every session start, query the live branch, HEAD, tree, relevant PRs/branches, and CI. Saved SHAs and dated reports are historical baselines only.

## 2. Work control and state

| Document | Sole responsibility |
|---|---|
| `docs/WORK_PROMPT.txt` | Mandatory startup, task slicing, evidence reuse, impact review, verification, and handoff procedure. |
| `docs/DOCUMENT_MAP.md` | Canonical owner registry, authority boundaries, and task routing. |
| `docs/WORK_STATE.md` | Current state, verified implementation slices, active branches, blockers, gates, and next work. Never use it as a changelog. |
| `docs/WORK_LOG.md` | Append-only dated record of completed work, decisions, and verification limits. |
| `docs/LAST_WORK_REPORT.md` | Latest complete session handoff; overwrite each session. |
| `docs/WORKING_TREE.md` | Repository directory/function guide; live Git tree remains authoritative. |
| `docs/CODEX_PROMPT.md` | Compatibility pointer to WORK_PROMPT; contains no independent workflow rules. |

## 3. Detailed cross-cutting rules

The root `WORKING_RULES` is the quick entry. Detailed normative rules are split by responsibility:

| Document | Sole responsibility |
|---|---|
| `docs/rules/DOCUMENT_CONTROL.md` | Rule hierarchy, authority, document maintenance, repository synchronization, branches, exceptions, and indexing. |
| `docs/rules/PROJECT_CONTRACTS.md` | C/Java project boundary, normative sources, ISO C and UCRT/CRT signal-handler semantics, language/compiler baseline, Windows platform contract, upstream reference, and licensing constraints. |
| `docs/rules/RUNTIME_ENGINEERING.md` | C memory/ownership, concurrency, ABI, JNI, nonblocking boundaries, HTTP/Servlet, errors, cancellation, threads, and runtime safety invariants. |
| `docs/rules/EVIDENCE_AND_VERIFICATION.md` | Research/source evidence, test gates, reproducibility, CI, and strength of claims. |
| `docs/MARKDOWN_LATEX_RULES.txt` | Canonical plain-text standard for GitHub Markdown structure, LaTeX delimiters, and parser-safe mathematical source. |
| `docs/NAMING_CONVENTIONS.txt` | Canonical plain-text naming and C formatting standard for Ckarta C, Java, JNI boundaries, tests, and documents. |

## 4. Architecture and product design

| Document | Sole responsibility |
|---|---|
| `docs/ARCHITECTURE.md` | Overall target architecture and C/Java/JNI responsibility boundary. Actual progress belongs to WORK_STATE. |
| `docs/DESIGN_DECISIONS.md` | Concise decision matrix and rationale; detailed evidence belongs to its specialist research owner. |
| `docs/ENTRYPOINT_DESIGN.md` | C process entry point and JVM bootstrap topology. |
| `docs/STARTUP_STATE_MACHINE.md` | Target startup, rollback, readiness, and shutdown state machine. |
| `docs/STARTUP_CONFIGURATION_RESEARCH.md` | Configuration parsing, validation, snapshot, and reload design research. |
| `docs/MODULE_ARCHITECTURE_RESEARCH.md` | Native module registration, loading, hooks, dependency ordering, and lifecycle research. |
| `docs/CORE_CONFIGURATION_CANDIDATES.md` | Candidate configuration options; not an implemented or committed public configuration API. |
| `docs/CODE_SIMPLICITY_AND_PERFORMANCE.md` | Cross-cutting code simplicity, maintainability, and performance engineering policy; not benchmark evidence. |

## 5. Runtime contracts and component owners

| Document | Sole responsibility |
|---|---|
| `docs/CKARTA_FUNCTION_FLOW.md` | Ckarta-owned function flow and implementation-level function/lifecycle conventions. |
| `docs/CONNECTION_OWNERSHIP.md` | Connection/request/Java request/AsyncContext ownership and lifetime relationships. |
| `docs/CONCURRENCY_MODEL.md` | High-level concurrency principles and C/Java parallelism boundary. |
| `docs/THREAD_MODEL.md` | Concrete thread roles, JNI attachment, queue ownership, and shutdown constraints. |
| `docs/CANCELLATION_MODEL.md` | Cancellation authority and terminal behavior across connection, Servlet async, JNI, and shutdown. |
| `docs/ERROR_STATE_MATRIX.md` | Canonical error × lifecycle × owner × HTTP outcome matrix and terminal arbitration. |
| `docs/JNI_ABI.md` | Canonical C/Java JNI ABI, descriptor, buffer, and exception contract. |
| `docs/REQUEST_HANDOFF.md` | Implemented HTTP request → JNI → Java NativeRequest handoff slice and its limits. |
| `docs/SERVLET_INPUT_STREAM_MODEL.md` | ServletInputStream/ReadListener semantics and native request-body bridge contract. |
| `docs/HTTP_FRAMING_POLICY.md` | Sole HTTP/1.1 message-framing and parser-semantics policy. |
| `docs/HTTP_RESPONSE_STATE.md` | Native response transaction state, Content-Length invariants, and response lifecycle. |
| `docs/EVENT_BACKEND.md` | UCRT64-native IOCP completion contract, operation lifetime, batching, and shutdown. |
| `docs/SECURITY_BASELINE.md` | Threat model, C input/format-string/semantic protocol validation, composite protocol-state requirements, TLS peer-certificate identity verification, concurrency-security requirements, and security verification baseline. |

## 6. Research and external evidence

| Document | Sole responsibility |
|---|---|
| `docs/REFERENCE_SOURCES.md` | Fixed upstream revisions, normative standards, official APIs, peer-reviewed research, source metadata, and reference-source authority routing. |
| `docs/HOT_PATH_REVIEW.md` | High-level Nginx/Tomcat hot-path comparison and Ckarta hot-path principles. |
| `docs/FUNCTION_TRACE.md` | Function-level trace of pinned Nginx/Tomcat implementations. |
| `docs/EXCEPTION_HANDLING_RESEARCH.md` | Long-form exception, error propagation, recovery, and retry research. ERROR_STATE_MATRIX owns the normative state mapping. |
| `docs/GATEWAY_SERVLET_NATIVE_BRIDGE_RESEARCH.md` | CGI/FastCGI, Servlet, CGIServlet, HotSpot, and Ckarta JNI execution-boundary research. |
| `docs/CGI_FASTCGI_RESEARCH.md` | CGI/FastCGI external-application gateway feasibility and product-boundary research. |
| `docs/WEB_SERVER_THEORY_SERVLET_NGINX.md` | Web-server concurrency/queueing theory and Servlet/Nginx/Tomcat comparison. |
| `docs/SERVLET_6_1_CRITIQUE.md` | Neutral Servlet 6.1 strengths, limitations, and compatibility strategy. |
| `docs/TOMCAT_SERVLET_USER_COMPATIBILITY.md` | Servlet/Tomcat user-facing mental models and compatibility expectations from public developer material. |
| `docs/JNI_COST_MODEL.md` | JNI transition/objectification cost model and OpenJDK HotSpot implementation observations. |
| `docs/OPENJDK_21U_SOURCE_AUDIT.md` | OpenJDK 21u tag-difference audit for JNI/HotSpot conclusions. |
| `docs/MEMORY_ALLOCATION_RESEARCH.md` | Ckarta native allocation ownership, Windows allocator API feasibility, and security assessment; research only, not a normative allocator contract. |

## 7. Verification plans and retained historical evidence

| Document | Sole responsibility |
|---|---|
| `docs/THREAD_BENCHMARK_PLAN.md` | Reproducible thread-topology/JNI benchmark design; not a result report. |
| `docs/TCK_INTEGRATION_PLAN.md` | Jakarta Servlet 6.1 TCK integration and acceptance plan. |

Dated audit snapshots are historical evidence only, not current authority. Retain a separate audit document only while it contains unique, still-relevant evidence that has not been moved to its canonical owner; otherwise keep provenance in Git history and WORK_LOG.


## 8. Build system and toolchain

| Document | Sole responsibility |
|---|---|
| `docs/BUILD_SYSTEM.md` | Build entry point, `debug/release/clean` profiles, C/Java compile-time instrumentation and test exclusion, MSYS2 UCRT64 toolchain, JDK/JNI linking/loading, runtime dependency isolation, packaging, and build verification. |

## 9. Task routing

| Task | Read first |
|---|---|
| Any new session / lost context | WORKING_RULES → WORK_PROMPT.txt → DOCUMENT_MAP.md → WORK_STATE.md |
| Overall architecture or responsibility changes | ARCHITECTURE, DESIGN_DECISIONS, affected runtime contracts |
| Startup, JVM bootstrap, module/configuration work | ENTRYPOINT_DESIGN, STARTUP_STATE_MACHINE, STARTUP_CONFIGURATION_RESEARCH, MODULE_ARCHITECTURE_RESEARCH, CORE_CONFIGURATION_CANDIDATES |
| C/Java/JNI ABI or request handoff | JNI_ABI, REQUEST_HANDOFF, CONNECTION_OWNERSHIP, THREAD_MODEL, affected source/tests |
| Threading, notification, shutdown, cancellation | THREAD_MODEL, CONCURRENCY_MODEL, EVENT_BACKEND, CANCELLATION_MODEL, ERROR_STATE_MATRIX |
| Windows IOCP/Winsock completion backend | EVENT_BACKEND, CONNECTION_OWNERSHIP, THREAD_MODEL, WORK_STATE |
| UCRT64 native platform implementation | PROJECT_CONTRACTS, BUILD_SYSTEM, EVENT_BACKEND, THREAD_MODEL, current Win32 source |
| Native memory allocation / allocator strategy | MEMORY_ALLOCATION_RESEARCH, RUNTIME_ENGINEERING, PROJECT_CONTRACTS, SECURITY_BASELINE, BUILD_SYSTEM and REFERENCE_SOURCES |
| Build script, profiles, release compile-out, UCRT64 toolchain/JNI/runtime dependencies | BUILD_SYSTEM, PROJECT_CONTRACTS, THREAD_MODEL, EVENT_BACKEND |
| Servlet behavior/compatibility | Servlet 6.1 specification/API first; SERVLET_INPUT_STREAM_MODEL, SERVLET_6_1_CRITIQUE, TOMCAT_SERVLET_USER_COMPATIBILITY, TCK_INTEGRATION_PLAN |
| CGI/FastCGI/external gateway | CGI_FASTCGI_RESEARCH, GATEWAY_SERVLET_NATIVE_BRIDGE_RESEARCH, MODULE_ARCHITECTURE_RESEARCH |
| Source comparison/upstream implementation | REFERENCE_SOURCES, FUNCTION_TRACE, HOT_PATH_REVIEW, relevant upstream source pinned to its actual commit |
| JNI/thread performance | JNI_COST_MODEL, OPENJDK_21U_SOURCE_AUDIT, THREAD_BENCHMARK_PLAN |
| HTTP request authority / TLS SNI-to-authority binding | HTTP_FRAMING_POLICY, SECURITY_BASELINE, ERROR_STATE_MATRIX, CONNECTION_OWNERSHIP, BUILD_SYSTEM, REFERENCE_SOURCES and affected TLS/HTTP tests |
| TLS-decrypted HTTP request owner / plaintext-to-parser lifetime integration | CONNECTION_OWNERSHIP, HTTP_FRAMING_POLICY, SECURITY_BASELINE, ERROR_STATE_MATRIX, BUILD_SYSTEM and affected TLS/HTTP/IOCP tests |
| Security change | SECURITY_BASELINE, PROJECT_CONTRACTS for C/CRT semantics, THREAD_MODEL for synchronization invariants, REFERENCE_SOURCES and EVIDENCE_AND_VERIFICATION for evidence, HTTP_FRAMING_POLICY where relevant, and affected security tests |
| TLS product contract / data-plane architecture | PROJECT_CONTRACTS, ARCHITECTURE, DESIGN_DECISIONS, SECURITY_BASELINE |
| OpenSSL linking, DLL staging, PE dependency closure, and packaging | BUILD_SYSTEM, PROJECT_CONTRACTS, REFERENCE_SOURCES |
| Markdown documents, tables, code fences, links, or LaTeX expressions | MARKDOWN_LATEX_RULES.txt and the affected canonical owner |
| C/Java identifiers, source/test file names, packages, or JNI-bound names | NAMING_CONVENTIONS.txt, JNI_ABI.md, and all affected declarations/callers |
| Code/document simplification | WORKING_RULES, docs/rules/DOCUMENT_CONTROL.md, CODE_SIMPLICITY_AND_PERFORMANCE.md |
| Current status / next task / previous handoff | WORK_STATE, LAST_WORK_REPORT; WORK_LOG only when historical context is needed |

## 10. Authority and conflict resolution

- User-approved scope and task boundaries govern what work is requested; a plan does not authorize implementation outside that scope.
- WORKING_RULES and the detailed docs/rules files govern cross-cutting engineering/work policy. MARKDOWN_LATEX_RULES.txt owns Markdown/LaTeX authoring style; NAMING_CONVENTIONS.txt owns project naming and C formatting.
- The canonical owner in sections 4–7 governs its own domain contract, design, research, plan, or audit purpose.
- Applicable external specifications and official APIs govern normative language/protocol/platform behavior. Reference implementations and research are evidence, not normative specifications.
- WORK_STATE reports current repository status; current source, tests, Git state, and CI must be checked before accepting it.
- WORK_LOG and LAST_WORK_REPORT are historical/handoff aids, not sources of current truth.
- When two documents disagree, inspect their scope, source baseline, and evidence; update the true owner and its dependent indexes. Do not silently choose, duplicate, or merge incompatible requirements.

## 11. Document change rules

Before adding or moving any document, identify the existing owner and check for duplicate content. Update this map and all affected cross-references in the same change. Prefer editing an existing owner over adding a new file. Do not create date-based duplicate specialist documents; date-based reports belong in WORK_LOG or historical audit files.
