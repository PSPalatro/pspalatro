# Session recovery card — PR #1526 merge pending CI fleet recovery

## State at final update (2026-09-17 ~21:10Z) — investigation CLOSED, retries EXHAUSTED

Outage conclusively GitHub-side: green run 35271010568 (20:28Z) and failing runs
35272422062/35272957172 all tested the SAME commit (c7f88a98) with the same
workflow. Gate rerun attempts on #1526: attempts 1–4 (last at 21:10Z) all failed
with steps=0 in ~3s; logs 404 BlobNotFound on every failed job. NO FURTHER RERUNS —
the 4th attempt added no information. Status page says All Systems Operational
(checked 20:59Z) — only unrelated Copilot incident. #1528 has the closing
comment + support-escalation template. Nothing further to probe; next action
belongs to the fleet, not this session.

## State at pause (2026-09-17 ~20:50Z)

- Repo-wide runner outage from ~20:32Z: every Actions job fails with zero steps.
  Evidence: runs 35271403786 (gate only, twice), 35271898848, 35272422062 (all jobs),
  35272957172 (manual dispatch probe). Runs ≤20:28Z green. Another session filed
  #1527 with the same account-level diagnosis; our #1528 duplicates it — keep #1528
  as the tracking issue (has run IDs + recovery commands), close #1527 as a duplicate
  or let the owner merge the two.

## Where each thread stopped

1. PR #1526 (fixes #1525): all five required jobs PASS (twice: attempt 1 + --failed
   rerun of the gate). Only the merge gate failed, with zero steps. Branch
   issue/1525-cashout-fill-invariant = github/main + d69416f7 (suite) + f3a71491 (CHG).
   Diff: tests/unit/test_cashout_components.c, tests/unit/Makefile, CHG-1525 + INDEX.
   No production source.

2. #1501: part 1 landed pre-session (PR #1506 / 0c3249ae). in-progress label RELEASED.
   Part 2 residual pinned by #1525's suite. Needs a closing comment pointing at #1526
   after merge.

3. issue/1501-well-sizing branch: stale local branch (feb204e7 cherry-picked to
   1525 branch). Safe to delete after #1526 merges.

## Recovery sequence (single command each, in order)

1. Wait for a green run anywhere: `gh run list --limit 3`
2. `gh run rerun 35271403786 --failed`
3. On green: `gh pr merge 1526 --merge --match-head-commit f3a7149170066e2ac04c921417bff4c045b7b286`
4. `gh issue close 1525 --comment "Landed via PR #1526; verify-fix-sha per AGENTS.md"`
5. `bash scripts/verify-fix-sha.sh --issue 1525` — must pass before closing
6. Comment on #1501: part 2 residual resolved by #1525/#1526
7. Cleanup: `git worktree remove` only after navigating out; delete
   issue/1501-well-sizing (local), keep issue/1525-cashout-fill-invariant until
   GitHub auto-deletes on merge

## Local verification already done (do not redo)

- ./test_cashout_components PASS (2 declared fills)
- Mutation check: UI_HBOX→UI_LABEL on backdrop ⇒ exit 134 "DEAD FILL: backdrop (type 4)"
- make -C tests/unit run: 76/76 suites PASS (final confirmation running in bg
  sh_0b121da5c001RgRGd1uSYuPT3X at pause)
- check-test-targets: 77 suites, no dupes; clang-format --staged clean
