# CHG-1832-sidebar-visible-on-pack-open

## Sidebar visible on pack open

## Defect

Opening any booster pack left the sidebar empty: the SHOP sign, the score/ante/
round/chips panel outlines and the joker/consumable slot frames all rendered, but
**none of the sidebar's data nodes did** — no score, no chips/mult, no hand name,
no cash, no "Opt".

Cause: `game_draw_shop()` dispatched on `sub_stage`, and both the sidebar data
update and the sidebar draw lived inside the `GAME_SUBSTAGE_SHOP_MAIN` branch.
Pack substages never reached them:

- `GAME_SUBSTAGE_SHOP_BOOSTER_NO_HAND` drew `g_booster_root` only.
- `GAME_SUBSTAGE_SHOP_BOOSTER_HAND` drew the hand/items through direct graphics
  calls and never touched a UI tree at all — the tarot-in-a-pack path.

Both called `draw_screen_chrome()`, which paints the baked sidebar *textures* and
the sign but not the tree's data nodes. That is why the frames showed structure
with no text rather than an empty column.

## Fix

One file, `src/screen/shop.c`. Common sidebar chrome is hoisted above the
substage switch so every substage inherits it, following the pattern already in
`src/screen/ingame.c:820-824`. `SHOP_MAIN` keeps its existing full draw; the two
pack substages walk and draw only the sidebar subtree, so unrelated shop widgets
are not painted over the pack. The duplicate branch-local
`draw_screen_chrome(g_shop_root)` calls are removed.

`g_shop_root`'s sidebar stays the single owner. A first attempt that built a
second sidebar into `g_booster_root` was reverted: it was invisible on
`BOOSTER_HAND` (which never draws that root) and duplicated state.

## Z-order note

The spec (`docs/design/specs/booster-open.md`) lists
`background → sidebar → content → skip button`, which would place the sidebar
under the pack's `0x88` dim. This change draws the sidebar *after* the backdrop
so it stays legible; pack content is still modal. This is a deliberate departure
from the spec's literal ordering.

## Verification

Capture-only, on device (PPSSPP, dedicated runtime), render slot 9, frame 120:

| Build | Sidebar | Pixels differing vs stored golden |
|-------|---------|-----------------------------------|
| main (control, fix stashed) | panels/sign only, **no text** | 1.7% |
| with fix | populated — "Round score", 0, chips/mult, Run Info, $0, Opt, 1/8 | 28.1% |

The control run is what establishes the delta is the fix and not collateral
damage: same warp, same slot, fix stashed. Both frames show the pack panel and
"Skip", so both reached the pack screen.

`make -C tests/unit test` → 42/42, `UNIT_EXIT=0`.
`make -j1 check-dev-build` → clean.

## Known gaps

- **The tarot path (`BOOSTER_HAND`) is fixed structurally but not verified on
  screen.** The fix is at `shop.c:948-949`; no render slot reaches
  `BOOSTER_HAND` and the capture above only exercises `NO_HAND`. This is the
  path #1833 concerns.
- **No host test covers this.** `game_draw_shop()` reaches `ui_draw()` and the
  booster hand/item draws, which need GPU symbols; `tests/unit/test_shop_screen.c`
  states the draw path is out of scope for host tests. `make test` was green
  throughout the regression. Tracked in #1840.

## Golden

`tests/integration/golden/booster_frame_120.{png,raw}` re-recorded, and the
`booster` sha256 in `golden.json` updated to match. Only that entry changed; the
`game_build` churn the update produced on the other ten screens was reverted.
