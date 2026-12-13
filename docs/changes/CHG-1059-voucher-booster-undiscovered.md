---
type: change
status: archived
area: project
tags: [chg, voucher,booster,undiscovered]
created: |
---

# CHG-1059-voucher-booster-undiscovered

| Field | Value |
|-------|-------|
| Created | 2026-08-15 |
| Last updated | 2026-08-15 |
| Owner | <agent> |
## Context

v1.6 research audit (PSP-26/#1054) finding 4, filed as GitHub #1059. The
reference draws the shared breathing `?` sprite for **any** undiscovered
center, Voucher and Booster included (`card.lua:170-182` — `G.v_undiscovered` /
`G.booster_undiscovered`, overdraw wobble at `card.lua:4432-4439`, §1.2 of
`docs/animation-requirements.md`). The C port's `game_item_is_undiscovered()`
hard-coded vouchers/boosters to "always discovered" (`src/undiscovered.c`),
so no `?` ever overdrew them, and the collection grid showed bare/dimmed art
instead of the `?` (`src/ui/ui_builders.c`).

Note on the "no discovery tracking" part of the audit: persistent voucher/
booster discovery already existed from #824 (v5 Profile block —
`discovered_vouchers[]`/`discovered_boosters[]`, saved in `profile*.dat` with
the v5→v6 offsetof round-trip in `save_profile.c`; marked on first purchase
`game_shop_buy_voucher` / open `game_buy_booster`). What was missing was the
`?` gate + overdraw, not the tracking — so no new arrays or save-format bump
were needed. Adding them to the run-scoped `DiscoveriesState` would have
created a second, unpersisted source of truth for the same data.

## Approach

1. **`src/undiscovered.c` — gate**: `game_item_is_undiscovered()` now covers
   `ITEM_TYPE_VOUCHER` / `ITEM_TYPE_BOOSTER`, reading the active profile's
   discovery block (booster index = `type*BOOSTER_PACK_SIZE_COUNT+size`, the
   same index `game_mark_booster_discovered` writes). No profile slot →
   treated as undiscovered (matches the collection grid's
   `coll_item_discovered` semantics). Playing cards stay never-`?`ed
   (reference doesn't `?` base cards).
2. **`src/draw_gameplay.c` — ingame draw paths**: `game_draw_voucher` and
   `game_draw_booster` overdraw the breathing `?` (tarot cell, §1.2 lockstep)
   when the item is undiscovered. The shop bypasses discovery (its UI-tree
   path never calls these draw funcs), matching the reference
   (`common_events.lua:2127`).
3. **`src/ui/ui_builders.c` — collection grid**: undiscovered voucher/booster
   cells now render as a UI_OBJECT whose draw func draws the dimmed art tile
   then the shared breathing `?` (reuses `game_draw_undiscovered_q`, same
   sprite as the joker/consumable overdraws).
4. **Tests**: `tests/unit/test_undiscovered.c` updated — vouchers/boosters are
   now `?`-gated by the profile flags (zeroed → undiscovered; flagged →
   discovered; OOB/negative safe; profile-less → undiscovered).

## Verification

- **Host tests**: `make test` — all suites pass; `test_undiscovered` covers
  the new gate (undiscovered→discovered flip, OOB, profile-less).
- **Gates**: `make dev` ✅ · `make -j8` ✅ · `make test` ✅ (all suites) ·
  `make pre-merge-check` (PSP_LATRO_SKIP_CPPCHECK=1) ✅.
- **Visual**: collection grid Vouchers/Boosters cells on a fresh profile show
  the breathing `?` over the dimmed art (vision pass requested in the issue
  thread).

## Files

- `src/undiscovered.c` — `game_item_is_undiscovered()` voucher/booster gate +
  profile accessor
- `src/undiscovered.h` — doc comment for the gate
- `src/draw_gameplay.c` — `?` overdraw in `game_draw_voucher` /
  `game_draw_booster`
- `src/ui/ui_builders.c` — `draw_coll_undiscovered_q_cell` + grid wiring
- `tests/unit/test_undiscovered.c` — gate assertions

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
