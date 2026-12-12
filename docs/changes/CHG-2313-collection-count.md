---
type: doc
status: done
area: project
tags: [template]
---

# CHG-2313-collection-count

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-18 |
| Last updated | 2026-10-18 |
| Owner | build agent |

## Context

feature-parity.md claimed the reference had 13 collection categories while C implements 12, marked unverified. The spec page was also internally inconsistent ("10 categories" then listing 12).

## Approach

Verified against balatrowiki.org/Collection: 12 categories (Jokers, Decks, Vouchers, Tarot, Planet, Spectral, Enhanced Cards, Seals, Editions, Booster Packs, Tags, Blinds). C implements exactly 12 — no drift. Corrected the reference count and the spec intro. Docs-only.

## Tasks

- feature-parity.md: reference count 13 -> 12, drop the "unverified" caveat
- collection spec: "10 categories" -> "12 categories"

## Verification

- [x] Balatro wiki Collection page confirms 12 categories
- [x] make check-docs green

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
