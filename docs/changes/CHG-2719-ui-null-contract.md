---
type: doc
status: done
area: project
tags: [ui, ub]
---

# CHG-2719-ui-null-contract

| Field | Value |
|-------|-------|
| Created | 2026-12-09 |
| Last updated | 2026-12-09 |
| Owner | build agent |

## Context

`ui_pool.c` states the #1252 contract: pool exhaustion returns NULL and builders propagate it. The
`ui_common.c` subpage helper family did not — it dereferenced each allocation — and several screen
roots did the same (30 `-Wnull-dereference` warnings in `ui_common.c` alone, plus the overlay,
blind-select and in-game roots).

Separately (#2720), `game_draw_joker()` computed `q_type = undiscovered ? ITEM_TYPE_JOKER : 0`,
but `ITEM_TYPE_JOKER` is 0 and 0 is `game_draw_item_sprite()`'s "no overdraw" sentinel, so the
ternary was always 0 (identical branches).

## Approach

- All six helpers now return NULL on a failed allocation, destroying a partial subtree where one
  exists (`ui_create_subpage_root`, `ui_create_subpage_panel`, `ui_create_subpage_title`,
  `ui_create_subpage_action_button`, `ui_create_subpage_action_button_color`,
  `ui_create_subpage_label`, `ui_create_subpage_spacer`). The back button was already safe (#2700).
- The compiler-flagged callers are guarded: the overlay builder, the blind-select SKIP button and
  root, the in-game root, the shop root, and the stats list/grid image. Guards return (or skip the
  image for that cell) rather than dereferencing.
- #2720: the dead joker ternary is removed. Unknown jokers show real art in shops/boosters; the
  collection owns the `?`.

## Tasks

- Hardened the helper family and guarded the flagged call sites.
- Removed the dead overdraw marker in `game_draw_joker()`.

## Verification

- [x] `-Wnull-dereference` over the unity TU: **0** (was 69; 30 in `ui_common.c`)
- [x] `-Wduplicated-branches`: only the benign spectral `? 1 : 1` remains (`all three spectral
      cards destroy one card`)
- [x] Build — `make edit-gate`: ok (18 suites, 60 s)
- [ ] `make landing-gate` — could-not-audit in this checkout: no bootable runtime

## Context sync

- [x] No — change is internal, no context update needed
- [ ] Yes — updated:

## Notes

Closes #2719 and #2720. The spectral `? 1 : 1` is left as-is: redundant, but the value is correct
for Familiar, Grim and Incantation.
