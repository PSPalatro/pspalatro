---
type: doc
status: done
area: project
tags: [tooling, dispatch]
---

# CHG-2157-dispatch-execute-honest

| Field | Value |
|-------|-------|
| Created | 2026-10-06 |
| Last updated | 2026-10-06 |
| Owner | build agent |

## Context

`scripts/dispatch.py --execute` printed

```
done. check progress with:  herdr agent list
```

on a run that dispatched **nothing**, and exited 1. The word said success; the
exit code said failure; neither matched the truth, which was that no agent was
prompted and no lease was taken. Reproduced three separate times on a clean
detached worktree of `github/main` with idle agents and an unclaimed issue.

The message is load-bearing rather than cosmetic. An agent that runs `--execute`,
sees `done`, and reports "dispatched" upstream has described work that does not
exist — which is how a queue looks tended for forty minutes while it drains
nothing. A `done` that does not mean work happened is worse than no message,
because it removes the operator's reason to look again.

The second half of #2157 was visible in the same run: a `src` directory lock.
The dry-run path already named the blocker — `unassigned:` lists every agent left
without an issue and the reason — but the execute path *computed the same reasons
and threw them away*. The honest output existed in the tool, on a code path the
operator had not chosen to run. That is the shape of the defect: not a missing
check, but a computed-and-discarded one.

## Approach

`execute()` returns the number of pairs that actually ran, and `main()` maps that
to the exit code. Two messages, never both:

- at least one pair ran → `done. check progress with: herdr agent list`, exit 0
- zero pairs ran → `dispatched NOTHING. No agent was prompted and no lease was
  taken.`, the `unassigned:` block the dry-run prints, exit 1

The `unassigned:` block is printed by the same loop the dry-run uses, so the
execute path can no longer drift from it: the reasons an operator sees after a
no-op `--execute` are the reasons they would have seen with the dry run, naming
the busy agent and the directories it holds.

One decision worth recording: the exit code is **non-zero** for a zero-dispatch
run, not zero. A quiet queue is a legitimate outcome an operator may want to
schedule around, but `dispatch.py --execute` is invoked to *do* work, and an
exit-0 no-op is the shape this bug already had. Non-zero keeps the two channels
— message and code — in agreement, which is the acceptance criterion; the value
of the code is that a caller can tell without parsing prose.

### The test pins both directions

`tests/unit/dispatch_execute_honest_control.py`, wired as
`check-dispatch-execute-honest`. The control drives the real
`propose() → execute() → main()` path against a synthetic fleet in a temp dir,
with every outside call (gh, herdr, git remote, screen read) stubbed and restored
after each case.

Cases, in both directions, because a one-directional test passes against a tool
that never prints `done` at all:

1. fully blocked fleet → `done` NOT printed, "dispatched NOTHING" printed, exit
   non-zero, no prompt, no claim
2. the `src` lock → the `unassigned:` block names the busy agent, the held
   directory, and the reason
3. one safe pair → `done` printed, agent prompted, lease taken, exit 0
4. a `tests/unit/`-only issue is NOT blocked by an agent holding only `src/`
   (#2158's per-issue rule, seen from the execute path)
5. a proposal skipped mid-execute (agent went working) → nothing dispatched, so
   no `done`, non-zero exit
6. no idle agents at all → nothing dispatched, so no `done`, non-zero exit

## Tasks

- [x] `execute()` returns the dispatched count instead of `None`
- [x] `done` printed only when at least one pair ran
- [x] `dispatched NOTHING` message plus the `unassigned:` block when zero ran
- [x] `main()` maps 0 → exit 1, N > 0 → exit 0; usage text updated to match
- [x] `tests/unit/dispatch_execute_honest_control.py` — 6 cases, both directions
- [x] wired as `check-dispatch-execute-honest` in `tests/unit/Makefile`
      (`.PHONY` and `run`)
- [x] registered in `check_dispatch_controls_hermetic.py` (#2076)

## Verification

- [x] `python3 tests/unit/dispatch_execute_honest_control.py` — 6/6 on this branch
- [x] **Fails against the unfixed tool**: with `scripts/dispatch.py` reverted to
      `HEAD` (via `git stash push`), the control reports 4 of 6 cases failing and
      exits 1, quoting the offending `done` in the failure text. Two cases pass
      in that state — the two that assert a pair *did* dispatch, which is the
      non-vacuity half and is expected to hold either way.
- [x] `make -C tests/unit check-dispatch-execute-honest check-dispatch-refusal
      check-dispatch-no-double-prompt check-dispatch-open-pr-guard
      check-dispatch-settle check-dispatch-already-landed
      check-dispatch-is-nested-cwd check-dispatch-conflict-dirs
      check-dispatch-controls-hermetic` — all pass
- [x] `make -C tests/unit check-test-targets check-gate-wiring` — 27 targets proved
      by their recipe, 29 gate-wiring checks pass. Relevant here: this change
      adds a rule to `tests/unit/Makefile`, and #2159's defect was a Makefile
      rule serving five targets, so the new target's wiring is judged by what
      `make -n` says it runs, not by the text of the rule.
- [x] `bash scripts/check-chg-record.sh` — passes

Not run: `make test` aborts at two repo-wide meta-checks (`check-ci-parity`,
`check-hook-fast-lane`) that read `.github/workflows/ci.yml`, which is absent
from this checkout. Pre-existing, unrelated to this change.

## Context sync

- [x] No — change is internal, no context update needed
- [ ] Yes — updated:

## Notes

Cross-referenced, not bundled (per the issue):

- **#2174** — same file, merge-aware exclusion in `already_landed()`. Distinct
  predicate; untouched here.
- **#2119** — lease read fails open. This change does not alter how leases are
  read, only what the tool says after the read. Worth noting the interaction:
  a fail-open lease read can still produce a zero-dispatch run, and after this
  change that run is *visible* rather than reported as `done`.
- **#2159** — the sibling gate-wiring fix. Directly relevant: it is why the
  `tests/unit/Makefile` edit in this branch is checked by `check_gate_wiring.sh`
  rather than trusted.

`--json` is unaffected: `main()` returns before the JSON branch on `--execute`,
so `--execute --json` still prints no JSON, as before. Not in scope to change.

The acceptance asked for "non-zero for failure, zero for success". A zero-dispatch
`--execute` is treated as a failure of the run rather than a success with an
empty result, and that is the reading the message now states explicitly.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
