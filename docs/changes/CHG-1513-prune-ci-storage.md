---
type: change
status: archived
area: build
tags: [chg, prune,ci,storage]
created: |
---

# CHG-1513-prune-ci-storage

| Field | Value |
|-------|-------|
| Created | 2026-09-17 |
| Last updated | 2026-09-17 |
| Owner | build agent |

## Context

#1498 pruned 1.5 GB of artifacts and its own verification said the account was under the cap — yet the
manual-dispatch upload path kept failing a day later with the same
`Artifact storage quota has been hit`. The measurement behind that conclusion was of **artifacts alone**,
and on this plan **Actions caches count against the same allowance**:

```
artifacts   276.8 MB
caches      315.1 MB   (PSP-latro 313.1 + opencode-model-monitor 2.0)
            ~592 MB  against a 500 MB allowance
```

So the tool that was supposed to clear the cap could not have: `scripts/workflow/prune-artifacts.sh` walks
one of the two pools. And a chunk of the second pool was dead weight — 164.1 MB on
`refs/pull/1380/merge`, a PR merged on 2026-09-12. That entry can never be restored, because git deletes
the merge ref when a PR merges (verified, not assumed: `git ls-remote github 'refs/pull/1380/*'` returns
`refs/pull/1380/head` alone). Deleting it took the account to ~432 MB and cleared the cap.

## Approach

- **`prune-artifacts.sh` → `prune-ci-storage.sh`**: the old name would lie about what it deletes — the same
  "declaration that does not match capability" shape this repo keeps finding, in a script name.
- **Artifacts** unchanged: older than N days, default 3 to match the workflow's `retention-days`.
- **Caches, new**: select by *reachability* rather than age — an entry on a ref no workflow will run again
  is unrestorable. `refs/pull/<n>/merge` where PR *n* is not open, and `refs/heads/<b>` where branch *b* is
  gone. `refs/heads/main` and open PRs are never selected, so no live build loses its toolchain cache (the
  PSP SDK cache is 156.5 MB and saves minutes per run). Unknown ref shapes are kept, and the choice is
  stated in the header rather than left implicit.
- **`--selftest`**: the selection rules fed fixtures, so the interesting half is checkable without an API
  call or a deletion. `--apply` remains dry-run-by-default; `--artifacts-only` / `--caches-only` split the
  pools.
- `docs/project/WORKFLOWS.md`: the `## CI Artifacts` section becomes `## CI Storage` and states that the two
  pools share the allowance.

## Tasks

- [x] Rename to `prune-ci-storage.sh`, keeping the artifact half byte-for-byte in behaviour
- [x] Add cache pruning, selected by ref reachability
- [x] Add `--selftest`, `--artifacts-only`, `--caches-only`
- [x] Update `docs/project/WORKFLOWS.md`

## Verification

- [x] `shellcheck scripts/workflow/prune-ci-storage.sh` — clean (rc 0)
- [x] `--selftest` — 6/6: merged PR's merge ref → dead; open PR's merge ref → kept; deleted branch → dead;
      `main` → kept; live branch → kept; unknown ref shape → kept
- [x] Live dry run, default window: **0 artifacts, 0 caches** selected — the tool does not over-select
      (the 184 remaining artifacts are from 09-14/09-15, inside the 3-day window, and the only cache left
      is on `refs/heads/main`)
- [x] Live dry run, `--artifacts-only --older-than-days 1`: **184 artifacts / 276.0 MB**, matching the
      account's artifact total measured through the API
- [x] Live dry run, `--caches-only`: **0 selected** — correct after the one-off delete of the dead entry
      (which this tool would have selected: its ref is `refs/pull/1380/merge` and PR #1380 is merged)
- [x] Unknown argument exits 2; `--help` prints usage
- [x] `--apply` deliberately **not** run: nothing deleted by this change
- [x] `bash scripts/check-chg-record.sh` passes
- [x] `bash scripts/check-context.sh` passes

## Context sync

- [x] Yes — updated:
  - [x] `docs/project/WORKFLOWS.md` (`## CI Storage`: the rename, both pools, the reachability rule)
  - [x] Ran `bash scripts/check-context.sh` — passed

## Notes

- **The one-off delete is not this change.** The 164.1 MB dead cache was removed by hand to unblock the
  dispatch upload path today (owner-approved); this change is the tool that makes the next occurrence a
  command rather than a discovery.
- The workflow half landed in #1499 and still bounds growth (`retention-days: 3`, uploads only on a manual
  dispatch). This is the cleanup half; both were needed, and #1498's closing note that "the backlog is not
  cleared" was right for a reason neither of us had measured yet.
- GitHub evicts caches not accessed for 7 days, so a dead PR cache would eventually go on its own. It is
  still worth selecting them explicitly: `actions/cache` never reuses an entry on a ref that no longer
  runs, so the eviction is luck while the selection is a fact.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
