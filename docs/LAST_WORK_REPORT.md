# Ckarta implementation report — 2026-12-30

## Branch and commits

- Branch: `UCRT64-dev`.
- RT-5 source/test commit: `443ac5d1d10e2fd6067a2920d3cea3f00ae9803a`.
- The source commit is verified by Windows UCRT64 Actions run [#1232 / ID 52723491314](https://github.com/einekuhmachtmuh/Ckarta/actions/runs/52723491314).
- No production HTTP/Servlet integration is claimed.

## Implemented

- Serialized JNI smoke runtime publication of `bootstrap_done`, `JavaVM *`, and `shutdown_status` with `runtime->lock`.
- Captured `JavaVM *` at dispatch admission while reserving the active-worker lifetime reference; worker attach/detach uses this captured pointer.
- Updated `THREAD_MODEL.md`, `SECURITY_BASELINE.md`, and `WORK_STATE.md`; appended verification to `WORK_LOG.md`.

## Verification

- Exact commit passed Windows Server 2022 / MSYS2 UCRT64 / Temurin JDK 21 workflow: environment verification, Debug `make test`, Release build, Clean, and all post-job cleanup.
- Debug log includes Servlet async API/request, native request, runtime lifecycle and smoke success markers.
- Debug and Release PE mitigation/import-closure audits passed; the OpenSSL app-local load probe passed.
- Workflow scope remains JNI/software-completion smoke plus standalone IPv4 IOCP listener/connection/worker loopback tests. Production HTTP dispatch/Servlet integration remains pending.
- The user's supplied local `make test` output has no exact tested HEAD; no local verification of this new commit is claimed. Run `make test` locally after syncing `443ac5d`.

## Remaining work

- RT-2 and RT-6 require separate caller/lifetime analysis before implementation.
- JAVA-9 remains partial; its public-entrypoint and task-`Error` paths remain open.
- Production listener/worker wiring, cross-layer identity, global network drain, HTTP response integration, TLS, Servlet TCK, fuzz/sanitizer, reproducible benchmarks and clean-machine deployment remain open.
- The next source slice should address one remaining shutdown/publication finding, with an associated deterministic Windows regression and canonical document updates.
