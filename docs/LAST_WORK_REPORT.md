# Last Work Report — 2026-12-30

## 1. Target and verified baseline

- Repository: `einekuhmachtmuh/Ckarta`, branch `UCRT64-dev`.
- Product target: Windows x64 / MSYS2 UCRT64 / UCRT / Win32 / Winsock / IOCP, Windows OpenJDK 21. Linux/main is not an acceptance gate.
- Session starting HEAD: `5f90480c2f4ccddda346a221d944a5836966f663`.
- Source/build fix: `9846f00b2c16d0bc11d6bd8c4d2e66811628871c`.
- Documentation baseline: `102ba9eb8904efb63b1fd4ff47346befe2726278`.

## 2. Build error diagnosis and correction

- Windows UCRT64 Actions run #1208 failed at the `iocp-worker` executable link inside `make test`.
- `tests/net/ck_iocp_worker_test.c` calls `ck_net_connection_init`, `ck_net_connection_post_receive`, `ck_net_connection_post_send`, `ck_net_connection_close`, and `ck_net_connection_destroy`. These functions are declared in `c/net/ck_iocp_connection.h` and implemented in `c/net/ck_iocp_connection.c`.
- The product PRODUCT_SOURCES array already included c/net/ck_iocp_connection.c. The separate iocp-worker compile_test invocation in scripts/build.sh listed ck_iocp_listener.c and ck_iocp_worker.c but omitted ck_iocp_connection.c. Because each test executable has its own explicit source list, the product source array did not satisfy this test's linker inputs. This precisely explains all five undefined references. The listener source supplies the runtime APIs needed by the connection owner; no additional source dependency was identified.
- Commit [`9846f00b2c16d0bc11d6bd8c4d2e66811628871c`](https://github.com/einekuhmachtmuh/Ckarta/commit/9846f00b2c16d0bc11d6bd8c4d2e66811628871c) adds only that required source to the worker-test link input. No API, ABI, declaration, definition or product behavior changed.
- Original failure: [Actions run #1208](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/52680561241). The PE import-closure and OpenSSL app-local probe passed before the linker error; native tests did not run after failure.
- Fixed build/test verification: [Actions run #1209](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/52682938648), exact source/test HEAD `9846f00b...`. Environment verification, Debug Build and test, Release build, Clean and all post-job cleanup passed. The Debug `make test` target runs `build/debug/tests/iocp-worker.exe`, so the repaired test was executed. Release PE audits also passed.

## 3. Concurrency-security research and project rules

Primary upstream evidence and exact version scopes are recorded in `docs/REFERENCE_SOURCES.md`:

- Apache httpd CVE-2019-0217: threaded `mod_auth_digest` race with cross-username authentication impact. The advisory does not identify the shared field or precise interleaving, so no more specific implementation-level claim is made.
- Tomcat CVE-2024-50379/56337: concurrent same-path reads/writes on case-insensitive filesystems and an incomplete prior mitigation. The inspected fix uses normalized per-resource read/write locking around resource metadata construction and the write.
- Tomcat CVE-2024-52317: HTTP/2 request/response recycling before concurrent stream processing had completed. The inspected fix separates stream replacement from request/response recycle, guards duplicate recycling and defers recycle until StreamProcessor completion.

The affected Tomcat releases are older milestone releases (11.0.0-M1 through 11.0.1 for CVE-2024-50379/56337; 11.0.0-M23 through M26 for CVE-2024-52317). The repository's Tomcat reference is 11.0.25, its Java baseline is 21, and Ckarta does not currently implement HTTP/2. These upstream CVEs are design and regression-test prompts, not evidence of Ckarta exposure.

Peer-reviewed supporting studies:
- Lu, Park, Seo and Zhou, ASPLOS 2008: 105 real-world concurrency bugs; sample-specific findings on operation ordering, multi-variable state and why lock-only changes often did not resolve bugs.
- Qiu et al., MSR 2022: empirical study of server-side request races.
- Llorente-Vazquez et al., IEEE Access 2023: concurrency memory-corruption vulnerabilities, exploitation and detection.

Project rules now require explicit multi-field invariants, request identity isolation, atomic check/use boundaries, exactly-once object reclamation, lock/callback boundaries, error/cancel/shutdown lifetime symmetry, and controlled interleaving tests. `THREAD_MODEL.md` owns the operational checklist; `RUNTIME_ENGINEERING.md` owns mandatory coding invariants; `REFERENCE_SOURCES.md` owns evidence and URLs.

## 4. Worker-pool implementation boundary

The low-level `c/net/ck_iocp_worker.[ch]` implementation exists and is included in the product source set. Its standalone `iocp-worker` loopback test starts two workers, dispatches AcceptEx completions, initializes connection owners, verifies the shutdown admission gate, closes/destroys owners, and stops the worker pool. `main()` does not start the pool. This is not production listener/HTTP/Servlet dispatch or global network-drain integration. Documentation distinguishes the compiled primitive/test from pending production wiring.

## 5. Current verification limits

- Run #1209 is the completed Windows UCRT64 evidence for the code correction and worker test.
- Documentation-only commit `102ba9eb8904efb63b1fd4ff47346befe2726278` triggered Actions run #1210, which completed successfully through all workflow steps. Later documentation-only status-reconciliation commits triggered runs #1211, #1212 and #1213; these were active/queued at the most recent check and must be checked live before handoff. They do not change the source/test revision verified by run #1209.
- This editing environment cannot execute MSYS2 UCRT64, Windows PE loading or PowerShell. No local Windows build is claimed.
- PowerShell isolated-PATH runtime validation and independent clean-Windows-machine deployment validation remain outstanding.
- A finite worker loopback test validates its tested schedules, not all scheduler interleavings or production load.

## 6. Next implementation gates

1. Integrate the existing low-level worker pool, listener, connection owner and HTTP ingress/egress adapters into a production listener/dispatcher with a generation-protected connection registry and cross-layer request/owner/lifetime/cycle identity validation.
2. Add production response status/close mapping and deterministic partial-send/backpressure coverage.
3. Implement global network completion drain and integrate listener/connection/worker shutdown with process/JVM shutdown ordering.
4. Implement the OpenSSL TLS listener/handshake/data path, then Servlet routing/security and Servlet 6.1 TCK.
5. Keep fuzzing, sanitizer-toolchain verification, clean-machine runtime validation and reproducible Windows benchmarks as separate gates.

Next-session startup: `WORKING_RULES` → `docs/WORK_PROMPT.txt` → `docs/DOCUMENT_MAP.md` → `docs/WORK_STATE.md`, then re-check live Git and CI.
