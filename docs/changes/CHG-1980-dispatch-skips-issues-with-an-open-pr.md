# CHG-1980-dispatch-skips-issues-with-an-open-pr

## What

`scripts/dispatch.py` gains `open_prs()` and a hard skip in `propose()`. An issue
that already has an open PR is never proposed, and the skip is **printed** with the
covering PR's number plus a claim command, so it stays actionable by hand.

`tests/unit/dispatch_open_pr_control.py` is the control, registered in
`tests/unit/Makefile` as `check-dispatch-open-pr-guard`.

## Why

On 2026-10-01, with 10 idle agents and 4 free issues, the proposal paired:

```
--- a2  -> #1829 [audio] SFX_CARD_FAN fires 8x with pad idle on entering a hand
--- d2  -> #1964 [audio] SFX_CARD_FAN is enum 4, not 3
```

Both were already covered by **open, unmerged PR #1972**. Executing it would have
produced a second PR against the same work — the duplicate-dispatch case AGENTS.md
and the fleet skill describe, reached through the supported path. Nothing in the
dispatcher's own output indicated a problem; it was caught by reading the proposal.

Lease state cannot stand in for the PR check. An agent finishes, opens its PR, and
releases its lease; the freed lease then reads as a free issue and is re-paired. The
lease table has no notion of a delivered PR, so the case is invisible to it.

## Why the skip prints a reason

A skip with no reason line is indistinguishable from a filter that matched nothing —
which is exactly why the duplicate was caught by hand on the night. The report gets
its own section rather than folding into `unassigned`:

```
skipped, already has an open PR (leases are free, the work is not):
  #1964  open PR #1972 already covers it
      to claim anyway: bash scripts/issue-lease.sh claim 1964 <identity>
```

## Why `--search`, not a title match

`gh pr list --search` matches the PR **body** as well as the title. That is load-
bearing here, not a detail: one PR legitimately covering several issues must be
reported for all of them. A title-only check would miss exactly the case that
produced the duplicate. Verified live — PR #1972's title names only #1964 and
#1968, but its body also references #1829, and the dispatcher reports all three:

```
gh pr list --state open --search 1829 --json number   ->  1972
gh pr view 1972 --state OPEN base=main | title: "... (#1964, #1968)"
```

## What the control proves

Two mutants, run against copies of `dispatch.py`, because one is not enough:

| variant | result |
|---|---|
| `open_prs()` reverted to `return []` (no guard) | **exit 1** — #1964 back in the proposals |
| guard present but the skip never reported | **exit 1** — "the skip was not reported" |

The second matters because it is the subtler half. A guard that silently drops the
issue passes every behavioural assertion except the one the issue asked for, and
leaves the operator unable to tell a correct skip from a filter that matched nothing.
Both halves are independently load-bearing, and the test asserts a third property
beside them: the genuinely-free issue (#1965) is **still** dispatched, so the guard
skips covered work without emptying the pool.

`open_prs()` fails **open** on a `gh` error, printing to stderr and returning `[]`.
Failing closed would drop every issue on a transient network failure, which would
present as "no free issues" and hide real work — a worse failure than the one being
fixed.

## Verified on the live repository

Run against the real fleet with no stubs, the guard immediately caught the live
duplicate: #1964 and #1829 were both in the candidate pool, PR #1972 is open against
both, and both were skipped and reported before any agent was paired.

## What this does not do

It does not decide whether the issue is *actually* resolved by the open PR — only
that PR text mentions it. That is the intended trade: a false positive costs one
reported skip with a claim command, while a false negative re-dispatches finished
work. The operator resolves it by hand, which the printed command is for.

It also does not touch `--include`. A seeded issue (`--include N`) bypasses
`open_issues()` by construction, because the operator named it explicitly; #1986's
seeding is the deliberate way to override the guard.