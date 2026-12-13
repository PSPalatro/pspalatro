# CHG-1851-pack-exit-from-consumables

## Return to the pack from the consumable slots

## Defect

Applying a consumable from inside an open booster pack left the player unable to
leave. The effect resolved — a tarot changed the cards' suits — but the pack
substage never released, and Skip (Circle / Triangle) did nothing.

Confirmed in play on build 3171. The player's own log
(`~/.config/ppsspp/PSP/GAME/PSPalatro/debug.log`) ends with 13 consecutive
`{"e":"snapshot","stg":3,"sub":1}` records, which decode to
`GAME_STAGE_SHOP` / `GAME_SUBSTAGE_SHOP_BOOSTER_HAND`: the session was sitting in
the pack and never left.

## Cause

`game_input_update_consumables()`'s `DOWN` branch routed to three stages —
`INGAME` → `HAND`, `BLINDS` → `BLIND`, `SHOP_MAIN` → `SHOP_NEXT_ROUND` — and had
no case for the two pack substages (`src/input/input_game.c:134-141`). `DOWN` from
the consumable slots while a pack was open therefore fell through every condition
and left the focused zone untouched.

The pack handler `game_input_update_booster_items()` owns the *only* skip
bindings, `CIRCLE` and `TRIANGLE`. So stepping up into the consumable slots
(`UP` → `game_util_focus_top_row()`, the mechanism `booster-packs.md:255`
specifies for using consumables mid-pack) was a one-way door: the pack's own exit
was no longer reachable.

`game_skip_booster()` (`src/game_items.c:464-476`) is unguarded — it always
leaves for `SHOP_MAIN` or the blinds — so it cannot fail silently. "Skip does
nothing" therefore means the press never reached it, which is what the focus
loss implies.

## Fix

One added case in `src/input/input_game.c:143`, returning focus to
`INPUT_FOCUSED_ZONE_BOOSTER_ITEMS` (and the first booster item) when `DOWN` is
pressed in either pack substage.

## Not changed, and why

The `==` completion test at `src/events_actions_tarot.c:771` is left alone.
#1833's acceptance criteria named it, but it is not the defect:
`booster-packs.md:255-256` specifies that the pack **stays open** after a
consumable and that Skip is the exit, so a tarot consuming no booster card should
not close the pack. The exit binding was missing, not the threshold wrong.

`#1833`'s `CONSUMABLES` guard in `USE_TAROT_END` is also retained. With this fix
`from_zone` is `BOOSTER_ITEMS` for this repro, so that branch is a backstop
rather than the live path.

## Verification

`tests/unit/test_input_matrix.c`,
`test_booster_consumables_down_returns_to_pack()` — drives the real press
sequence (pack → UP → consumables → DOWN → skip) for both pack substages, then
pins the three existing `DOWN` destinations (shop main, ingame, blinds) so the
added case cannot shadow them.

- Suite: `UNIT_EXIT=0`, 42/42.
- Mutant control: making the new branch unreachable aborts the run with exit 134
  on exactly `zone == INPUT_FOCUSED_ZONE_BOOSTER_ITEMS`. The test bites.
- The `game_util_focus_top_row()` stub in that test previously returned `true`
  with no side effect; it now mirrors `src/util_shop.c:382-395` (jokers first,
  else consumables), which the round trip depends on.

**Not played on device.** The host test covers the routing; the pack round trip
has not been exercised in PPSSPP.

## Related

- #1850 — the revert of an earlier #1845 attempt. Its record claims there is no
  route to the consumable slots from a pack; `game_util_focus_top_row()`
  (`util_shop.c:389-394`) is one. What is missing is the **return** leg, not the
  outbound one. Filed as #1851.
- #1845 — the soft-lock, open.
- #1833 — closed by `b0ede72c`, reopened; that fix repairs the `CONSUMABLES`
  branch, which this repro never reaches.
- #1840 — no host coverage can drive `game_draw_shop()`; the reason a
  green suite coexisted with an unplayable pack.
- #1846 — Next Round from the shop returns to the same page (undiagnosed, same
  family as #1831: `game_input_update()` dispatches on the focused zone alone).

## Reference check

The #1850 revert established that the reference keeps the player **in** the pack
after a consumable used from the consumable slots
(`functions/button_callbacks.lua:2208-2227`: the `area == G.consumeables` arm
restacks the pack and does not call `end_consumeable`). This fix is consistent
with that — it returns the player to the pack rather than inventing an exit out
of it. `1df0ce19` stays reverted.

The process note in that record is taken seriously here: a host test whose
assertion encodes the mistake proves only that the code does what the test says.
The test here drives the real press sequence and its mutant fails at the exact
assertion, but the *direction* of the fix was checked against the reference
rather than inferred from the symptom.
