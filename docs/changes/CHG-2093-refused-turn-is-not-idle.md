---
type: change
status: done
area: tooling
tags: [chg, tooling, dispatch, fleet, observability]
created: 2026-10-03
---

# CHG-2093-refused-turn-is-not-idle

| Field | Value |
|-------|-------|
| Created | 2026-10-03 |
| Last updated | 2026-10-03 |
| Owner | build agent |

## Context

#2093 reported a turn killed by a provider refusal leaving the fleet reading healthy. On agent <agent>, issue #2062: two consecutive attempts died to a nous fair-share rate limit, and every field the dispatcher reads said fine — `agent_status: idle`, session id present, `interactive_ready: true`, cwd present.

The damage was not the failed turn. It was that a refused turn is indistinguishable from a finished one, so:

- the obvious response, re-prompt, was made and failed identically (a second prompt does not clear a rate limit);
- the settle check reported `UNSETTLED` with the advice "Ask it to push and open a PR" — impossible advice for a turn that died before writing anything;
- `--execute` printed `dispatched` and returned success.

Six uncommitted files in a disposable worktree, nothing on the remote.

## What herdr can actually report — measured, not assumed

The issue asked for this to be measured on a real refusal rather than assuming a vocabulary. Measured on the live fleet:

```
herdr agent list, 13 agents -> agent_status: {done: 5, idle: 5, working: 3}
```

That is the **complete** enum. There is no `blocked`, no `error`, and no second key carrying one (`interactive_ready`, `focused`, `state_change_seq` are the only other state-adjacent fields, and none of them encode an error). So the issue's first option — a distinct status, if herdr can supply one — **is not available**, and screen inspection is the only signal. That is half the issue settled by measurement rather than by argument.

## Why the signature is not the error text

The issue proposes matching `Nous Portal rejected the request` / `not retryable failed` / `Provider has been unresponsive`. **That does not work, and measuring it is why.**

While writing this, I read the real log lines into my own scrollback and then ran the proposed signature over the live fleet. Agent `j2` — me, working normally — matched **all five** candidate strings. Trimming does not help: `herdr agent read` returns the whole scrollback in every source mode (`visible`, `recent`, `recent-unwrapped`, `detection`), at 12 lines and at 120. There is no tail to trim.

A triage tool that flags the agent doing the triage is worse than no triage tool, so the signature had to be something an agent cannot produce by discussing the failure.

What is used instead is the harness's **own transcript marker**, a fixed literal in `agent/turn_failure_copy.py`:

```python
FAILED_TURN_NOTICE         = "Your request was not processed. Send it again if you still want me to carry it out."
PARTIAL_FAILED_TURN_NOTICE = "This turn did not complete. Some actions may already have run; verify their effects before resending."
```

That module's docstring is explicit that these are Hermes-authored and that *"no provider/model error or refusal detail is ever interpolated"* — the provider's words ride `final_response` instead. That is exactly the property needed: the notice announces **a turn**, and text **from** the provider is structurally excluded, so neither a quoted refusal nor an agent writing about one can produce it.

Both notices are matched, because a partial refusal is still a refusal.

## Approach

Detect and report; do not pretend to fix. **This cannot clear a rate limit.** The value is that the operator learns "e3 cannot run, stop prompting it" instead of "e3 is idle, prompt it again".

- `REFUSED_MARKERS` + `refusal_from_screen()` — pure, no I/O, returns the harness's own wording so the operator sees the real banner rather than a reconstruction.
- `read_screen()` — returns `None` for UNKNOWN, deliberately never `""`. An empty read is unreadable, not clear (see M5 below).
- Fleet scan: a refused agent is dropped from `idle` and reported as its own skip reason, so `--execute` cannot print `done` over it.
- `execute()`: the screen is re-read immediately before every prompt, for the same reason the status already is — the fleet snapshot is taken once and goes stale.
- `unsettled()`: the "Ask it to push" advice is suppressed for a refused agent and replaced with the blocker and the fact that **there is nothing to push**.
- An unreadable screen leaves the agent dispatchable — UNKNOWN is not evidence of a refusal — but is reported, because a silent unreadable screen is indistinguishable from a clean one.

## Tasks

- [x] Measure what `herdr agent list` can report for a refused agent (done above: `{done, idle, working}`, no blocked/error).
- [x] Measure the proposed error-text signature against the live fleet and reject it (self-match on `j2`, no tail to trim).
- [x] Find a signature a discussing agent cannot produce (the harness's own notices).
- [x] Add the refusal branch to the fleet scan, as its own skip reason.
- [x] Re-check the screen before each prompt in `execute()`.
- [x] Suppress the "ask it to push" advice for a refused agent.
- [x] Add a control covering all three states distinctly: finished, in-flight, refused.
- [x] Mutation-check, including the fold-into-idle mutation the issue demands.

## The control

`tests/unit/dispatch_refusal_control.py`, 14 cases, own fixtures — it reads no live agent, no live issue and no live remote ref. `run()` raises on any unmocked command, so a case that reaches out fails rather than passing quietly.

The three states the issue asks to be distinguished:

| State | Fixture | Verdict |
|---|---|---|
| finished | `DONE_SCREEN` | `UNSETTLED`, push advice **kept** |
| in flight | `WORKING_SCREEN` | `still in flight` |
| refused | `REFUSED_SCREEN` / `PARTIAL_SCREEN` | `REFUSED`, push advice **suppressed** |

Plus the regression that fixes the signature choice: `QUOTING_SCREEN` is the screen of an agent discussing this very issue, quoting the provider error verbatim. It must **not** be flagged.

## Mutation table — 9 mutants, all die

| # | Mutation | Result |
|---|---|---|
| M1 | detector neutered — `refusal_from_screen` always `None` (**the fold-into-idle mutation**) | **FAIL** (5 cases) |
| M2 | settle check ignores the refusal, falls through to push advice | **FAIL** (2) |
| M3 | signature switched to the provider's error text | **FAIL** (5) |
| M4 | partial-refusal notice dropped from the marker list | **FAIL** (3) |
| M5 | unreadable screen collapses to empty output | **FAIL** (1) |
| M6 | refused agents left dispatchable in the fleet scan | **FAIL** (1) |
| M7 | refused advice replaced by the old push advice | **FAIL** (2) |
| M8 | `execute()` no longer skips a refused agent (**the re-prompt this issue is about**) | **FAIL** (1) |
| M9 | `execute()` skips *every* agent (over-block) | **FAIL** (1) |

### Three of these found real problems

**M5 survived the first run.** `read_screen` tested only `rc != 0`, so a read that succeeds and returns `""` read as "no refusal here" — the false-clear direction, in the mirror image: not a false all-clear about delivery, a false all-clear about the agent. Fixed in code (`or not out`) and pinned by a case that drives the **real** `read_screen`.

**M6 survived the first run, and the cause was the test, not the code.** Removing the refusal filter entirely still passed. With a stubbed fleet, #2003's worktree check returns UNKNOWN and `propose()` blocks every agent, so `proposals` came back empty and the assertion `"e3" not in proposed` was vacuously true. Fixed by stubbing `dt.in_flight_or_none` **and** adding a non-vacuity assertion — `assert "ok" in proposed` — so the case now fails loudly if the proposal list is empty for any reason. Worth stating plainly: a test that passes because the thing it inspects never got populated is the same class of defect as the one this issue is about.

**M8 survived the second run — the `execute()` prompt-block was untested.** Removing the block entirely (so a refused agent *is* prompted, reproducing #2062 exactly) passed every case: the fleet-scan and settle paths were covered, the prompt path was not. That is the branch the issue opens with. Fixed with two cases, one per direction, because a single "it did not prompt" case passes for any mutant that skips *everything* — M9, which skips all agents, is now killed by the paired case.

**Two mutants "died" on a `SyntaxError`, not an assertion.** Twice I wrote a malformed replacement; the module failed to import, the control exited non-zero with zero cases run, and a naive rc!=0 would have scored that as a kill. The mutation runner now treats any stderr as a non-kill, and both mutants were re-written as valid Python before being scored. A table entry that says FAIL because the file no longer parses is a fabricated result.

**M7 initially "died" on a `SyntaxError`** — my mutation was malformed, so the module failed to import and the control exited non-zero without any case running. That is a false kill, and reporting it as one would have been a fabricated result. Re-written as a valid mutation; it then died on 2 genuine assertion failures.

## The gate caught a break in two OTHER controls

`make pre-merge-check` failed on `check-dispatch-no-double-prompt` and
`check-dispatch-controls-hermetic`, both of which pass on clean `main`. They were
**my** breakage, and it was a design error rather than a coding slip.

My first version skipped the prompt when the screen was *unreadable*, reasoning
that refusing to guess is the safe direction. It is not — it is the same
false-clear error wearing a different hat. An unreadable screen is not evidence of
a refusal, so turning it into a block manufactures one. It cost two controls:

- `dispatch_double_dispatch_control.py` stubs `run()` to return `""` for
  `herdr agent read`, so the agent was never prompted and its assertion
  `PROMPTED_COUNT=1` failed — meaning **the #1966 double-dispatch orphan it exists
  to catch went unobserved**, silently, in the very control for that bug.
- `check_dispatch_controls_hermetic.py` runs every control with `gh`/`herdr`
  poisoned and failed for the same reason.

The rule, and it is the same one stated three ways in this record: **UNKNOWN is
never collapsed into a verdict, in either direction.** Not into `clear` (M5), and
not into `refused`. An unreadable screen is reported in the fleet scan and the
prompt proceeds on the status alone — exactly as it did before this change.

## Verification

- [x] **Fails on `github/main`** — in a clean `--detach` worktree with only the new control copied in: 5/9 cases fail (`module has no attribute 'refusal_from_screen'`).
- [x] Passes after: 14/14.
- [x] `dispatch_settle_control.py` (the #2002 control) still passes 8/8 — the three-state model extends it rather than replacing it. Its fixture gained a `read_screen` stub; that is what proved the addition did not perturb existing verdicts.
- [x] **No false positive on the live fleet**: 10 named agents read, `flagged: none` — including `j2`, whose screen quotes every candidate string verbatim.
- [x] Mutation table as above, 9/9 killed, every kill on a real assertion (the runner rejects a mutant that only fails to parse).
- [x] The two controls this change broke mid-flight (`dispatch_double_dispatch_control`, `check_dispatch_controls_hermetic`) pass again, and pass on clean `main` too — so they are a true regression check, not a pre-existing failure I learned to live with.
- [ ] **Confirmed on a real, currently-occurring refusal — NOT DONE.** The detection is exercised against refusal-shaped fixtures built from the harness's real literals, and validated against the live fleet for absence of false positives, but no refusal was in flight while this ran. The remaining claim — that a genuinely refused agent is reported as refused in a live `dispatch.py` run — is untested. This would need a real rate limit or a fault-injection stub, and neither was available here.

## Context sync

- [x] No — change is internal to tooling, no context update needed
- [ ] Yes — updated:
  - [ ] `docs/project/CONTEXT.md`
  - [ ] `docs/project/REFERENCES.md`
  - [ ] `docs/project/WORKFLOWS.md`
  - [ ] `docs/ARCHITECTURE.md`
  - [ ] Ran `bash scripts/check-context.sh` — passed

## Notes

- **The general rule, as the issue states it:** a turn that was refused is not a turn that ended, and not one in flight. All three collapse toward `idle`, which is why every status-driven decision was wrong — including the re-prompt.
- **`UNKNOWN` is never collapsed into `clear`.** An unreadable screen leaves the agent dispatchable and is reported. The opposite choice would be a guard that manufactures a false all-clear, which is how #1966's lease was orphaned.
- **Two agents in this very fleet state may warrant a look.** `d3`, `c2` and `e` have been `idle` with `state_change_seq` in the double digits to low hundreds while others churn past 1900 — a stale-looking population the detector deliberately does *not* flag, because there is no evidence of a refusal on their screens. Detection is evidence-based, not staleness-based.
- The lease-script claim for this issue needed a non-fast-forward, unrelated to this work.

## See Also

- [[docs/README|Documentation Map]]
- [[docs/changes/INDEX|Change Index]]
- [[HOME|Back to Home]]