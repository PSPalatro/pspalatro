---
type: change
status: done
area: game
tags: [chg, game, booster, animation, focus-zone, 2034, 1782]
created: |
---

# CHG-2034-booster-opening-beat

| Field | Value |
|-------|-------|
| Created | 2026-10-02 |
| Last updated | 2026-10-02 |
| Owner | build agent |

## Context

Opening a booster pack landed on a screen that was already fully laid out. There
was no moment: no sealed pack, no tear, no staged entry. The reveal row existed
and worked (#313) but the player arrived at it rather than being led to it. This is
step 2 of #1782 — the beat.

Step 1 (render slot 9) and step 3 (focus-zone assertion, #2031) are in flight
elsewhere, and #2024 landed today making the focus chain into the panel correct
for both pack substages. That was the routing half. This is the feel half.

**What was already there and must not be replaced.** `booster_reveal_tick` runs in
the frame loop and was added (#313) to make slot 9's capture deterministic — 15
frames per item, so a golden capture lands on the same pixels every run. #1806
built the first booster golden on that determinism. The beat is therefore derived
from that tick rather than added as a second clock: a second timer would not just
be redundant, it would be a second source of truth for a screen whose capture
reads the first, and the determinism would be the first casualty.

## Approach

`src/booster_open_beat.h` — pure functions over the existing tick. Three phases:

| phase | ticks | what is on screen | input |
|---|---|---|---|
| `SEALED` | 0–29 | sealed pack, centred | swallowed |
| `TEARING` | 30–49 | the pack parting | swallowed |
| `OPEN` | 50+ | the reveal row, unchanged | live |

Three decisions worth stating.

**The reveal row's schedule is untouched.** Item *i* still reveals at
`(i+1) * BOOSTER_REVEAL_FRAMES`; the beat is *prefixed* to it. Every reveal is
delayed by exactly 50 frames and none is otherwise moved, so a capture taken at a
given frame still describes the same state as before. The test asserts this
against explicit frame numbers rather than letting it fall out of the arithmetic.

**Input is swallowed during the beat, and the beat is still skippable.** The player
pressed something to open the pack; honouring that same press while the pack is
still sealed spends the pack (CROSS) before it has appeared, or backs out of a
screen the player has not seen (CIRCLE). The skip needed no new binding — SQUARE
already meant "skip" on this screen — so `BOOSTER_BEAT_SKIP_TICK` is the same 999
`input_game.c` already wrote, and it now clears the beat too. It stays a *large*
value rather than a negative one: a negative tick means "before the beat began",
which is the opposite of skip, and that mapping is asserted.

**The skip handler had to move ABOVE the gate, and that is load-bearing.** It was
first written where it always lived — below the CIRCLE branch, ~50 lines under the
new gate — which silently made the beat unskippable. An edge-detected press is
*consumed* by whichever reader asks first, so a gate that tested for SQUARE would
eat the press the skip depends on. Fixed by handling SQUARE before the gate
returns. The mutant (skip restored below the gate) fails
`test_booster_beat_skippable` with rc 134, so the ordering is pinned, not
documented-and-hoped.

**The arithmetic lives in a header, not in either renderer.** The reveal condition
was duplicated in `screen/booster.c` and `draw_gameplay.c` — two copies that must
agree, in files a host test cannot link because they pull in the UI tree. Putting
it in a header is **the fix for that duplication, not a workaround around it**: the
test and both renderers execute the same source of truth, and the second copy is
gone rather than joined by a third.

The cross-compile is the argument for that choice, made concrete. `psp-gcc` rejected
my first `graphics_draw_quad` call — 7 arguments to a 9-argument function — in
`game_draw_booster_open_beat`, code no host test links and `pre-merge-check` skips
when the toolchain is absent. The reveal arithmetic had been duplicated into two
renderers precisely because neither could be reached from a test; putting the
*decision* in a header is what let a test cover it at all, and the one part still
outside that reach is the pixel work, which is named as such below rather than
counted as covered. Same reasoning as #2002's `sfx_emitter.h`.

`reduced_motion` pins the tear at "not started" rather than skipping the beat: the
beat is a state change, and a player who asked for less motion should not be held
through an animation either.

## Tasks

- [x] `src/booster_open_beat.h` — the state machine, over the existing tick,
      plus `BOOSTER_BEAT_COMPLETE_TICK` (the tick at which the beat is over) so
      tests state that intent instead of writing a literal
- [x] `test_booster_open_beat.c` — 41 checks: phases, ordering, swallowing, the
      skip, the reveal schedule, `all_revealed`, tear clamping
- [x] `game_input_update_booster_items` swallows during the beat; SQUARE named as
      `BOOSTER_BEAT_SKIP_TICK`
- [x] `game_draw_booster_items` draws the beat and returns before the reveal row
- [x] Both renderers call the shared reveal condition; the two local
      `BOOSTER_REVEAL_FRAMES` defines removed
- [x] `game_draw_booster_open_beat` — sealed pack + tear, from existing primitives
- [x] Wire the target into `make run`; `check-test-targets` reports 91 suites
- [x] `test_input_matrix`: three new groups — beat swallows input (5 pre-OPEN
      ticks × CROSS/CIRCLE/RIGHT, plus a beat-over control); SQUARE skips and the
      next press lands; reveal schedule is prefixed not stretched. Fixtures that
      assert on selection now place the clock at `BOOSTER_BEAT_COMPLETE_TICK`
- [x] Change record with its INDEX row

## Verification

- `test_booster_open_beat` — **rc 0**, 41 checks
- `test_input_matrix` — **rc 0**, 7 new checks in 3 groups
- `make check-test-targets` — **rc 0**, 91 suites
- `test_shop_focus_zone`, `test_game_state`, `test_automated_events`,
  `test_input_rail` — **rc 0**, no regressions

Two mutants, both of which fail with **rc 134** (so these tests have teeth):

| mutant | expected failure | got |
|---|---|---|
| beat gate removed from `game_input_update_booster_items` | swallow cases fail | rc 134, 0 of the 2 swallow checks pass |
| SQUARE skip moved back below the gate | `test_booster_beat_skippable` fails | rc 134, check does not print |

The second mutant is not hypothetical: it is the bug this change actually shipped
in its first draft, and the test that catches it is the reason it is now fixed.
- **psp-gcc cross-compile** of all three changed translation units
  (`draw_gameplay.c`, `input/input_game.c`, `screen/booster.c`) — clean
- `make pre-merge-check` — rc 0

**On the fixture that failed first.** `test_booster_circle_back_cross_select`
drove the handler at `reveal_tick == 0` and expected CROSS/CIRCLE to land. That
tick is not a state a player can act from: `game_shop.c:365` zeroes the tick on
entry, `draw_gameplay.c:940` advances it unconditionally every frame, and
`event_run()` runs before `game_input_update()` in the same frame — so tick 0 is
reachable for exactly one frame, the one the beat starts on, and a press there is
swallowed by design. The fixture was asserting a state no player can reach; the
gate was correct. The fix is to the fixture, and it sets the clock to
`BOOSTER_BEAT_COMPLETE_TICK` — a named constant, not a literal — so the intent
survives the beat length changing.

The cross-compile caught a real error that nothing else would have: my first
`graphics_draw_quad` call passed 7 arguments to a 9-argument function. Host tests
cannot see it — the renderers do not link on the host — and `pre-merge-check`
skips the PSP build when the toolchain is absent. It was caught only because
`psp-gcc` happens to be installed here.

Not run, and **not claimed**:

- **No runtime, so no pixels were ever seen.** The installed `EBOOT.PBP` is dated
  14 Aug and predates this work, so deploying it would not exercise this code.
  `game_draw_booster_open_beat` has never rendered. Treat it as a first pass to
  look at, not as art.
- **No golden re-recorded**, and deliberately so. `booster:9`'s golden is
  mis-recorded (#1997: the recorded build cannot have drawn those bytes), so
  re-recording before this lands would make the screen look covered when nothing
  changed. It must be re-recorded **after** this merges, against a deployed build,
  and that re-record is the evidence the beat exists on screen.
- `make golden-test` proves nothing here: pre-merge-check says outright it does not
  check rendered frames.

## Context sync

- [x] No — change is internal, no context update needed
- [ ] Yes — updated:
  - [ ] `docs/project/CONTEXT.md` (if key files or constraints changed)
  - [ ] `docs/project/REFERENCES.md` (if skills or docs added/removed)
  - [ ] `docs/project/WORKFLOWS.md` (if build/test/deploy commands changed)
  - [ ] `docs/ARCHITECTURE.md` (if layer structure changed)
  - [ ] Ran `bash scripts/check-context.sh` — passed

## Notes

**Step 4 (art) is deliberately not attempted.** #1782 says not to start there and
it is right: without a beat there is no frame to hang art on and nothing to verify
it against. `game_draw_booster_open_beat` is where step 4 goes — it reuses the
deck-back blit the reveal row already uses, so there is no new art to be wrong
about, and the shape is deliberately plain.

**The 50-frame beat is a judgement, not a measurement.** At 60fps that is roughly
0.83s sealed and 0.33s tearing. It has never been watched. If it feels long it is
one constant in the header, and the test asserts the constants explicitly so a
change there is a deliberate edit rather than a silent drift.

Refs: #1782 (tracking scope; steps 1/3 elsewhere, step 4 to follow), #2031
(focus-zone assertion), #2024 (focus chain, landed today as `a6f30004`), #313
(reveal tick, capture determinism), #1806 (first booster golden), #1997 (the
mis-recorded golden), #2004 (posture on unverifiable visual work).

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]