---
type: doc
status: done
area: project
tags: [change, animation, card-transform, timing, clock, 2475]
---

# CHG-2475-card-clock

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-20 |
| Last updated | 2026-10-20 |
| Owner | build agent |

## Context

#2473 gave the base transform one owner and the sequence seam; #2474 made motion
compose instead of overwrite. This ticket is the third ownership change in the
parent spec (#2472): **who owns time.**

The scoring sequence decided when a stage was over by counting frames, and the
counts were smaller than the motion those stages started:

- `SCORE_WAIT_MOVE` waited 30 frames (`MOVE_TIMESPAN * 3`), `SCORE_WAIT_SCORING`
  10, `SCORE_WAIT_SCORED_ROW` 20, `SCORE_WAIT_HAND_BACK` 10.
- The movement spring those stages retarget parks a 50–400 px move after 57–63
  frames, and a 1000 px warp after 115 (`MOVE_SPRING_*`, measured — see
  `docs/design/animation-timing.md` §4). `MOVE_TIMESPAN` (10) was a cadence that
  happened to be read as a settle time, because `move_math.h` said the spring
  settled "in ~10 frames" — that is the frame the card first *crosses* its
  target, not the frame it parks.
- So every boundary re-targeted a card that was still moving, and the sequence
  carried manual `spring_vx = spring_vy = 0` resets at three stage entries to
  kill the momentum the previous short wait had left behind. Those resets are
  the tell: they exist only to compensate for the previous stage's timing.
- Speed was half-applied. `VARIABLE_TIME()` shortened the sequence's waits by
  `1 / GAMESPEED`, but the spring always integrated real time, so at 4× the
  numbers ran four times faster than the cards (user story 5), and at 0.5× the
  waits ended while the motion was still going.

The parent spec rules out a new animation engine (#1482 recorded the rewrite as
rejected); this is a clock and ownership change inside the existing event
coroutine and spring.

## Approach

**One clock, owned by the sequence.** `g_current_speedup` (= `1 / GAMESPEED`)
already scaled `VARIABLE_TIME()`. It is now the single clock for motion too:

- `card_motion_clock_scale()` (`src/entity_event.c`) returns `1 / g_current_speedup`
  clamped to the shipped GAMESPEED range (0.25…4).
- `move_springs_tick(dt)` integrates `dt · card_motion_clock_scale()`, sub-stepped
  into at most 1/60 slices so a 4× frame is four real integrations rather than
  one `0.05`-clamped jump.
- The clock is started when a sequence starts (`automated_event_push` onto an
  empty stack, and `automated_event_set`) from `sequence_clock_from_settings()`,
  and released to `1.0` when the stack empties. It cannot leak from a score into
  the shop just because the last hand ran at 4×; before this it did — the score
  event set the factor and nothing reset it.

**A stage boundary waits for the motion it started.** `auto_event_macros.h` gains
`AUTO_EVENT_STAGE_WAIT_MOTION(id, location)`, `..._MOTION_MIN(id, location,
min_frames)` and `..._MOTION2(id, loc_a, loc_b)`. They gate on
`card_motion_idle(location)` (`src/entity_event.c`), which is true when:

1. `move_springs_idle(location)` — every card there has no pending spring delay
   and both springs are inside the settle dead zone; and
2. no active motion event (pop, flip-on-use, deal flip, juice, dissolve, shatter,
   shake, explode) still owns a **painted** card in that location. A card at
   alpha 0 is not painted, so a dissolved card's off-screen move does not have to
   arrive.

`MOTION_SETTLE_CAP` (180 frames, expressed as `VARIABLE_TIME(180)` so it is in
the same clock) is a liveness guard, not a duration: it cannot elapse before a
spring that is still progressing, and a 1000 px warp parks inside it. A stage is
never waiting *for* the cap.

**The waits that changed** (`src/events_score.c`):

| Stage | Before | After |
|-------|--------|-------|
| `SCORE_WAIT_MOVE` | `MOVE_TIMESPAN * 3` (30) | played row and hand parked |
| `SCORE_WAIT_SCORING` | `MOVE_TIMESPAN` (10) | played row parked |
| `SCORE_WAIT_SCORED_ROW` | `MOVE_TIMESPAN * 2` (20) | played row parked |
| `SCORE_WAIT_CARD_KICK` | `VARIABLE_TIME(14)` | at least that **and** the kick's pop/juice done |
| `SCORE_WAIT_DISCARD` | `20` | at least `VARIABLE_TIME(20)` **and** the sweep's move/dissolve done |
| `SCORE_WAIT_HAND_BACK` | `MOVE_TIMESPAN` (10) | hand parked |

**The manual velocity zeroing is removed.** Three blocks in the scoring setup
(`SCORE_MOVE_TO_PLAYED`, `SCORE_MOVE_SCORING`, `SCORE_SCORED_ROW`) wrote
`spring_vx = spring_vy = 0` "so the next move starts from rest". With the boundary
waiting for the previous move to park, there is no residual momentum to clear.
The per-card `spring_delay = 0` writes and the deliberate 0.25-card-height drop
in `SCORE_MOVE_TO_PLAYED` are kept — they shape the move, they do not patch it.

**Stage ids are named once.** They were a file-local enum in `events_score.c`;
they move to `src/events_score_stages.h` so the asserting test names the same
constants the coroutine uses rather than re-encoding magic numbers.

**Why the clock did not move to a new global.** `g_current_speedup` was already
the waits' clock; adding a second "motion clock" would have reproduced the split
this ticket removes. The only new state is the lifetime discipline (set on
sequence start, released on empty).

## Measurement

New suite `tests/unit/test_card_clock.c` drives the **real** scoring coroutine
(`automated_event_push(AUTOMATED_EVENT_SCORE)`) over a real played-hand arrange,
with `event_run()` — and therefore the real `move_springs_tick()` — stepped in
the order `game_update()` uses. Before each `automated_event_run()` it records
whether the played row and the hand were parked; when a wait stage is observed to
hand off to the next stage, it asserts they were. The predicate is the spring's
own `move_spring_settled()`, so the suite compiles and runs against the pre-fix
tree.

Post-fix:

```
── one clock: a stage waits for the motion it started ──
  WAIT_MOVE -> MOVE_SCORING        wait  62 frames (frame   1 ->  63), played parked / hand parked
  WAIT_SCORING -> SCORED_ROW       wait  51 frames (frame  64 -> 115), played parked / hand parked
  WAIT_SCORED_ROW -> BOSS_EFFECTS  wait  41 frames (frame 116 -> 157), played parked / hand parked
  setup phase at 1x: 157 frames (2.62 s)
  PASS: every setup boundary opened with its row parked
── one clock: game speed moves the cards too ──
  300px hand move: 63 frames at 1x, 16 frames at 4x
  PASS: motion follows GAMESPEED (3.9x faster in wall frames)
── one clock: the sequence and its motion share one rate ──
  setup phase: 157 frames at 1x, 49 frames at 4x
  PASS: 4x shortens the sequence and the motion it waits on
OK: card clock (#2475)
```

**Pre-fix control.** The identical test file compiled and linked against
`18622ff4` (the integration tip before this branch) plus only the stage-id
header it includes. Verbatim:

```
FAIL: WAIT_MOVE -> MOVE_SCORING opened on frame 30 while the played row was still moving
FAIL: WAIT_MOVE -> MOVE_SCORING opened on frame 30 while the hand was still moving
Assertion failed: (!boundaries[i].played || played_ok), function run_setup_phase, file test_card_clock.c, line 203.
```

That is the defect in one line: the boundary the sequence chose (frame 30) is
less than half of the spring's settle time (~62 for that row), and the next stage
was expected to paper over it with `spring_v* = 0`.

Same file, the two assertion lines disabled for the capture only (otherwise the
first failure aborts the run), shows all three pre-fix boundaries and the clock:

```
FAIL: WAIT_MOVE -> MOVE_SCORING opened on frame 30 while the played row was still moving
FAIL: WAIT_SCORING -> SCORED_ROW opened on frame 40 while the played row was still moving
FAIL: WAIT_SCORED_ROW -> BOSS_EFFECTS opened on frame 60 while the played row was still moving
  setup phase at 1x: 60 frames (1.00 s)
  300px hand move: 63 frames at 1x, 63 frames at 4x
  setup phase: 60 frames at 1x, 60 frames at 4x
```

Every boundary opened with the row moving; motion ignored GAMESPEED entirely
(the same frame count at both settings); and the whole sequence ignored it too
because its waits were already shorter than one settle.

## Tasks

- [x] Add `card_motion_clock_scale()` and the clock to `move_springs_tick()`
      (sub-stepped, clamped to the GAMESPEED range)
- [x] Start the clock on sequence start and release it when the stack empties
      (`events_actions_generic.c`); `sequence_clock_from_settings()` guarded for
      the unset-settings host case
- [x] Add `move_springs_idle()` / `card_motion_idle()` to `entity_event.c`
- [x] Add `AUTO_EVENT_STAGE_WAIT_MOTION(_MIN|2)` + `MOTION_SETTLE_CAP` to
      `auto_event_macros.h`
- [x] Move the score stage ids to `src/events_score_stages.h`
- [x] Convert the six scoring waits in `events_score.c`
- [x] Delete the three manual velocity resets
- [x] Correct the spring's settle-time comments in `move_math.h` (they were the
      reason the counts were believed to be enough)
- [x] Add `tests/unit/test_card_clock.c` + its Makefile block, regenerate
      `targets.mk`
- [x] Prove the sequence assertion and the clock case fail on the pre-fix tree
      (verbatim above)
- [x] Document the clock in `docs/design/animation-timing.md` §4

## Verification

- [x] `make` (PSP unity build + deploy) — exit 0
- [x] `make -C tests/unit run` — exit 0, all suites passed; `test_card_clock`
      passes and every other suite still passes
- [x] Pre-fix control fails and post-fix control passes (verbatim above)
- [x] `make pre-merge-check` — exit 0, every step passed (clean build, unit
      suite via `make test`, cppcheck, per-file dev build, memory budget, asset
      gates, DISC_ID isolation, docs corpus). **There is no golden step in this
      line's pre-merge gate** — #2480 added one on `main` only; the pixel verdict
      below was run by hand with `make golden-sweep`.
- [x] `make golden-sweep` — 22/25 match; the three failures fail with the
      pre-existing numbers (see "Goldens")
- [x] Merged `github/integ/card-transform` (already up to date at `18622ff4`)
      and re-ran `make pre-merge-check` — exit 0

## Goldens

`make golden-sweep GOLDEN_RUNTIME=<deployed dir with the licensed archive>`
(1693 s for 25 screens, one retry each on failure):

```
screens: 22 matched of 25 · 3 failing · 0 flaking (retry differed) · 0 could not run
PASS menu title ingame run_setup settings credits cashout runinfo stats
     collection collection_list collection_detail challenges profile options
     language high_scores pause booster_hand won_end lost_end deck_info
FAIL blinds  (1282 px over tolerance, max 221) — both attempts
FAIL shop    (1793 px over tolerance, max 255) — both attempts
FAIL booster (4535 px over tolerance, max 239) — both attempts
```

`make`'s exit is 2 (a failing recipe); the sweep script's own verdict is exit 1
(three screens failed both attempts, none was a flake and none could-not-run).

The three failures are **pre-existing on this line, not caused here**. The same
three screens captured from a pristine `18622ff4` build (the integration tip this
branch started from) and fail with byte-identical numbers:

```
FAIL  blinds   (rc=2, 1282 px over tolerance, max 221) — both attempts
FAIL  shop     (rc=2, 1793 px over tolerance, max 255) — both attempts
FAIL  booster  (rc=2, 4535 px over tolerance, max 239) — both attempts
screens: 0 matched of 3 · 3 failing · 0 flaking · 0 could not run · 328s total
```

Those are also CHG-2474's numbers for the same three screens on `edf2edb9` and
after its change, so the three have been stable across three trees. **No golden
was re-recorded or moved.**

The build number is derived from the commit count, so `menu` (9 px) and `title`
(14 px) — the screens that draw the version label — differ by the label only and
pass within tolerance. That is the version stamp speaking, not the card transform.

## Context sync

Yes — the animation timing document is the owner of the durations and the
sequence contract, so it carries the clock section (§4, "The sequence clock").

- [ ] No — change is internal, no context update needed
- [x] Yes — updated:
  - [ ] `docs/project/CONTEXT.md` (if key files or constraints changed)
  - [ ] `docs/project/REFERENCES.md` (if skills or docs added/removed)
  - [ ] `docs/project/WORKFLOWS.md` (if build/test/deploy commands changed)
  - [ ] `docs/ARCHITECTURE.md` (if layer structure changed)
  - [ ] Ran `bash scripts/check-context.sh` — passed
- [x] `docs/design/animation-timing.md` — §4 "The sequence clock"

## Notes

- **This line predates #2479, so `docs/changes/rows/` does not exist here** —
  that convention landed on `main` only. The record is therefore in the
  historical `docs/changes/INDEX.md` table. CHG-2475 is **above** #2479's cutover
  id, so when this branch merges to `main` its row must move out of `INDEX.md`
  into a `docs/changes/rows/2475.md` fragment (whatever the cutover aid names it);
  leaving it in the table would fail #2479's append-only rule on the merged tree.
- **Feel change, stated.** The scoring setup is ~157 frames at 1× instead of
  ~63, because the spring is allowed to complete (~62 + ~51 + ~41 frames) instead
  of being cut at 30/10/20 and patched with a velocity reset. That is the ticket's
  point ("a stage waits for the motion it started"), not a retune: no spring
  constant, curve or target moved.
- **The per-hand speed ramp now moves the cards too.** `inc_score_count()`
  (`automated_events.c`) decays `g_current_speedup` by 0.8 every six scoring
  increments — pre-existing behaviour. Because there is now one clock, that ramp
  speeds the motion alongside the waits. Scaling only the waits would have
  reintroduced the split this ticket removes; the ramp's rate is untouched.
- **Gate scoping.** The gate is applied to the scoring sequence, where the
  velocity resets were. Other sequences still use their own counts: the discard's
  10-frame cadence, for example, removes a discarded card while its 42-frame
  dissolve is still running. That is a cadence decision in the discard flow and
  changing it would retime how long a discard takes ("re-tuning the feel … is out
  of scope", parent spec), so it is recorded here rather than quietly changed.
- `SCORE_WAIT_CARD_KICK` keeps its 14-frame minimum because the beat is
  legibility, not motion; `SCORE_WAIT_DISCARD` keeps its 20-frame minimum for the
  same reason. The gate is added to them, not substituted for them, so
  `reduced_motion` (where no motion events are queued) still gets its beat.
- `g_current_speedup` is declared weak in `tests/unit/test_stubs.c` because the
  motion-only suites (dissolve, shatter, pop, …) link `entity_event.c` without
  the event coroutine; without it, `card_motion_clock_scale()` would be an
  undefined symbol there. 1.0 is the correct value in those suites — no sequence
  is running.
- Alternative rejected: making `VARIABLE_TIME()` the only clock and leaving the
  spring on real time, then compensating by having each gate wait *longer* than
  the scaled wait. That satisfies "the motion completes" but keeps fast mode
  slower than the numbers (user story 5), which is the symptom, not the fix.

## What I did not establish

- **A scoring-time pixel golden.** No committed golden captures a scoring tick,
  so the boundaries are asserted by the sequence seam and its measurements, not
  by pixels. The settled screens the goldens do cover are unchanged.
- **Hands-on device feel.** The motion is proven to reach the paint stream and to
  scale with GAMESPEED; no manual PPSSPP play-through beyond the golden captures
  was done.
- **The discard flow's own cadence.** It still removes a card after 10 frames
  while its dissolve runs 42. See the Notes for why that is out of scope here.

## See Also

- [[docs/changes/CHG-2474-card-compose.md|CHG-2474]] — motion composes instead of
  overwriting; the channel set the gate inspects
- [[docs/changes/CHG-2473-card-transform.md|CHG-2473]] — the base transform's one
  owner and the update+draw sequence seam
- [[docs/design/animation-timing.md|Animation Timing Spec]] — §4 motion
  composition and the sequence clock
- [[docs/changes/INDEX.md|Change Index]]
