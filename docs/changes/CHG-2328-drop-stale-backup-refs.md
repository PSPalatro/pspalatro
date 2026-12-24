---
type: doc
status: done
area: project
tags: [chg, mainline, bootstrap, docs]
---

# CHG-2328-drop-stale-backup-refs

| Field | Value |
|-------|-------|
| Created | 2026-10-18 |
| Last updated | 2026-10-18 |
| Owner | build agent |

## Context

The canonical working tree moved to `<local>/PSP-latro-clean` and the local bare
backup mirror `<local>/psp-latro-backup.git` was deleted as part of the repo cleanup
tracked by #2328. Both `origin` and `github` in the surviving checkouts now point at
`github.com/scotthawes/PSP-latro`, so a difference between `origin/main` and `github/main`
is fetch freshness, not two lines.

Several places still described the deleted mirror as a live, separate line:

- `CONTRIBUTING.md`, `docs/project/GIT_WORKFLOW.md` and `scripts/workflow/integrate.sh`
  called `origin` "a local backup mirror" and told readers not to base on `origin/*` —
  advice aimed at a remote that no longer exists.
- `docs/project/collaboration.md` and `docs/project/guide.md` pointed the Obsidian vault
  and the OpenLore analysis at `<local>/projects/psp-latro`, a checkout that was
  removed.
- `scripts/bootstrap-worktree.sh`'s base-hygiene preflight identified the stale-base
  hazard (#1318) *by the remote's name*: it warned whenever `origin/main` fell behind or
  diverged from `github/main`. With the mirror gone, that warning fires on a
  non-difference and tells users to re-base over nothing.
- `docs/project/GIT_WORKFLOW.md`'s divergence table described two checkouts that no longer
  exist, with no date, reading as current fact.

The local tickets that drove this (11–14 for the prose and paths, 15 for the runtime guard,
17 for sharing the predicate) are sub-tasks of #2328. The bare `#11`–`#17` first written in
the commit subjects resolved to unrelated merged PRs in this repo, so they were reworded to
cite #2328.

## Approach

Re-express the doctrine rather than delete it, and judge a ref by *what it is* — its URL
and its position relative to the integration tip — not by the remote's name:

- `refs/remotes/<r>/main` on a remote whose URL is the canonical repository names the
  integration line itself, merely fetched less recently: silent, however far behind.
- `refs/heads/main`, or a `main` on a remote with any other URL, is a line of its own: warn
  unless it already contains the integration tip, naming the backlog when behind and both
  counts when diverged.
- An absent ref is still not a stale one (#1559); the integration ref is never judged
  against itself.

The canonical-fetch predicate is one rule with two callers (`scripts/check-mainline-checkout.sh`
and the `bootstrap-worktree.sh` preflight), so it lives once in `scripts/lib/mainline.sh`
(`mainline_canonical_repo`, `mainline_remote_is_canonical`,
`mainline_ref_is_canonical_fetch`). Only the predicate is shared; the loops legitimately
differ (the checker judges one line and returns exit codes 0/1/3/4; the guard iterates every
`*/main` ref and warns per ref).

## Tasks

- Remove the deleted-mirror prose from `CONTRIBUTING.md`, `docs/project/GIT_WORKFLOW.md` and
  the `scripts/workflow/integrate.sh` comment.
- Date the `GIT_WORKFLOW.md` divergence table as a 2026-09-19 snapshot, not current fact.
- Repoint the Obsidian vault and OpenLore paths at `<local>/PSP-latro-clean`.
- Re-express the `bootstrap-worktree.sh` base-hygiene preflight to judge a `main` ref by URL
  and position.
- Move the canonical-fetch predicate into `scripts/lib/mainline.sh` and call it from both the
  checker and the guard.
- Add `tests/unit/check_mainline_doctrine.sh` pinning the sharing and wire
  `check-mainline-doctrine` into `tests/unit/Makefile`.

## Verification

- [x] `bash tests/unit/check_mainline_checkout.sh` — passes
- [x] `bash tests/unit/check_mainline_doctrine.sh` — passes
- [x] `make -C tests/unit check-test-targets` — passes
- [x] `make check-docs` — passes
- [ ] Visual verification (not applicable — no UI change)

## Context sync

- [x] Yes — updated:
  - [ ] `docs/project/CONTEXT.md` (if key files or constraints changed)
  - [ ] `docs/project/REFERENCES.md` (if skills or docs added/removed)
  - [ ] `docs/project/WORKFLOWS.md` (if build/test/deploy commands changed)
  - [ ] `docs/ARCHITECTURE.md` (if layer structure changed)
  - [ ] Ran `bash scripts/check-context.sh` — passed

## Notes

The four commits were rebased onto `github/main` after #2315 (per-worktree `--worktrees`
warning) and #2355 landed; conflicts in `scripts/check-mainline-checkout.sh` and
`tests/unit/Makefile` were resolved by keeping main's `--worktrees` mode and adding the
shared-predicate call and the new test target. No commit was superseded.

The `docs/issue-tracker.md` change restores a `gh version` provenance line; the stray
unterminated ` `` ` fence at the end of that file predates this branch and is left alone.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
