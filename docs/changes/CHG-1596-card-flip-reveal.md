---
type: change
status: archived
area: gameplay
tags: [chg, card,flip,reveal]
created: |
---

# CHG-1596-card-flip-reveal

| Field | Value |
|-------|-------|
| Created | 2026-09-19 |
| Last updated | 2026-09-19 |
| Owner | build agent |

## Context

Dealt cards appeared face-up the instant they landed. The reference does not
work that way: a card sits in `G.deck` as a back — `CardArea:align_cards`
forces every card in a deck-type area to `'back'` (`cardarea.lua:412-415`) — and
`CardArea:emplace` flips it as it lands in the hand (`cardarea.lua:38-40`),
because `draw_card`/`CardArea:draw_card_from` asks the blind's `stay_flipped`
rule per card and passes the answer down (`common_events.lua:386-424`).

The port had neither half. Cards were created face-up, so there was nothing to
reveal; and the four face-down rules (The Fish, The Mark, The Wheel, The House)
were applied by `game_util_drawn_to_hand_boss_effects()` as whole-hand loops
*after* the draw finished, which is why the issue reads "no flip animation"
rather than "the flip is wrong": the reveal had no state to animate, and the
hand loop turned the right cards down with no reveal at all.

The existing `event_add_pop_up_card` (the #841 use-flip) is the right shape —
scale 1→0.15→1 with a 360° sweep — but it is a dissolve-side effect that
restores identity and never touches `facing`, and it deliberately no-ops under
reduced motion. The reveal is different in kind: it is a state change that has
to land whether or not it is animated.

## Approach

**Event** (`EVENT_FLIP_CARD`, `entity_event.c`). 18 frames = 0.3 s. The pinch
and sweep are the same formula as the use-flip; the difference is that this
event *owns the card*: `facing` swaps at t = 0.5, where the card is thinnest
(scale ≈ 0.15), matching the reference's sprite-face swap at width 0
(`card.lua:4122-4134`) so no frame shows a full-size face change.

Every exit path leaves the card face-up at identity — completion, force-eviction
through `event_complete` (#856/#1061 already runs an evicted event's func at
`current_time == duration`, so this needed no new machinery), a full queue, and
`reduced_motion`. That last one is the one real design decision: `reduced_motion`
here reveals the card **instantly** rather than skipping the event's effect. A
face-down card in hand is not a missing animation, it is an unplayable card —
`input_game` cannot select it and the player has no way to turn it up — so the
reveal is state and only its motion is optional.

**Draw path** (`game_draw_card_into_hand`, `game.c`). The card is set
`facing = true` (it is coming off the deck, a back) and then either the blind's
rule keeps it down or `event_add_flip_card()` queues the reveal. Because this
runs once per card inside `automated_event_draw_cards`, the reveal inherits the
deal's existing per-card stagger for free — the acceptance criterion about
stagger is satisfied by where the call sits, not by a second stagger constant.
The card is held **by pointer**, not index: `game_sort_hand()` runs immediately
after the draw and would leave an index pointing at a different card.

**Blind rule** (`game_util_stay_flipped`, `util_boss.c`). The reference's
`Blind:stay_flipped` (`blind.lua:605-622`) as a per-card predicate: The Wheel
rolls 1-in-7 per card, The House requires the first hand *and* no discard used
(`blind.lua:611` — the port's loop dropped that term), The Mark takes the card's
rank, The Fish reads its `prepped` arm, and Chicot vetoes all of it (the same
guard the sibling boss-effects functions use). The four whole-hand loops in
`game_util_drawn_to_hand_boss_effects()` are removed; only The Fish's one-shot
`prepped` clear stays, because it now has to survive the whole draw instead of
one pass at the end.

Two behaviours change beyond the animation, both in the direction of the
reference: The House no longer hides the first hand after a discard has been
used, and The Wheel no longer re-rolls for cards already in hand (it rolled once
per hand card on every draw, so a card could flip down later in the round).

## Tasks

- [x] `EVENT_FLIP_CARD` — pinch + sweep, face swap at the minimum
- [x] Face-up on every exit path (completion, eviction, full queue, reduced_motion)
- [x] `game_util_stay_flipped()` per-card rule; four whole-hand loops removed
- [x] Wire the draw path; stagger comes from the deal, not a new constant
- [x] Host checks: reveal lifecycle, reduced_motion, NULL, eviction, the deal
      end-to-end, stay_flipped rules
- [ ] Frame sequence of the reveal in motion — blocked on #1479's capture
      machinery, same as the other motion slices; a single frame at 120 shows a
      settled hand, so the goldens can only witness the end state, not the pinch

## Verification

**Host suite** — `make test` on this branch: `All suites passed`, **540 PASS
lines**, `TEST_EXIT=0` (535 on `github/main` at `19d4c533`; +5 from the new
checks). New: `test_flip_card` (4 checks), the `stay_flipped` section in
`test_boss_effects` (1), and the deal end-to-end section in
`test_automated_events` (4).

Three suites, three altitudes:

- `test_flip_card` is the event in isolation, frame by frame: identity and still
  a back at t = 0, still a back at t = 0.444 with scale > 0.25 (no full-size
  face change), swapped at t = 0.5 with scale ≈ 0.15 / angle ≈ π, identity and
  face-up at completion.
- `test_automated_events` is the **wiring**, linking the real `game.c` draw,
  real `game_util_stay_flipped`, and real `EVENT_FLIP_CARD` — a draw path that
  forgot to queue the reveal fails here, which is the failure mode this issue is
  actually about. Its stagger check measures the two frames rather than assuming
  a constant: the first card turns up at frame 8, the deal completes at frame 23
  (`PASS: deal reveal — first card up at frame 8, deal done at 23`). A batched
  reveal at the end of the deal would put those numbers together.
- `test_boss_effects` covers the rule per case: The House with and without a
  discard used, The Mark per rank (and `NULL`), The Fish only while armed, and
  The Wheel across 210 calls — a constant `true` or a constant `false` both fail
  it. The existing Chicot test now also asserts `game_util_stay_flipped()` is
  vetoed, which is where the rule moved to.

**Teeth** — two mutations, each reverted after:

- `src/game.c`: replace the `facing = true` + `event_add_flip_card()` pair with
  `facing = false` (no reveal at all). `test_automated_events` aborts at
  `test_automated_events.c:566`, `Assertion failed: (first->facing == true)`.
- `src/entity_event.c`: flip the face swap to `facing = true` (the swap never
  happens). `test_flip_card` aborts at `test_flip_card.c:66`,
  `Assertion failed: (card.facing == false)`.

Each mutation is caught by the check written for it and by no other — the
wiring check does not pass on a broken event, and the event check does not pass
on a broken wiring.

**Build** — `make clean && make -j8`: exit 0, `EBOOT PSPalatro v2719_726e3390`,
no new warnings. `make -C tests/unit check-test-targets`: 80 suites, every one
wired and defined.

**Pre-merge gate** — `PSP_LATRO_SKIP_CPPCHECK=1 ./scripts/pre-merge-check.sh`
reports one failure, `check-context.sh`, which is **pre-existing and not this
branch's**: the same script run with this branch stashed produces byte-identical
`❌` lines (`docs/ORIENTATION-v1.6.md` references the retired `src/generated/`).
Every other step passes, including `make clean && make`, `make test`, the
card-render visual test build, and the memory budget (13,380 KB free of 11,776
required). `make profile` / `make dev` also fail, on #1520's unity-order guard
for `src/ui/sidebar.c` — the caveat the board already carries for this task, and
this diff touches no `ui/` file.

**Golden frames** — the full sweep (`scripts/golden-sweep.sh`,
`GOLDEN_RUNTIME=PSPalatro-verify-main`, software renderer, one screen per boot,
retry on a differing capture):

```
PASS  menu   (17 px over tolerance)      PASS  shop       (118 px over tolerance)
PASS  title  (190 px over tolerance)     PASS  run_setup  (0 px over tolerance)
PASS  blinds (222 px over tolerance)     PASS  settings   (11 px over tolerance)
PASS  ingame (236 px over tolerance)     PASS  credits    (6 px over tolerance)
screens: 8 matched of 8 · 0 failing · 0 flaking · 0 could not run
```

For the screen this change actually touches, `ingame`, the control was built by
`git stash`ing the branch and rebuilding the same harness:

| arm | pixels over tolerance (budget 652) | ratio | max channel diff | verdict |
|-----|-----------------------------------|-------|------------------|---------|
| control `github/main` | 236 | 0.181% | 238 | `within_tolerance: true` |
| this branch | 236 | 0.181% | 238 | `within_tolerance: true` |

Both arms are **byte-identical** (`sha256 4bdd1cbd72e2…`), and both carry a
~236-pixel baseline over the committed golden — this machine's renderer against
a golden recorded elsewhere, reproducible with none of this branch's code
present (the other seven screens show the same machine baseline: 17 to 222 px,
none of them touched by this diff). So the honest reading is that the goldens
prove **no regression**, not that they witness the reveal: the frame is captured
at frame 120, long after the last flip completes (the measured deal ends at
frame 23 for three cards; eight cards at the 6-frame stagger finish well inside
120), so what they pin is the end state — the hand settled face-up at identity.
A reveal that left a card face-down or stuck at scale 0.15 would move that frame
a long way; the pinch itself is not visible in a single frame, which is the gap
#1479 exists to close.

## Context sync

- [x] No — no file ownership, key path or layer change. `docs/animation-requirements.md`
      §5.4 stays the single source for the flip formula; this record cites it.
      The new event is a sibling of `EVENT_POP_UP_CARD`, in the same module.

## Notes

- **Why not reuse `EVENT_POP_UP_CARD`?** It takes only a `DrawObject` and no-ops
  under reduced motion. Making it own a card would change the use-flip's
  contract (the tarot/spectral/planet call sites pass a draw whose card is being
  dissolved, and their reduced-motion path is correct as-is). A sibling event
  with the same maths and a different terminal contract is smaller than a flag
  on the existing one.
- **`struct Card` is forward-declared in `events_api.h`**, so `struct Event`
  gains a `struct Card *card` without dragging `types.h` into every events
  translation unit. The pointer is only dereferenced in `entity_event.c`, which
  includes `global.h`.
- **The face swap is one-way.** Nothing in this event can leave a card
  face-down, and nothing turns a revealed card back down — the reference's other
  direction (`f2b`, the tarot conversion and deck/discard areas) is already
  wired where it is needed (#981, #979).
- **`event_add_flip_card` returns -1 under reduced motion by design** — the same
  signature as the other event adders, where -1 means "nothing queued". Callers
  must not read it as "the card was not revealed"; the reveal happened.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
