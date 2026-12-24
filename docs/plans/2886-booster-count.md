# Plan: #2886 — the booster shelf keeps its capacity

**Current** — the plan being implemented for #2886.
**Issue:** https://github.com/scotthawes/PSP-latro/issues/2886

## The fault

The owner reported that **no booster packs appear in the shop after a spectral
pack has been used**. It is state, not pixels: the shelf is emptied and stays
empty for the rest of the run.

`#2817` fixed a real symptom — opening one pack hid the packs after it — by
compacting the shelf when a pack is ripped open
(`src/events_actions_blind_booster.c:404-421`). The compaction is right; its
target is wrong. It decrements **`shop.total_boosters`**, and that field is not
"packs left for sale". It is the shelf's **capacity**, set once at run init from
`g_settings.shop_booster_slots` (`src/game_state.c:200`, clamped 1..4 by
`game_settings_load.c:94`). Every `game_start_shop(true)` then does
`booster_count = total_boosters` (`src/game_shop.c:602`), so each pack opened
permanently shrinks every later shop by one slot. After `N` packs the shop
generates zero packs — for the rest of the run, silently.

The three `if (total_boosters < 1) total_boosters = 1` blocks in `src/main.c`
(824, 908, 997) are the same fault seen from the render-test warps: they patch
capacity back up so a scripted buy has something to buy.

## The split to state

| field | means | written by |
|---|---|---|
| `shop.total_boosters` | capacity: how many packs this shop's shelf holds | run init (`game_state.c:200`), run load |
| `shop.booster_count` | live: how many packs are still for sale | `game_shop_set_boosters()`, compaction |

The draw, the hit test, the navigation and the row's centring all want the
**live** count. `#2817` happened because draw (`screen/shop.c` —
`booster_count`) and navigation (`input_shop.c` — `total_boosters`) disagreed
about which one was which.

## Changes

1. **One rule for consuming a pack.** Move the inline compaction out of the event
   into `game_util_consume_shop_booster(int index)` in `src/util_shop.c` (its
   `Slot availability` section). It shifts the tail down inside `booster_count`,
   marks the vacated slot unavailable, decrements `booster_count`, and clamps the
   highlight. It never touches capacity. `util_shop.c` is already linked into both
   suites that need it (`test_events_actions_blind_booster`, `test_game_shop`), so
   the rule is reachable from a test without a new link set.
2. **Event calls it.** `events_actions_blind_booster.c`'s `BLIND_OPEN_SUBSTAGE`
   becomes a call plus the existing highlight clamp.
3. **Live-count call sites.** `total_boosters` → `booster_count` in:
   - `src/game_shop.c:8` (`game_buy_booster` bounds),
   - `src/game_shop.c:215/220` (position loop and the count that centres the row —
     the remaining packs re-centre, as the design's tray contract expects),
   - `src/util_shop.c:172` (`game_util_get_first_shop_booster_index`),
   - `src/input/input_shop.c:199/202/230` (RIGHT/LEFT bounds and the walk).
4. **Load derives capacity from settings.** `src/save_run.c:576` clamps
   `total_boosters` from the save. Use `g_settings.shop_booster_slots` instead and
   clamp `booster_count` to it, so a save written by the buggy build (capacity 0)
   heals on load rather than resuming with an empty shelf forever.
5. **Warps stop patching capacity.** `src/main.c` 824/908/997 set
   `booster_count = 1` for the pack they plant, and leave capacity alone. Once
   set_boosters no longer destroys capacity these guards are dead, but the warps
   still plant exactly one pack, so the count is what they must set.

## Tests

- `tests/unit/test_events_actions_blind_booster.c` — the `#2817` test currently
  **asserts the bug** (`total_boosters == 1` after opening one of two). It becomes:
  capacity stays 2, `booster_count` is 1, the survivor is the second pack, the
  vacated slot is unavailable.
- Same suite, new `test_shelf_refills_next_round`: capacity 2, one pack opened,
  then a second shelf generation (`game_shop_set_boosters` semantics) leaves two
  packs for sale. This is the reported round transition.
- `tests/unit/test_game_shop.c` — `test_consume_booster_keeps_capacity`: capacity
  3, consume index 0 and 1, assert capacity 3 / count 1 / survivor at index 0 and
  a fresh `game_shop_set_boosters()` returns 3 available packs.

Red first: the `#2817` assertion change fails against today's code, which is what
proves the repro is aimed at the fault.

## Risks

- **Row centring moves.** A shop with one pack left now centres that pack instead
  of leaving it in slot 0 of a two-wide row. That is the intended reading of
  `booster_row.h`'s "a one-card bay centres its card"; it is a visible change, so
  it wants a look on hardware or a PPSSPP screenshot.
- **Stale saves.** Handled at load (change 4). A save from the buggy build carries
  capacity 0; the fix must not inherit it.
- **`total_items` is not symmetric.** Tags legitimately add shop singles
  (`game_shop.c:719`), so capacity is *not* re-derived for items. Boosters have no
  such path (`tag_data.c` NEW_BLIND tags open a pack directly, they do not add
  slots), which is what makes the settings derivation safe.

## Out of scope

- The odds audit (#2887).
- The draw-path class (#2868/#2875/#2876) — those draw *existing* state; this
  ticket never produces the state.
