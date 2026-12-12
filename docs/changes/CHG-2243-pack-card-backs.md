---
type: doc
status: done
area: project
tags: [ui, pack, render]
---

# CHG-2243-pack-card-backs

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-13 |
| Last updated | 2026-10-13 |
| Owner | build agent |

## Context

Opening a pack showed unrevealed items with no card back — transparent. The `!revealed` branch in `ui_update_booster_open()` sampled UV(0,0) of TEX_8BIT_DECK_LOW intending a "generic card back", but that sheet holds faces only: its corner is transparent background (measured 334/6745 opaque on the repo's own art). This is NOT the #2247 silent-id seam — the card path does no `ui_find_by_id`; the UV was simply wrong.

## Approach

Point unrevealed items at the selected deck's back from Enhancers.png via `g_deck_tex_coords` — the fourth instance of the established pattern (`game_draw_deck()`, `shop_draw_card_back()`, the atlas facing path). The Enhancers deck cells measure 6397/6745 opaque. Extended the existing BOOST suite (`test_booster_open.c`, no new wiring): after one update tick (guard-asserted still unrevealed) all 3 slots must carry the Enhancers handle + deck UVs; reverted code aborts on the assertion (exit 134, verified).

## Tasks

- [x] Fix the unrevealed-item UV in `src/screen/booster.c`
- [x] Extend `test_booster_open.c` with the unrevealed-back assertions
- [x] Prove the test bites (revert → SIGABRT) and passes with the fix
- [x] Full `tests/unit run` green; land via PR

## Verification

- [x] Build passes (`make clean && make`) — BOOST suite links clean (only pre-existing warnings in untouched files); full PSP build below
- [x] Tests pass (`make test`) — extended suite green; revert aborts exit 134; full `tests/unit run` green (see below)
- [ ] Visual verification (if UI change) — no PPSSPP runtime (Balatro.exe) on this machine; verified by pixel measurement (transparent corner vs opaque back cell) + host suite instead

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
