---
type: doc
status: done
area: project
tags: [chg, tests]
---

# CHG-2203-disc-slug-tail-from-name

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-10 |
| Last updated | 2026-10-10 |
| Owner | build agent |

## Context

`make pre-merge-check` fails step 0e:

```
FAIL branches sharing a DISC_ID (parallel worktrees would collide): PSPALATRO-rescue211-wip
```

It reads as a stale worktree registration — no worktree here is named for it. It is
not: it is a live collision between three remote branches.

`_DISC_SLUG` (Makefile) keeps the **first 9 alphanumerics** and appends the first 6
of the **last token**. For `rescue/2112-nested-worktree-check-wip`:

| step | value |
|---|---|
| stripped + lower | `rescue2112nestedworktreecheckwip` |
| first 9 | `rescue211` — the digit that distinguishes 2112/2113/2114 is past it |
| last token | `wip` (shared by all three) |
| slug | `rescue211-wip` |

So `rescue/2112-…`, `rescue/2113-…` and `rescue/2114-…` all resolve to
`PSPALATRO-rescue211-wip` — three branches, one `ms0:/PSP/SAVEDATA/` directory, which
is precisely the #1316 hazard. This is the **second** leak of the truncation domain:
the first (#1302, `hermes/hermes-<hex>`) was fixed by adding the trailing token, and
that fix was itself lossy.

## Approach

Take the tail from the **stripped name** instead of from the last token:
`substr(n,1,9)-substr(n,length(n)-5,6)`.

A first-9-plus-last-token split cannot separate these branches because the
information that differs lives in the *middle* of the name. The last 6 alphanumerics
of the stripped name differ wherever the name does, so the slug is injective over the
branch set rather than over the token-shaped subset.

Rejected: widening the prefix cap alone. That fixes `rescue/211X` but *re-breaks*
#1302, because `hermes/<dispatch>` and `hermes/<dispatch>` differ only in
their tails.

Measured over every remote branch (168, after `sort -u` collapses the `github/` and
`origin/` copies):

| rule | distinct IDs | collisions |
|---|---|---|
| old | 165 | 1 (`rescue211-wip`) |
| new | 166 | **0** |

**Migration, stated plainly:** every non-shared branch's SAVEDATA directory is
renamed (`hermesher-0982fb` → `hermesher-82fb66`). Shared lines are special-cased to
the bare `PSPALATRO` and are unaffected, so the blast radius is dev worktrees with
in-progress saves. The alternative — a rule that special-cases the known collisions —
is non-monotonic: a later branch would have to change an earlier branch's ID to stay
distinct.

The derivation exists in **three** places (Makefile `_DISC_SLUG`, the check script's
`slug_of`, and the parity script's `slug`). All three changed in the same commit;
`check_disc_slug_parity.sh` is the gate that proves they agree, and it passes.

## Tasks

- [x] Reproduce the collision and confirm it is live branches, not a stale worktree
- [x] Measure both rules over the whole branch set
- [x] Change the derivation in all three copies in one commit
- [x] Update the 7 pinned `expect` values and the two wiring pins
- [ ] `make pre-merge-check` step 0c still fails on 129 unmerged branches — that is
      #2095 and is not touched here

## Verification

- [x] Build passes (`make clean && make`)
- [x] Tests pass (`make test`)
- [x] `scripts/check-disc-id-isolation.sh` — "DISC_ID isolation holds"
- [x] `scripts/check_disc_slug_parity.sh` — 468 branches, 0 mismatches

Verified: the check now passes; before this change it failed on the same branch set.

## Context sync

<!-- If this change alters file ownership, key paths, or architecture docs,
     update the relevant context files and check the boxes below. -->

- [ ] No — change is internal, no context update needed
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
