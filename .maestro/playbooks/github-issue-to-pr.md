# GitHub Issue → Fix → PR

Automation that reads open GitHub issues, selects one, implements the fix, and opens a PR to main.

## Instructions for the agent

Your job is to:

1. Run `gh issue list --limit 20 --json number,title,labels,state` to find unassigned/open issues
2. Pick the highest priority one (bugs first, then features, then chores)
3. Assign yourself: `gh issue edit <N> --add-assignee "@me"`
4. Read the issue: `gh issue view <N>`
5. Create a worktree branch from main: `git worktree add -b fix/issue-<N>-<slug> ../PSP-latro-worktrees/issue-<N> github/main`
6. Implement the fix
7. Build and test: `make clean && make -j$(nproc)` then `make -C tests/unit test`
8. Commit with message referencing the issue: `git add -A && git commit -m "fix: resolve #<N> — <short description>"`
9. Push: `git push github fix/issue-<N>-<slug>`
10. Create PR: `gh pr create --base main --fill --body "Closes #<N>"`
11. Report the PR URL

## Tasks

- [ ] Fetch and select an open issue
- [ ] Implement the fix in a worktree
- [ ] Build, test, commit, push
- [ ] Open PR to main
