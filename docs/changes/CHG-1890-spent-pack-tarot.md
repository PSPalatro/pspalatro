# CHG-1890-spent-pack-tarot

## A tarot used in a pack cannot be used again

## The gap

#1853 guarded `game_use_consumable()` and was play-verified. It did not cover
the pack path, which is a different function with a different cleanup:

```
consumables (TAROT_CLEANUP):  shift tail down, item_count--, clear vacated slot
booster     (TAROT_CLEANUP):  available = false, booster_item_count--
```

Nothing compacts `booster_items[]`. A spent tarot keeps its slot, its
`ITEM_TYPE_TAROT` tag and its payload; the only thing marking it dead is
`available`, which `game_use_booster_item()` never read. It had no range check
either, so one tarot could be applied at will.

## Why both reports are one bug

Applying a tarot **from the consumable slots while a pack is open** runs the
CONSUMABLES cleanup branch, which is correct. But the next Circle press is
dispatched to `game_use_booster_item()` (`input_game.c:624`), which had no guard.
The pack report and the ingame-consumables report are one reuse reaching through
two entry points.

## The fix

A range check and an `available` check at the top of `game_use_booster_item()`.
Both are required: the count bounds the index, and `available` is what says the
slot is live, since nothing compacts the array.

`game_shop.c:81/120/144` also set USE events unguarded, but those index
`shop.items[]` — shop stock, gated by `available` set at purchase — and are not
part of this defect.

## Evidence

- `tests/unit/test_boss_effects.c` — `test_1855_spent_pack_tarot_is_spent`
- mutation: removing the guard yields `reuse=1` and aborts, exit 134
- restored: exit 0; full suite 42/42, exit 0

## A host-harness gap the test exposed

The first run failed on a *live* tarot. The cause was not the guard:
`game_util_can_tarot_be_used()` reads `g_tarot_types[]`, which the host harness
never initialises, so a tarot with `min_targets > 0` is judged on garbage. The
test uses `THE_FOOL`, whose gate depends only on
`last_used_consumable_item_type` and is deterministic without the table.

The #1853 test did not hit this because it exercised `consumables`, not
`booster_items`. Any future test of a tarot's usability rule needs either the
table or a tarot with no target constraints.

## Not yet play-verified

Unit and mutation evidence only. The device reproduction (tarot applied twice in
a pack) is still to be confirmed.
