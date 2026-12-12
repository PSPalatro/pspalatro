---
type: change
status: archived
area: build
tags: [chg, ci,lint,base,merge,base]
created: |
---

# CHG-1448-ci-lint-base-merge-base

| Field | Value |
|-------|-------|
| Created | 2026-09-13 |
| Last updated | 2026-09-13 |
| Owner | build agent |

## Context

The `Code Style (git clang-format)` job can fail a PR for lines its branch never touched.

`.github/workflows/ci.yml:49-58` fetched `origin/$GITHUB_BASE_REF` at job time into `BASE`, then ran `git clang-format --diff --commit "$BASE"`. `--commit <rev>` is a two-dot `git diff <rev>` against the checked-out tree, and `actions/checkout` checks out the PR *merge ref* — a commit built from the base as it stood when that ref was created. Advancing `main` between the two makes the diff contain the inverse of main's newer lines, and clang-format reports the lines *around* those regions as the author's changed lines.

Observed twice: PR #1446 (run `34786143416`) failed on `tests/unit/test_stubs.c @@ -608,4 +608,7 @@` inside a 6-file diff — a file that branch never touched; the sibling lane hit the same friction in `f3abeeea`. Rebasing onto current main cleared both, which hid the cause: the author is told to fix a file they did not write.

## Approach

Normalise `BASE` to the merge base of the fetched base and the checked-out commit — one line after the existing if/else:

```bash
BASE=$(git merge-base "$BASE" HEAD)
```

- **Fresh merge ref (the healthy case) is unchanged.** The merge commit's first parent *is* the fetched base, so `merge-base(base, merge) == base` — measured, not assumed (probe 2). Same verdict as before.
- **Stale merge ref**: only the branch's own changes are judged, which is what the job's own comment already claims it wants ("this job's verdict must be a function of the diff").
- The push-event path is untouched in effect: `BASE="HEAD~1"` and `merge-base(HEAD~1, HEAD) == HEAD~1`.
- **Detection power is unchanged** — measured with a deliberately misformatted added line under both forms (probe 3).

Rejected: pinning the checkout to the PR head sha (`ref: ${{ github.event.pull_request.head.sha }}`). It also fixes the staleness, but it changes what the job lints in the healthy case (the head commit, rather than the merge result the branch will actually land as) — a wider blast radius for the same defect.

## Tasks

- [x] Reproduce the false positive on a stale-base checkout
- [x] Normalise `BASE` with `git merge-base`
- [x] Confirm the fresh-merge-ref case is a no-op, and that detection still bites
- [ ] PR open — the PR's own Code Style run exercises the new line

## Verification

Measured 2026-09-13 on `main 1f138e93`, clang-format 22.1.8 (the CI pin), scratch worktrees under `<local>/tmp`:

| Probe | Checkout | `BASE` | hunks | expected |
|---|---|---|---|---|
| 1 | `bd5ef22c`, base `172df045` — checking `tests/unit/test_stubs.c`, untouched by the branch | `1f138e93` (today's form) | **1** | 1 — false positive reproduced |
| 1 | same | `172df045` (merge base) | **0** | 0 |
| 2 | merge(`bd5ef22c` into `1f138e93`) — a fresh merge ref | `merge-base(origin/main, HEAD)` = `1f138e93` | **0** | 0, and it equals `origin/main`, so no-op |
| 3 | probes 1 and 2, plus a misformatted added line in `src/ui/ui_pool.c` | merge base | **1** | 1 — detection intact |

- [x] `.github/workflows/ci.yml` still parses as YAML (7 jobs; lint job 3 steps)
- [x] `bash scripts/check-chg-record.sh` — passes
- [x] `bash scripts/pre-merge-check.sh` — passes
- No build/test run: no C source is touched (workflow-only change).
- The PR's own Code Style run is the acceptance test for the changed job: `pull_request` runs use the PR's merge-commit workflow, so the normalised `BASE` executes there.

## Context sync

- [x] No — change is internal, no context update needed

## Notes

- `scripts/pre-commit-checks.sh:113` uses `--staged`, so the local gate cannot misattribute lines. The defect was CI-only.
- Whole-file formatting is **not** this repo's contract. On `main` today, 230 of the 263 files under the job's pathspec fail a whole-file `clang-format --dry-run --Werror`, while main's own last-commit changed lines are clean. The gate judges changed lines only; conflating the two is what made an earlier report against `tests/unit/test_stubs.c` wrong (correction comment on #1440).
- Related: #1397 (same job, different defect — a red badge with no diagnostic, and `tests/` was never linted).
- Not addressed here: a stale-base red is still an unexplained red for the author — the job names the file, not the fact that the range includes lines main added after the merge ref. Removing the false positives is the fix; a diagnostic would need the merge ref's first parent, which the job does not cheaply have. A guard test against the normalisation being reverted would have to extract and run the job's shell block against a constructed stale-base fixture — left out to keep this change surgical.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
