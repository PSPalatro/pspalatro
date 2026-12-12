---
type: doc
status: done
area: project
tags: [template]
---

# CHG-2174-dispatch-merge-aware

| Field | Value |
|-------|-------|
| Created | 2026-10-06 |
| Last updated | 2026-10-07 |
| Owner | build agent |

## Context

`scripts/dispatch.py` excludes an agent from new work when its checked-out
branch has commits not on `github/main`. It never asks whether a PR already
delivered those commits. An agent whose work has been merged is therefore
excluded from all new work, permanently, and the fleet reads as idle while a
real queue sits undispatched.

Measured 2026-10-05: 9 of 10 agents idle, 13 issues free, and `dispatch.py`
reporting `no dispatch proposed`. Three agents were blocked by work already
merged (c3 via PR #2091, h2 and j2 similarly).

This is the agent-side counterpart to #2092 (which added `already_landed()` on
the issue side). The general shape: **a merge does not retire anything the
tooling keys off.**

## Approach

Add `delivered_by_mainline()` to `dispatch_worktree.py`, and consult it from
`propose()`'s in-flight gate.

A squash-merge does NOT make the branch's commits reachable from the line — it
mints new ones — so the branch keeps reporting commits `github/main` lacks
forever. The question `propose()` now asks is **"did a merged PR deliver THIS
branch"**, and the test that the delivery actually landed is
`merge-base --is-ancestor <PR mergeCommit> github/main`.

### Why NOT patch-id (the mechanism the issue prescribed)

The issue asks for patch-id matching, the way `verify-fix-sha.sh` matches a
cited sha. Measured against the two instances the issue itself cites, it
answers **wrong on both**, and so does every local content comparison tried:

| test | #2109 (PR #2145, squash) | #2121 (PR #2137, squash) |
|---|---|---|
| per-commit patch-id in branch commits | NO MATCH | NO MATCH |
| combined branch diff patch-id | NO MATCH | NO MATCH |
| branch blob == main blob, per file | 4/6 files | 1/3 files |
| branch blob anywhere in main's history | 4/6 files | 1/3 files |

Both branches **were** delivered (`--is-ancestor` confirms merge commits
`38a6c811` and `bb295b46` are on `github/main`), yet no content identity
matches:

- **`docs/STATUS.md` is GENERATED.** `make status` rewrites the build number
  (`v3339` → `v3344`) and issue counts, so the branch blob and the merged blob
  differ *by construction*. #2121's two diffs are the same patch in 360 vs 362
  lines, differing only in generated figures.
- **Squashing destroys per-commit identity.** #2109's 2 commits became 1.
- **The branches are stale.** `INDEX.md` and `tests/unit/Makefile` are touched
  by nearly every commit, so the branch's exact intermediate blob is nowhere in
  main's history — even though main carries the same content plus later edits
  (`grep 2109` matches on both sides; the `BLD` target is on both).

Also rejected, with measurements: `CHG-<issue>-*.md`-on-main frees
`rescue/2109-blinds-draw-real-path-wip`, which holds 5 files of content main
never received (false positive). `git merge-tree` conflicts on every stale
branch, so it distinguishes nothing.

A merged PR is authoritative and survives all of those: a squash, a rebase and
a fast-forward each produce a MERGED PR whose merge commit is an ancestor of
the line. Patch-id is dead weight here, and its `_patch_index` made the
dispatcher rebuild a 500-commit index per agent.

### Fails closed

An unreadable repo, a detached HEAD, an absent `github/main`, a `gh` failure
and unparseable JSON all return `(False, why)`. The guard's job is to keep
unfinished work from being dispatched over, and a tree nobody could read is
not free capacity. `why` names which failure it was, and the reason string in
`propose()` carries it, so the report distinguishes "gate failed" from "gate
worked and held this agent".

Uncommitted changes still block even when every commit is delivered — they exist
nowhere else.

## Tasks

- [x] Add `_cmd()` to `dispatch_worktree.py` (`gh` is not `git`; routing it
      through `_git()` produced a gate that failed closed forever — a fix that
      could never fire)
- [x] Add `merged_prs_for()` — merged PRs whose head branch is exactly this one
- [x] Add `delivered_by_mainline()`
- [x] Wire it into `propose()`'s in-flight check, keeping the dirty-tree block
- [x] 11 unit tests in `check_dispatch_worktree.py` for `delivered_by_mainline`
- [x] End-to-end control `dispatch_merged_branch_control.py`: the dispatcher
      actually uses the answer, both directions
- [x] Mutation-verified: reverting the gate in `dispatch.py` fails the control

## Verification

**28 tests in `check_dispatch_worktree.py`** (11 new for `delivered_by_mainline`),
all passing:

| test | asserts |
|---|---|
| `test_merged_pr_frees_the_agent` | merged PR whose merge commit is ON the line → delivered |
| `test_genuinely_unmerged_branch_is_still_held` | **no regression** — same tree, nothing delivered → held |
| `test_query_is_restricted_to_merged_prs` | `--state merged` and exact `--head` are passed; an OPEN PR cannot free an agent |
| `test_merged_pr_not_on_the_line_does_not_free_the_agent` | PR landed elsewhere / reverted → held |
| `test_gh_failure_fails_closed_and_says_why` | `gh` rc≠0 → held, reason names the failure |
| `test_unreadable_json_fails_closed` | non-JSON body (a rate-limit page) → held |
| `test_unreadable_repo_fails_closed` | no repo → held |
| `test_detached_head_fails_closed` | detached HEAD → held |
| `test_missing_integration_ref_fails_closed` | absent line → held, not "0 ahead" |
| `test_clean_branch_is_delivered_without_consulting_gh` | nothing to deliver → delivered, and `gh` is never called |
| `test_pr_without_merge_commit_does_not_free_the_agent` | null `mergeCommit` (rebase-and-drop) → held |

**`dispatch_merged_branch_control.py`** — the end-to-end control. Two idle
agents, both in real worktrees, both holding unmerged commits; one delivered,
one not:

```
PROPOSED=[3001]
PAIRED=[('merged-agent', 3001)]
UNASSIGNED: agent busy-agent has work in flight (1 unmerged commit(s), 0 uncommitted) on b/held in /repo -- review or land it first [control: no merged PR]
RESULT=PASS
```

`gh` is STUBBED in the unit suite (these are unit tests; a live query would make
the suite depend on the network and on real PR state), so the live query was
exercised separately against the two worktrees the issue names, with live `gh`:

| agent | branch | unmerged | before | after |
|---|---|---|---|---|
| h2 | `test/2109-blinds-draw-real-path` | 2 | held | **delivered** — PR #2145 merged it, merge commit `38a6c81185` is on `github/main` |
| j2 | `fix/2121-status-harness-stale` | 1 | held | **delivered** — PR #2137 merged it, merge commit `bb295b4635` is on `github/main` |

Both are the instances from the issue, and both are now dispatchable.

All existing dispatch controls pass:
- `dispatch_already_landed_control.py` — 16/16
- `dispatch_open_pr_control.py` — OK
- `dispatch_double_dispatch_control.py` — OK
- `dispatch_settle_control.py` — 8/8
- `dispatch_refusal_control.py` — 14/14
- `dispatch_nested_cwd_control.py` — 21/21
- `dispatch_conflict_dirs_control.py` — OK
- `check_dispatch_controls_hermetic.py` — OK
- `check_dispatch_leases.py` — 23/23
- `dispatch_is_nested_cwd_control.py` — 9/9

## Notes

- The `dispatch_issue_dirs_control.py` failure is pre-existing and unrelated
  to this change.
- `delivered_by_mainline()` costs one `gh pr list` per agent with commits ahead,
  and none at all for a clean tree — the `ahead == 0` early return keeps the
  common path free of a network call.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]