---
type: doc
status: done
area: project
tags: [template]
---

# CHG-2392-lookup-seam-migration

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-17 |
| Last updated | 2026-10-17 |
| Owner | build agent |

## Context

ui_find_by_id ignored its root argument and searched a global hash, so identifiers leaked across live screens with no single owner for registration, lookup, or staleness.

## Approach

Per-screen ID tables owned by the router beside the root slots; builders publish, lookups resolve, destroys discard through the seam. Staged per scene/panel/layer batch on the credits/root-wave template; global hash deleted with the last screen. NULL-root search kept as a documented debug/test affordance.

## Tasks

- Scene batches lookups (#2393), panel lookups (#2394), layer lookups plus hash teardown (#2395)
- Review fixup: refresh logging, same-key growth fails, fixed-drops gate case, discard-on-NULL-set, stale comment corrected

## Verification

- [x] Router suite green per batch; full unit run green; PSP build green
- [x] Two-axis code review clean after fixup
- [ ] Local pre-merge-check green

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
