# Last Work Report — 2026-12-30

## 1. Target and baseline

- Repository: `einekuhmachtmuh/Ckarta`, branch `UCRT64-dev`.
- Product target: Windows x64 / MSYS2 UCRT64 / UCRT / Win32 / Winsock / IOCP, Windows OpenJDK 21. Linux/main is not an acceptance gate.
- Session starting HEAD: `5f90480c2f4ccddda346a221d944a5836966f663`.
- Build-fix commit: `9846f00b2c16d0bc11d6bd8c4d2e66811628871c`.

## 2. Build error diagnosis and correction

- Windows UCRT64 Actions run #1208 failed at the `iocp-worker` executable link inside `make test`.
- `tests/net/ck_iocp_worker_test.c` calls `ck_net_connection_init`, `ck_net_connection_post_receive`, `ck_net_connection_post_send`, `ck_net_connection_close`, and `ck_net_connection_destroy`. These functions are declared in `c/net/ck_iocp_connection.h` and implemented in `c/net/ck_iocp_connection.c`.
- The `iocp-worker` `compile_test` invocation in `scripts/build.sh` included `ck_iocp_listener.c` and `ck_iocp_worker.c` but omitted `ck_iocp_connection.c`. This missing translation unit explains every reported undefined reference. The listener source already supplies the runtime APIs needed by the connection owner; no additional source dependency was identified.
- The fix adds `c/net/ck_iocp_connection.c` to that test's link inputs. It changes no function, header, ABI, or product source selection.
- Run #1208's PE import-closure and OpenSSL app-local load probes passed before the failing test link. Native tests did not execute after the linker failed.

## 3. Concurrency-security research and project rules

Primary upstream evidence and exact version scopes are recorded in `docs/REFERENCE_SOURCES.md`:

- Apache httpd CVE-2019-0217: threaded `mod_auth_digest` race with cross-username authentication impact. The public advisory does not disclose a precise shared-field interleaving, so none is asserted.
- Tomcat CVE-2024-50379/56337: concurrent same-path reads/writes on a case-insensitive filesystem and an incomplete prior mitigation. The inspected fix uses normalized per-resource read/write locking around resource metadata construction and the write.
- Tomcat CVE-2024-52317: HTTP/2 request/response reuse occurred before concurrent stream processing had completed. The inspected fix separates stream replacement from request/response recycle, guards duplicate recycling, and defers recycle to StreamProcessor completion.

The affected Tomcat releases were 11.0.0 milestone versions through 11.0.1 for CVE-2024-50379/56337 and 11.0.0-M23 through M26 for CVE-2024-52317. The repository's Tomcat reference is 11.0.25, and its Java baseline is 21. Ckarta does not currently implement HTTP/2. These upstream issues are design and regression-test prompts, not evidence of Ckarta exposure.

Peer-reviewed studies included:
- Lu, Park, Seo and Zhou, ASPLOS 2008: 105 real-world concurrency bugs; sample-specific findings on ordering, multi-variable state and why lock-only changes often did not resolve bugs.
- Qiu et al., MSR 2022: empirical study of server-side request races.
- Llorente-Vazquez et al., IEEE Access 2023: concurrency memory-corruption vulnerabilities, exploitation and detection.

Project rules now require explicit multi-field invariants, request identity isolation, atomic check/use boundaries, exactly-once object reclamation, lock/callback boundaries, equivalent error/cancel/shutdown lifetime guarantees, and controlled interleaving tests. `THREAD_MODEL.md` owns the operational checklist; `RUNTIME_ENGINEERING.md` owns mandatory coding invariants; `REFERENCE_SOURCES.md` owns evidence and URLs.

## 4. Worker-pool implementation boundary

The low-level `c/net/ck_iocp_worker.[ch]` implementation already exists. Its `iocp-worker` loopback test exercises two-worker AcceptEx dispatch, accepted connection-owner initialization, shutdown rejection of new receive/send submissions, owner close/destroy and worker stop. This is a standalone test harness, not production process/runtime or HTTP/Servlet integration. Documentation distinguishes the worker primitive from pending production wiring, connection registry, HTTP dispatch, global drain and JVM shutdown integration.

## 5. Verification status

- Build-fix commit: [`9846f00b2c16d0bc11d6bd8c4d2e66811628871c`](https://github.com/einekuhmachtmuh/Ckarta/commit/9846f00b2c16d0bc11d6bd8c4d2e66811628871c).
- Failed baseline run: [#1208](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/52680561241), failure reproduced in the job log.
- Corrected run: [#1209](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/52682938648), was in progress when this report was written. Do not mark the source fix verified until environment verification, Debug Build and test, Release build, Clean and post-job cleanup all complete.
- This editing environment cannot execute MSYS2 UCRT64, Windows PE loading or PowerShell. No local Windows build is claimed.
- Remaining local verification: `make clean && make test && make release && make clean` in the MSYS2 UCRT64 shell, followed by the isolated-PATH PowerShell runtime probe and independent clean-Windows-machine deployment test.

## 6. Next implementation gates

1. Confirm the corrected UCRT64 Actions run and inspect its build/test log, including execution of the `iocp-worker` test.
2. Integrate the tested HTTP ingress/egress adapters and existing low-level worker pool with a production listener and generation-protected connection registry. Add production request identity propagation and response status/close mapping.
3. Add deterministic partial-send/backpressure tests and exercise the production dispatch path.
4. Implement global network completion drain and integrate worker/listener/connection shutdown with process/JVM shutdown.
5. Implement OpenSSL TLS listener/handshake/data flow, then Servlet routing/security and Servlet 6.1 TCK.
6. Keep fuzzing, sanitizer-toolchain verification, clean-machine runtime validation and reproducible Windows benchmarks as separate gates.

Next-session startup: `WORKING_RULES` → `docs/WORK_PROMPT.txt` → `docs/DOCUMENT_MAP.md` → `docs/WORK_STATE.md`, then re-check live Git and CI.
