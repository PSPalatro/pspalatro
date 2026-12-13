# CHG-2003-dispatch-worktree-owner

## Context

#2003 records that the dispatcher reports success when a turn ends. This change
addresses the specific defect that produced two wrong answers on 2026-10-02,
both of which had to be caught by hand.

The fleet spans two checkouts of the same remote:

- `<local>/PSP-latro-1` — hosts agents `a`, `c`, `c2`, `d2`, `d3`, `e`, `g`, `a2`
- `<local>/projects/psp-latro` — hosts `h2`, `j2`

`scripts/dispatch.py` asked every git question of ONE assumed root. A branch that
lives in the other checkout was invisible to it, and `git rev-list --count
<absent-ref>..<branch>` exits 128 with empty stdout — indistinguishable, to a
naive parse, from "0 commits ahead". The dispatcher therefore reported agents
whose branches held real unmerged work as clean and free.

Two consequences observed:

1. **#2046 was dispatched after it had already been done and merged.** The issue
   list came from a cache taken before the merge; the dispatcher reported `done`.
2. Three branches holding landed-but-unmerged work were nearly deleted on the
   strength of that "clean" reading.

## Approach

New module `scripts/dispatch_worktree.py` resolves the facts the dispatcher was
guessing:

- `owning_repo(cwd)` — the checkout that contains a worktree, read from that
  worktree's own `--git-common-dir`, never from a configured root.
- `unmerged_count(cwd, ref)` — commits on the branch that `github/main` lacks.
  Returns **None** (UNKNOWN) when the repo or ref cannot answer, never 0.
- `in_flight(cwd)` — owning repo, branch, dirty file count, unmerged count, and
  an explicit `unknown` flag distinct from `in_flight`.

`scripts/dispatch.py` now skips an agent before zipping it to an issue when its
worktree is in flight, or when its state is unreadable. Both reasons are
reported with the branch name and owning repo, so the skip says which remedy
applies: land the work, or read the repo.

UNKNOWN is deliberately not treated as clean. That is the inversion this change
exists to remove.

## Testing

14 tests in `tests/unit/test_dispatch_worktree.py`, each against real git
worktrees in a temp origin (no mocking of git). Two are controls that pin the
failure mode rather than the happy path:

- `test_missing_ref_is_unknown_not_zero` — an absent ref must yield None.
- `test_missing_ref_would_be_zero_if_parsed_naively` — proves the naive parse
  really would return 0 while an unmerged commit exists, so the first test
  cannot be passing for the wrong reason.
- `test_unknown_is_not_in_flight_but_is_flagged` — an unreadable repo is
  distinguishable from a verified-empty one.

Mutation pass over the guards:

| mutation | result |
|---|---|
| unreadable repo returns 0 instead of UNKNOWN | caught |
| uncommitted files no longer count as in-flight | caught |
| `unknown` flag hardcoded False | caught |
| drop the `rev-parse --verify` guard | **survived** |

The surviving mutation is reported, not argued away: the `isdigit()` check on
`rev-list`'s stdout is what actually enforces UNKNOWN, and the preceding
`rev-parse --verify` is redundant defence-in-depth. Both are kept — the cost is
one subprocess call — and the control test's docstring now says which guard
carries the behaviour so the next reader does not assume the verify is load-
bearing.

Live check: `scripts/dispatch.py --exclude f` now reports `h2` and `d2` as
"has work in flight (1 unmerged commit)" with branch and owning repo, and
refuses to zip them to new issues. It also correctly reports `j2` UNKNOWN —
that worktree is in detached HEAD, so its branch cannot be read.

## Trade-offs

- **UNKNOWN is not dispatchable.** An agent whose repo cannot be read is
  skipped rather than offered. That is the intended bias: the cost of a wrong
  "clean" is overwriting unreviewed work.
- **Two subprocess calls per agent** (branch + rev-list) in the dry-run path.
  Negligible against a `gh issue list` network call, and only for idle agents.
- **`in_flight` is False when state is UNKNOWN**, with `unknown` True alongside.
  Callers must check both; a caller reading only `in_flight` would treat
  UNKNOWN as clean. The dispatcher checks both, and the test pins the
  distinction, but this is a sharp edge for future callers.
- Not addressed here: the stale-cache re-dispatch of an already-merged issue
  (#2046). That is a separate defect in the issue-list read, and the in-flight
  gate does not cover it.