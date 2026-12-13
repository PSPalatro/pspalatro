---
type: doc
status: done
area: project
tags: [changes]
---

# CHG-2407-reclamation-control

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-18 |
| Last updated | 2026-10-18 |
| Owner | build agent |

## Context

`make -C tests/unit check-branch-reclamation` was red on a clean HEAD: arm 1
(`ctl-landed`, a synthetic squash-merged branch that must classify LANDED)
reported `got None`. The control that proves the reclamation sweep separates
LANDED from AT-RISK was therefore not guarding the sweep's negative case (#2407).

Root cause, confirmed by hand: `fixture_branches()` built the landed fixture by
`git checkout -b ctl-landed <base>` and then `git branch -f ctl-landed <sha>`.
`git branch -f` refuses to move a branch that is checked out — and `ctl-landed`
was checked out in the very fixture worktree being used to build it — so it
exited 128. The exit code was ignored, the branch silently stayed at the base,
`merge-base(main, ctl-landed)` collapsed to the base, `git range-diff` found no
branch-side patch, the sweep skipped the branch as holding nothing on any remote,
and arm 1 read a bare `None`. The fixture branch names (`ctl-landed`,
`ctl-at-risk`, `ctl-multi`) are also repo-global refs of the caller's repository,
so a run that died before cleanup left them behind and the next run's
`git checkout -b` would fail the same silent way.

## Approach

Keep the arms and mutants exactly as they are; fix only how the fixtures are
built and torn down, in `tests/unit/branch_reclamation_control.py`:

- **Never check out a fixture branch.** Fixtures are built on a detached HEAD and
  published with `git branch <name> <sha>`. This removes the `branch -f`-on-a-
  checked-out-branch failure at its source, so there is no silent-stale-sha path.
- **Unique names per run.** `ctl-landed-<pid>-<token>`, etc. Two runs (or a
  crashed predecessor) can no longer collide, and no fixture name can shadow a
  real branch.
- **Check every fixture step.** `fixture_step()` raises `FixtureError` naming the
  failed step (`git commit-tree`, `git branch`, `git checkout --detach`,
  `git add`, `git commit`). A half-built fixture now fails the control by name
  instead of letting an arm measure a stale sha.
- **Self-cleaning.** A `created` list records the refs this run actually made;
  the `finally` removes the worktree, prunes stale worktree admin entries, and
  deletes exactly those refs. Nothing is left for a later run to trip over.
- **Stable output.** Verdict messages name the fixture *role*
  (`ctl-landed`/`ctl-at-risk`), not the per-run ref, so the run is byte-identical
  every time — the determinism the issue asks for.

Constraint honoured: `tests/unit` only; the classifier (`scripts/branch_reclamation_sweep.py`)
and the sweep are untouched, so no check was weakened.

## Tasks

- [x] Reproduce: run `make -C tests/unit check-branch-reclamation` twice on the
      clean HEAD; arm 1 fails both times (`got None`).
- [x] Confirm by hand that `git branch -f ctl-landed <sha>` exits 128 while the
      branch is checked out in the fixture worktree, and the rc is ignored.
- [x] Build fixtures on a detached HEAD and publish with `git branch`, never
      checking out a fixture branch.
- [x] Give fixtures per-run unique names (pid + `os.urandom` token).
- [x] Assert the return code of every fixture git step, failing loudly by name.
- [x] Delete the created refs and prune worktrees in `finally`, so a run leaves
      no `ctl-*` branch and no temp worktree.
- [x] Run the control 5 times in a row; identical all-pass output each time.

## Verification

- [x] `make -C tests/unit check-branch-reclamation` — 8 checks, 8 passed, 0
      failed, 5 consecutive runs, byte-identical output.
- [x] `git branch | grep ctl` empty and `git worktree list` gains no
      `sweepctl-*`/`sweepmut-*` entry after a run.
- [x] Collision test: a planted stale `ctl-*` branch does not perturb the run.
- [ ] Build passes (`make clean && make`) — not applicable: `tests/unit` only, no
      C source changed.
- [ ] Tests pass (`make test`) — not applicable beyond the gate above.
- [ ] Visual verification (if UI change) — not applicable.

## Context sync

- [x] No — change is internal, no context update needed

## Notes

The diagnosis in the issue named the repeat-run leftover as the failure. It is
both: on this git, `branch -f` already fails on run 1 because the fixture branch
is checked out in the worktree doing the checkout, and the leftover-name
collision would break run 2 in the same silent way. Building on a detached HEAD
and removing the refs in `finally` addresses both, so the control is green on a
clean HEAD and stays green on repetition.

Mutant M1 was originally asked about the real branch `pr-2086`; it is now asked
about the same synthetic landed ref arm 1 uses, so the mutant bites on the
fixture the arm actually asserts rather than on whether `pr-2086` happens to
exist in the checkout. The other mutants are unchanged.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
