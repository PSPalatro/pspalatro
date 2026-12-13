---
type: change
status: archived
area: project
tags: [chg, orientation,retired,path]
created: |
---

# CHG-1581-orientation-retired-path

| Field | Value |
|-------|-------|
| Created | 2026-09-19 |
| Last updated | 2026-09-19 |
| Owner | build agent |

## Context

`docs/ORIENTATION-v1.6.md` named `src/generated/` on two lines, so
`scripts/check-context.sh` failed and **`make pre-merge-check` was red on `main`** — for
every branch, not just the one that noticed. Measured in a clean detached worktree at
unmodified `github/main`, so not a branch artefact: the directory-existence check fired
twice and the retired-path check fired twice.

The gate cannot tell "this document is stale" from "this branch broke a reference", so a
red gate on an untouched tree teaches everyone to ignore it. It also blocked the honest
pre-push path for unrelated work — PR #1579 (#1565) reported 10 PASS / 1 FAIL, this being
the only failure.

Both lines were truthful when written (audit dated 2026-08-15) and were overtaken by
#1072 Part 2, which moved the carrays to `build/generated/`, generated at build time, so
`git ls-tree -r github/main -- src/generated` now returns nothing.

## Approach

Editorial, not deletion — and the checker already provides for exactly this case. A line
may name a dead path *while explaining that it is dead*:

```
RETIRE_CUE='(remov|retir|no longer|deleted|previously|moved|legacy|names that|was |since CHG|renamed)'
```

Both checks skip a line matching that cue (`scripts/check-context.sh`, checks 3 and 4).
So each line keeps the audit's own figures — 1,661 LOC of god function, 381,926 committed
LOC across 47 files — and gains what the reader needs: that the path is gone, when, by
which change, and where the content went. Deleting the mentions would have erased the
record that there was once 381,926 committed LOC of bloat, which is the reason the item was
filed in the first place.

Nothing else in the document was touched: the other references in it resolve, and `src/`
file paths and line-count claims were already clean.

## Tasks

- [x] Add a retirement note to the #1072 findings line (both parts, and where the carrays went)
- [x] Add a retirement note to the "Generated bloat" line, keeping the measured figures
- [x] Confirm no other document regressed under the same run

## Verification

- [x] `bash scripts/check-context.sh` — exit 0, `✅ Context check passed — all references
      valid`, including `✅ No current doc points at src/generated/`
- [x] The same script failed on the same file before this change (control arm: a clean
      detached worktree at unmodified `github/main`), so the delta is the edit and not the
      tree moving under it
- [x] `make pre-merge-check` context step is the one this clears; full run recorded on the PR

## Context sync

- [x] No — change is internal to an existing audit document, no context update needed

## Notes

Adjacent and deliberately not folded in: #1563 is the other half of doc drift — backticked
repo paths that resolve to nothing, which this check cannot see because it inspects
directory-shaped tokens. This issue is the half the check *does* see, which was sitting red.

Worth knowing for the next dead path: the exemption is a regex on the *line*, not a marker
on the path, so the cue has to be in the same line as the mention. A retirement note on the
following line does not count.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
