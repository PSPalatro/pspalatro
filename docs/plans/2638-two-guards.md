# Plan: #2638 — two guards for states that already burned a session

**Current** — the plan being implemented for #2638; once merged it is the record of the decision.
**Issue:** [#2638](https://github.com/scotthawes/PSP-latro/issues/2638)

## Goal

Two read-only checks, each reporting a state that is invisible today and cost real time in one session.
Neither is a code change; both are guards in the shape this repo already uses (`scripts/check-*.sh`,
rc 0/1/2, a `tests/unit/checks/*.mk` entry so `check-phase` runs it, and a verdict line via
`scripts/lib/verdict.sh`).

| guard | the state it reports | what it cost |
|---|---|---|
| `check-primary-checkout` | the worktree owning the common git dir is on a **named branch other than `main`** | `git merge --ff-only` failed with "Not possible to fast-forward", which reads as a merge problem |
| `check-tracked-ignored` | a tracked path is matched by `.gitignore` | `PIC1.PNG` was ignored *and* tracked; a press-kit image took a research ticket to identify, and five files are in the state right now |

## Seams under test

1. **`scripts/check-primary-checkout.sh [--repo DIR]`**
   - rc 1 when the primary worktree's `HEAD` is a named branch other than `main`, naming the branch and
     the fix (`git switch main`).
   - rc 0 when it is on `main`.
   - rc 0 **with a note** when `HEAD` is detached: a CI checkout is detached by default, and a guard that
     reds every CI run teaches the bypass it exists to prevent. Detached-plus-dirty is already
     `check-detached-head-work`'s job.
   - rc 2 when the repo or its common dir cannot be resolved.
   - What it misses: a worktree that is on `main` but behind the integration tip — that is
     `check-mainline-checkout`'s question, not this one.

2. **`scripts/check-tracked-ignored.sh [--repo DIR]`**
   - rc 1 listing every tracked path matched by ignore rules, with the `git rm --cached <path>` remedy.
   - rc 0 when the list is empty.
   - rc 2 when `git ls-files -i -c --exclude-standard` itself fails.
   - What it misses: a rule that is merely *redundant* (an ignored path that is not tracked) is not a
     defect; this check only reports the contradictory state.

Both read git's own state and never assume a build exists (#2629's lesson: `check-phase` runs before the
suite loop builds anything).

## Wiring

- `tests/unit/checks/guards-2638.mk`, so `gen_check_targets.sh` picks both selftests up for `check-phase`.
- `scripts/session-start.sh` calls `check-primary-checkout` and warns — the session start is where the state
  is created and where it is cheapest to see. It reports; it does not block (only free space blocks there).
- **Not** in the pre-commit lane: `git ls-files -i` is O(index) but the state changes only on `git add`/`rm`,
  and the gate already runs both after the commit.

## Verification

- Both selftests drive real temporary repositories: on-main / feature-branch / detached for the first,
  tracked-and-ignored / ignored-untracked / after-`rm --cached` for the second, plus the not-a-repo case.
- `make -C tests/unit check-phase` green, `make edit-gate`, and the full suite once at the end.
- The guards are run against **this** repo, and the `check-tracked-ignored` finding is reported, not fixed
  here: the five files are a separate decision (two are #2609's press kit).
