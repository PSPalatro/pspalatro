---
type: doc
status: done
area: project
tags: [template]
---

# CHG-2638-two-guards

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-12-02 |
| Last updated | 2026-12-02 |
| Owner | build agent |

## Context

Two states burned one session and nothing reported either.

The integration checkout wore `research/claims-prune-rehearsal` (an agent worked in the primary
tree), and `git merge --ff-only origin/main` answered *"Not possible to fast-forward"* — a message
about the wrong thing. `check-mainline-checkout` judges a ref; `check-detached-head-work` judges a
detached HEAD; neither asks whether the primary worktree is on `main`.

`assets/PIC1.PNG` was both tracked and matched by `.gitignore`, so the rule applied to nothing and
`git check-ignore` stayed silent. A research ticket (#2607) established what `git ls-files -i -c`
answers in a second. Five paths are in that state today.

## Approach

- `scripts/check-primary-checkout.sh` — rc 1 when the primary worktree's HEAD is a **named** branch
  other than `main`; rc 0 (with a note) when detached, because a CI checkout is detached by default
  and a guard that reds every CI run teaches the bypass it exists to prevent.
- `scripts/check-tracked-ignored.sh` — rc 1 listing tracked-and-ignored paths with `git rm --cached`,
  rc 2 when the query fails.
- Both REPORT in `session-start.sh` rather than gating `check-phase`, because both findings are true
  of this tree today: a planned red is how people learn to ignore red (#2621's lesson). Each is
  promoted to a blocking step when its finding set is empty — recorded in `tests/unit/checks/guards-2638.mk`.
- Both read git's own state and never assume a build exists (#2629).

## Tasks

- Add the two guards, each with a selftest against real throwaway repositories.
- Wire both into `session-start.sh` as warnings; wire their selftests into `check-phase`.
- Record the promotion condition for each in the check's own header comment.
- Report the five tracked-and-ignored paths; fix none of them here (two are #2609's press kit).

## Verification

- [x] Both selftests: 7 and 6 assertions, driven against temporary repositories
- [x] `make -C tests/unit check-phase` green
- [x] `make edit-gate` rc 0
- [x] Both guards run against this repo: primary-checkout rc 0, tracked-ignored rc 1 with the 5 known paths
- [ ] Landing gate not run: no `src/` change

## Context sync

<!-- If this change alters file ownership, key paths, or architecture docs,
     update the relevant context files and check the boxes below. -->

- [x] No — change is internal, no context update needed
- [ ] Yes — updated:
  - [ ] `docs/project/CONTEXT.md` (if key files or constraints changed)
  - [ ] `docs/project/REFERENCES.md` (if skills or docs added/removed)
  - [ ] `docs/project/WORKFLOWS.md` (if build/test/deploy commands changed)
  - [ ] `docs/ARCHITECTURE.md` (if layer structure changed)
  - [ ] Ran `bash scripts/check-context.sh` — passed

## Notes

<!-- Anything else worth recording: gotchas, alternatives considered, follow-ups. -->

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]

## Review follow-ups

The merge review found one blocker and several observations; the blocker and three observations are
closed here.

- **Blocker:** both guards emitted `verdict_emit` for names with no row in `scripts/lib/verdict.sh`, so
  every verdict read as `error` — including rc 0. The plan's promotion route maps `error` to **fail**, so
  the first gate run would have been red on a clean tree. Six rows added, and each selftest now asserts
  the rc→state mapping, because an unmapped rc is silent.
- The "not a repository" test passed a **non-existent** path, so it exercised `not_a_directory`. It now
  passes an existing directory that is not a repo.
- The promotion condition is now stated in **each script's header** as well as in `guards-2638.mk`, which
  is what this record always claimed.
- `session-start.sh` no longer prints a second `🛑` above the guard's own.

Left as observations: an untested primary-elsewhere worktree case, `--help` range overshoot, the message
naming `.gitignore` while the query also honours `.git/info/exclude` and `core.excludesFile`, non-ASCII
path quoting, and submodules.
