# Last Work Report — 2026-12-29

## Scope

Preserve the previous UCRT64 preflight state on a new development branch and remove that preflight commit from `main`.

## Result

- Created `UCRT64-dev` from the prior main HEAD `abca5c2c31478e223aa246a3579d380a996029ed`.
- Updated the branch's own `WORK_STATE.md`, `WORK_LOG.md`, and `LAST_WORK_REPORT.md` to identify it as the active UCRT64 work branch.
- Reverted the UCRT64 preflight commit from `main` using `06ac80ad9ca6291670c189ecb336faafdbad6e4c`. The revert restores the preflight commit's three changed files to their exact parent versions.
- Updated main's branch registry to list `UCRT64-dev` as active.

## Current refs

- `main`: `06ac80ad9ca6291670c189ecb336faafdbad6e4c`
- `UCRT64-dev`: `cc5ccb428267bfe136f67640fe3aeb845fd9ca9c`
- `UCRT64-dev` preserves the previous preflight commit `abca5c2c31478e223aa246a3579d380a996029ed` in its ancestry.
- No open PR was created.

## Scope of rollback

The reverted commit changed only:
- `docs/LAST_WORK_REPORT.md`
- `docs/PTHREAD_COMPATIBILITY_RESEARCH.md`
- `docs/WORK_LOG.md`

The current repository tree contains no `scripts/build.sh`; the inspected main history contains no UCRT64-specific build-script change to revert. Older Win32/socket research commits were not treated as UCRT64/build.sh work and were left intact.

## Verification and limits

- Verified both branch refs after writing.
- The main revert restored the three affected files to the exact blobs from the preflight commit's parent.
- Branch and main work-state/handoff records were read back.
- No source, tests, Makefile, build script, or CI workflow was changed.
- No build or test was run because this task changed only Git refs and documentation.
- This operation does not claim that UCRT64 or Windows builds work.

## Next step

Continue UCRT64 implementation on `UCRT64-dev` only. Keep `main` as the stable baseline; do not merge the branch until its source, build, runtime dependency, Windows CI, and verification gates have evidence.
