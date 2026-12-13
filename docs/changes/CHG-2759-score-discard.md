---
type: doc
status: done
area: game
tags: [scoring, discard, motion]
---

# CHG-2759-score-discard

| Field | Value |
|-------|-------|
| Created | 2026-12-09 |
| Last updated | 2026-12-09 |
| Owner | build agent |

## Context

From the running build, on the scoring and discard sequences:

> discard is usually quite slow and only one card at a time … when cards are scored they slowly
> raise into the scoring zone and then the card suit spins when scoring … we want multiple cards
> to discard quicker … cards to quickly receive a bump when they are scored, the chips/mult
> should then appear overhead … if a joker is triggered then that should bump the joker as well
> with the mult label.

Plus a bug: the card tooltip stayed on an in-hand card while the played hand scored.

## Approach

**Discard is one throw, not five.** `automated_event_discard()` threw one selected card per pass
and looped `DISCARD → DISCARD_WAIT → DISCARD_REMOVE` for the next, so a five-card discard cost
five motions. Every selected card now gets its `EVENT_MOVE_CARD` + dissolve in one pass, one
`SFX_SLICE`, one wait, and `DISCARD_REMOVE` walks backwards removing them all.

**The score cue is a bump, not a flip.** The per-card step called `event_add_pop_up_card()`,
which sweeps the card 360° for 16 frames — the "suit spins". It is now
`event_add_juice(draw, 0.6, 0.0)`: a scale pop with zero rotation.

**The contribution floats where it happened.** #1769 had removed the per-card chips/mult
floaters as sidebar duplication. The owner's call overrides that: `event_add_show_number()`
anchors "+N" / "+N MULT" / "xN MULT" to the card, and `event_add_show_number_joker()` anchors it
to the joker that produced it — so a joker's contribution floats above the joker, which already
bumps through `event_add_pop_joker()`.

**The tooltip cannot outlive the hand.** `game_draw_hand_hint()` is gated on the sub-stage being
`INGAME_PICK_HAND`, and the score sequence never leaves that sub-stage — so a highlighted in-hand
card kept its tooltip through the score. It now also refuses while `hand_score_display.active`.

## Tasks

- [x] `src/events_actions.c`: all selected cards thrown in one `DISCARD` pass; removal walks back
- [x] `src/screen/ingame.c`: no hint while a hand is scoring
- [x] `src/events_score.c`: the per-card kick is a juice bump, no 360° sweep
- [x] `src/automated_events.c`: chips/mult floaters, card- or joker-anchored
- [x] `docs/changes`: this record

## Reference review (the three deviations it found)

Read against `state_events.lua` and `common_events.lua`:

| step | reference | port before this change |
|---|---|---|
| play a hand | one `draw_card(..., i*100/#n, ...)` per card, same delay for all — the move is simultaneous and `i*100/n` only pitches the card sound | cascade (the owner's call, kept) |
| discard | all highlighted queued at once; a `card1` per card pitched by index | all at once; one slice sound |
| score a card | `card_eval_status_text`: popup above the card, `card:juice_up(0.6, 0.1)`, `G.ROOM.jiggle += 0.7` | juice `0.6, 0.0`; no jiggle on a plain card eval |
| the played row | **one row**, `T.r = 0`, no fan above the scoreline | `SCORE_SCORED_ROW` fanned a second row |
| a suit spin | **none anywhere** — the only rotation is the 0.1 rad juice twist | `pop_up_card`'s 360° sweep (removed earlier) |
| after scoring | the row leaves together, pitched by index | dissolve/exit scale |

Applied from that review:

- **The scored-row stage is gone.** The reference has no second row, so the stage that moved the
  cards into one (and, before #2744, waited for it) was the last "slow raise". The row stays in
  the play area and scoring is marked by the per-card bump.
- **The cue is the reference's**: `juice_up(0.6, 0.1)` — the 0.1 rad twist was missing — plus
  `screen_shake_add_jiggle(0.7)` on the card's own eval, not only on joker ones.
- **Discard audio is per card**, pitched `0.85 + 0.2·i/n`, which is the only cascade the
  reference actually has.

## Verification

- [x] Build passes (`make -j8 EBOOT.PBP`)
- [x] `edit-gate --budget 300` — ok (part 1: 14 suites, part 2: 12 suites)
- [ ] Emulator/hardware look — owner's pass

## Context sync

- [x] No — the animation spec's score section described the pop; the cue is now a bump, recorded here

## Notes

- #1769's reasoning ("the sidebar already shows chips and mult") was sound but the owner reads the
  per-card value as the *cause* being visible, so the floater is back by decision, anchored to its
  source rather than to the scored card only.
- Still open in #2759: the slow raise into the scored row before scoring begins. That stage has a
  pinned type table (`test_card_clock`) and two layout tests, so it is its own change.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
