# Last work report

## Slice

Implement the first bounded listener/virtual-host configuration representation and transactional validation tests on Windows x64 MSYS2 UCRT64. This slice does not initialize per-host TLS contexts or start production listeners.

## Baseline and mandatory startup

- Completed WORKING_RULES MANDATORY STARTUP in order: root rules, WORK_PROMPT.txt, DOCUMENT_MAP.md, WORK_STATE.md, live branch/HEAD/tree/branches/PR/CI, task-routed canonical owners, log/sanitizer.log, current source/test/build paths and applicable naming/Markdown/evidence rules.
- Branch: UCRT64-dev. Pre-slice HEAD: 668ecf4d61287723f4be055a35b4f6256d2bc290. No open PRs. Exact-head pre-slice workflow #1442 / ID 53102154755 passed both CLANG64 sanitizer and UCRT64/OpenJDK 21 jobs. This verifies only the parent source/test baseline.
- Read the checked-in manual log/sanitizer.log; it records the prior 24-executable CLANG64 sanitizer run and the intentional Java AssertionError failure-path stimulus followed by native cleanup markers. No local UCRT64 run is claimed. The GitHub connector exposes the committed remote tree, not the user's local working-tree status.

## Source changes

- c/config/ck_config.h and c/config/ck_config.c: added bounded listener and virtual-host records; explicit endpoint/name/TLS-policy setters; numeric IPv4/IPv6 parsing; normalized IDs and DNS names; duplicate endpoint/name and cross-field validation; bounded arrays; and clone/commit/destroy support in the existing configuration transaction.
- c/core/main.c: registered the flat listener/vhost directives. The executable explicitly rejects the new mode after declaration validation and before TLS preparation/JVM startup because the per-host TLS context set and production listener owner are not implemented.
- tests/config_load_test.c and tests/config/*.conf: added transactional IPv4/IPv6, duplicate-endpoint, malformed-address, default/name, duplicate-name, per-host mTLS cross-field, mixed-mode, capacity, wildcard/port/name-policy and failed-reload preservation cases.

## Configuration contract

The grammar is flat and ID-based; no block syntax was added. Initial bounds: 16 listeners, 64 virtual hosts, 16 server names per host and 1–65535 for both backlog and max_connections. Each listener needs one default host; named hosts need a DNS name; all hosts need certificate/key paths. Per-host client auth defaults to none; required needs a CA, while CRL/depth require required. Legacy global TLS directives cannot be mixed with the multi-host mode. Wildcards and trailing-dot names are rejected; accepted DNS names are lowercased A-label syntax only, with no IDNA conversion/Punycode validation in this parser.

## Documentation changes

Updated STARTUP_CONFIGURATION_RESEARCH.md, STARTUP_STATE_MACHINE.md, SECURITY_BASELINE.md, CORE_CONFIGURATION_CANDIDATES.md, REFERENCE_SOURCES.md, BUILD_SYSTEM.md, WORK_STATE.md, WORK_LOG.md and this report. DOCUMENT_MAP.md was not changed because ownership/task routing did not change.

## Verification and limits

- The new exact-head Windows UCRT64 build/test result is PENDING at this handoff; do not infer success from the parent #1442 run.
- No local MSYS2 UCRT64 execution is claimed.
- The configuration tests do not prove certificate file existence, key pairing, DNS/IP SAN coverage, SNI selection, per-host handshake verification, HTTP authority matching or production listener readiness.
- No production socket, Winsock startup, OpenSSL context, worker, JVM or Servlet container is started by the new configuration handlers.
- Re-read all committed source/tests/docs and compare the final tree diff before handoff; update the verification status only from the exact-head workflow result.

## Next gate

1. Pass/fix the exact-head UCRT64 Debug test, Release build and clean.
2. Implement TLS context preparation for every virtual host, including certificate/key validation and SAN identity coverage.
3. Implement and test SNI/default/no-SNI/unknown-SNI selection and full per-host client-auth policy on synchronous and asynchronous handshake paths.
4. Only then design the process/network owner and its reverse-order partial-startup rollback before production listener admission.
