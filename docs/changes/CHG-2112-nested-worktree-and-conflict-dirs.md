# CHG-2112-nested-worktree-and-conflict-dirs

The nested-worktree guard skipped real worktrees, and the conflict rule never fired.

## The two claims, and what each turned out to need

#2112 reported three defects in `scripts/dispatch.py`:

1. `is_nested` was `"/.worktrees/" in cwd`, a substring test that called **every
   ordinary worktree** nested, because the fleet's worktrees live at
   `<repo>/.worktrees/<name>` — the very location `GIT_WORKFLOW.md` documents.
2. `busy_dirs` was computed and never read, so the rule the module docstring
   advertises was not enforced.
3. `--dirs` appeared in the usage docstring with no argparse entry, so the
   documented invocation exited 2.

All three reproduced on `github/main` before any edit.

## 1. The nested predicate

Replaced with `is_nested_cwd()`, which asks git what worktrees exist and whether
the one **owning** cwd sits inside another that is not the primary checkout.

The rule that works, and the three that do not:

| candidate | verdict |
|---|---|
| "is cwd under any worktree" | wrong: every worktree is under the primary |
| "is cwd at `.worktrees/` depth" | wrong: an agent parked in `src/` reads as nested |
| "count ancestors, threshold ≥ 2" | wrong: depends on a depth the fleet may change |
| **owner sits inside a non-primary worktree** | correct |

Plain containment gets both directions wrong. Excluding the primary from the
ancestor count is the entire fix: every ordinary worktree has the primary as an
ancestor, so counting it makes the whole repo look nested.

Realpath throughout — `<local>/tmp` → `<local>/private/tmp` on macOS would otherwise never
match the path git prints.

The #2000 guard is not weakened. It is pinned by the same control, which now
runs 21 checks including both directions.

## 2. `busy_dirs` — the rule was inverted, not merely unread

Enforcing the rule surfaced a second defect underneath it, **present on
`github/main`**: the population loop read

```python
if a["status"] not in ("idle", "done"):
    continue
```

so `busy_dirs` collected only **idle and done** agents — the opposite of the
comment above it, and the opposite of `busy_trees` a few lines below, which
counts an agent as busy precisely when its status is *not* idle/done. A running
agent never registered a busy directory. Corrected to `if a["status"] in
("idle", "done"): continue`.

So the issue's framing — "write-only" — was one of **two** reasons the check
never fired. Fixing only the missing read would have left the rule inert.

## 3. A latent bug that enforcing the rule exposed

`dispatch_open_pr_control.py` passed on `github/main` and started failing here.
The cause was in `touches()`:

```python
os.path.isdir(os.path.join(cwd, d))   # cwd == "" -> isdir("src")
```

With an unreadable cwd, `os.path.join("", "src")` is the *relative* `"src"`,
which `isdir` resolves against the **process** working directory. Every agent
with an unreadable cwd appeared to hold every conflict directory in the repo.

Harmless while `busy_dirs` was write-only. The moment the rule was enforced it
blocked agents that hold nothing at all. `touches()` now returns `[]` for an
absent cwd, and a control check pins it — this was the one mutation that
initially survived.

## `--dirs`

Added to argparse as a repeatable directory list, threaded through
`propose(conflict_dirs=...)`, defaulting to `DEFAULT_CONFLICT_DIRS` so every
existing caller is unaffected. The report's `conflict_dirs` field now reports
the list actually used, not the constant, so `--json` does not lie.

## Controls, and the failure mode this had to rule out

Two controls, because they test different functions:

- `dispatch_nested_cwd_control.py` (extended, 21 checks) drives `agents()`.
- `dispatch_conflict_dirs_control.py` (new, 20 checks) drives `propose()` — the
  only place `busy_dirs` is read. A control driving only `agents()` would pass
  identically before and after the fix.

**The requirement was that a control must fail if the fix is reverted, not merely
pass on the branch.** Verified by running both controls against pristine
`github/main`:

| control | `github/main` | this branch |
|---|---|---|
| nested_cwd | rc=1, **3 FAILs** | rc=0 |
| conflict_dirs | rc=1, **3 FAILs** | rc=0 |
| open_pr | rc=0 | rc=0 |

Getting there required fixing the controls themselves, which had been passing for
the wrong reasons:

- The conflict control **crashed** on main (`propose() got an unexpected keyword
  argument 'conflict_dirs'`), so it died before the headline claim was reached.
  A non-zero exit from a traceback looks like a passing guard to anyone reading
  only the exit code. It now catches that and reports it as a failure, then
  drives `propose()` the **pre-#2112 way** to demonstrate the actual bug: the
  conflicting idle agent comes back proposed, not blocked.
- Its fixture returned **no open issues**. `proposals` is a list of (agent,
  issue) *pairs*, so with nothing to pair, "proposed rather than blocked" was
  unobservable — the one contrast the issue is about. It now supplies two issues.
- The nested control's new #2112 checks initially survived a full revert, because
  the pre-existing cases only ever exercised the hazard side and both rules
  report the innermost worktree as nested. Added explicit ordinary-worktree and
  subdirectory cases.

## Mutation testing

Eight mutations against the shipped source; **8 caught, 0 survived**:

| mutation | caught by |
|---|---|
| revert `is_nested` to the substring test | nested_cwd (3) |
| nested always false (#2000 weakened) | nested_cwd (8) |
| realpath dropped | nested_cwd (8) |
| primary no longer excluded from ancestors | nested_cwd (3) |
| `touches("")` guard removed | conflict_dirs |
| `busy_dirs` guard inverted again | conflict_dirs |
| conflict filter disabled | conflict_dirs (4) |
| `conflict_dirs` ignored (`--dirs` inert) | conflict_dirs |

## Hermetic

Every path is a `TemporaryDirectory`; every external command is answered by a
local `fake_run`. No live worktree, stash, agent or GitHub issue is read. Both
controls run in a checkout of `github/main` without touching the fleet.

## Notes for review

- The inverted `busy_dirs` guard and the `touches("")` bug are **pre-existing on
  `github/main`**, not introduced here. #2112 did not report either; both were
  found only because the rule was actually enforced and an existing control
  started failing.
- `git worktree list --porcelain` carries **no field** marking a worktree nested
  — every entry is identical — so nesting has to be derived from the paths. That
  is why this is longer than a string test.

## Rescue provenance

This record's work reached `main` from `rescue/2112-nested-worktree-check-wip`
(`8739002860`, 2026-10-03). That branch's commit message is the only record of where the
work came from, so it is preserved here before the branch is pruned (#2450).

```
PRESERVATION COMMIT — NOT FOR MERGE AS-IS

WIP rescued from a2's worktree after all agent sessions were closed on 2026-10-03.
The work for #2112 was uncommitted in a disposable worktree with no commit and no
remote: nothing but this disk held it. Copy-only; the fast pre-commit lane was NOT
run to green, because it is not the deliverable here.

Disposition: this belongs to a2. Restore it by checking this branch out in
<local>/.herdr/worktrees/PSP-latro-1/<agent>, or by cherry-picking it onto a fresh cut from github/main and finishing
it properly (gate, record, PR). If #2112 is closed instead, delete this branch
rather than land it.
```

Rescued from agent <agent>'s worktree (`<agent>`); uncommitted, with no commit and no
remote. The commit touched `scripts/dispatch.py` and
`tests/unit/dispatch_nested_cwd_control.py` (2 files, +262 / −16). No measurement is
recorded in the message.
