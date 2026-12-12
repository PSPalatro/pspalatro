---
type: change
status: archived
area: project
tags: [chg, automation,targets,main]
created: |
---

# CHG-021-automation-targets-main

| Field | Value |
|-------|-------|
| Created | 2026-09-10 |
| Last updated | 2026-09-10 |
| Owner | build agent |

## Context

The workflow scripts and the agent instructions named three branches, none of which is the line the project is built from:

| Touchpoint | It said | Reality |
|------------|---------|---------|
| `scripts/workflow/pre-work.sh:15` | `BASE_REF="${2:-developer}"` | every agent worktree was **cut from** `developer` |
| `scripts/workflow/post-fix.sh:~90` | `--base developer` | every agent PR was **aimed at** `developer` |
| `scripts/workflow/integrate.sh` | merges into `developer`, closes the PR *"Merged into developer via integration gate"* | merges landed on a line nothing is built from |
| `.opencode/opencode.json` (orchestrator + project-manager) | "Create branch from **develop**", "PR (base: **develop**)" | `develop` does not exist on the remote |
| `.maestro/playbooks/github-issue-to-pr.md` | worktree from `origin/master`, `--base master` | `master` does not exist; `origin` is a local backup mirror |
| `.maestro/cue.yaml:88` | "branch already merged to **master or develop**" | neither exists |
| `.opencode/skills/github-workflow/SKILL.md` (6 places) | `git checkout develop`, `git pull github develop`, `base="develop"`, `git rebase develop` | `develop` does not exist |

`GIT_WORKFLOW.md` on `main` is unambiguous — one integration branch, `main` — and mentions `developer` zero times. A session that followed its own mandatory instructions therefore could not land on `main`: the work went to `developer`, the shas cited on closing stayed unreachable from the line everything is built from, and #1322/#1323/#1338 were closed against exactly such commits (#1339 is the rule that says that closure is invalid).

`integrate.sh` also pushed to `origin`, which in this checkout is `<local>/psp-latro-backup.git` — a local mirror with no `developer` branch — so even the wrong-branch merge was pushed nowhere.

## Approach

Name the real line everywhere the automation names a branch, and make the one place that merges fail closed.

- `pre-work.sh`: default base `main` (still overridable as `$2`).
- `post-fix.sh`: `BASE_REF="${BASE_REF:-main}"`, used as the PR `--base`.
- `integrate.sh`: merges into `main`; resolves the remote by URL (falls back to `github`) instead of hardcoding `origin`; and **step 0 refuses any PR whose `baseRefName` is not `main`**, printing the `gh pr edit <N> --base main` fix. This is the pre-flight guard: the merge step is where the wrong base did its damage.
- Agent instructions (`opencode.json` ×3, playbook ×5, `cue.yaml`, `github-workflow` skill ×6): `develop`/`master` → `main`.
- `verify-fix-sha.sh` comment updated to describe one integration line.

Not changed: `AGENTS.md:119` still describes `developer` as an existing integration line. It is a protected agent-instruction file and the write was not approved, so it is left for its owner.

## Tasks

- [x] `pre-work.sh` base default → `main`
- [x] `post-fix.sh` PR base → `main` (via `BASE_REF`)
- [x] `integrate.sh`: merge target → `main`, remote resolved by URL, base guard added
- [x] `opencode.json`, `.maestro` playbook + cue, `github-workflow` skill → `main`
- [x] `verify-fix-sha.sh` comment
- [ ] `AGENTS.md:119` wording (needs the file's owner)
- [ ] Retire the remote `developer` branch once this lands

## Verification

- `bash -n` on all three scripts; `python3 -c "json.load(...)"` on `.opencode/opencode.json`.
- Remote resolution returns `github` in this checkout (the `origin` fallback is unreachable because `origin` does not match the URL pattern).
- Residual-name sweep: `grep -rnE '\b(develop|master)\b' scripts/workflow .maestro .opencode/opencode.json .opencode/skills/github-workflow` → none.
- The guard is exercised by a PR whose base is not `main` (fails with the retarget instruction) — see the issue.
- `make pre-merge-check` on this branch.

## Context sync

- `check-context.sh` clean (no doc references a retired path).
- `verify-fix-sha.sh` header now matches the one-integration-line model.

## Notes

Retiring `developer` is the follow-up this change unblocks: with the automation no longer targeting it, the branch can be deleted, and its commits are all reachable from `main` via the merge in #1349.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
