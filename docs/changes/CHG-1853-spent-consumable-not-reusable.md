# CHG-1853-spent-consumable-not-reusable

## A consumed consumable can be used again

## Defect

Applying a tarot from the consumable slots resolved its effect — the cards were
deleted — but the tarot was **not discarded**. The same tarot could be applied
repeatedly, each time deleting more cards. One tarot could empty the deck at
will, leaving a run unwinnable but unlosable.

Reported from play.

## Cause

`game_use_consumable()` (`src/game_items.c:233`) indexed the consumable array
with **no bounds check against `consumables.item_count`**:

```c
if (g_game_state.consumables.items[g_game_state.ui_anim.highlighted_item].type == ITEM_TYPE_PLANET)
```

Two things combined to make the stale slot reachable:

1. **`TAROT_CLEANUP` (`src/events_actions_tarot.c:626-643`) never clears the
   vacated slot.** It shifts the tail down and decrements `item_count`, leaving
   a byte-for-byte copy of the consumed item at the old last index. Nothing
   writes to index `item_count` afterwards on this path, so the copy persists.
2. **`highlighted_item` is clamped to 0, not to `item_count - 1`.** With one
   tarot in slot 0: `item_count` 1 → 0, and `highlighted_item` 0 → -1 → clamped
   to **0**.

The handler then read `items[0]` while holding **zero** consumables, at the
stale copy whose `type` was still `ITEM_TYPE_TAROT`.
`game_util_can_tarot_be_used()` passed, so the event started again.

The inconsistency is the evidence: the spectral path
(`src/events_actions_spectral.c:472-473`) clamps correctly —

```c
if (g_game_state.ui_anim.highlighted_item >= g_game_state.consumables.item_count)
    g_game_state.ui_anim.highlighted_item = g_game_state.consumables.item_count - 1;
```

— while the tarot (`events_actions_tarot.c:635-637`) and shop-single
(`events_actions.c:988-991`) paths do not. The same shift-without-clear pattern
appears at `events_actions_spectral.c:468-471` and
`events_actions.c:985-988`, so the stale tail is latent for all three item
types; the tarot is where it is reachable today.

## Fix

**The guard** — `src/game_items.c`, `game_use_consumable()` rejects an
out-of-range `highlighted_item`. It belongs at the point of use rather than in
each cleanup path: `highlighted_item` is set from several places and by input, so
every caller needs the check, not only the one that mis-set the index.

**Defence in depth** — `TAROT_CLEANUP` now clears the vacated tail, so a stale
item cannot be observed by anything else that walks the array.

## Verification

`tests/unit/test_boss_effects.c`,
`test_consumed_consumable_is_not_reusable()` — drives the real index
arithmetic: sets up one tarot, runs the actual cleanup, then asserts the spent
tarot is refused. Also asserts out-of-range indices are refused generally, and
that a genuinely held consumable still works, so the guard is not a blanket that
breaks normal play.

- Suite: `UNIT_EXIT=0`, 42/42.
- Mutant control: short-circuiting the new guard aborts with **exit 134** on
  exactly `reused == false`. The exploit reproduced and the test bites.

The test lives in `test_boss_effects` because it links the real
`src/game_items.c`. `test_input_matrix` carries a **stub** of
`game_use_consumable` (`test_input_matrix.c:131`, `return false`), so a test
there would have passed against nothing.

**Not played on device.**

## Related

- #1846 — shop input routing; the same "an index is trusted without a range
  check" family.
- #1840 — no host coverage for the game-state paths that produce this; a host
  test on `game_use_consumable()` is straightforward and would have caught it.
