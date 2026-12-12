---
type: change
status: archived
area: project
tags: [chg, anim,pulse,wavefront]
created: |
---

# CHG-1623-anim-pulse-wavefront

| Field | Value |
|-------|-------|
| Created | 2026-09-19 |
| Last updated | 2026-09-19 |
| Owner | build agent |

## Context

#1481 landed §5.8's `float` + `bump` (`CHG-1481-text-float-bump.md`), #1562 `rotate`
(`CHG-1562-rotate.md`) and #1614 `pop_in`/`pop_out` (`CHG-1614-anim-pop-in.md`). `pulse` is the last
of the six rows without a C home, and this is slice 4 of #1481 (#1623).

The port *did* have a counter pulse: #1543 wired the reference's two triggers onto the sidebar and
implemented the effect as a `text_size` pulse of the whole label. The triggers were right (which
text, on what change, with which amount); the curve was an approximation, and the approximation is
visible — the reference's number **ripples**, the port's number **swells**.

The reference (`engine/text.lua`):

```lua
-- :216-225  pulse, per letter k
if self.config.pulse then
    letter.scale = letter.scale + (G.SETTINGS.reduced_motion and 0 or 1)*(1/self.config.pulse.width)*self.config.pulse.amount*(math.max(
            math.min((self.config.pulse.start - G.TIMERS.REAL)*self.config.pulse.speed + k + self.config.pulse.width,
                     (G.TIMERS.REAL - self.config.pulse.start)*self.config.pulse.speed - k + self.config.pulse.width + 2),
            0))
    letter.r = letter.r + (G.SETTINGS.reduced_motion and 0 or 1)*(letter.scale - 1)*(0.02*(-#letters/2 - 0.5 + k))
    if self.config.pulse.start > G.TIMERS.REAL + 2*self.config.pulse.speed*#letters then self.config.pulse = nil end
end
-- :247-255  the declaration
function DynaText:pulse(amt)
    self.config.pulse = {speed = 40, width = 2.5, start = G.TIMERS.REAL, amount = amt or 0.2, silent = false}
end
```

Three things #1623 asks the implementer to find rather than guess, all now pinned from the shipped
archive:

- **What it is consumed as: `letter.scale`, a per-letter size about the glyph's own centre, plus a
  tilt.** The draw multiplies by `real_pop_in*letter.scale*self.scale` with `ox/oy = half the
  letter's dims` (:304-307), and `letter.r` (:303) is the rotation. `letter.scale` is reset to 1
  each frame (:214) and is a **different variable** from the reveal (`real_pop_in`, :296) — which is
  why `float`'s `60*(letter.scale-1)` term (:234) reads the pulse and not the reveal.
- **`reduced_motion` gates it completely** — both the scale (:217) and the tilt it induces (:221).
  That is the asymmetry with `pop_in`/`pop_out`, which carry no such factor at all (:187-194).
- **It has no state of its own beyond its launch second.** `pulse()` stamps `start = REAL` and fixes
  speed 40 / width 2.5; the wave is a pure function of `(start, REAL, k)`.

## Approach

**API** (`src/text_effect.h`) — one bit, `TEXT_EFFECT_PULSE` (the header already reserved the slot),
plus the declaration the formula needs on `struct TextEffects`: `pulse_start_sec` (the reference's
`pulse.start`), `pulse_amount` (`amt or 0.2`), `pulse_speed` (40) and `pulse_width` (2.5). The
caller owns the launch second, the same contract `pop_in` already uses; the renderer still keeps no
state. Defaults leave the effect inert (`amount = 0`), so nothing that does not opt in changes.

`text_effect_evaluate` grows one pure block (`src/text_effect.h:145-154`) that computes the
triangular window `max(min(head, tail), 0)`, turns it into `letter.scale = 1 + window/width*amount`,
and adds the tilt `(letter.scale-1)*0.02*(-N/2 - 0.5 + k)` — note **no `/N`**, unlike the `rotate`
fan, because :221 does not divide. The block runs **first**, because `letter.scale` is what the
float row consumes.

Two consequences of doing it faithfully, both of which the earlier records had to leave open:

- **`float`'s `60*(letter.scale-1)` term is now live.** `CHG-1481` recorded it as zero "because
  `letter.scale` is 1 in this slice": the term was transcribed but inert, since nothing could move
  `letter.scale`. `pulse` is what moves it, so the term is added to the float row
  (`src/text_effect.h:171`). Labels with no pulse are unaffected to the bit (`letter_scale == 1`).
- **`pop` and `pulse` multiply, they do not override.** They are two different variables in the
  reference (`real_pop_in` × `letter.scale`), so the transform's `scale` is now their product and
  the pop arm writes a local `pop_scale` (`src/text_effect.h:211`). `CHG-1614`'s behaviour is
  unchanged — with no pulse bit set the product is `pop_scale * 1.0f`.

**Where the declaration lives.** A wave is armed by a *trigger*, which is the caller's, and it must
survive the frame it was armed in — so it belongs on the node, not in the draw. `struct UINode`
gains `text_pulse_amount` and `text_pulse_start_sec` (`src/ui.h:79-80`), and `ui.h` gains the single
node→effects conversion (`ui_node_text_effects`, `src/ui.h:175`) that `ui_draw_leaf` uses
(`src/ui/ui.c:628`). Putting that conversion in the header is deliberate: it is the one place the
node's declaration crosses into the effect, and a host suite can assert it without a renderer.
`CHG-1614` noted that the node path could not express `pop_in` "because the renderer owns no state":
the fix is this shape, and `pop_in` could now ride it too (not in this slice).

**Wiring: the two reference sites the port already owns** (`src/ui/sidebar.c`). #1543's triggers are
kept exactly — hand name changes, chip total updates, each with the reference's amount — and the
node is now *armed* instead of scaled: `sidebar_pulse_arm()` (`:170`) stamps
`text_pulse_start_sec = g_real_time_sec` and the amount on the changing frame, and the effect plays
out from the declaration. The `SIDEBAR_PULSE_TICKS` countdown, `sidebar_pulse_factor()` and
`sidebar_pulse_apply()` are **deleted**, and `sidebar_pulse_arm` writes nothing to `text_size`: the
wave no longer moves the label's layout, which the old approximation could not avoid. The third
node (mult) keeps the port's own 0.3 amount.

**Not in this slice:** `G.FUNCS.text_super_juice` (`button_callbacks.lua:1898-1904`, the score
chips' quiver+pulse), the screenwipe message (`:3052`) and the attention text
(`UI_definitions.lua:909,916`) — none has a port draw site yet. Also out: the sandbox
`G.FUNCS.pulseme` (`game.lua:1313`), which is authoring UI rather than game feedback.

## Measured

The wave has no standing amplitude: at width 2.5 the triangle's crest is `width + 1 = 3.5` letters
wide, so the peak is `1 + 1.4*amount` **on one letter**, and the crest advances one letter per
`1/speed` second.

| quantity | value |
|----------|-------|
| crest peak, `amount = 0.5` | `1.7×` on a single letter (vs the retired approximation's `1.5×` on every letter) |
| crest speed | 40 letters/s — 0.263 s to cross a 6-glyph label |
| `float`'s pulse term, `amount = 0.5` | up to **3.56 px** of vertical shift, against float's own ~1.09 px |
| tilt on the crest, `amount = 0.5` | `0.02*(letter.scale-1)*(-N/2 - 0.5 + k)` — up to **2.0°** at the first letter of a 6-glyph label (4.4° at 12), no `/N` |

The numbers are printed by the host suite so a sequence capture has something to compare against;
the mid-flight px figures are the same `TEXT_EFFECT_PIXELS_PER_TILE` calibration the other rows use.

## Tasks

- [x] `TEXT_EFFECT_PULSE` and the start/amount/speed/width declaration
- [x] Pure evaluation of the window, the scale and the induced tilt; reference `reduced_motion` gate
- [x] `float`'s `60*(letter.scale-1)` reads the pulse scale; `pop` × `pulse` compose
- [x] Tilted glyphs route through the rotated submission path; layout/advance untouched
- [x] Node-side declaration (`struct UINode`) and one conversion helper used by the draw
- [x] Sidebar arms the wavefront on #1543's triggers, replacing the `text_size` approximation
- [x] Host checks (q)-(t) with an independent transcription, five teeth-checked mutants
- [x] Change record + INDEX row; two dated doc corrections
- [ ] The three remaining `pulse` sites (score-chips juice, screenwipe message, attention text)
- [x] Golden frames for the four sidebar screens — run, exit 0 (see Verification)
- [ ] Sequence frames for the wave itself (event-triggered, ~0.26 s window — the sequence-golden gap is #1479)

## Verification

**Claim lease.** `bash scripts/issue-lease.sh claim 1623 …` printed `FAIL: could not push claim ref
for issue #1623`, and unlike the earlier records' reproductions the ref did **not** land this time:
`git ls-remote github refs/heads/claims/issue-1623` is empty and `status 1623` reads `unclaimed`. The
documented secondary guard was used (`gh issue edit 1623 --add-label in-progress`), and no other
branch or PR touches the issue (it was filed by this lane minutes earlier).

**Host suite** — `make -C tests/unit clean && make test` on this branch merged up to `github/main`
at `59589cbc` (15 commits in): `All suites passed`, exit 0, **1220 `PASS`/`OK` lines** across the 80
suites `check-test-targets` reports, and the log's only `FAIL` string is a suite's own
`PASS: produced no FAIL` line. The text-effects suite prints (a)-(t), the new ones:

```
PASS (q): pulse wavefront per letter (crest k=1 → k=2, peak 1.650), off-wave bit-static
PASS (r): FLOAT|PULSE carries 60*(letter.scale-1) (3.56 px of shift off the float alone)
PASS (s): reduced_motion zeroes the wavefront — static quads, no tilt
PASS (t): POP_IN|PULSE compose (reveal × letter.scale) at 2 sampled glyphs
pulse at amount 0.5 / width 2.5: crest peak 1 + 1.4*amount = 1.70 on one letter, crossing 6 glyphs in 0.263 s
```

(q)-(t) compare against an **independent transcription** of :216-221 and :247-255
(`ref_pulse_scale`/`ref_pulse_rotate` in the test), never against a call into
`text_effect_evaluate`, so they cannot pass by agreeing with themselves. (q) pins the properties
the retired approximation could not have: the crest **moves** (argmax k=1 → k=2), the glyphs off the
wave are the static quads *to the bit*, a wave that has crossed the string is opt-out, and a wave
armed for a later second is inert. (q) also walks the two submission paths together, because a
tilted glyph is submitted rotated: the boxes are matched in glyph order regardless of which path
each went down.

`test_sidebar`'s two counter cases now assert the *declaration* rather than a size: the amount is
the reference's (0.5 / 0.2), the launch second is the frame's `g_real_time_sec`, `text_size` never
moves, feeding the same value again does not re-stamp the launch, and the declaration fed through
`ui_node_text_effects` evaluates to a crest that settles. Its opt-in table moves ud 6/7/8 to
`FLOAT|PULSE`.

**Teeth** — five, each on the shipping code and each reverted after the run:

| break | result |
|-------|--------|
| the window loses its trailing edge (`fmin(head, tail)` → `head`, `src/text_effect.h:150`) | check (q) aborts — `Assertion failed: (fabs((double)box.w - (double)stat[k - 1].w * want_scale) < 1e-4), file test_text_effects.c, line 788`, `RUN_EXIT=134` |
| float drops `60*(letter.scale-1)` (`src/text_effect.h:171`) | check (r) aborts — `Assertion failed: (fabs(got - want) < 1e-3), line 864`, `RUN_EXIT=134` |
| the pulse loses its `reduced_motion` factor (`src/text_effect.h:146`) | check (s) aborts — `Assertion failed: (t.scale == 1.0f && t.rotate == 0.0f), line 913`, `RUN_EXIT=134` |
| the two multipliers compose additively instead of multiplying (`src/text_effect.h:211`) | check (t) aborts — `Assertion failed: (fabs((double)box.w - (double)stat[k - 1].w * want) < 1e-4), line 957`, `RUN_EXIT=134` |
| the sidebar arms without a launch stamp (`src/ui/sidebar.c:174`) | `test_sidebar` aborts — `Assertion failed: (chips->text_pulse_start_sec == (double)g_real_time_sec), file test_sidebar.c, line 431`, `RUN_EXIT=134` |

Line numbers are the merged tree's, and every mutant was built with `make -C tests/unit clean`
first — without it the header mutation is invisible to make and the mutant "survives" (see Merged
base).

**Other gates** — `PSP_LATRO_SKIP_CPPCHECK=1 scripts/pre-merge-check.sh` re-run on this branch's
merged tree: **16 steps PASS, 1 FAIL**, and the one failure is Step 0h (see below). Passing:
`check-chg-record` (1 record, 1 row added), `check-context`, `check-assets`, `check-textures`,
`check-reachability`, `check-asset-pipeline`, DISC_ID isolation, `check-test-reachability`,
`check-conflict-markers` (both the index and the committed tree), `doc-status.py --check`,
`make clean && make`, `make test-visual`, `make check-dev-build` and `make test`; memory budget
13377 KB free against 11776 KB.

**One gate was red, and it was not this branch's — it is now green.** Step 0h reported
`unindexed: docs/changes/CHG-1615-lease-false-failure.md is not named by docs/changes/INDEX.md`.
It reproduced on a pristine `github/main` worktree — the record file had landed there without its
INDEX row. It was deliberately **not** repaired here (the row belonged to the lane that owned that
record, and a second copy added by this branch would have collided with theirs on the next
`INDEX.md` append). While this branch was in flight, that lane landed the row itself as #1637
(`5df824d4`, merge `8c88915e`, `CHG-1637-restore-chg-row.md`), and this branch merged it. Both
gates are green on the merged tree: `scripts/check-chg-record.sh` exit 0 and
`python3 scripts/check-doc-index.py` exit 0 (`docs corpus ok: 91 document(s)`), verified both here
and on a pristine `github/main` checkout of `8c88915e`.

**Golden frames — run, and green.** The runtime this worktree's own deploy dir lacks was available
on this machine: `~/.config/ppsspp/PSP/GAME/PSPalatro-verify-main` carries the archive
(`Balatro.exe`) and the flat assets, which is the README's "Running it locally" escape hatch. So
this is not the usual "cannot run here":

```
make golden-test GOLDEN_RUNTIME=$HOME/.config/ppsspp/PSP/GAME/PSPalatro-verify-main \
     GOLDEN_SCREENS="blinds:1 ingame:2 shop:3 cashout:7"      # the four screens whose golden.json
                                                              # `sources` name src/ui/sidebar.c
```

**exit 0** — `GOLDEN PASS` on all four, and `check_distinct.py` over `GOLDEN_ALL_SCREENS` reports
9 screens / 9 distinct frames.

| screen | pixels over tolerance | ratio (budget 0.005) | mean abs channel diff |
|--------|----------------------:|---------------------:|----------------------:|
| blinds | 325 / 130560 | 0.002489 | 0.089 |
| ingame | 312 / 130560 | 0.002390 | 0.0898 |
| shop | 118 / 130560 | 0.000904 | 0.0387 |
| cashout | 1 / 130560 | 0.000008 | 0.0004 |

The sub-tolerance residue is **not this change's**: the same two screens captured from a pristine
`github/main` worktree (`8c88915e`, `GOLDEN_SCREENS="blinds:1 ingame:2"`) return the *identical*
figures — blinds 325 / 0.002489 / 0.089 and ingame 312 / 0.002390 / 0.0898 — because the compared
goldens were recorded on an older build and the frames carry a build stamp. That is the control
this change needed: at frame 120 the per-letter wavefront moves no pixel that the retired
label-wide `text_size` pulse did not, and the four sidebar screens still match.

What the goldens cannot show is the wave itself — it is event-triggered with a ~0.26 s window, and
frame 120 has no wave in flight on any of these screens. The positive evidence for the *motion* is
the host suite's captured quads ((q)-(t)); what a fixed frame *can* witness is the negative — an
armed node at rest draws exactly the static quads, which is what (q)'s settled/armed cases and (s)
assert. Sequence frames for the live wave remain #1479's gap, the same one `CHG-1481`, `CHG-1562`
and `CHG-1614` record.

**Drift heuristic.** `golden.json` lists `src/ui/sidebar.c` among the `sources` of those four
screens, so #1600's report flags them as presumed stale — that is a report, not a gate, and the run
above is the answer to it. No re-record is needed: the frames match.

**Idle cost.** The wave costs no frames: `graphics_text_per_letter` returns false for a pulse-only
node under reduced motion, and the evaluator is a handful of `fmin`/multiplies per glyph on the
existing per-letter loop, not a new pass. This is the "one batched pass" the issue's open design
question anticipated — the transform is computed inside the loop that already walks the characters,
and the only new submission is the already-existing rotated path for a tilted glyph.

## Merged base

The branch was cut at `35e91383` and carries three merges of `github/main` taken before the PR:
`2a5e0276` (then at `59589cbc`, 15 commits), `61c22ce4` (then at `18881e67`, 23 from the cut) and
`dcaee9e5` (then at `8c88915e`, 25 — that one is the merge that took #1637's INDEX row, and with it
Step 0h from red to green). The only file that ever conflicted is `docs/changes/INDEX.md`, both
sides appending to the same table, resolved by union each time — the base's rows are kept verbatim
and this record's row is added exactly once. Verified with `comm -13` against
`git show github/main:docs/changes/INDEX.md`: the diff adds this record's row and removes nothing.
(Main carries the `CHG-1549-chip-popup-chips2.md` row **twice**; the merges keep main's bytes
rather than silently repairing a pre-existing duplicate inside an unrelated landing.)

Gates were re-run after each merge; the numbers above are the third (final) merged tree's, where
every step of `scripts/pre-merge-check.sh` passes except the ones listed there and `make test`,
`make check-dev-build` and `make golden-test` are green.

**One trap worth naming for the next lane.** `tests/unit/Makefile`'s hand-written link sets list
*`.c` files only* (`TEF_SRCS = test_text_effects.c test_stubs.c`), so a mutation of a **header**
leaves the previously built binary untouched — `make -C tests/unit test_text_effects` then re-runs
the *clean* binary and the teeth check passes for the wrong reason. The first teeth run of this
slice did exactly that (four mutants "survived"), and the fix is `make -C tests/unit clean` before
each mutant, not a rebuild. The same stale binary then poisoned a later `make test` in this
worktree (the TEF target was never rebuilt after the source was restored), which is why the numbers
above come from a run started with an explicit `clean`.

## Context sync

- [x] No — `docs/animation-requirements.md` §5.8 remains the source for the formulas; this record
  cites it and adds two dated corrections where the prose described the retired mechanism:
  §5.8's row-3 note (the counters pulse) and the 2026-09-15 coverage snapshot.
  - Still unrepaired, deliberately (doc lanes own the corpus): §5.8's preamble says the six effects
    are "all gated by `reduced_motion`", which is false for `rotate`'s fan (:215) and
    `pop_in`/`pop_out` (:187-194); and four rows' evidence cells cite the archive 1-9 lines above
    where this machine's copy puts the code (`float`/`bump`/`rotate`/`pulse` at `:234`/`:235`/`:215`/
    `:216-225`, table says `:225`/`:11,:226`/`:214`/`:215-222`). Both were flagged by
    `CHG-1562`/`CHG-1614` and are one doc change, not this slice's.

## Notes

- **The pulse is a timestamp, not a countdown.** The arm is written once, on the changing frame, and
  never cleared: the effect is inert before its start and inert again once the wave has passed, so
  "armed" is not a state the draw has to unwind. That is why the tests assert the *effect* settling
  rather than the field resetting — the field legitimately outlives the wave, and every restore of
  the old countdown shape would have re-introduced a per-frame counter, which #1070 forbids.
- **The reference's expiry rule (:222-224) is not ported.** `pulse.start > REAL + 2*speed*#letters`
  drops a launch scheduled far in the future; `pulse()` never schedules one (it stamps `REAL`). The
  rule is the caller's state, and a future start is already inert in a stateless evaluator.
- **`width == 0` is treated as inert.** The reference divides by `pulse.width` (:217) and would
  produce `inf`; `pulse()` never sets 0, so this is a degenerate-input guard in the same spirit as
  the zero `bump_rate` the float row already documents.
- **The third node's amount (0.3) is the port's.** The reference pulses the hand name (0.2) and the
  chip total (0.5) only; #1543 added the mult node between them and this record keeps its amount
  rather than silently dropping a landed behaviour.
- **The `chips2` sound is still absent** — it belongs to #1549's sound map work, not to the curve.
- **References read from the licensed archive** (gitignored; here recovered from this repo's own
  `game_unpacked/engine/text.lua` history, since the archive is not present in the worktree):
  `engine/text.lua` (:10, :187-194, :214-225, :234-235, :247-255, :270, :296, :302-309, :247-255),
  `functions/common_events.lua` (:548-556), `functions/button_callbacks.lua` (:1898-1904, :3050-3054),
  `functions/UI_definitions.lua` (:909-916), `game.lua` (:1313).

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
