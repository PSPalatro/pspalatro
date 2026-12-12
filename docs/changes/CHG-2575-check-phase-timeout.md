---
type: doc
status: done
area: project
tags: [tests, gates, agents]
---

# CHG-2575-check-phase-timeout

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-22 |
| Last updated | 2026-10-22 |
| Owner | build agent |

## Context

`make -C tests/unit run` would print some rows and then stop with no verdict, and
nothing in the output distinguished a check that was slow from one that would
never return.

Three facts in `tests/unit/run_check_phase.sh` combined into that:

1. **No timeout.** The nested `make -C <dir> <target>` (line 93) was unbounded.
   Nothing in the file capped a target.
2. **One hang stopped the launches, not just one worker.** The pool reaps FIFO —
   `wait "${pids[0]}"` — so a hang in the oldest slot blocked the loop that starts
   new work. Throughput went to zero while `ps` showed a normal process tree.
3. **Output was buffered until every target finished** (the replay, deliberate and
   correct: #2418 requires two runs of one tree to print identical bytes). The
   consequence is that the phase had no progress signal at all, so a hang looked
   exactly like a slow check.

The result was a silent stall: an agent waits at "N rows, then nothing", spends
the wait thinking the suite is running, and the phase never reaches a verdict.
That is the "stops at 25" report, even though the specific hang was never
reproduced on this tree.


<!-- Why does this change need to happen? What problem does it solve? -->

## Approach

- **A cap, not a skip.** Each target runs under `tests/unit/timeout_exec.py`
  (`PSP_LATRO_CHECK_TIMEOUT`, default 600 s; `--timeout` on the pool). Expiry exits
  **124** and the replay prints `check-phase: TIMED OUT <target> after Ns`, which
  fails the phase. A timeout is a finding about the check, never a pass.
- **The whole process tree dies.** `subprocess.call(timeout=…)` kills only the
  direct child; a nested make leaves a grandchild holding the captured log, so the
  pool would hang somewhere else than where it timed out. The helper starts the
  child in its own session and `killpg`s it, the way `timeout(1)` does.
- **Progress on stderr only.** `check-phase: start/done <target> (Ns, rc=…)` when
  stderr is a terminal, or when `PSP_LATRO_CHECK_PROGRESS=1` asks for it — an agent
  pipeline is not a terminal and is exactly where "hung or slow?" matters most.
  Stdout is untouched, because it is the replay the #2418 invariant pins.
- **The FIFO reap stays.** Ordering is a feature, and with a bounded target slot 0
  can no longer block indefinitely. The selftest pins that: a hang in slot 0 with
  `--jobs 2` must still let the third target launch.

Why 600 s and not 300: `check-unmerged-branches-selftest` range-diffs every
non-merged branch (~350) and is documented as minutes of work. A false timeout is
worse than a late one — it fails a check that passes.

## Tasks

- [x] `tests/unit/timeout_exec.py` — cap a command, kill its process group, 124 on expiry
- [x] `run_check_phase.sh` — `--timeout` / `PSP_LATRO_CHECK_TIMEOUT`, per-check cap
- [x] `run_check_phase.sh` — `TIMED OUT <target>` in the replay, distinct from `FAILED`
- [x] `run_check_phase.sh` — `start`/`done` progress on stderr only
- [x] Selftest cases 6 and 7: a hang in slot 0 does not stop launches; progress never touches stdout
- [x] `docs/project/WORKFLOWS.md` — the two knobs and the stdout/stderr rule

## Verification

- [x] `check_check_phase_pool_selftest.sh` — 7/7 cases, including the new hang and
      stderr cases; the `sleep 60` hang completes in ~1 s, so the group kill leaves
      no orphan
- [x] The selftest is isolated from the operator's environment: it compares the
      **stdout** replay only, so `PSP_LATRO_CHECK_PROGRESS=1` exported in the shell
      cannot make its determinism cases fail. It did exactly that on the first run
      inside the pool, which is how the isolation gap was found
- [x] The pre-existing cases still pass unchanged: parallel == serial bytes, two
      parallel runs byte-identical, a failure fails the phase, empty list is a no-op
- [x] `make -C tests/unit run` on this tree still reports `All suites passed`
- [x] Build passes (`make clean && make`)
- [x] Visual verification — no UI change

## Context sync

<!-- If this change alters file ownership, key paths, or architecture docs,
     update the relevant context files and check the boxes below. -->

- [x] Yes — updated:
  - [ ] `docs/project/CONTEXT.md` (if key files or constraints changed)
  - [ ] `docs/project/REFERENCES.md` (if skills or docs added/removed)
  - [x] `docs/project/WORKFLOWS.md` (if build/test/deploy commands changed)
  - [ ] `docs/ARCHITECTURE.md` (if layer structure changed)
  - [x] Ran `bash scripts/check-context.sh` — passed

## Notes

The hang the user reported was not reproduced: a full `make -C tests/unit run` on
`feat/verification-tiers` finished clean (145 suites PASS, 0 FAIL). So this change
does not claim to have fixed an observed stall; it removes the mechanism that made
one silent, which is why case 6 asserts the *launch-blocking* consequence rather
than only "it eventually failed".

A false gap in the same spirit, from #2578: a gate that reports something the
operator must dismiss is a gate that stops being read. That is the risk of an
aggressive default cap, so the default is 600 s and the timeout is named.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
