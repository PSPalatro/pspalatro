# CHG-1833-tarot-pack-stuck

| Field | Value |
|-------|-------|
| Created | 2026-09-26 |
| Last updated | 2026-09-26 |
| Owner | build agent |

## Context

#1833, reported from play: applying a Tarot from the consumable slots
**while a pack is open** left the player stuck on the pack screen. Skip
(Circle / Triangle / back-out) did nothing.

## Root cause

Input reaches the pack only through `game_input_update_booster_items()`,
and that handler carries the skip bindings:

```c
// src/input/input_game.c:591-603
if (input_was_button_pressed(INPUT_BUTTON_CIRCLE))   { game_skip_booster(); return; }
if (input_was_button_pressed(INPUT_BUTTON_TRIANGLE)) { game_skip_booster(); }
```

`game_input_update()` dispatches on `input_focused_zone` alone, so the zone
decides whether any skip binding is reachable at all.

`USE_TAROT_END` (`src/events_actions_tarot.c:745`) restored focus to
`INPUT_FOCUSED_ZONE_CONSUMABLES` whenever the tarot came from the consumable
slots — including while a pack was open. In that zone the booster-items
handler never runs, so no skip binding exists: the player is stuck.

## Change

`src/events_actions_tarot.c` — when a pack is open, focus returns to the
pack; otherwise it returns to the consumable slots exactly as before.

```c
bool pack_open = (g_game_state.stage_state.stage == GAME_STAGE_SHOP &&
                  (sub_stage == GAME_SUBSTAGE_SHOP_BOOSTER_HAND ||
                   sub_stage == GAME_SUBSTAGE_SHOP_BOOSTER_NO_HAND));
```

This is also what `booster-packs.md` specifies: consumables are usable from
inside the pack, and the player leaves with the pack's Skip.

## Verification

`tests/unit/test_events_actions.c` — two cases:

- `test_tarot_in_open_pack_restores_pack_focus` — pack open, tarot from
  consumables → focus is `INPUT_FOCUSED_ZONE_BOOSTER_ITEMS`
- `test_tarot_in_shop_no_pack_keeps_consumable_focus` — same tarot, no pack
  → focus is still `INPUT_FOCUSED_ZONE_CONSUMABLES`, so the non-stuck path
  is pinned unchanged

**Mutant control**: forcing `pack_open = false` (the old behaviour) aborts
the suite, RC=134, on the stuck case specifically. Reverted, clean RC=0.

## Edge cases checked

- **Pack open, all cards already picked** — the game has already left the
  pack, so `pack_open` is false and focus goes to the consumable slots.
- **Last consumable consumed** — the `item_count > 0` guard skips this
  branch entirely and the existing `else` path is unchanged.
- **Tarot in the shop with no pack** — takes the original path verbatim.

## Not verified

Not played on device or emulator. The reasoning is from the code path and the
host test, not from a session where the player was stuck and then was not.

Refs: #1782 (pack opening redesign, tracking), #1832 (sidebar during a pack).
