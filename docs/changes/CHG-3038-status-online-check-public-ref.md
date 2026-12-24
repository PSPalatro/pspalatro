---
type: doc
status: done
area: tooling
tags: [status, public-sync, tooling, 3038]
---

# CHG-3038-status-online-check-public-ref

Issue: https://github.com/scotthawes/PSP-latro/issues/3038

| Field | Value |
|-------|-------|
| Created | 2026-12-24 |
| Last updated | 2026-12-24 |
| Owner | build agent |

## Context

Two retro findings:

- A public-sync branch checked out in a private-clone worktree resolves
  `origin/main` to the private line; `doc-status.py --check` then reports a false
  freshness failure (observed 4694 commits behind on the public PR branch), while
  `check-suite-erosion.sh` already accepts `PSP_LATRO_REF`.
- `doc-status.py --check` is offline by design, so it passes a stale generated
  queue; observed: `docs/STATUS.md` still said 13 open after GitHub had 11, and
  `--check` returned `ok` until `make status` was run.

## Approach

- `scripts/doc-status.py`: `mainline_ref()` honours `PSP_LATRO_REF` through the
  same `mainline.sh resolve` path (explicit ref, never guessed). Add
  `--check-online` which runs the existing offline validation, regenerates the
  two generated blocks using `gh`, compares them to the committed blocks, and
  fails with the `make status` remedy when they differ (exit 2 when `gh` cannot
  answer).
- `Makefile`: add `status-check` target wrapping `doc-status.py --check-online`.
- `AGENTS.md`: add the closure hint to run `make status` after status changes and
  `make status-check` to verify the generated queue against GitHub.
- `docs/project/flip-runbook.md`: document preparing public-sync work in a public
  clone, or using `PSP_LATRO_REF` for the mainline checks when a private worktree
  is used.
- `tests/unit/check_doc_status_selftest.sh`: add cases for `PSP_LATRO_REF` with no
  `github/main` ref, and for `--check-online` passing on a regenerated fixture and
  failing when its queue block is stale (stub `gh`).

## Tasks

- [x] Write the plan and tests first (selftest seams).
- [x] Implement `PSP_LATRO_REF` and `--check-online` in `scripts/doc-status.py`.
- [x] Wire `make status-check`.
- [x] Update `AGENTS.md` and `docs/project/flip-runbook.md`.
- [x] Add CHG record and run gates.

## Verification

- [x] `bash tests/unit/check_doc_status_selftest.sh`
- [x] `make status-check` on a clean page
- [x] `python3 scripts/check-doc-index.py`, `check-context.sh`,
      `check-docs-portable.py`, `check-chg-record.sh`
- [x] `make edit-gate --base origin/main`, `make landing-gate`

## Context sync

- [x] Yes — `AGENTS.md` closure hint and `docs/project/flip-runbook.md`
      public-sync workflow note; `doc-status.py` docstring/usage updated.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
