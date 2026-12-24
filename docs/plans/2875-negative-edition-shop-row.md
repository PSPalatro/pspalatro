---
type: doc
status: done
area: project
tags: [ui, shop, edition, visual]
---

# Plan: #2875 — Ectoplasm's Negative joker visibly changes on screen

**Current** — implemented and extended across the shop and in-run direct draws.
**Issue:** [#2875](https://github.com/scotthawes/PSP-latro/issues/2875)

## Fault

Ectoplasm sets `edition = CARD_EDITION_NEGATIVE` on an owned joker, and the state
half is already pinned by #2878. The missing half was visual: the shop owned row
and the in-run tray are direct draws (`src/screen/shop.c`,
`src/screen/ingame.c`) that painted only the base tile + stickers and never
called `game_draw_joker()`. They therefore had no edition rendering — neither
Negative's GE logic-op inversion nor the Foil/Holographic/Polychrome overlay.

## Fix

- Shared edition helpers in `src/card_render.c` / `src/card_render.h`:
  - `card_draw_edition_begin/end(edition)` — GE logic-op inversion bracket for
    Negative (`GU_COLOR_LOGIC_OP` + `GU_COPY_INVERTED` + alpha test), no-op on
    host / other editions;
  - `card_draw_edition_overlay(draw, edition, x, y, w, h, angle)` — the
    Foil/Holo/Poly overlay from `TEX_ENHANCERS` with sheen alpha; Base/Negative
    draw none.
- `game_draw_joker()` uses the helpers instead of local copies.
- Direct draws updated: shop owned/flying jokers and consumables in
  `src/screen/shop.c`, and in-run owned jokers/consumables in
  `src/screen/ingame.c`.
- Host tests cover the real helper (`test_draw_gameplay`) and the shop and
  in-run direct draws (`test_draw_shop`, `test_ingame_screen`), with weak stubs
  for suites that do not link `card_render.c`.

## Verification approach

- `make -C tests/unit test_draw_gameplay test_draw_shop test_ingame_screen test_card_batch test_booster_open test_shop_screen test_shop_builder test_shop_focus test_events_actions test_game_shop`
- `make edit-gate` against `origin/main`
- `make -j8 EBOOT.PBP PSP_BASE=psCARD/PSPalatroD1 DISC_ID=PSPA66366`
- Docs/context/CHG checks; goldens skipped per session direction (#2585 frozen).

## Record

- Change record: `docs/changes/CHG-2875-negative-edition-shop-row.md`.
- Renderer docs: `docs/card_rendering.md`.
