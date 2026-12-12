---
type: doc
status: done
area: project
tags: [template]
---

# CHG-2380-root-wave-migration

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-16 |
| Last updated | 2026-10-16 |
| Owner | build agent |

## Context

Sixteen screen roots still live in file-scoped globals, leaking lifetime and lookup semantics across builders. One screen (credits) already proved the router slot seam; the rest is mechanical migration.

## Approach

Three batched migrations (scene, panel, layer) on the credits template: table row to slot, builder through ui_screen_root/set_root, legacy global deleted same change, router suite extended per screen. Overlay-backed screens explicitly out. Behavior and goldens unchanged.

## Tasks

- Scene batch: menu, blinds, run, shop, endgame (#2381)
- Panel batch: options, settings, run_setup, high_scores, challenges, stats (#2382)
- Layer batch: pause, run_info, booster, cashout, scoring (#2383)

## Verification

- [x] Router suite green per batch; full unit run green
- [x] clang-format clean; behavior/goldens unchanged
- [ ] Local pre-merge-check green

## Context sync

<!-- If this change alters file ownership, key paths, or architecture docs,
     update the relevant context files and check the boxes below. -->

- [ ] No — change is internal, no context update needed
- [x] Yes — updated:
  - [ ] `docs/project/CONTEXT.md` (if key files or constraints changed)
  - [ ] `docs/project/REFERENCES.md` (if skills or docs added/removed)
  - [ ] `docs/project/WORKFLOWS.md` (if build/test/deploy commands changed)
  - [ ] `docs/ARCHITECTURE.md` (if layer structure changed)
  - [x] Ran `bash scripts/check-context.sh` — passed

## Notes

<!-- Anything else worth recording: gotchas, alternatives considered, follow-ups. -->

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
