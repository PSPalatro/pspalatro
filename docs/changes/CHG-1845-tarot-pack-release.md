# CHG-1845-tarot-pack-release

> **REVERTED — see `Reverted` below.** This record was written for a fix that
> the reference contradicts. `1df0ce19` is reverted by the commit that follows
> it; do not read the "Outcome" section as current behaviour.

| Field | Value |
|-------|-------|
| Created | 2026-09-27 |
| Last updated | 2026-09-27 |
| Owner | build agent |

## Context

#1845, reported from play: selecting cards and choosing a tarot during an Arcana
pack opening applies the effect (cards change suit) but **does not exit the pack
opening substage**. The session stays in `SHOP / BOOSTER_HAND` and cannot be
interacted with.

The player's own log ends with 13 consecutive `snapshot` records at
`{"stg":3,"sub":1}` — `GAME_STAGE_SHOP` / `GAME_SUBSTAGE_SHOP_BOOSTER_HAND`.

## Root cause — this was #1833's fix, and it was half a fix

#1833 (`b0ede72c`) was written against the symptom "Skip does nothing", and
fixed it by restoring focus to `INPUT_FOCUSED_ZONE_BOOSTER_ITEMS` when a pack is
open. That made the skip *reachable* but left the player **in the pack**, which
is a different soft-lock with the same surface: no way forward.

The `USE_TAROT_END` stage is gated:

```c
if (from_zone == INPUT_FOCUSED_ZONE_CONSUMABLES && g_game_state.consumables.item_count > 0) {
```

and inside it, the #1833 arm set focus and returned to the pack. The pack is
then only released by the `INPUT_FOCUSED_ZONE_BOOSTER_ITEMS` arm's pick-limit
test:

```c
if (g_game_state.shop.booster_total_items - g_game_state.shop.booster_item_count == (...)) {
    game_go_to_stage(GAME_STAGE_SHOP, GAME_SUBSTAGE_SHOP_MAIN);
}
```

**That test can never be satisfied on this path.** The tarot was consumed from
the *consumable* slots, so `TAROT_CLEANUP` ran the `INPUT_FOCUSED_ZONE_CONSUMABLES`
case (`events_actions_tarot.c:650-655` is the booster arm; the consumable arm
decrements `consumables.item_count`). It never touched
`shop.booster_item_count` — the very counter the pick-limit test reads. The pack
therefore still believed a full pick was outstanding, and the session sat in
`BOOSTER_HAND` indefinitely.

So #1833 moved the player from *unable to leave* to *unable to leave*, and the
closure claim on #1833 was wrong.

## Approach

Leaving the pack is the same transition the SPECTRAL and PICK cases already
make (`game_items.c:298-302`): the pack is over, the shop main is next. The
`pack_open` arm now performs that transition directly rather than returning to
a pack whose pick limit can never be met.

Reusing the existing transition rather than re-deriving the pick limit is the
point: for a tarot consumed *outside* the pack, no pick was ever made from the
pack, so "is the pick complete?" is not the question. "The pack is over" is.

The non-pack path is untouched — a tarot in the plain shop still returns focus to
the consumable slots.

## Alternatives rejected

- **Decrement `shop.booster_item_count` in the consumable cleanup arm** — would
  make the pick-limit test pass, but fabricates a pack pick that never happened.
  The pack did not give you a tarot; a consumable did.
- **Give the player back to the pack and rely on Skip** — that is #1833, and it
  is the reported bug.
- **Drive the release from `game_use_booster_item()` (the SPECTRAL shape)** — the
  tarot event can also be started from a shop single, where no pack exists.
  Handling the transition at the end of the event covers every entry point.

## Outcome

`src/events_actions_tarot.c`, `USE_TAROT_END`: the `pack_open` arm now sets
focus, zeroes `highlighted_item`, and calls
`game_go_to_stage(GAME_STAGE_SHOP, GAME_SUBSTAGE_SHOP_MAIN)`.

## Test note — a harness limitation had to be cleared first

The existing #1833 test asserted the *old* behaviour (focus returns to the pack)
and was rewritten to assert the release. It then still failed with the fix in
place.

`tests/unit/test_stubs.c:19` provides a **weak** `game_go_to_stage` that does
nothing, and `EACT_SRCS` (`tests/unit/Makefile:123`) does not link the real
`game_state.c`. In that binary **every sub-stage transition is silently
dropped**, so a test cannot observe a release at all. `test_events_actions.c`
now defines a strong `game_go_to_stage` that records and applies the transition.

This is worth knowing beyond this issue: any host test in this suite asserting a
stage or sub-stage change was, until now, asserting against a no-op. That is the
same class of blind spot as the golden-harness game id in #1841 — the harness
silently passing while proving nothing.

## Verification

- `test_events_actions` green, including the rewritten pack case and the
  existing no-pack case (unchanged behaviour).
- **Mutant control**: restoring #1833's behaviour aborts (RC=134) on
  `sub_stage == GAME_SUBSTAGE_SHOP_MAIN` — the test bites on exactly this defect.
- Full unit suite: EXIT=0, zero assertion failures.
- `make EBOOT.PBP`: clean.

## Not verified here

No on-device run. The fix is proven by host test and mutant control against the
staged sub-stage, not by a playthrough. #1845's second reported symptom — "Next
round" / "Skip blind" from the shop still landing on the same page — is a
separate defect and is **not** addressed by this change.


---

## Reverted

`1df0ce19` made a tarot used during an open pack call
`game_go_to_stage(GAME_STAGE_SHOP, GAME_SUBSTAGE_SHOP_MAIN)`. The reasoning was
sound **about the port** and wrong **about the game**: the pack's pick-limit test
reads `shop.booster_item_count`, which a consumable used outside the pack never
decrements, so the pack could indeed never release itself on that path. The
error was concluding the player should be returned to the shop.

### What the reference does

`functions/button_callbacks.lua:2208-2227`, the tail of
`G.FUNCS.use_consumable`:

```lua
if (prev_state == G.STATES.TAROT_PACK or prev_state == G.STATES.PLANET_PACK or
  prev_state == G.STATES.SPECTRAL_PACK or prev_state == G.STATES.STANDARD_PACK or
  prev_state == G.STATES.BUFFOON_PACK) and G.booster_pack then
  if area == G.consumeables then
    G.booster_pack.alignment.offset.y = G.booster_pack.alignment.offset.py
    G.booster_pack.alignment.offset.py = nil
  elseif G.GAME.pack_choices and G.GAME.pack_choices > 1 then
    ...
    G.GAME.pack_choices = G.GAME.pack_choices - 1
  else
    G.CONTROLLER.interrupt.focus = true
    ...
    G.FUNCS.end_consumeable(nil, delay_fac)
  end
```

- `area == G.consumeables` is the **owned**-consumable case. It restacks the
  pack and **keeps the player in it**.
- Only the `else` branch — a **pack-sourced** consumable with the choices
  exhausted — reaches `end_consumeable` and leaves.

So "the player stays in the pack" is the reference behaviour, and the port was
inventing an exit the game does not have. Returning focus to the pack (the #1833
behaviour) is the correct target state, and this record's fix is reverted to it.

### What this exposed instead

The real defect is a **missing route**, not a wrong exit. In `BOOSTER_HAND` the
port dispatches only `game_input_update_booster_items()`, whose bindings are
Left/Right (pack items), Up (hand), Circle (skip), Square (reveal) and R/CROSS
on a pack item. There is **no binding that reaches `INPUT_FOCUSED_ZONE_CONSUMABLES`**
— the joker and consumable handlers are only entered from `SHOP_MAIN`.

So a player who owns a tarot cannot use it while a pack is open, because the port
has no way to get there. The reference reaches it because it is a real UI tree
with per-node focus, not a focus-zone enum; that architectural difference is the
gap. Tracked in #1850.

### Also in this revert

The `game_go_to_stage` strong definition added to
`tests/unit/test_events_actions.c` is **kept**. `test_stubs.c:19` still provides
a weak no-op, and without the strong definition that binary silently drops every
sub-stage transition, so no test there can observe one regardless of this issue.

### Process note

The fix was verified by a host test whose assertion encoded the mistake, plus a
mutant control that merely confirmed the assertion was load-bearing. Neither
consulted the reference. A green suite proved the code did what the test said,
not that it matched the game.
