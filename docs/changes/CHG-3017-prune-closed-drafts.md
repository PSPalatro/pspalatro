---
type: doc
status: done
area: project
tags: [branch-reclamation, prune, 2451, 2433]
---

# CHG-3017-prune-closed-drafts

Issue: https://github.com/scotthawes/psp-latro/issues/3017

| Field | Value |
|-------|-------|
| Created | 2026-12-24 |
| Last updated | 2026-12-24 |
| Owner | build agent |

## Context

Third prune pass for #2433 / #2451, keyed to follow-up issue #3017. The remote
still carried four branches whose issues are closed and whose content is either
landed/evolved on main or deliberately abandoned:

| Ref | Tip | Why it is disposable |
|---|---|---|
| `feat/2532-wireframe-generator` | `713b39c7` | #2532 closed as stale; draft PR #2544 closed because the generator never reproduced the approved wireframes |
| `rescue/2112-nested-worktree-check` | `5a783f60` | stale-tip; counterpart landed as `d115041d` (PR #2097); issue #2094 closed |
| `fix/2656-sfo-fields` | `b3fbc151` | #2656 closed as fixed by #2673/#2658 (SFO shape + in-place DISC_ID/DISC_VERSION patch); the branch's `-s DISC_ID=` route was rejected by #2670/#2658 |
| `build/2795` | `c9d15fe7` | older snapshot of the jokers 3x2 fan change landed as `f591cd67`; PR #2797 closed unmerged |

None of the four is named on main or is the last ref for a cited sha, and none
has a local worktree.

## Approach

- Checked each ref against `origin/main` with `git cherry`, commit history and
  issue/PR state.
- Ran the whole-set citation guard and `prune-stale-refs.sh` dry-run, then
  `--apply` (per-ref `--force-with-lease`).

## Tasks

- [x] Confirmed the four refs are droppable and uncited.
- [x] Dry-run + apply with `scripts/prune-stale-refs.sh --apply`.
- [x] Remote heads 152 -> 148.

## Verification

- [x] Dry-run: `would_delete=4 held=0 absent=0 refused=0 unauditable=0`.
- [x] `--apply`: `deleted=4 late_absent=0 late_refused=0 unknown=0 failed=0`.
- [x] `git ls-remote --heads origin | wc -l`: 152 -> 148.
- [x] `python3 scripts/check-doc-index.py`, `bash scripts/check-context.sh`,
      `python3 scripts/check-docs-portable.py`, `bash scripts/check-chg-record.sh`.
- [x] `make edit-gate` and landing gate (`--no-pixels`) before handoff.

## Context sync

- [x] Dated audit rows stay true; no current doc points at a deleted branch as a
      live path (whole-set citation guard passed). No source/ownership change.

## Notes

Deleted refs (4):

- `feat/2532-wireframe-generator` — `713b39c7`
- `rescue/2112-nested-worktree-check` — `5a783f60`
- `fix/2656-sfo-fields` — `b3fbc151`
- `build/2795` — `c9d15fe7`

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
