---
type: doc
status: done
area: tooling
tags: [release, retro, 3042]
---

# CHG-3042-release-tooling-guards

Issue: https://github.com/scotthawes/PSP-latro/issues/3042

| Field | Value |
|-------|-------|
| Created | 2026-12-24 |
| Last updated | 2026-12-24 |
| Owner | build agent |

## Context

The v0.16.0 release retro found release-tooling gaps:

- `scripts/release.sh` hardcoded the GitHub owner/repo. The public export had
  to be corrected separately (public PR #5) because the private target leaked
  into the public tree.
- `release.sh` accepted a draft notes file containing `DRAFT` / `TBD`
  placeholders in dry-run and would have published it.
- Release and hardware-debug workflow traps were not recorded in the agent
  environment notes: ephemeral `TMPDIR` artifacts were lost on restart, large
  PSPLink `savemem` / direct VRAM reads wedged USB hostfs, broad
  `pkill -f ppsspp` killed unrelated sessions, new worktrees outside the session
  workspace needed a session move, and GNU make gate arguments need the
  `EDIT_GATE_ARGS` / `LANDING_GATE_ARGS` form.

## Approach

- `scripts/release.sh` derives the GitHub repository from the `origin` remote
  URL, so private and public trees use one script without a hardcoded owner.
- Reject notes containing `TBD`, `TODO`, `DRAFT` or `do not publish` before
  version/tree checks, including dry-run.
- Print the derived repository in the release summary.
- Update `docs/project/RELEASING.md` for the new checks.
- Record the workflow traps in the global agent notes; the public-repo export
  guards and public CI/workflow corrections are in the public repo PR.

## Tasks

- [x] Derive the GitHub release repository from `origin` in `release.sh`.
- [x] Reject draft/TBD/TODO release notes in `release.sh`.
- [x] Update `docs/project/RELEASING.md`.
- [x] Record release/debug traps in global agent notes.

## Verification

- [x] Draft notes (`Build number: TBD`) fail `release.sh --dry-run` with exit 1
      naming the placeholder lines.
- [x] Valid `v0.16.0` notes passed `release.sh --dry-run` on public `main`
      before the guard change; public counterpart PR #6 exercises the updated
      script (`repo : PSPalatro/pspalatro`).
- [x] `bash -n scripts/release.sh` syntax check passes; origin parsing covers
      `https://github.com/`, `git@github.com:` and `ssh://git@github.com/` URLs.
- [x] `bash scripts/check-chg-record.sh origin/main` passes.
- [x] `bash scripts/pre-commit-checks.sh` passes.
- [x] `make edit-gate EDIT_GATE_ARGS="--base origin/main --budget 300"`:
      `verdict: ok — 0 suite(s)` (docs/scripts only; build: no).
- [x] `make landing-gate LANDING_GATE_ARGS="--no-pixels --base origin/main"`:
      `verdict: ok — golden=skipped markers=ok ci=ok` (88s).
- [x] `python3 scripts/check-doc-index.py`: docs corpus ok.

## Context sync

- [x] No — change is internal tooling, no architecture/ownership update needed.

## Notes

The public-specific export guards (public AGENTS/WORKFLOWS CI wording,
issue-tracker target, release script target check) live in the public repo and
are checked by `scripts/check-public-surface.sh` in its docs-gate CI job.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
