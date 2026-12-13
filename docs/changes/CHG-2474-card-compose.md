---
type: doc
status: done
area: project
tags: [change, animation, card-transform, composition, 2474]
---

# CHG-2474-card-compose

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-20 |
| Last updated | 2026-10-20 |
| Owner | build agent |

## Context

#2473 gave the base transform one owner: the hand is laid out by
`src/hand_layout.c`, and `game_draw_ingame_hand()` reads `x/y/angle/scale` and
writes nothing. It also added the sequence seam that steps update and draw
together, because the previous event suites were green while their animations
were discarded by the renderer.

That left the second half of the defect. Pop, flip and dissolve still wrote
`draw->scale` and `draw->angle` **absolutely**, then "restored" identity:

- `EVENT_POP` wrote `scale = 1 + 0.5·2⁻¹⁰ᵗ·sin(10πt)`;
- `EVENT_POP_UP_CARD` / `EVENT_FLIP_CARD` wrote `scale = 0.15 + 0.85·|cos(πt)|`
  and `angle = 2πt`, and zeroed both at init and completion;
- `EVENT_DISSOLVE` / `EVENT_SHATTER` wrote the 1.0→0.6 shrink into `scale`;
- `EVENT_SHAKE` read, added to and damped `angle`.

Every one of those fields belongs to layout. So one animation erased another,
and the visible symptoms were the ones the parent spec names:

- the scored row is fanned by `game_set_card_scored_row_positions()` (6° per
  row step, `src/game.c:422`). The scoring "raise" is `event_add_pop_up_card()`
  (`src/events_score.c:633`), whose init zeroed `draw->angle` — so the row
  un-fanned card by card, and every card settled at 0°, not at its fan angle.
- the discard's dissolve shrink, the deal's flip pinch and the tarot pop were
  written, but the draw paths that consumed `draw->scale` were also the ones
  layout wrote, so the motions could not coexist with the base.

The juice channel (#914) was already the existence proof of the right rule:
`juice_scale` is a multiplier and `juice_angle` an addend, documented as not
clobbering `draw->scale`. #2474 extends that rule to the other four motions
rather than inventing a second one.

## Approach

**One channel per concern, composed at draw.** `struct DrawObject` gains six
fields (`src/types.h`), each owned by exactly one event family:

| Channel | Owner | Composed as |
|---------|-------|-------------|
| `pop_scale` | `EVENT_POP`; the shop row's arrange pop | multiplication |
| `flip_scale` | `EVENT_POP_UP_CARD`, `EVENT_FLIP_CARD` | multiplication |
| `flip_angle` | `EVENT_POP_UP_CARD`, `EVENT_FLIP_CARD` | addition (radians) |
| `burn_scale` | `EVENT_DISSOLVE`, `EVENT_SHATTER` | multiplication |
| `shake_angle` | `EVENT_SHAKE` | addition (radians) |
| `exit_scale` | the scoring row's terminal shrink (`events_score.c`) | multiplication |

`src/card_motion.h` is the one place that answers "what is this card painted
with": `card_motion_scale()` multiplies the scale channels,
`card_motion_angle()` adds the angle channels, and `card_paint_scale_angle()`
composes them with the base (layout) and juice. `card_draw_setup()` — the
card-body renderer used by the hand, played row and scored row — calls it, and
so does the sequence test, so the test asserts the painter's own composition
rather than re-encoding it.

A channel is neutral at its identity (1.0f scale, 0.0f angle). A scale channel
`<= 0` reads as neutral, the same guard the spring and juice channels already
carry: `struct DrawObject` is memset in tests and in slot reuse, and a card must
not vanish because a slot was zeroed. `game_init_draw_object()` restores
identity on recycle, because a dissolve-out deliberately leaves `burn_scale` at
0.6 (exactly as it used to leave `scale` at 0.6).

**No animation writes the base.** `src/entity_event.c` now contains zero
assignments to `draw->scale` / `draw->angle`. The per-frame reset writes in the
draw that defended against them were already removed by #2473; the two sides
were load-bearing only against each other, and #2474 removes the last writer of
the pattern. The event semantics are otherwise unchanged: same durations, same
curves, same completion values, same `reduced_motion` gates.

**The other DrawObject draw paths consume the channels**, because they already
consume juice: `game_draw_item_sprite()` (tarot/planet/spectral/joker),
`game_draw_ingame_hand()`'s joker and consumable rails, and the shop's `_DRAW`
macro. At rest every channel is identity, so none of this moves a settled pixel.

**The scored row's draw is named.** `game_draw_played_hand()` is the block that
used to be inline in `game_draw_ingame()`; naming it lets the sequence seam step
the scored-row draw the same way it steps the hand (spec user story 19). It is a
pure extraction — same order, same phases, same overlays.

## Measurement

The seam now records **both** transforms per painted card:

```
(frame, card, target, painted position, base scale/angle, painted scale/angle)
```

`base` is `draw->scale/angle` (layout's); `painted` is
`card_paint_scale_angle()`. Recording both is what makes the defect visible: a
painted transform alone cannot distinguish "the motion was composed" from "the
motion overwrote the base", because both paint the same number in the frame
where it happens. The pre-fix tree paints the flip perfectly — absolutely.

**Pre-fix control.** The new test compiled against `edf2edb9` (the integration
tip, where the motions still write the base) plus only the mechanical seam
(fields, header, and the named row draw). The behaviour under test is untouched:
events still write `draw->scale` / `draw->angle`.

Deal flip — the painted sample *equals* the base sample on every frame, which
is the absolute-write signature:

```
  frame  card  target(x,y)      painted(x,y)   base(sc,ang)  painted(sc,ang)
      0     0  ( 242.0, 150.0)  ( 406.0, 194.7)   1.00  0.000   1.00  0.000
      1     0  ( 242.0, 150.0)  ( 404.1, 194.2)   0.99  0.349   0.99  0.349
      5     0  ( 242.0, 150.0)  ( 390.0, 190.4)   0.70  1.745   0.70  1.745
      9     0  ( 242.0, 150.0)  ( 370.0, 184.9)   0.15  3.142   0.15  3.142
     17     0  ( 242.0, 150.0)  ( 327.5, 173.3)   0.99  5.934   0.99  5.934
     18     0  ( 242.0, 150.0)  ( 322.6, 172.0)   1.00  0.000   1.00  0.000
  painted pinch frames=5 sweep frames=16 min_scale=0.150 max|angle|=5.934
FAIL test_hand_sequence.c:287: the deal flip wrote the base transform instead of composing
      (0.987, 0.349, 1.000, 0.000)
```

Scored-row fan — the pop zeroes the fan (base \(-0.2094\) rad = \(-12°\)) before
the first painted frame, and every sample settles back to 0°:

```
  frame  card  target(x,y)      painted(x,y)   base(sc,ang)  painted(sc,ang)
      0     0  ( 207.8,  68.0)  ( 405.8, 194.2)   1.00  0.000   0.86  0.000
      8     0  ( 207.8,  68.0)  ( 368.7, 170.6)   0.15  3.142   0.16  3.168
     16     0  ( 207.8,  68.0)  ( 317.1, 137.7)   1.00  0.000   1.01  0.009
  pop pinch frames=5 rotation frames=15 base fan lost=46 (fan=-0.2094 rad)
FAIL test_hand_sequence.c:412: the scoring pop erased the scored row's fan angle
      (0.000, -0.209, 0.000, 0.000)
```

The discard shrink fails the same way (the painted shrink is real, but it was
written into the base, so it would erase any other base scale):

```
  painted shrink frames=16 min_scale=0.600
FAIL test_hand_sequence.c:346: the discard wrote the base scale instead of composing the shrink
      (0.990, -0.000, 1.000, 0.000)
```

**Post-fix.** The same three assertions pass, and the base column stays at the
layout's value while the painted column carries the motion:

```
  frame  card  target(x,y)      painted(x,y)   base(sc,ang)  painted(sc,ang)
      0     0  ( 242.0, 150.0)  ( 406.0, 194.7)   1.00  0.000   1.00  0.000
      9     0  ( 242.0, 150.0)  ( 370.0, 184.9)   1.00  0.000   0.15  3.142
     18     0  ( 242.0, 150.0)  ( 322.6, 172.0)   1.00  0.000   1.00  0.000
  painted pinch frames=5 sweep frames=16 min_scale=0.150 max|angle|=5.934
  settled: scale=1.000 angle=0.000
PASS: deal flip is painted by update+draw, base untouched
```

```
  frame  card  target(x,y)      painted(x,y)   base(sc,ang)  painted(sc,ang)
      0     0  ( 207.8,  68.0)  ( 405.8, 194.2)   1.00 -0.209   0.86 -0.209
      1     0  ( 207.8,  68.0)  ( 403.5, 192.7)   1.00 -0.209   1.14  0.137
     16     0  ( 207.8,  68.0)  ( 317.1, 137.7)   1.00 -0.209   1.01 -0.201
  pop pinch frames=5 rotation frames=14 base fan lost=0 (fan=-0.2094 rad)
  settled: angle=-0.2094 (fan -0.2094) scale=1.000
PASS: scored row keeps its fan angle through the scoring pop
```

```
  frame  card  target(x,y)      painted(x,y)   base(sc,ang)  painted(sc,ang)
      0     1  ( 284.0, 152.2)  ( 406.2, 194.7)   1.00 -0.000   1.00  0.000
     42     1  ( 284.0, 152.2)  ( 292.5, 155.2)   1.00 -0.000   0.60  0.000
  painted shrink frames=16 min_scale=0.600
PASS: discard shrink is painted by update+draw, base untouched
```

The event suites were updated to assert the channel the family owns, not the
base field: `test_flip_card`, `test_pop_up_card`, `test_dissolve`, `test_shatter`,
`test_move`, `test_automated_events`, and the two re-resolution suites whose
sentinel field was the base scale/angle. They now also assert the base stayed
put, which is the regression guard for a return to absolute writes.

## Goldens

`make golden-sweep` (PPSSPP, licensed runtime supplied locally) — every committed
screen, captured on the committed tree (source commit `292fac8c`; the run spans
the docs commits that follow it, and the menu/title re-capture below is on
`58a649b1`):

```
screens: 22 matched of 25 · 3 failing · 0 flaking (retry differed) · 0 could not run
PASS menu title ingame run_setup settings credits cashout runinfo stats
     collection collection_list collection_detail challenges profile options
     language high_scores pause booster_hand won_end lost_end deck_info
FAIL blinds  (1282 px over tolerance, max 221) — both attempts
FAIL shop    (1793 px over tolerance, max 255) — both attempts
FAIL booster (4535 px over tolerance, max 239) — both attempts
```

The three failures are **pre-existing on the integration line, not caused here**.
The same three screens were captured from a pristine `edf2edb9` build and fail
with byte-identical numbers:

```
=== base golden [blinds] ===
{"match": false, "within_tolerance": false, "max_channel_diff_any_pixel": 221, "pixels": 130560,
 "pixels_over_tolerance": 1282, "pixel_ratio_over_tolerance": 0.009819, "mean_abs_channel_diff": 0.1817}
=== base golden [shop] ===
{"match": false, "within_tolerance": false, "max_channel_diff_any_pixel": 255, "pixels": 130560,
 "pixels_over_tolerance": 1793, "pixel_ratio_over_tolerance": 0.013733, "mean_abs_channel_diff": 0.3238}
=== base golden [booster] ===
{"match": false, "within_tolerance": false, "max_channel_diff_any_pixel": 239, "pixels": 130560,
 "pixels_over_tolerance": 4535, "pixel_ratio_over_tolerance": 0.034735, "mean_abs_channel_diff": 0.8709}
```

`booster`'s 4535 px is the exact number CHG-2473 recorded for the stale
`booster:9` on this same line. `check-golden-fixtures` reports these three (and
twelve more) as presumed stale: their anchors predate commits that touched the
code they draw, and re-recording needs a runtime. No golden was re-recorded by
this change, because no screen moved: at rest every motion channel is identity.

The build number is derived from the commit count, so the menu and splash
labels change when this branch commits. Both were re-captured on the committed
tree and still pass within tolerance (`menu` 8 px / ratio 6.1e-05, `title`
246 px / ratio 0.0019). Nothing is re-recorded for that: the label difference is
the version stamp speaking, not the card transform. **No golden was moved by
this change.**

## Tasks

- [x] Add `src/card_motion.h`: one composition rule (scale product, angle sum)
- [x] Add the six motion channels to `struct DrawObject` and reset them in
      `game_init_draw_object()`
- [x] Move `EVENT_POP`, `EVENT_POP_UP_CARD`, `EVENT_FLIP_CARD`, `EVENT_DISSOLVE`,
      `EVENT_SHATTER`, `EVENT_SHAKE` and the shop arrange pop onto their channels
- [x] Move the scoring row's terminal shrink onto `exit_scale`
- [x] Compose the channels in `card_draw_setup`, `game_draw_item_sprite`, the
      ingame joker/consumable rails and the shop `_DRAW`
- [x] Name the played-row draw (`game_draw_played_hand()`) for the seam
- [x] Extend `test_hand_sequence.c` with painted/base assertions for the deal
      flip, the discard shrink and the scored-row fan
- [x] Update the event suites to assert their channel and the untouched base
- [x] Prove the flip and the scored-row fan fail on the pre-fix tree (verbatim
      above)
- [x] Update `docs/design/animation-timing.md` and the in-game spec's helper list

## Verification

- [x] `make` (PSP unity build + deploy) — exit 0
- [x] `make -C tests/unit run` — exit 0, all suites passed, 77 checks
- [x] Pre-fix controls fail and post-fix controls pass (verbatim above)
- [x] `make golden-sweep` — exit 1: 22/25 match; the 3 failures (`blinds`, `shop`,
      `booster`) fail identically on `edf2edb9`, so nothing moved (above)
- [x] `make pre-merge-check` — exit 0, every step passed (clean build, unit
      suite via `make test`, cppcheck, per-file dev build, memory budget, asset
      gates, DISC_ID isolation, docs corpus). **There is no golden step in this
      line's pre-merge gate** — #2480 added one on `main` only; the pixel verdict
      above was run by hand with `make golden-sweep`.

## What I did not establish

- **A scoring-time pixel golden.** No committed golden captures a scoring tick,
  so the fan-through-the-pop result is asserted by the sequence seam, not by
  pixels. The settled frames it does cover are unchanged.
- **Overlay geometry during a motion.** `card_get_draw_rect()` still composes the
  base scale and idle breath but not juice or the new motion channels, so the
  selection ring/badge/seal do not shrink with a dissolving or flipping card.
  That is the pre-existing treatment for juice; making the chrome follow every
  motion is a separate visual decision, and changing it here would add
  mid-animation pixel churn the ticket did not ask for.
- **Device feel.** The motion is proven to reach the paint stream; no hands-on
  PPSSPP play-through was done beyond the golden captures.

## Notes

- The shop's `_DRAW` consumes the motion channels now (it already consumed
  juice). Two animations that were written and discarded there become visible:
  the voucher-purchase row pop (`event_func_arrange_cards`, shop singles) and
  the shrink half of a sold item's dissolve. Settled frames are unchanged, and
  no golden moved; this is the uniform application of the composition rule, not
  a retune.
- `exit_scale` is separate from `burn_scale` because the scoring exit runs a
  20-frame interpolate to zero and the sweep then starts a dissolve; sharing one
  channel would have the two events overwrite each other, which is the defect
  this ticket removes.
- This line predates #2479, so the change-row convention here is the historical
  `docs/changes/INDEX.md` table. CHG-2474 is below that cutover, where #2479's
  own rule 4c keeps ids ≤ 2479 in the table and accepts them after the merge.
- The change record's citation fix: `docs/card_rendering.md` named
  `game_draw_card()` at `draw_gameplay.c:201`, which only matched the prefix of
  `game_draw_card_frame()`; the shifted line made the stale citation fail, and
  it now names the real definition (`card_render_atlas.c:181`).

## See Also

- [[docs/changes/CHG-2473-card-transform.md|CHG-2473]] — the base transform and
  the sequence seam this builds on
- [[docs/design/animation-timing.md|Animation Timing Spec]] — §4 motion
  composition
- [[docs/design/specs/ingame.md|In-Game Screen Spec]] — direct-draw hand and row
- [[docs/card_rendering.md|Card Rendering]] — the card draw path
