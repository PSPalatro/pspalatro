# CHG-1862-consumable-cleanup-tail-test

## Test the tail-clear that #1861 added but did not cover

## The gap

#1861 added a `memset` of the vacated tail to three cleanup paths — sell,
planet and spectral — and stated in its own PR that no test asserted the tail
for any of them. This closes that.

The existing tarot test asserted `item_count == 0` and stopped there. That is
exactly the assertion that passed while the defect was live: the count reaches
zero and the stale copy is still in `items[0]`. A test that only checks the
count cannot see the thing it is meant to guard.

## What is added

**`test_used_planet_leaves_no_stale_slot`** — two planets held, the first used
from the consumable slots. It asserts three things:

- `item_count == 1` — the card is consumed;
- `items[0]` now holds the *surviving* Jupiter planet — the shift still works,
  so the test would catch a cleanup that zeroed the wrong slot;
- `items[1]` is not a planet and does not hold Mars — the vacated tail is
  clean.

Two planets rather than one so the shift is exercised as well as the clamp. A
single-planet case would pass under a cleanup that dropped the array entirely.

The tarot test gains the same two tail assertions.

## Naming the real assertions

There is no `ITEM_TYPE_NONE`. The `memset` leaves `ITEM_TYPE_JOKER`, the zero
value, which is a valid item type. Asserting `type == ITEM_TYPE_NONE` would be
asserting a sentinel that does not exist, so the assertions are negative:
*the slot is no longer a usable consumable of that kind*.

Planets are `PLANET_TYPE_MARS` / `PLANET_TYPE_JUPITER`; there are no
`PLANET_TYPE_JACK` / `PLANET_TYPE_QUEEN`, which an earlier draft of this test
assumed.

## Not covered

The **sell** and **spectral** paths still have no tail assertion. They are the
same shape, and the planet test is the proof the assertion technique works
against a real cleanup, but neither path has a test here. Recorded rather than
claimed.

## Evidence

- Unit suite: 42/42, exit 0.
- Mutation control: deleting the planet `memset` fails the new test at
  `items[1].type != ITEM_TYPE_PLANET`, exit 134. The test catches the defect it
  was written for rather than passing for an unrelated reason.
- No production change.
