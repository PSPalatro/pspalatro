---
type: doc
status: done
area: ui
tags: [hand, motion]
---

# CHG-2757-hand-cue

| Field | Value |
|-------|-------|
| Created | 2026-12-09 |
| Last updated | 2026-12-09 |
| Owner | build agent |

## Context

From the running build: **"when navigating through cards they bounce and move a lot which is very
unnatural instead of just being raised … the card should become fully visible, and if the player
selects the card it should be raised."**

Three separate causes behind one complaint:

1. The hover cue set `draw_spring.target = 1.2` — a 20% zoom. In a fan with 3–4 px of overlap a
   card that grows 20% covers its neighbours: "moves a lot".
2. The raise ran on the generic card spring (tension 800, damping 0.90/frame ≈ ζ 0.22), so a
   14 px lift overshot by about half and rang for several frames: the bounce.
3. The hand was painted in index order in all three draw passes, so the card the player was
   looking at was covered by the neighbours painted after it — "fully visible" was never a lift
   problem.

## Approach

**The cue is a raise, and the values are one pure function.** `hand_card_lift_target()`:
resting 0, navigated `HAND_HOVER_LIFT` (12 px), selected `HAND_SELECT_LIFT` (26 px);
`HAND_CUE_SCALE` is 1.0, so nothing zooms.

**It arrives and stops.** `ui_spring_update_critical()` is an exponential approach
(`value = target + (value − target)·e^(−ω·dt)`, ω = √tension) — monotonic, no overshoot — and the
hand's `draw_spring` / `y_offset_spring` use it. The generic spring, and the motions that want
its life (deal flips, the booster's rip/pop), are untouched.

**"Fully visible" is an order.** `hand_draw_order()` returns the paint order: resting cards in
fan order, then selected cards, then the focused card **last**, so nothing covers it. All three
hand passes (bodies, edition/white overlays, overlays + rings) use the same array, so a card
cannot be half on top of another.

Nothing else moves: no neighbour shuffle, no horizontal travel.

## Tasks

- [x] `src/hand_layout.h/.c`: `HAND_HOVER_LIFT`, `HAND_SELECT_LIFT`, `HAND_CUE_SCALE`,
      `hand_card_lift_target()`, `hand_draw_order()`
- [x] `src/ui.h`, `src/ui/ui.c`: `ui_spring_update_critical()`
- [x] `src/screen/ingame.c`: the update targets the pure lift with the critical spring; the three
      draw passes share the paint order
- [x] `tests/unit/test_hand_layout.c`: lift values, order (focused last, selected before resting,
      stable, no duplicates, empty hand)
- [x] `docs/changes`: this record

## Verification

- [x] Build passes (`make -j8 EBOOT.PBP`)
- [x] `test_hand_layout` passes, including `PASS: navigating raises the card and paints it last`
- [x] `edit-gate --budget 300` — see the PR
- [ ] Emulator/hardware look — the owner's pass

## Context sync

- [x] No — the animation doc already says the hand's motion is the spring's; this changes the cue,
      not the model

## Notes

- The bounce is gone from the *navigation* cue only. Deal/discard/tarot motion keeps the generic
  spring deliberately — that is where overshoot reads as weight.
- `HAND_SELECT_LIFT` is 26 px so select is unmistakably higher than hover; both are constants in
  one header, so a future dial moves both ends together.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
