# CHG-1764-hand-focus-treatments

| Field | Value |
|-------|-------|
| Created | 2026-09-22 |
| Last updated | 2026-09-22 |
| Owner | build agent |

## Context

#1764: hand cards wobble on focus; focus zoom, selection lift, and focus
flash allegedly missing — with a fix direction to drive the springs.

## Verdict

STALE — the described defects predate the report. No code changed.

## Evidence (per claim)

1. "Idle tilt never switches off": refuted. `game_draw_ingame_hand`
   sets `draw_spring.target`/`y_offset_spring.target` per frame
   (`src/screen/ingame.c:497-509`, in tree since July), and the idle gate
   skips exactly those cards. `test_idle_motion` asserts it verbatim
   ("focused cards skip idle motion", green).
2. "No +5% focus zoom": superseded by a recorded deliberate decision.
   #1522 shipped a 1.2 hover / 1.15 selected hierarchy (same lines) with
   the rationale documented (no pointer at 480×272) — the issue's 1.05
   demand contradicts that landing, not the code.
3. "No selection lift": present — 20px target, applied at draw via
   `hand_card_lift_override`, visible in the committed ingame golden
   (raised card + tooltip).
4. "No focus flash": the port ships the #1522 ring composition (white
   focus ring + gold selection ring) plus the focus tooltip instead of
   the reference's transient flash — same deliberate-decision territory
   as (2).

## Notes

- The current ingame golden shows a correct fan: lifted focused card,
  tooltip, clean overlaps. A live wobble complaint would need a frame
  sequence, not a still — none was attached, and every mechanism cited
  in the report checks out.
