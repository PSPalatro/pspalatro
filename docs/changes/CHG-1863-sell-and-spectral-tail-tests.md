# CHG-1863-sell-and-spectral-tail-tests

## Cover the last two consumable cleanup paths

## Gap

#1861 added a tail-clear to four cleanup paths — tarot, sell, planet and
spectral. #1862 tested the tarot and planet paths and recorded that **sell and
spectral still had no assertion**. This closes that, so every path that
`#1861` touched now has a test for the clear it added.

## Added

**`test_sold_consumable_leaves_no_stale_slot`** — two planets, the first sold.
Sale is zone-independent (it reads `highlighted_item` and the item type
directly, with no `from_zone` branch), so no focus zone is set. Asserts the
count dropped, the survivor shifted into slot 0 as Jupiter, and the vacated
tail is not a usable planet.

**`test_used_spectral_leaves_no_stale_slot`** — one spectral, used. The
spectral cleanup clamps `highlighted_item` to `item_count - 1` rather than `0`,
so it was the least exposed of the four; the single-card case is pinned because
that clamp is the only thing keeping it safe. Asserts the count is zero and the
slot holds no spectral.

## Mutation control, run separately

Both memsets were removed individually rather than together, because removing
both lets the first failing assertion mask the second:

- sell `memset` removed → exit 134 at
  `items[1].type != ITEM_TYPE_PLANET` in the sell test;
- sell `memset` restored, spectral `memset` still removed → exit 134 at
  `items[0].type != ITEM_TYPE_SPECTRAL` in the spectral test.

The second run is the one that matters: it confirms the spectral test fails for
its own reason, not as a passenger behind the sell test.

## A note on how the mutation was applied

An earlier attempt to strip the comments matched on a `#1861` tag, but the sell
path's comment reads `#1853` — the tag it was written under before the issue was
renumbered. The match silently found nothing and the "mutant" passed at exit 0.
That is a mutation that did not mutate, and it is the reason the run now checks
the remaining `memset` count before trusting an exit code.

## Evidence

- Unit suite: 42/42, exit 0.
- Mutation: two independent failures, exit 134 each, detailed above.
- No production change.
