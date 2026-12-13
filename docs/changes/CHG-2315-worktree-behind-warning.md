---
type: doc
status: done
area: project
tags: [process, worktree, mainline]
---

# CHG-2315-worktree-behind-warning

| Field | Value |
|-------|-------|
| Created | 2026-10-18 |
| Last updated | 2026-10-18 |
| Owner | build agent |

## Context

A worktree on an old merge-base can diverge from `github/main` by hundreds of commits
while looking perfectly healthy. #2315's own evidence: branch
`issue/1525-cashout-fill-invariant` was **891 commits behind** `github/main`, merge-base
`c7f88a98` (PR #1523 era). The risk is concrete — a contributor working there unknowingly
duplicates or reverts already-merged work, and a "fixed in `<sha>`" claim made from that
lane names a commit the integration line does not have (AGENTS.md: a fix is landed when it
is reachable from `github/main`).

The repo already has a guard for *one* branch: `scripts/check-mainline-checkout.sh` (#1559)
asks whether the local `main` a checkout stands on is an ancestor of the integration tip,
and keeps DIVERGED (1), MISSING (3) and SHADOWED (4) apart. What it does **not** do is look
at the other worktrees: it answers about the branch you are standing on, so a sibling lane
cut months ago and left to sit is invisible until someone happens to read that specific
branch. That is the whole gap #2315 names, and the existing tooling does not cover it — so
the issue's evidence reduces to the missing per-worktree half, not to a second tool.

The repo is also genuinely sprawling while this lands — **12 linked worktrees** (11 were
listed at triage; a fresh one was cut for this issue) and **470 remote refs**. That is
operational state, not this change's job: the change makes the tool *report* the lanes, and
explicitly does not clean any of them up.

## Approach

Extend the existing mainline tooling rather than add a parallel one — one seam for
resolving the integration ref (`scripts/lib/mainline.sh`) and one script to reason from it.

1. **`scripts/check-mainline-checkout.sh --worktrees`** — a new mode on the existing guard.
   It reuses the same integration-ref resolution block (so MISSING=3 and SHADOWED=4 behave
   identically), then iterates `git worktree list --porcelain` and, for each worktree's
   **HEAD commit** (branch or detached — the risk is the commit, not the ref name), counts
   `git rev-list --count <head>..<tip>`. It prints each lane past the threshold with its
   behind-count, path and label, then a summary. The default branch-judging mode is
   untouched, so `make check-mainline-checkout` and its selftest cases are unchanged.
2. **Warn by default; fail only past a hard cap.** `PSP_LATRO_STALE_WORKTREE_THRESHOLD`
   (default **100**) is where a lane is reported; `PSP_LATRO_STALE_WORKTREE_HARD_CAP`
   (default **500**) is the only distance that fails. The decision is deliberate: a feature
   lane is *ahead of* and *behind* `main` by construction, so staleness is hygiene, not a
   defect in the branch being merged, and a gate that goes red on a sibling worktree's
   staleness is a gate people learn to ignore — the same reasoning that made the cppcheck
   row a shrinking baseline instead of a bare exit code (`pre-merge-check.sh`, #2136). Past
   the hard cap the merge-base predates enough of the line that a fix claim from the lane
   cannot be relied on, which is the one case worth failing. Exit codes: `0` clean, `5`
   STALE (advisory), `1` FAIL (past the hard cap), and the existing `2/3/4`.
3. **Wire it into `pre-merge-check`** as advisory step **0c-2**, mapped like step 0c: `5`
   is a printed warning that does not set `EXIT_CODE`, `1` fails, `3`/`4` are "nothing
   judged" notes. It is cheap — `git worktree list` plus one `rev-list --count` per lane.
4. **A root target** `make check-stale-worktrees` for the explicit question, mirroring
   `make check-mainline-checkout`.
5. **Document the expectation** in `docs/project/WORKFLOWS.md`
   (§ *Sync and rebase expectations*) and point at it from `docs/project/GIT_WORKFLOW.md`.

## Tasks

- [x] Red first: add `--worktrees` cases to `tests/unit/check_mainline_checkout.sh` (stale,
  within-threshold, detached, env-overridden hard cap, threshold opt-out, MISSING)
- [x] Add the `--worktrees` mode to `scripts/check-mainline-checkout.sh`, reusing
  `scripts/lib/mainline.sh` and the existing ref-resolution block
- [x] Add `make check-stale-worktrees` to the root `Makefile`
- [x] Wire advisory step 0c-2 into `scripts/pre-merge-check.sh`
- [x] Document rebase/sync expectations in `docs/project/WORKFLOWS.md`; pointer from
  `docs/project/GIT_WORKFLOW.md`
- [x] Do **not** clean up worktrees or branches — report only; that is a separate
  operational act

## Verification

- `bash tests/unit/check_mainline_checkout.sh` — **OK** (all pre-existing cases plus the five
  new `--worktrees` cases; exit 0).
- `bash scripts/check-mainline-checkout.sh --worktrees` against the live repo — **exit 5**,
  naming the genuinely stale lanes. This is the "has teeth" evidence: on 2026-10-18, of
  **12** linked worktrees **4** were more than 100 behind `github/main`:

  ```
  WARN   101 behind  <local>/private/tmp/wt-2352                                   [fix/2352-zone-table-tracer]
  WARN   141 behind  …/.local/share/opencode/worktree/a7934e/psp-2319-cold-clone  [(detached HEAD)]
  WARN   136 behind  <local>/wt-int-2316                               [fix/2316-ci-triggers]
  WARN   128 behind  <local>/wt-main-check                             [sidebar-positioning-migrate-20261014]
  ```

  Nothing was rebased or removed — the check reports, the operator decides.
- `make -C tests/unit run` — green.
- `make check-docs` — green (new section indexed by the reachable WORKFLOWS.md; record
  reachable from `docs/changes/INDEX.md`).
- `bash scripts/check-chg-record.sh` — green.

## Context sync

- [ ] No — change is internal, no context update needed
- [x] Yes — updated:
  - [ ] `docs/project/CONTEXT.md` (if key files or constraints changed)
  - [ ] `docs/project/REFERENCES.md` (if skills or docs added/removed)
  - [x] `docs/project/WORKFLOWS.md` (if build/test/deploy commands changed)
  - [ ] `docs/ARCHITECTURE.md` (if layer structure changed)
  - [x] Ran `bash scripts/check-context.sh` — passed

## Notes

- **Scope reduced, deliberately.** The issue's three proposed actions were: a per-worktree
  warning, documented rebase expectations, and "ensure `verify-fix-sha.sh` is run before
  closing". The third is already covered by existing tooling — `scripts/verify-fix-sha.sh`
  and its exit-code contract live in AGENTS.md § *Issue Closure*. Only the first two were
  missing, so this change is the per-worktree warning plus the docs, and does not touch
  `verify-fix-sha.sh`.
- **Warn-only by default is the point, not a weakening.** The existing one-branch guard
  still fails (exit 1) on a local `main` that is not an ancestor of the tip; the per-worktree
  half is advisory because it describes lanes you are not merging. `--strict`-style teeth are
  available by lowering `PSP_LATRO_STALE_WORKTREE_HARD_CAP`.
- Rebase rather than merge is the documented move: a merge commit here puts the lane on its
  own line the ancestry checks then have to reason about (see `docs/project/WORKFLOWS.md`).

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
