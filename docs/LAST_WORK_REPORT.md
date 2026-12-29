# Last Work Report — 2026-12-29

## Scope and baseline

UCRT64 Windows portability preflight for `einekuhmachtmuh/Ckarta`. The live `main` baseline at task start was `af29b873c567456f500481c6bcd5c8109178d232`. The mandatory startup sequence was followed, beginning with root `WORKING_RULES`.

## Work completed

1. Re-read `WORKING_RULES`, `docs/WORK_PROMPT.txt`, `docs/DOCUMENT_MAP.md`, and `docs/WORK_STATE.md`.
2. Read the canonical Win32/Linux platform research, historical Win32 source audit, event backend, completion notification research, connection ownership, thread model, project/runtime/evidence rules, naming rules, and Markdown authoring rules.
3. Verified the live repository state: `main` pointed to `af29b873c567456f500481c6bcd5c8109178d232`; there were no open pull requests. The `build-smoke` run `52499953689` for this exact HEAD remained `in_progress` at the last check.
4. Reviewed the current socket-related source boundary and related tests. The existing API still exposes POSIX `int` socket handles and `ssize_t`; reader/writer code checks POSIX `errno` values; listener, connection, registry, and tests consume the descriptor representation. Linux `epoll` and `eventfd` remain a separate, later backend/notification gate.
5. Corrected the stale statement in `docs/PTHREAD_COMPATIBILITY_RESEARCH.md`: the current registry implementation uses pthread mutex APIs, a connection race test uses pthread create/join, and the Makefile applies `-pthread` through shared C flags.

## Findings and constraints

- A socket-handle migration must cover listener, connection, registry, HTTP reader, output writer, socket result/error semantics, invalid-handle representation, and the associated Linux integration tests as one coherent slice. A type-only rename is insufficient.
- Winsock `SOCKET` cannot be treated as POSIX `int`; the current platform wrapper also exposes `ssize_t` and makes higher layers inspect `errno`, so the I/O result contract must be addressed with the handle type.
- The current `ck_event_loop` is an epoll backend and also receives the Linux completion-notification descriptor. It must not be relabeled as a portable IOCP abstraction. Per the current WORK_STATE ordering, completion notification/event abstraction is a later, independent stage.
- The source review in this session was targeted preparation, not the required complete post-CI portability rescan.
- The presence of `-pthread` does not by itself prove a dynamic `libwinpthread-1.dll` dependency. No UCRT64 build, PE import-table inspection, or Windows runtime execution has been performed.

## Verification

- Repository rules and selected current source/docs were read from GitHub.
- The latest Linux Actions job for task-start HEAD was checked and remained in progress; no CI pass is claimed.
- No source/build/test/CI changes were made. The only project change in this preflight is the correction to the canonical pthread research document and the corresponding work records.

## Next actionable step

Recheck current `main` HEAD and its exact GitHub Actions result. Only after the current-HEAD Linux `make test` gate passes, perform the complete source-level socket portability rescan required by `docs/WORK_STATE.md`, then implement and test the full socket-handle contract migration as one cohesive change. Keep IOCP/completion notification and the UCRT64 PE import audit as separately verified later gates.
