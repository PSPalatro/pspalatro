---
type: change
status: archived
area: project
tags: [chg, jiggle,impulse]
created: |
---

# CHG-1486-jiggle-impulse

| Field | Value |
|-------|-------|
| Created | 2026-09-15 |
| Last updated | 2026-09-15 |
| Owner | build agent |

## Context

#1478's coverage audit found §5.6's jiggle half of the screen shake dead:
`screen_shake_add_jiggle` had a definition (`src/draw_core.c:545`) and a
declaration (`src/draw_api.h:239`) and **no caller anywhere in `src/`**, so the
accumulator — reset, decayed, snapshotted and multiplied into all three offset
terms every frame (`src/shake_math.c:20-42`, `src/draw_core.c:576`) — was
permanently zero. The audit filed it as #1486; this record closes it.

## Approach

Went back to the reference function the audit cited rather than to the port's own
structure. `card_eval_status_text` (`common_events.lua:892-895`) does two things in
one function: `juice_up(0.6, 0.1)` **and** `jiggle += 0.7`. The port inlined that
function's juice at seven sites (all tagged `#914`) and dropped the jiggle term at
every one of them — which is precisely why the accumulator had no caller.

Wired, reference line cited at each site:

- seven eval-juice sites → `screen_shake_add_jiggle(0.7f)`:
  `src/events_joker_table.c:40`, `:65`, `:91`;
  `src/joker_independent.c:176`, `:211`, `:239`;
  `src/automated_events.c:180`.
- `src/screen/booster.c:109` → `screen_shake_add_jiggle(3.0f)`.

The booster site also needed a comment corrected. The port had read
`jiggle += 3` (`game.lua:3353-3355`) and reinterpreted it as the *panel spring's*
initial velocity — `s_drop_vel = 3.0f; // jiggle += 3 (game.lua:3353-3355)`. Those
are two different quantities in the reference: `alignment.offset.y = -2.2` is the
panel's arrival, `jiggle += 3` is the shake impulse. The spring stays (it is the
panel, and it is already tuned), and the impulse is now raised for real. That also
answers #1486's third question: the booster's private motion is not a fork of the
shared accumulator and should not become one.

## Measured amplitude

The impulse magnitudes are the reference's; what they are *worth* is set by the
port's own pixel scale. Computed from the shipped terms
(`SHAKE_PX_PER_TILE = 200`, `SHAKE_VIBRATION_PX = 1.0`, coefficients 0.015/0.01,
`jiggle_snapshot*0.2` into `curr_vibration`), at `reduced_motion = false`:

| slider | amp | sway | one eval (0.7) | 6 evals (4.2) | pack drop (3.0) |
|--------|-----|------|----------------|---------------|-----------------|
| 1 (default) | 0.30 | 0.90 px | +0.25 px → 1.15 px | +0.76 px → 1.66 px | +1.09 px → 1.99 px |
| 5 | 1.50 | 4.50 px | +3.28 px → 7.78 px | +18.90 px → 23.40 px | +14.05 px → 18.55 px |
| 10 | 3.00 | 9.00 px | +12.73 px → 21.73 px | +75.60 px → 84.60 px | +54.55 px → 63.55 px |

Decay is 383 ms for a 0.7 impulse and 667 ms for a 3.0 one (`1-5dt` per tick), so
stacked evals accumulate rather than each being lost to the next.

Read: at the **default** slider a single eval is sub-pixel (+0.25 px on a 0.90 px
sway — a widened wobble, not a kick), a full hand stacks to a visible +0.76 px, and
the booster drop's +1.09 px more than doubles the amplitude, which is visible. At
the reference's own default (see Notes) the same impulses are unmissable. These are
modelled from the shipped constants, not profiled on hardware.

## Tasks

- [x] Wire the seven eval-juice sites to the accumulator
- [x] Wire the booster panel drop; correct the conflated comment
- [x] Count the impulse in the host stub and assert the gameplay hop
- [x] Record the measured per-impulse amplitude, marked modelled
- [ ] Default-shake question — recorded as an open question, not changed here

## Verification

- [x] `test_joker_effects.c` asserts the impulse reaches the accumulator
  (1 trigger, 0.7 total), not just that the math runs — `PASS: Joker independent
  → mult=2→6, jiggle impulse 0.7`
- [x] Assertion shown to have teeth: with the wired call site at
  `src/joker_independent.c` commented out, the same test aborts (rc 134) at
  exactly that case; restored, it passes
- [x] Full host suite passes: `HOST_TEST_RC=0` (1052 PASS lines)
- [x] Golden frames unmoved — captured one screen per invocation against a
  known-good runtime, budget 652 px of 130,560: title 197 (README documents 188
  for a label-only change) · ingame 84 · menu 17 and 15 on two runs · blinds 0 ·
  shop 0 · run_setup 0. A/B control: with the four `src/` files stashed the same
  frames give identical numbers, so no frame difference is attributable to the
  wiring
- [ ] Pre-merge gate passes

## Context sync

- [x] Yes — the #1478 coverage audit's §5.6 row is the context this closes; the
  audit table itself stays evidence at a revision and is not edited in place

## Notes

- **The port's default shake is 5× weaker than the reference's.** `shake_math.c`
  says "Default slider 1 → 0.3 (= reference 50)", but reference 50 is
  `50/100*3 = 1.5`, i.e. **slider 5**. Either the default or the comment is wrong,
  and the note is arithmetic, not taste. Not fixed here: it moves every existing
  shake — not just the jiggle — and is a feel decision that needs a user call.
- **The top of the slider is violent now.** At slider 10 a six-eval hand reaches
  ~85 px of offset (measured above). That is what the reference's coefficients say
  at maximum shake, and it was invisible only because the accumulator was dead. If
  it reads wrong, the knob is the jiggle coefficient (0.01), not the impulse — the
  impulse must stay 0.7/3.0 to remain the reference's number.
- `tests/unit/test_shake.c` (d) already covered the math hop (jiggle → offsets, and
  calls 0.5 px a "visible kick"). The defect was the hop *before* it — gameplay
  never raising the accumulator — so that is what the new assertion covers.
- The primitive was never untested: `test_shake.c` drove `screen_shake_add_jiggle`
  directly at four sites. "Zero callers" was true of the shipped game only, and
  #1486's wording is scoped to `src/` for that reason.
- **Two deployed dirs carry a licensed archive; only one reproduces the goldens.**
  `~/.config/ppsspp/PSP/GAME/` holds two memstick game dirs with a
  byte-identical 54,536,299-byte `Balatro.exe`: `PSPalatro-t_9516f40d` (flat
  assets drifted) and `PSPalatro-PSP-latro-1-credits-golden` (reproduces). Against
  the drifted one the menu frame reports 1423 px over tolerance; against the good
  one, 17 px. The archive's size does not identify a known-good runtime — the flat
  assets do, and `--runtime` only warns about the archive.
- **The multi-screen golden sweep flakes in this environment.** `make golden-test`
  with all six screens aborts intermittently with `HARNESS FAIL: emulator exited
  before frame dump was produced` — once on `blinds` (third), once on `menu`
  (first) in the same configuration that had just passed. Each screen run as its
  own invocation (`GOLDEN_SCREENS=<name>:<id>`) captures reliably, which is how
  the verification below was obtained. Not attributable to this change: the A/B
  control carries the same flake exposure and produced identical pixels.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
