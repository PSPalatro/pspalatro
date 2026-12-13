# CHG-1844-sidebar-hand-no-placeholders

| Field | Value |
|-------|-------|
| Created | 2026-09-27 |
| Last updated | 2026-09-27 |
| Owner | build agent |

## Context

#1844. Investigation of the `ingame_frame_120` golden drift (5390 px vs
`github/main`) found the sidebar's hand-type line carried two placeholder
strings that keyed off the **selection count** rather than the **hand**:

`src/ui/sidebar.c`, case 6 — when no hand is resolved during PICK_HAND:

```c
if (g_game_state.scoring.selected_cards_count == 0)
    snprintf(hand_buf, sizeof(hand_buf), "Select cards...");
else
    snprintf(hand_buf, sizeof(hand_buf), "No hand");
```

The user asked for the hand line to show the hand and nothing else.

## Approach

Replace both placeholders with an empty label. The hand name path is untouched:
`input_game.c:257` already derives `current_poker_hand` from the selected cards
via `game_get_selected_poker_hand(...)`, and the `naming` branch at case 6
renders it whenever a hand resolves. Only the no-hand fallback changes.

The chips and mult pills (cases 7 and 8) are untouched — they remain the
scoring readouts and read 0 when nothing is selected, so the player is not left
with an unexplained empty column.

`sidebar_pulse_arm` is still called on the empty string, so the #1537 pulse
trigger fires on the change to empty and the label does not linger when the hand
resolves later in the same sub-stage.

## Alternatives rejected

- **Show the hand only when cards are selected, else leave the previous text** —
  the previous text is a placeholder, which is the thing being removed.
- **Show "Hand: —"** — still a placeholder describing the selection state.
- **Seed `selected_cards_count` in the render test** — that was the other half of
  the drift story, and it is the harness's job, not the renderer's. Recording a
  frame whose text depends on an unseeded selection is what made this golden
  stale in the first place.

## Outcome

Build clean (`make EBOOT.PBP`, EXIT=0). The label zone is now empty in the
capture **and** in the golden:

```
"Select cards.." zone (30-120, 98-118), bright pixels:
  capture = 0     golden = 0
```

So the rendered frame no longer depends on `selected_cards_count` at the dump
tick. That was the stated goal and it is met.

## Follow-up found, not fixed here

Total over-tolerance only fell 5390 → 5157, because a **second, independent**
difference remains: the hand cards are laid out at different x positions in
capture vs golden. Sample evidence — the same card face appears at different
columns:

```
(220,165) capture = white card face   golden = background
(258,165) capture = background        golden = white card face
```

Same content, different position: a card-ordering difference in the hand, not a
rendering fault. Pre-existing and unrelated to this change. It is what still
keeps the `ingame` golden red, and it needs its own investigation — do not
re-record the golden over it, or the ordering defect gets baked in the same way
the placeholder did.
