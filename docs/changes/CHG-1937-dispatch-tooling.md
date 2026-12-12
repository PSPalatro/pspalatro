---
type: change
status: done
area: project
tags: [chg, tooling, herdr, dispatch]
created: |
---

# CHG-1937-dispatch-tooling

| Field | Value |
|-------|-------|
| Created | 2026-09-30 |
| Last updated | 2026-09-30 |
| Owner | owner |

## Context

The Herdr fleet was being operated by hand: one `herdr agent prompt` line per
agent, typed by a human who had to decide which agent got which issue, hold
the lease identity in their head, and remember not to prompt an agent that was
already working. Every one of those steps is a chance to collide, and the
collision that actually happened cost a session (`a` and `b` shared one Hermes
session; `b` was three worktrees deep inside `a`).

The lease mechanism itself was already sound and is unchanged by this. What was
missing was the step between "an agent is free" and "an agent is working on a
leased issue".

## Approach

- `scripts/dispatch.py` — reads the live fleet, the live lease refs and the
  open-issue list, then pairs idle agents to unleased issues and claims the
  lease under an identity the agent is told to reuse. Dry-run is the default
  and prints the exact command `--execute` would run; `--execute` dispatches.
- `scripts/workspace.sh` — idempotently opens or reuses a three-tab layout
  (`fleet` / `mine` / `build`), build split for long-running commands.
- `docs/project/WORKFLOWS.md` — the claim → prompt → monitor → verify → merge
  → release loop, and what each step refuses to do.

**The bug class worth recording.** Three defects in `dispatch.py` shared one
cause: a rule the output *stated* and the code did not *enforce*.

1. The `done` skip was computed and printed but never applied to the pairing
   filter, so an agent reported as `SKIPPED` was paired two lines below it.
2. `busy_trees` used a stale definition of "free" and marked a finished
   agent's worktree as available, so its idle neighbour was paired into work
   the finished agent still held.
3. The pairing loop used `zip(idle, free)`, which advances both lists
   together — so skipping an agent for a busy worktree silently consumed an
   issue as well.

(3) surfaced only as a contradiction: after fixing (1) and (2), the script
reported no dispatch while two idle agents and one free issue existed. The
output was the evidence. A skip list that is displayed but not applied is
worse than no skip list, because it reads as a safety guarantee.

**Deliberate non-goal.** Pairing is positional: first free agent to first free
issue. The script refuses *unsafe* pairs; it cannot refuse *unimportant* ones.
Which issue matters stays a human decision, and the script says so on every
run.

## Tasks

- [x] `scripts/dispatch.py` — pairing, lease claim, prompt, dry-run default
- [x] `--exclude` (never dispatch the operator's own pane), `--only`
- [x] Skip `done` agents, nested worktrees, shared busy worktrees
- [x] Filter issues that need a human (billing/account) and report them
- [x] `scripts/workspace.sh` — idempotent three-tab layout
- [x] Document the loop in `docs/project/WORKFLOWS.md`

## Verification

- [x] Tests pass (`make test`) — unaffected; no C changed
- [x] `make check-docs` — 125 documents reachable
- [x] Dry-run verified against the live fleet: a `done` agent skipped, a
      shared-worktree agent skipped *with a stated reason*, the clean agent
      paired, and a skipped agent no longer consumes an issue
- [x] `make pre-merge-check` — passed on the branch head

## Context sync

- [ ] No — change is internal, no context update needed
- [x] Yes — updated:
  - [x] `docs/project/WORKFLOWS.md` (new Parallel Agent Dispatch section)
  - [x] Ran `bash scripts/check-context.sh` — passed

## Notes

The dry-run originally printed the agent prompt text with no framing. It read
like an instruction to the operator and was pasted as one twice. It now prints
`to run:` with the exact command, and states that nothing above ran.

A prompt string is data for an agent to receive, not a command for a human.
That distinction is now load-bearing in three places: the dry-run output, the
JSON field names, and the comment on `prompt_text()`.

Unrelated to the code: the operator's own pane is reported by `herdr agent
list` as an ordinary idle agent with nothing marking it as human, and Herdr
does not inject `HERDR_PANE_ID` into agent processes on this machine, so an
automatic self-identification is not available. `--exclude` is explicit for
that reason.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
