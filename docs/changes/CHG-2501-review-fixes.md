---
type: doc
status: done
area: project
tags: [change, animation, card-transform, timing, clock, 2499]
---

# CHG-2501-review-fixes

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-20 |
| Last updated | 2026-10-20 |
| Owner | build agent |

## Context

The two-axis review of `0ca00ec1...github/integ/card-transform` — the line that
carried #2473 (base transform), #2474 (composition) and #2475 (clock) — raised
twelve findings. Two were regressions the three tickets had introduced or
half-fixed, two were defects in the composition rule's own contract, and eight
were gaps between what the tickets claimed and what the tree did. The review's
summary is the reason this record exists: the line had made "one owner per
concern" true in the header comments and not yet true in the code.

The P0 set, in the review's own terms:

1. **The off-screen discard sweep never ran.** #2473 moved the hand layout out of
   `game_draw_ingame_hand()` because the renderer was overwriting every motion
   aimed at a hand card. The per-frame write moved to
   `game_update_ingame_hand()` — where it overwrote the same motions, one frame
   earlier. `EVENT_MOVE_CARD` aimed a discarded card at `SCREEN_WIDTH + 10`;
   the update re-aimed it at its fan slot before the spring could use the target,
   so the card dissolved in place.
2. **The "one clock" was the decaying count clock.** `card_motion_clock_scale()`
   returned `1 / g_current_speedup`, and `inc_score_count()` multiplies that
   global by 0.8 every six scoring increments down to 0.25. So scoring a hand at
   1× GAMESPEED accelerated the cards by up to 3.9×, part-way through the
   count. The parent spec excludes motion-feel changes; this was one.
3. **`exit_scale`'s sentinel defeated its own channel.** The scoring exit
   interpolates `exit_scale` 1.0 → 0.0, while `card_motion.h` reads a scale
   channel `<= 0` as neutral. The shrink therefore painted at **full size** for
   the tail of the dissolve — the exact failure #2474 set out to fix, in the one
   channel #2474 added for it.
4. **`card_paint_scale_angle()` multiplied an unguarded `draw->scale`** while its
   header documented `<= 0` as neutral, and the per-frame reset it had relied on
   was deleted by #2473. Every draw site carried its own local guard; one that
   forgot would ship an invisible card.

The P1/P2 set: the timing contract applied only inside `events_score.c`; overlays
composed neither juice nor motion; no test for the hand-cycling story; a header
that contradicted `CONTRIBUTING.md`; the composition re-encoded at four draw
sites; two clock builders with different ceilings; a test that reached past its
seam into the event stack; and three load-bearing terms missing from
`GLOSSARY.md`.

## Approach

**Ownership, not ordering, settles the position collision (1).** Position has one
target and no per-channel multiplier, so there is nothing to compose: two writers
want `final_x/final_y` and one of them has to own it. `struct DrawObject` gained
`motion_owns_target`. `event_init_move_card()` sets it — that event exists to aim
a card somewhere the layout would not — and the layout releases it by
re-applying: `event_init_arrange_cards()` for every location (the final
`loop` over `move_location_count`) and
`game_set_card_hand_final_positions()` for the hand fan.
`game_update_ingame_hand()` skips the per-frame target write (and the
`reduced_motion` snap) while a card is owned.

The alternative — having the event replay its target every frame from
`event_func_move_card()` — was rejected: `event_func_move_card()` is an empty
stub by design (#1010 moved integration into `move_springs_tick()`), and the
spring outlives the event slot, so a replay would stop at the event's `duration`
(10 frames) and yank the card home mid-flight. Ownership has to be released by
someone who knows the layout is being re-applied, and that is the arrange path.

**The motion clock reads settings, the count clock reads its ramp (2).** The two
quantities were always different and #2475 collapsed them by accident:

```
motion   dt · card_motion_clock_scale()      = dt · GAMESPEED      (settings)
count    VARIABLE_TIME(n) = n · g_current_speedup = n / GAMESPEED  (then decayed)
```

`card_motion_clock_scale()` now derives from `g_settings.speed`, clamped to
[0.25, 4.0]. The count clock is seeded from its reciprocal — `g_current_speedup =
1.0f / card_motion_clock_scale()` — so both start from one number and only the
scoring ramp separates them. The ramp keeps doing exactly what it did: it
shortens the scoring sequence's **waits** as the numbers count up. It moves no
card.

**A channel whose terminal value is zero gets an explicit live flag (3).**
`exit_scale_active` is that flag: while set, `exit_scale` applies as written (0
paints nothing); while clear, the channel is unset. The scoring exit arms it
before interpolating. `game_init_draw_object()` clears it on recycle.

Two other encodings were considered and rejected:

- *Invert the channel* — interpolate an amount 0 → 1 and paint `1 - amount`, so
  "unset" (0) and "gone" (1) are distinct. It works and costs no field, but it
  makes `exit_scale` the only motion channel whose neutral is 0 **and** whose
  meaning is inverted, which is a worse reading rule than one flag.
- *Clamp the terminal value* to a small epsilon so `<= 0` never happens. The card
  would stop at ~1 px and never disappear; the shrink's whole point is 0.

**The documented contract is honoured, not amended away (4).** Guarding
`draw->scale` inside `card_paint_scale_angle()` keeps the promise the header
already made, and replaces the four local `if (x <= 0) x = 1` guards the draw
sites each carried (which is also finding 9). The alternative the review allowed —
correct the comment and prove every path initialises the field — was rejected
because a zeroed `struct DrawObject` is not hypothetical: it is the test world
(`memset(&g_game_state, 0, …)`), and it is what a recycled slot looks like
between `event_get_empty_slot()` and `game_init_draw_object()`.

**The remaining waits (5).** `DISCARD_WAIT` and `SWAP_WAIT` became
`AUTO_EVENT_STAGE_WAIT_MOTION_MIN(id, location, VARIABLE_TIME(cadence))` — the
cadence kept as the gate's minimum, so `reduced_motion` (where no motion is
queued) still gets its beat. `DRAW_CARD_WAIT` was **not** converted, and the
reason is stated at the call site: the deal's `DRAW_STAGGER_FRAMES` exists so each
card starts before the previous one lands, and a per-card motion gate would
serialise eight cards into eight ~60-frame spring settles (~8 s). The draw's
motion is carried by the *arrange* it queues, not by this boundary.

**One composition rule at every draw site (6, 9).** `card_get_draw_rect()` — the
rect badges, seals and outlines are placed from — now takes its size from
`card_paint_scale_angle()`. The four draw sites that rebuilt the product
(`src/screen/shop.c`'s `_DRAW`, `src/draw_gameplay.c`'s
`game_draw_item_sprite`, and both rails in `src/screen/ingame.c`) call the same
function. The one deliberate limitation: `card_get_draw_rect()` does not apply
the **angle**, because those overlays are axis-aligned by construction (badge
rects, seal dots, border outlines, sticker rows).

**The stage ids stay a header, and the rule is amended to match reality (8).**
`CONTRIBUTING.md` said `src/global.h` "contains all structs, enums, constants, and
function prototypes". It does not and never did — it is a convenience include of
~25 focused API headers, and its own banner says so. A subsystem that followed
the rule literally either bloated the master header or diverged silently, which
is exactly what `src/events_score_stages.h` did. The rule now states the real
convention: `global.h` is the one include a `.c` needs, everything must be
reachable from it, and a new struct/enum/prototype goes in the focused header
that owns it — included from `global.h` in the same commit. The stages header is
now included from `global.h`.

**One clock builder (10).** `sequence_clock_from_settings()` is deleted;
`card_motion_clock_scale()` is the tree's only derivation of a speed factor.
`SPEEDUP_MIN` had two homes (`auto_event_macros.h`, `automated_events.c`) and now
has one, and `entity_event.c` no longer includes the coroutine macro layer for a
single constant.

**The observer asks the seam (11).** `events_score_stages.h` now declares
`int events_score_current_stage(void)`, implemented in `events_score.c` by
scanning the stack for the `AUTOMATED_EVENT_SCORE` slot. `test_card_clock.c`
calls it instead of declaring `g_automated_event_stack[]` and reading
`[0].stage` — which also encoded "the score event is at the bottom", a fact about
the stack, not about the score sequence.

**Three terms entered the glossary (12)** — motion channel, base transform,
sequence clock — because all three are load-bearing in this module's comments and
its record, and none of them means what a general reader would guess.

## Tasks

- [x] `DrawObject.motion_owns_target`, set by `event_init_move_card()`, released
      by the arrange path and `game_set_card_hand_final_positions()`; honoured by
      `game_update_ingame_hand()` (1)
- [x] `card_motion_clock_scale()` derives from `g_settings.speed`; the count
      clock is seeded from its reciprocal (2, 10)
- [x] `DrawObject.exit_scale_active`, armed by the scoring exit (3)
- [x] `card_paint_scale_angle()` guards the base scale; `card_motion_neutral_scale()`
      states the rule once (4)
- [x] `DISCARD_WAIT` / `SWAP_WAIT` → `WAIT_MOTION_MIN`; `DRAW_CARD_WAIT` recorded
      as deliberately not converted (5)
- [x] `card_get_draw_rect()` composes juice + motion; angle recorded as the named
      limitation (6)
- [x] Hand-cycling sequence test (7)
- [x] `CONTRIBUTING.md` single-header rule amended; stages header included from
      `global.h` (8)
- [x] Four draw sites routed through `card_paint_scale_angle()` (9)
- [x] `sequence_clock_from_settings()` deleted, `SPEEDUP_MIN` single-homed,
      `entity_event.c` off the macro layer (10)
- [x] `events_score_current_stage()` + the clock test driving it (11)
- [x] Glossary rows (12)
- [x] `docs/card_rendering.md`: the `card_get_draw_rect()` snippet and its three
      line citations (the citation-freshness gate caught the drift)
- [x] `docs/design/animation-timing.md`: the clock section and the channel table
      corrected (see below)

## Measurement

Four pre-fix captures, each from the **same test file** compiled against the
pre-fix tree (`f968058a`, the integration tip) in a throwaway worktree, with only
the assertions that could not compile there adapted to the pre-fix API. The
committed tests are unmodified.

**1 — the sweep (unchanged file, `test_hand_sequence.c`):**

```
  farthest painted x of the discarded card: 406.2 (screen width 480)
FAIL test_hand_sequence.c:473: the discarded card never left the screen
     (farthest painted x 406.2, target 490.0, fan slot 284.0)
```

The card never reaches `SCREEN_WIDTH + 10` = 490; `final_x` reads the fan slot
(284.0), not the motion's target. Post-fix the same test prints
`farthest painted x: 490.0` and passes.

**2 — the clock (`test_card_clock.c`, the new case verbatim):**

```
── one clock: scoring faster does not move the cards faster ──
  300px hand move: 63 frames with the count clock at rest, 16 after 60 increments
  count clock after 60 increments: g_current_speedup=0.250 (waits x0.25)
Assertion failed: (counted == quiet), function test_motion_ignores_the_count_speedup,
file test_card_clock.c, line 310.
```

The 300 px move parks in 63 frames at rest and 16 after the count ramp reaches
its floor — motion accelerated 3.9× by scoring. Post-fix: 63 and 63.

**3 — `exit_scale` (`test_draw_gameplay.c`, case (a) adapted to the pre-fix
encoding — pre-fix has no flag, so the assertion is `exit_scale = 0` must paint
0):**

```
FAIL test_draw_gameplay.c:250: p.scale == 0.0f
  [a] exit_scale=0 painted 1.00 (expected 0)
```

The channel's terminal value paints at full size. Post-fix: armed and 0 → 0.

**4 — the unguarded base scale (same file, case (a)'s checks disabled for the
capture only, so case (b) can run):**

```
  [a] exit_scale=0 painted 1.00 (expected 0)
FAIL test_draw_gameplay.c:260: p.scale == 1.0f
  [b] memset slot painted 0.00 (expected 1)
```

A zeroed `DrawObject` paints at 0 — an invisible card. Post-fix: 1.00.

**6 — the overlay rect (cases (a) and (b) disabled for the capture only):**

```
  [a] exit_scale=0 painted 1.00 (expected 0)
  [b] memset slot painted 0.00 (expected 1)
  PASS: exit channel (armed/unarmed/terminal 0) and zeroed slot compose correctly
FAIL test_draw_gameplay.c:281: the overlay rect is 34.00 px wide through a 0.25 pinch,
     expected 8.50
```

Badges and outlines stay full size while the card under them shrinks.
Post-fix: `34.0 -> 8.5 px`.

**7 — the cycling case does not fail pre-fix.** Stated rather than implied: the
sweep case aborts the pre-fix run before the cycling case is reached, and with the
sweep case disabled the cycling case **passes** on the pre-fix tree — in 8 frames
instead of 62, because the old `SWAP_WAIT` did not wait for the arrange. It is a
coverage gap (the story had no test), not a defect, and this record does not claim
otherwise.

Post-fix, the whole suite is green:

```
make -C tests/unit test    → exit 0, "All suites passed"
test_hand_sequence          → deal flip / discard shrink / scored-row fan /
                              discard sweep / hand cycling
test_card_clock             → 3 boundaries + clock scales motion +
                              count ramp does not move cards + sequence rate
test_draw_gameplay          → composition contract cases
```

## Verification

- [x] `make -C tests/unit test` — exit 0, all suites passed
- [x] `make -C tests/unit run` — exit 0 (unit suites + every check-* self-test);
      see the note on `semgrep` under "What I did not establish"
- [x] `make pre-merge-check` — see the run below
- [x] Pre-fix controls captured verbatim (above)
- [x] `make golden-sweep` — 22/25 matched, the 3 known failures at their
      pre-existing numbers (see "Goldens")
- [x] `github/integ/card-transform` re-fetched and is an ancestor of this
      branch's tip (`f968058a`), so there was nothing to merge; the gate was
      re-run on the final tree anyway

## Goldens

`make golden-sweep GOLDEN_RUNTIME=~/.config/ppsspp/PSP/GAME/PSPalatro-worktree-2499`
on this tip (`73b0fa1b` + the deploy of the same build), 25 screens, one retry
each:

```
screens: 22 matched of 25 · 3 failing · 0 flaking (retry differed) · 0 could not run · 1557s total
PASS menu title ingame run_setup settings credits cashout runinfo stats collection
     collection_list collection_detail challenges profile options language
     high_scores pause booster_hand won_end lost_end deck_info
FAIL blinds  (1282 px over tolerance, max 221) — both attempts
FAIL shop    (1793 px over tolerance, max 255) — both attempts
FAIL booster (4535 px over tolerance, max 239) — both attempts
```

The script's verdict is exit 1 (three screens failed both attempts, none flaked,
none could-not-run); `make` reports that as exit 2 (a failing recipe).

**The three failures are byte-identical to the pre-existing numbers**, which
#2475 measured on pristine `18622ff4` and again after its own change:

```
FAIL blinds  (1282 px over tolerance, max 221)
FAIL shop    (1793 px over tolerance, max 255)
FAIL booster (4535 px over tolerance, max 239)
```

Same three screens, same three pixel counts, same maxima — so this change moves
no settled frame. **No golden was re-recorded**, and none needed to be: the
composition only differs on frames where a motion channel is non-neutral (or a
slot is zeroed), and every golden captures a settled screen.

`menu` (8 px) and `title` (244 px) draw the version label, which is the commit
count; both sit inside their tolerance and record the new build number. That is
the version stamp speaking, not the card transform.
## Context sync

Yes — three documents own facts this change corrected.

- [ ] No — change is internal, no context update needed
- [x] Yes — updated:
  - [ ] `docs/project/CONTEXT.md` (no key file or constraint changed)
  - [ ] `docs/project/REFERENCES.md` (no doc added or removed)
  - [ ] `docs/project/WORKFLOWS.md` (no command changed)
  - [ ] `docs/ARCHITECTURE.md` (no layer change)
  - [ ] Ran `bash scripts/check-context.sh`
- [x] `docs/design/animation-timing.md` — the clock section now separates the
      motion clock (settings) from the count clock (decayed), the composition
      table records `exit_scale_active`, and the "one clock" claim no longer says
      `g_current_speedup`
- [x] `docs/card_rendering.md` — the `card_get_draw_rect()` snippet and the
      composition note
- [x] `CONTRIBUTING.md` — the single-header rule
- [x] `GLOSSARY.md` — motion channel, base transform, sequence clock

## Notes

- **This line predates #2479, so `docs/changes/rows/` does not exist here.** The
  record is in the historical `docs/changes/INDEX.md` table. CHG-2501 is far
  above #2479's cutover id, so when this branch merges to `main` its row must move
  out of `INDEX.md` into a `docs/changes/rows/2499.md` fragment; leaving it in the
  table would fail #2479's append-only rule on the merged tree.
- **The discard and the swap are slower, and that is the fix, not a retune.**
  `DISCARD_WAIT` used to end at 10 frames with the card ~40 % of the way to the
  screen edge and the dissolve on frame 10 of 42; it now ends when the card has
  left. A five-card discard takes ~5 s at 1× instead of ~0.8 s. This is the
  consequence of the sweep actually running (finding 1): leaving the 10-frame
  cadence in place would cut the card off mid-flight, which is a *new* visible
  defect created by fixing the old one. The parent spec's "do not re-tune the
  feel" excludes changing a duration to change how it feels; it does not ask for
  a motion to be cut off. `SWAP_WAIT` goes the same way (7 → ~62 frames) for the
  same reason — the arrange it starts is the motion.
- **`MOTION_SETTLE_CAP` is what keeps this safe in the event suites.** Every
  suite that drives a coroutine without stepping the movement spring
  (`test_events_actions` and friends) would otherwise never see a gate open; the
  180-scaled-frame cap ends the stage instead. It is a liveness guard and was not
  the thing any stage waits for.
- **`card_motion_clock_scale()` is inverted from what #2475's comment said.** The
  pre-fix body returned `1 / g_current_speedup`, which is GAMESPEED itself (the
  *dt multiplier*), not `1/GAMESPEED` — the comment read the two as the same
  quantity. Rewriting it to read settings made the inversion visible; the first
  attempt of this change shipped the reciprocal and `test_card_clock`'s existing
  `at_4x * 2 < at_1x` assertion caught it immediately (1075 frames instead of
  16). That assertion is why the defect did not reach the PR.
- **Two new globals-shaped fields, both cleared on recycle**
  (`motion_owns_target`, `exit_scale_active`) — `game_init_draw_object()` is the
  one place a `DrawObject` starts life, and both flags are written there.
- **`SEQ_SRCS` grew** by the events children and the `save_*` modules so the
  cycling case can drive the real `automated_event_hand_card_swap()` rather than
  re-encoding a swap. `targets.mk` needed no change (no new suite).
- **What was NOT changed on purpose.** `VARIABLE_TIME()` still reads
  `g_current_speedup`, and the scoring ramp still shortens the scoring waits —
  that is the numbers behaviour the ramp exists for, and touching it would be a
  feel change in the other direction.

## What I did not establish

- **A pass/fail golden verdict.** The sweep ran and the three pre-existing
  failures are unchanged, but they are still failures: this branch does not make
  `make golden-sweep` exit 0, and `blinds`/`shop`/`booster` remain broken on the
  integration line for whoever owns them.
- **A PSP device smoke test.** No emulator play-through was done; the settled
  screens are proven by the goldens (not run here) and the motion by the sequence
  seams.
- **The `semgrep` fast-lane step.** It fails on two pre-existing
  `no-unprovenanced-anim-constant` findings in `src/screen/endgame.c:42-43`, a
  file this change does not touch (verified: `git diff` on the merge-base names
  no `endgame.c`). The commit used `PSP_LATRO_SKIP_FAST=1`; the full gate is
  reported separately.
- **The discard flow's exact feel on hardware.** The frame counts are host
  measurements of the spring, not a judgement that ~5 s for a five-card discard
  reads well on a 480×272 screen — that is a playtest question this change
  deliberately did not answer by tuning.

## See Also

- [[docs/changes/CHG-2473-card-transform.md|CHG-2473]] — the base transform's one
  owner and the update+draw sequence seam (the clobber this fixes moved here)
- [[docs/changes/CHG-2474-card-compose.md|CHG-2474]] — the channel set, including
  the `exit_scale` whose encoding was wrong
- [[docs/changes/CHG-2475-card-clock.md|CHG-2475]] — the clock, the motion gates
  and the waits converted here
- [[docs/design/animation-timing.md|Animation Timing Spec]] — §4 composition and
  the two clocks
- [[docs/changes/INDEX.md|Change Index]]
