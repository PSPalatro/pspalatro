---
type: change
status: archived
area: project
tags: [chg, bootstrap,worktree,base]
created: |
---

# CHG-1318-bootstrap-worktree-base

| Field | Value |
|-------|-------|
| Created | 2026-09-12 |
| Last updated | 2026-09-12 |
| Owner | build agent |

## Context

A worktree cut from the wrong ref starts silently behind, and nothing says so. Observed directly: this session's worktree tracked `origin/project-isolation/psp-self-contained` at 1930 commits while `github/main` was at 2456 — 526 commits behind, and 11 behind even its own upstream — and two parallel sessions built the same mcp-ppsspp work because of it.

`origin` here is not GitHub. It is a local bare backup mirror (`<local>/psp-latro-backup.git`) that drifts; the real remote is `github`. Three things kept the trap open:

1. `scripts/bootstrap-worktree.sh` Step 1 was built around `develop`: it printed "vs develop" from a local ref and fetched/merged `github/develop`. Neither `develop` nor `developer` exists on the remote any more, so that fetch could only fail.
2. `CONTRIBUTING.md` told contributors to "create a feature branch from `develop`".
3. No check anywhere reported that the chosen base had gone stale.

## Approach

- `scripts/bootstrap-worktree.sh` now resolves the integration line (`github/main`, falling back to `main`) into `BASE_REF`, prints ahead/behind against it, and uses it for the Step 1 fetch/merge and the Step 4 summary. A base-hygiene preflight warns when the current branch's upstream is `origin/*` (naming the mirror explicitly) and when `origin/main` is behind or has diverged from the resolved line.
- `CONTRIBUTING.md`: PR-workflow step 1 now says `github/main`; a new "Worktree base" section names both wrong bases and why they are wrong.
- Deliberately not changed: the `origin` remote itself. Refresh-on-schedule vs drop-the-mirror is an operator decision (the issue proposes both); the preflight now makes drift visible instead of silent.

## Tasks

- [x] Step 1 resolves and reports the integration line
- [x] preflight warns on an `origin/*` upstream and on mirror backlog/divergence
- [x] Step 1 fetch/merge retargeted off `github/develop`
- [x] Step 4 summary reports drift against the integration line
- [x] `CONTRIBUTING.md` workflow step + "Worktree base" section
- [x] verified on a synthetic stale-mirror repo (both paths) and a full run

## Verification

- `bash -n scripts/bootstrap-worktree.sh` → OK.
- Synthetic repo, upstream `origin/main`, mirror 1 commit behind: reports `vs github/main: 0 ahead, 0 behind`, then `⚠ upstream is origin/main — 'origin' is a local backup mirror, not the integration line` and `⚠ origin/main is 1 commits behind github/main — backup mirror only, never a base (#1318)`.
- Same repo with upstream `github/main`: the upstream warning is gone; the mirror-backlog warning still fires — correct, since the mirror really is behind.
- Full run in that repo: `script_exit=0`, summary `Status: 0 ahead, 0 behind github/main`.
- Non-interactive run: the failed `/dev/tty` redirect no longer leaks a bash error; it degrades to "merge skipped by user".

## Context sync

- [x] No — internal to scripts and the contributing guide; no architecture or ownership doc changes.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
