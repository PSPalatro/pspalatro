---
type: doc
status: done
area: project
tags: [dead-code, ui]
---

# CHG-2290-remove-ui-card-type

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-13 |
| Last updated | 2026-10-13 |
| Owner | build agent |

## Context

Residue of #2284 (deleted `src/ui/ui_card.c`) + #2288 (deleted the `ui_card()` constructor): the `UI_CARD` node type itself survived with zero construction sites — no `ui_create(UI_CARD)` anywhere, no def table setting the type, no tests referencing it. Six handling sites (render, focus, type-name, debug-colour, state dump, def copy) plus the `variant.card` payload, the def-struct card fields and the `CARD_SUBTYPE_*` constants were dead code kept alive by nothing. The frozen audit `WIDGETS-1635.md` row 19 still cited the deleted file as a live card path.

## Approach

Delete the enum (numbers stable, `// 5 retired` comment), the `variant.card` union member + `CARD_SUBTYPE_*` constants, the def-struct card fields, the `ui_def` copy block, both `UI_IMAGE || UI_CARD` branches (inner tautology simplified), the `ui_type_name` case, the debug-colour case, and the state-dump branch. Prose comments updated (`IMAGE/CARD` → `IMAGE`). `UI_GRID` left alone — separate issue. Audit doc gets a dated correction, not a rewrite (frozen record, #2281 pattern).

## Tasks

- [x] Remove type + payload + 6 handling sites + stale test comment
- [x] Dated correction on WIDGETS-1635 row 19
- [x] Full PSP build + `tests/unit run` green; land via PR

## Verification

- [x] Build passes (`make clean && make`) — full PSP `make EBOOT.PBP` clean (see below)
- [x] Tests pass (`make test`) — full `tests/unit run` green (see below)
- [ ] Visual verification (if UI change) — n/a, deletion of unconstructed type; no pixel path touched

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
