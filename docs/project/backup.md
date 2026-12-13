---
type: doc
status: done
area: project
tags: [backup, recovery, strategy]
priority: p1
---

# Backup Strategy

**Proposed** — never built: this repository has no backup tooling. Git history on the GitHub remote
is the backup, and nothing else is backed up by anything in this tree.

## What is actually backed up

| What | Where it lives | How it survives a lost machine |
|---|---|---|
| The source, docs and tests | The GitHub remote (`scotthawes/PSP-latro`) | `git clone` — every merged commit is on `github/main` |
| Unpushed work | A local worktree only | **Nothing** — it is lost with the disk. Push or it does not exist |
| The vault's local settings, OpenLore's analysis | The checkout on this machine | **Nothing** — neither is committed |

## Not here

This page used to carry inline listings for two backup scripts, a crontab entry to run them
nightly, and a GitHub Actions workflow to archive the repository as an artifact. None of those files
was ever written, and the CI the workflow assumed has been retired; the listings were removed
rather than left to read as instructions a contributor should follow.

If scheduled backups are wanted, they are a decision to take first: what to include, where the
archives land, and how long they are kept are all unanswered, and a script that quietly tars a
vault into a home directory is not a backup anyone has restored from.

## Restoring

```sh
git clone https://github.com/scotthawes/PSP-latro.git
```

A working checkout is also reproducible without cloning by hand: `scripts/bootstrap-worktree.sh`
builds one from this repository's own history.

## See Also

- [[docs/project/WORKFLOWS|Workflows]]
- [[docs/project/GIT_WORKFLOW|Git Workflow]]
- [[HOME|Back to Home]]
