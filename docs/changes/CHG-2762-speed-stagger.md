---
type: doc
status: done
area: ui
tags: [settings, scoring, motion]
---

# CHG-2762-speed-stagger

| Field | Value |
|-------|-------|
| Created | 2026-12-09 |
| Last updated | 2026-12-09 |
| Owner | build agent |

## Context

**Game Speed could not be changed in game.** Pause → Settings did open and draw — the screen
router builds the settings screen for the pause overlay (`cur_settings()`) — but
`game_input_update_pause_overlay()` handled **only CIRCLE** while that overlay was up and then
returned. The settings screen's input (`UP/DOWN`, `LEFT/RIGHT`, `CROSS`, `LT/RT`) was `static` to
`input_menu.c` and reachable only from the menu. So a run's speed was fixed at whatever the main
menu had set, and scoring (which scales every wait by `1/card_motion_clock_scale()`) could not be
sped up from inside the run.

The owner also asked for the played hand to **enter the scoring zone as a cascade**: card 1
starts, then 2, 3, 4, 5, each a few frames after its predecessor — not the whole row arriving as
one block (#1769 had removed the old centre-out stagger entirely).

## Approach

**One owner for the settings input.** `game_input_update_menu_settings()` and its CROSS handler
became `game_input_update_settings()` / `game_input_update_settings_cross()`, called by the menu
arm and by the pause overlay. The overlay keeps CIRCLE as "back to pause" and otherwise forwards
the pad to the screen it is showing.

**The row is a cascade, and it travels.** `SCORE_MOVE_TO_PLAYED` gives each played card
`spring_delay = index * HAND_PLAY_STAGGER` (6 frames ≈ 0.1 s) instead of zeroing it, and the card
is left **where it is in the hand** — it used to be teleported to `final_y − 0.25·CARD_HEIGHT`,
so every card began a few pixels above its destination and the row read as one small hop ("raise
and squeeze") rather than cards being placed into the play zone. The spring now carries each card
from the hand to the played row, one after another. `move_springs_idle()` counts a pending delay
as "not idle", so `SCORE_WAIT_MOVE` cannot start the next stage on a half-arrived row.

The reference's own play flow was checked (`state_events.lua:483-486`): it queues
`draw_card(G.hand, G.play, i*100/#n, ...)` per card, but the third argument is the **card sound's**
pitch and every event carries the same delay, so the movement there is simultaneous and only the
sound is staggered. The sequential movement is the owner's call, recorded here.

**Scoring speed follows the setting, now that it can be set.** The score sequence already derives
its count clock from `card_motion_clock_scale()` (`g_current_speedup = 1/speed`) and the motion
ticker advances by the same factor, so 4× is four times fewer frames in both.

## Tasks

- [x] `src/input/input_menu.c`: the two settings handlers are non-static and shared
- [x] `src/input/input_pause.c`: the pause overlay forwards the pad to the settings screen
- [x] `src/events_score.c`: `HAND_PLAY_STAGGER` and the per-card delay
- [x] `tests/unit/Makefile`: `input_menu.c` on the input-matrix link (the pause handler now calls it)
- [x] `docs/changes`: this record

## Verification

- [x] Build passes (`make -j8 EBOOT.PBP`)
- [x] `test_input_matrix` passes; `edit-gate --budget 300` ok, 16 suites
- [ ] Emulator/hardware look — owner: Pause → Settings → Game Speed, then a scored hand at 1× vs 4×

## Context sync

- [x] No — the settings screen's input contract is unchanged, it just has a second caller

## Notes

- The cascade is left-to-right by index (`i * HAND_PLAY_STAGGER`), which is the order the row is
  laid out in — so the eye reads card 1 first every time, not from the middle.
- Under `reduced_motion` the delays still count down but the motion snaps, so the hold is one
  frame per card rather than a visible stagger.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
