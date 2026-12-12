---
type: doc
status: done
area: project
tags: [change, animation, layout, card-transform, 2473]
---

# CHG-2473-card-transform

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-19 |
| Last updated | 2026-10-19 |
| Owner | build agent |

## Context

The hand layout was recomputed **inside the draw**, every frame. Phase 0 of
`game_draw_ingame_hand()` wrote `final_x/final_y` for every hand card and reset
`scale` to `1.0` and `angle` to `0` before painting. That made the renderer the
update as well as the renderer, and it ran over every motion aimed at a hand
card: the deal's flip pinch, the discard shrink and the tarot pop were written
by their events and then overwritten before the frame was submitted. The event
suites stayed green because they never call the draw — "looks right in the
test, wrong on the PSP".

A second, linear-spread layout lived in `src/game.c`
(`game_set_card_hand_positions()`, `(i+1)/(count+1)` across `DRAW_HAND_WIDTH`).
Its only production caller was the render-test preset, which the fan overrode
on the next frame, and one host test re-encoded its formula. Nobody on screen
used it, so it was a layout that tests and the preset believed was real.

The other half of the defect is the `g_hand_y` indirection. `game_set_hand_y()`
was set for the scoring phase (`DRAW_HAND_Y_IN_SCORE`) and the booster hand
(`DRAW_HAND_Y_IN_BOOSTER`), and the arrange path consumed it — but the draw
hardcoded `DRAW_HAND_Y`, so the hand never moved. Setting it meant nothing on
screen.

## Approach

**One named module owns the base transform.** `src/hand_layout.c` answers
"card at index `i` of `count` in this area — position and angle", with the
spread, the clamped span and the parabola inside it. The arithmetic is the
shipped fan moved out verbatim (including the fact that the edges sit on the
baseline and the centre dips `HAND_FAN_Y_RISE`, which the old inline comment
described backwards). `HAND_FAN_ANGLE` stays `0.0f`, the PSP
`GU_TRANSFORM_3D` workaround, but the value now belongs to the layout.

**The owners split by concern.**

- `game_update_ingame_hand()` (new, called from `game_update()` after the
  automated events and before `event_run()`) applies the layout to the
  movement-spring targets, ticks the hover/select springs, and snaps under
  `reduced_motion`. It deliberately does **not** write `angle` or `scale`.
- `game_set_card_hand_final_positions()` — the arrange path — applies the
  same slots and writes the base angle on layout changes only.
- `game_draw_ingame_hand()` reads `draw->x/y/angle/scale` and paints. It
  writes no targets and resets neither scale nor angle.

**The legacy layout is deleted.** `game_set_card_hand_positions()` and its
declaration/weak stubs are gone. The render preset in `src/main.c` calls the
real layout and parks the springs on it for a settled dump; the ingame test
calls `hand_layout_fan_slot()` instead of re-encoding a formula.

**The sequence seam.** `tests/unit/test_hand_sequence.c` steps `event_run()`
(update) and `game_draw_ingame_hand()` (draw) together and records, through a
strong `game_draw_card_body()` stub, the ordered list
`(frame, card, target, painted position, scale, angle)`. It asserts the list is
ordered and that the deal flip reaches the paint stream as a pinch
(`scale < 0.5`) and a sweep (`|angle| > 0.5`), then finishes at identity.
`tests/unit/test_hand_layout.c` asserts the module's interface directly.

## Measurement

The pre-fix tree (sequence assertions compiled against `0ca00ec1`, before the
draw stopped writing) records the flip as invisible — the target is the fan,
the card is gliding to it, and the painted transform is identity every frame:

```
  frame  card  target(x,y)      painted(x,y)     scale   angle
      0     0  ( 242.0, 150.0)  ( 405.7, 194.7)   1.00   0.000
      9     0  ( 242.0, 150.0)  ( 368.9, 184.9)   1.00   0.000
     18     0  ( 242.0, 150.0)  ( 321.5, 172.0)   1.00   0.000
  painted pinch frames=0 sweep frames=0 min_scale=1.000 max|angle|=0.000
FAIL: the deal flip never reached the frame (pinch frames=0, sweep frames=0,
      min_scale=1.000, max|angle|=0.000)
```

Post-fix the same sequence shows the pinch and sweep:

```
      0     0  ( 242.0, 150.0)  ( 406.0, 194.7)   1.00   0.000
      9     0  ( 242.0, 150.0)  ( 370.0, 184.9)   0.15   3.142
     18     0  ( 242.0, 150.0)  ( 322.6, 172.0)   1.00   0.000
  painted pinch frames=5 sweep frames=16 min_scale=0.150 max|angle|=5.934
  settled: scale=1.000 angle=0.000
PASS: deal flip is painted by update+draw
```

Settled frames were checked with the golden gate (PPSSPP, runtime supplied
locally): `ingame:2`, `pause:13` and `deck_info:17` are **pixel-identical**
(`max_channel_diff_any_pixel` 0, `pixel_ratio_over_tolerance` 0.0).

Two screens move, and one of them already failed before this change:

| Screen | Result | Cause |
|--------|--------|-------|
| `booster:9` | FAIL before and after, same numbers (`4535` px, ratio `0.034735`) | Pre-existing stale golden on `integ/card-transform`; not this change |
| `booster_hand:14` | Was PASS on the base, now moved | The hand now honours `DRAW_HAND_Y_IN_BOOSTER` (100) instead of the draw's hardcoded `DRAW_HAND_Y` (150); the diff vs base is confined to `y=100..147`, `x=171..401` — exactly the hand cards |

`booster_hand:14` is re-recorded, anchored at the source commit. That is the
stated reason for the golden move: the hand's baseline was dead while the draw
owned the layout, and honouring it is the resolution of the `g_hand_y`
indirection (spec #2472, user story 16).

## Tasks

- [x] Add `src/hand_layout.{c,h}`: area → slot, with spread, clamp and parabola
- [x] Split the hand's per-frame layout/spring work into `game_update_ingame_hand()`
- [x] Make `game_draw_ingame_hand()` read the transform and write no targets
- [x] Delete `game_set_card_hand_positions()` and its declarations/stubs
- [x] Move the render preset (`src/main.c`) and the ingame test to the real layout
- [x] Add `tests/unit/test_hand_layout.c` (module interface)
- [x] Add `tests/unit/test_hand_sequence.c` (update+draw ordered list)
- [x] Prove the sequence fails on the pre-fix tree for the deal flip
- [x] Wire `game_update_ingame_hand()` into `game_update()` before `event_run()`
- [x] Re-record `booster_hand:14` for the hand-baseline fix
- [x] Update `docs/card_rendering.md`, `docs/design/specs/ingame.md`,
      `docs/design/animation-timing.md`, the C API reference and the diagram source

## Verification

- [x] `make -C tests/unit run` — exit 0, all suites passed (includes the two new
      suites and `check-phase`/`check-color-constants`)
- [x] `make` (PSP unity build + deploy) — exit 0
- [x] New sequence test fails on the pre-fix tree and passes after (verbatim above)
- [x] `make golden-test GOLDEN_SCREENS=ingame:2` — PASS, 0 differing pixels
- [x] `make golden-test GOLDEN_SCREENS=pause:13` — PASS, 0 differing pixels
- [x] `make golden-test GOLDEN_SCREENS=deck_info:17` — PASS, 0 differing pixels
- [x] `booster:9` fails identically on `github/integ/card-transform` before this
      branch — diagnosed as stale, not caused here
- [x] `make pre-merge-check` — exit 0, run after the source commit and again
      after merging `github/integ/card-transform` into the branch (it was
      already up to date; both runs passed all steps)
- [x] `make -C tests/unit check-golden-fixtures` — exit 0; the `booster_hand`
      anchor names `925b652a`, the source commit, and is accepted as an
      ancestor of the commit under test

## What I did not establish

- **A full golden sweep.** `booster:9` is stale on the integration branch and
  fails with the same numbers before and after this change; the sweep was not
  run to completion, so other pre-existing stales may exist. This branch only
  re-recorded the one screen it moved (`booster_hand:14`).
- **Scoring-time pixels.** The hand now honours `DRAW_HAND_Y_IN_SCORE` (174)
  during scoring; no committed golden captures a scoring tick, so that motion
  is asserted by the update path but not by pixels.
- **The scored-row fan and the discard shrink** are the same defect class but
  are not in this ticket's seam; only the deal flip is proven end to end here.
  The draw no longer resets scale/angle for any of them, but a sequence test
  per flow belongs to the sibling tickets.
- **Device feel.** No PPSSPP hands-on play-through was done beyond the settled
  golden captures.

## Context sync

- [x] Yes — updated:
  - [x] `docs/card_rendering.md` — the hand fan is now the layout module; the
        legacy linear spread is recorded as deleted
  - [x] `docs/design/specs/ingame.md` — the hand helpers and the draw's role
  - [x] `docs/design/animation-timing.md` — fan/spring citations moved to
        `hand_layout.c` / `game_update_ingame_hand()`
  - [x] `docs/architecture/c-api-reference.md` — dropped the deleted function
  - [x] `docs/architecture/diagrams/*.svg` — regenerated from
        `tools/diagrams/card_system.py` (citations now name the layout module)
  - [x] `bash scripts/check-context.sh` — run by `make pre-merge-check`

## Notes

- `g_hand_y` was resolved by **honouring** it, not deleting it. The field is a
  real layout input for scoring (`DRAW_HAND_Y_IN_SCORE`) and the booster hand
  (`DRAW_HAND_Y_IN_BOOSTER`); the draw was the only thing ignoring it.
- The layout's parabola is `-4*y_rise*(t*t - t)`: the **edges** sit on the
  baseline and the **centre** is one rise lower. The old inline comment ("0 at
  center, max at edges") had it backwards; the arithmetic was shipped unchanged
  and the test now pins it.
- The clamp's contract is the span of card **left edges** (area width minus one
  card width). It keeps the last card off the deck column for the shipping
  spread up to eight cards; above eight the shipped fan overlaps and this change
  deliberately does not retune it, because a layout move must be pixel-identical
  at rest.
- The draw's phase-0 spring tick moved from after `event_run()` to before it.
  At rest the spring value is its target, so settled frames are identical; during
  a glide the spring is one phase fresher, which is the point of moving it out
  of the renderer.

## See Also

- [[docs/changes/CHG-2429-sfx-position-overflow|CHG-2429]] — the record shape
  this one follows
- [[docs/design/animation-timing.md|Animation Timing Spec]] — §4 hand rows
- [[docs/card_rendering.md|Card Rendering]] — the hand fan layout
- [[docs/design/specs/ingame.md|In-Game Screen Spec]] — direct-draw hand
- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
