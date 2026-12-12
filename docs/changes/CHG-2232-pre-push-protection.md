---
type: doc
status: done
area: project
tags: [tooling, git, hooks]
---

# CHG-2232-pre-push-protection

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-12 |
| Last updated | 2026-10-12 |
| Owner | build agent |

## Context

Nothing stops a force-push to `main` (or `master`/`production`) or a deletion of those refs from leaving this machine. The global agent config ships `keep/pre-push` for exactly this, but `core.hooksPath` is `.githooks` in this checkout, which shadows `.git/hooks` entirely — a file installed there never executes. CI is refused account-wide (#1532), so there is no server-side backstop either. Rewriting the integration line is unrecoverable in a way no corpus row is.

## Approach

Enforce the rule where the hook actually runs: a protected-refs guard inside `scripts/pre-push-checks.sh`, following the lane's own membership rule (pure git plumbing — `merge-base` on shas git already handed over; milliseconds, no toolchain, no `make`, so `check_hook_fast_lane.sh` stays green).

- Refuse: force-push to and deletion of `main`/`master`/`production` (local sha all zeros = deletion; `merge-base --is-ancestor` exit 1 = non-fast-forward).
- Allow: fast-forward pushes of main, and all feature-branch flows including `--force-with-lease` — only the integration line is guarded.
- Fail-open with a loud warning when merge-base errors (exit ≠ 0/1, e.g. unreadable objects): a hook that blocks on infra failure trains `--no-verify`.
- The lane-wide `PSP_LATRO_SKIP_PRE_PUSH=1` escape still applies; there is deliberately no per-ref skip for rewriting main.

## Tasks

- [x] Protected-refs guard in `scripts/pre-push-checks.sh` (before the lane checks run, so refusal is fast and clear)
- [x] Cases 4b (force-push refused, remote untouched) and 4c (deletion refused, ref survives) in `tests/unit/check_pre_push_hook.sh`
- [x] Housekeeping in global config: fixed stale install path in `keep/pre-push` header (`hooks/` → `keep/`) plus a note that `core.hooksPath` checkouts must fold the rule into the running hook instead

## Verification

- [x] Build passes (`make clean && make`) — n/a, no buildable code touched (shell only)
- [x] Tests pass (`make test`) — `check_pre_push_hook.sh` 20/20, `check_hook_fast_lane.sh` green, shellcheck clean on both files, `bash -n` clean
- [ ] Visual verification (if UI change) — n/a, no UI touched

## Context sync

<!-- If this change alters file ownership, key paths, or architecture docs,
     update the relevant context files and check the boxes below. -->

- [x] No — change is internal, no context update needed
- [ ] Yes — updated:
  - [ ] `docs/project/CONTEXT.md` (if key files or constraints changed)
  - [ ] `docs/project/REFERENCES.md` (if skills or docs added/removed)
  - [ ] `docs/project/WORKFLOWS.md` (if build/test/deploy commands changed)
  - [ ] `docs/ARCHITECTURE.md` (if layer structure changed)
  - [ ] Ran `bash scripts/check-context.sh` — passed

## Notes

<!-- Anything else worth recording: gotchas, alternatives considered, follow-ups. -->

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
