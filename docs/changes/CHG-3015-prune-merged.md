---
type: doc
status: done
area: project
tags: [branch-reclamation, prune, 2451, 2433]
---

# CHG-3015-prune-merged

Issue: https://github.com/scotthawes/psp-latro/issues/3015

| Field | Value |
|-------|-------|
| Created | 2026-12-24 |
| Last updated | 2026-12-24 |
| Owner | build agent |

## Context

Follow-up to `CHG-2451-prune-residue.md`, which pruned the 56 safe refs from the
#2433 survey's 57-ref ready set and recorded the remaining residue classes.

This pass clears two further residue classes against current `origin/main`:

1. **Merged PR branches left on the remote.** Six branches are now ancestors of
   `origin/main` (fully merged via their PRs) and were still published.
2. **The four "human look" refs.** The survey held these back because their
   verbatim line overlap with `main` was below 80%; each now has a confirmed
   counterpart commit on `main`, with the missing lines explained by follow-up
   commits that evolved the same work.

## Approach

- `git merge-base --is-ancestor <tip> origin/main` confirmed the six merged tips.
- For each human-look ref, compared its diff with the landed counterpart on main:

| Ref | Survey concern | Counterpart on main | Why the lines differ |
|---|---|---|---|
| `feat/2095-branch-sweep-v2` (`f8698ee0`) | 76% of 464 added lines | `ddf40c05` "feat(#2095): a sweep..." (PR #2218), evolved by `eb5b4eec`, `89f4a622`, #2462 mainline resolution, #2355 worker pool | Older pre-review snapshot of the same sweep; the main copy was hardened and later documented `pre-merge-check` as retired (#2573) |
| `fix/2294-deterministic-capture-clock` (`5c452676`) | 75% of 24 added lines | PR #2303 (`4dd7418d`, `8b357e53`, `3fce056a`), `fa38de3c` (#2335), subsequent golden anchors (#2431, #2550) | The branch re-anchors `game_build` in an old golden.json snapshot; main carries the same re-anchor mechanism with later anchors and the trimmed golden format |
| `rescue/2-issue-1930` (`f694450c`) | 66% of 366 added lines | `2269d08e` "test(#2023): pin hand scroll and collection paging" (PR #2026); #2043 later removed the dead scroll machinery | The merge tip wraps the same test patch, and main's tests evolved after #2043 deleted `hand_scroll_follow_highlight()` and `hand_scroll_offset` |
| `wt/1624-lease-push-400` (`6add4d19`) | 77% of 70 added lines | `8a48f245` "fix(dev): build lease commits on the empty tree (GH #1699, #1624)" | Same change, squash-merged with review edits; main's `issue_lease.py` has the empty-tree `_tree()` and its tests |

- The whole-set citation guard and `prune-stale-refs.sh` dry-run passed for each
  set before `--apply` (per-ref `--force-with-lease`).

## Tasks

- [x] Verified the six merged branches are ancestors of `origin/main`.
- [x] Verified all four human-look refs have landed counterparts on `main`.
- [x] Dry-run + apply the 6-branch merged set (`deleted=6`).
- [x] Dry-run + apply the 4-branch human-look set (`deleted=4`).
- [x] Remote heads 162 -> 152; one citation-held ref stays (`archive/agent-<id>/issue-2000`).

## Verification

- [x] `scripts/prune-stale-refs.sh` dry-run: `would_delete=6`, then `--apply`:
      `deleted=6 late_absent=0 late_refused=0 unknown=0 failed=0`.
- [x] `scripts/prune-stale-refs.sh` dry-run: `would_delete=4`, then `--apply`:
      `deleted=4 late_absent=0 late_refused=0 unknown=0 failed=0`.
- [x] `git ls-remote --heads origin | wc -l`: 162 -> 152.
- [x] `python3 scripts/check-doc-index.py`, `bash scripts/check-context.sh`,
      `python3 scripts/check-docs-portable.py`, `bash scripts/check-chg-record.sh`.
- [x] `make edit-gate` and landing gate (`--no-pixels`) before handoff.

## Context sync

- [x] Dated audit rows stay true; no current doc points at a deleted branch as a
      live path (whole-set citation guard passed). No source/ownership change.

## Notes

Deleted refs (10):

### Merged to main (6)

- `feat/2770-run-setup-page` — `2bdfddb1`
- `fix/2113-animation-coverage-verdict` — `9b4d8719`
- `fix/2229-citation-extractor` — `336a6ab7`
- `fix/2817-blind-tint-convention` — `23ba895a`
- `fix/2817-fan-overflow` — `1b19b2e9`
- `rescue/2111-boss-debuff-index` — `7c877f07`

### Human-look set, confirmed landed (4)

- `feat/2095-branch-sweep-v2` — `f8698ee0`
- `fix/2294-deterministic-capture-clock` — `5c452676`
- `rescue/2-issue-1930` — `f694450c`
- `wt/1624-lease-push-400` — `6add4d19`

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
