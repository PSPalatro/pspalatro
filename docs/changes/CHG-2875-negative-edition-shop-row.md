---
type: doc
status: done
area: project
tags: [ui, shop, edition, visual]
---

# CHG-2875-negative-edition-shop-row

Issue: https://github.com/scotthawes/PSP-latro/issues/2875
Plan: `docs/plans/2875-negative-edition-shop-row.md`

| Field | Value |
|-------|-------|
| Created | 2026-12-23 |
| Last updated | 2026-12-24 |
| Owner | build agent |

## Context

Using Ectoplasm from a spectral pack applies `CARD_EDITION_NEGATIVE` to an owned
joker, but the joker did not visibly change on screen. The first landing
(#2968) fixed the shop's direct-drawn owned-joker row. The in-run owned row
(`src/screen/ingame.c`) and the direct-drawn consumable rows had the same gap:
they draw their base tile with `game_item_tile()` rather than calling
`game_draw_joker()`, so they painted no edition at all — neither Negative's GE
logic-op inversion nor the Foil/Holographic/Polychrome `TEX_ENHANCERS` overlay.

`game_draw_joker()` itself was the only path carrying that edition logic, which
is why the edition rendering needed one shared home rather than a second copy.

## Approach

- Generalise the edition helpers in `src/card_render.c` / `src/card_render.h`:
  - `card_draw_edition_begin(int)` / `card_draw_edition_end(int)` bracket the
    base sprite with `GU_COLOR_LOGIC_OP` + `GU_COPY_INVERTED` + alpha test for
    Negative (no-op on the host, and for non-Negative editions). `end` flushes
    pending quads while logic op is still armed.
  - `card_draw_edition_overlay(draw, edition, x, y, w, h, angle)` draws the
    Foil/Holo/Poly overlay from `TEX_ENHANCERS` with the shared sheen alpha and
    skips Base/Negative.
- Route `game_draw_joker()` through those helpers (replacing the duplicated
  joker-specific helpers).
- Call the helpers around the direct owned-card draws:
  - `src/screen/shop.c`: owned jokers, flying bought joker, owned consumables,
    flying bought consumable.
  - `src/screen/ingame.c`: in-run owned jokers and consumables.
- Keep weak stubs for host shop/ingame suites that do not link `card_render.c`,
  and add assertions:
  - `test_draw_gameplay`: real helper binds the Foil UV/size and skips
    Base/Negative; begin/end callable for Negative.
  - `test_draw_shop`: owned Negative/Foil jokers route through the helpers.
  - `test_ingame_screen`: in-run Negative/Foil jokers route through the helpers.

## Tasks

- [x] General shared edition helpers in `card_render.c` and use them in
  `game_draw_joker()`.
- [x] Route shop and in-run direct owned joker/consumable draws through them.
- [x] Add host regressions for the helper and both direct draw surfaces.
- [x] Update the existing #2875 plan/record and card-rendering docs.

## Verification

- [x] Focused host suites pass: `test_draw_gameplay`, `test_draw_shop`,
  `test_ingame_screen`, `test_card_batch`, `test_booster_open`,
  `test_shop_screen`, `test_shop_builder`, `test_shop_focus`,
  `test_events_actions`, `test_game_shop`.
- [x] `make edit-gate` against `origin/main`: 10 diff-linked suites passed in
  21s of a 600s budget.
- [x] PSP build: `make -j8 EBOOT.PBP PSP_BASE=psCARD/PSPalatroD1 DISC_ID=PSPA66366`
  rc=0.
- [x] Docs checks: `check-doc-index.py`, `check-docs-portable.py`,
  `doc-status.py --check`, `check-context.sh`, `check-chg-record.sh`.
- [x] Goldens skipped per session direction (#2585 frozen baseline).

## Context sync

- [x] No — localised edition rendering; `docs/card_rendering.md` updated for
  the shared rule. Ran `bash scripts/check-context.sh` — passed.

## Notes

The existing Ectoplasm state test (#2878) still pins edition/negative_count/hand
size; this closes the missing-pixels half in the shop and in-run rows. The
Negative logic op is the same one the tray already used, now shared once for all
direct draws.

## See Also

- [[docs/plans/2875-negative-edition-shop-row|Plan: 2875]]
- [[docs/card_rendering|Card Rendering Pipeline]]
- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
