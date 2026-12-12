# CHG-1782-booster-render-slot

| Field | Value |
|-------|-------|
| Created | 2026-09-22 |
| Last updated | 2026-09-22 |
| Owner | build agent |

## Context

The booster screen was the only major screen with no render-test slot (9 unassigned) and no golden — invisible to the visual pipeline. Step 1 of #1782: give it a slot and a before-state anchor.

## Change

- `src/main.c`: `RENDER_TEST_SCREEN == 9` warp — enter shop, settle the slide-out transition (#1676 deferral would otherwise leave the shop unstocked), force a deterministic standard/normal pack into slot 0, `game_buy_booster()`, pump the open event to `BOOSTER_NO_HAND`, drain the rest (emplace/dissolve), focus middle item, pin faces (3/6/10, base edition).
- `Makefile`: `booster:9` in `GOLDEN_ALL_SCREENS`.
- New `booster_frame_120.raw/.png` + golden.json entry.

## Verification

- Host probe of the warp: `NO_HAND`, `total_items=3`, all available, all CARD, tree slots visible after 130 updates.
- `golden-test booster:9`: match true, 0px (deterministic across boots).
- Known gap filed as #1805: the frame shows the focused slot + peeks — neighbours don't fully render despite perfect state. The anchor pins reality; the redesign must not build on the missing slots.
