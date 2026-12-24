---
type: doc
status: in-progress
area: project
tags: [shop,boosters,state]
---

# CHG-2886-booster-count

Issue: https://github.com/scotthawes/PSP-latro/issues/2886
Plan: `docs/plans/2886-booster-count.md`

| Field | Value |
|-------|-------|
| Created | 2026-12-12 |
| Last updated | 2026-12-12 |
| Owner | build agent |

## Context

After a spectral pack was used, the shop stopped offering booster packs for the
rest of the run. The fault is a single field doing two jobs: `#2817`'s compaction
(`events_actions_blind_booster.c`) decrements `shop.total_boosters`, which is the
shelf's **capacity** (set once from `g_settings.shop_booster_slots`), not the
number of packs still for sale. `game_shop_set_boosters()` copies capacity into
`booster_count` at every shop entry, so each opened pack permanently shrank every
later shop by one slot until nothing generated at all.

## Approach

Split the two meanings and give the consumption one testable rule.

- `total_boosters` = capacity; written at run init and on load, never by a buy.
- `booster_count` = live packs; written by `game_shop_set_boosters()` and by
  consumption. Draw, hit test, navigation and row centring read this one.

The compaction moves out of the event into
`game_util_consume_shop_booster(int index)` in `util_shop.c`, which both host
suites already link. Load derives capacity from settings so a save written by the
buggy build heals instead of resuming with an empty shelf.

## Tasks

- Added `game_util_consume_shop_booster(int index)` to `src/util_shop.c`: shift
  the tail down inside `booster_count`, vacate the last slot, decrement, clamp the
  highlight.
- `src/events_actions_blind_booster.c` calls it instead of its inline copy.
- `src/game_shop.c` reads `booster_count` in `game_buy_booster` and in the
  position pass (bounds and the count that centres the row).
- `src/util_shop.c` `game_util_get_first_shop_booster_index` reads `booster_count`.
- `src/input/input_shop.c` RIGHT/LEFT bounds and the availability walk read
  `booster_count`.
- `src/save_run.c` derives `total_boosters` from `g_settings.shop_booster_slots`
  and clamps `booster_count` to it.
- `src/main.c` render-test warps set `booster_count = 1` for the pack they plant
  instead of patching capacity.
- `tests/unit/test_events_actions_blind_booster.c`: the `#2817` test asserts
  capacity survives; new round-transition test.
- `tests/unit/test_game_shop.c`: capacity survives repeated consumption and the
  next shelf is full.
- `tests/unit/test_events_score.c`: a weak stub for the new rule — that suite links
  the booster TU but not `util_shop.c` (`test_events_score.c` already weak-stubs
  the shop helpers it does not link).

## Verification

- [ ] Build passes (`make clean && make`)
- [ ] Tests pass (`make test`)
- [ ] Visual verification (if UI change)

## Context sync

- [x] No — change is internal, no context update needed

## Notes

The visible side effect is intentional: with one pack left in a two-slot shop the
surviving pack re-centres, because the row is centred on the live count
(`booster_row.h`'s "a one-card bay centres its card"). Before this change the live
count and the row's count disagreed, which is what made `#2817` possible.

**Coverage gap — `src/main.c`.** No host suite links `main.c`; the three touched
lines are render-test warps (`RENDER_TEST`/debug warp presets), exercised by the
warp automation in `test_debug_warp` only indirectly and by a boot under
`make landing-gate`. There is no assertion to add that would be about the shop
count rather than about the warp scaffolding, so the gate names it and this record
says why.

**Incidental, pre-existing drift.** `check-doc-index.py` failed on `main` (d8cd4a67)
for `docs/plans/2877-deck-preview.md` and `docs/plans/2880-runinfo.md`: neither was
indexed in `docs/README.md` nor led a status marker. This branch adds the two
missing rows and marker lines, and indexes its own plan, so the pre-push lane is
green rather than carrying a third instance of the same drift.

## See Also

- [[docs/plans/2886-booster-count|Plan: 2886]]
- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
