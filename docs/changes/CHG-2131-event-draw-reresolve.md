---
type: doc
status: done
area: project
tags: [template]
---

# CHG-2131-event-draw-reresolve

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-08 |
| Last updated | 2026-10-08 |
| Owner | build agent |

## Context

`#2122` added `event_refresh_draw()` and applied it to `event_init_shake`,
`event_func_shake`, `event_init_pop` and `event_func_pop` only. Every other
family still stored `event->draw` raw for the event's whole lifetime:

| family | add entry point | init/func that writes |
|---|---|---|
| pop | `event_add_pop_item` | `event_init_pop` / `event_func_pop` |
| shake | `event_add_shake_item` | `event_init_shake` / `event_func_shake` |
| juice | `event_add_juice` | `event_init_juice` / `event_func_juice` |
| dissolve | `event_add_dissolve{,_dur}` | `event_init_dissolve` / `event_func_dissolve` |
| explode | `event_add_explode` | `event_init_explode` / `event_func_explode` |
| shatter | `event_add_shatter` | `event_init_shatter` / `event_func_shatter` |
| pop_up_card | `event_add_pop_up_card` | `event_init_pop_up_card` / `event_func_pop_up_card` |

`jokers[]` is a **value array** that `game_remove_joker()` shifts left, so a raw
`&jokers[k].draw` is wrong the instant the rail moves — and wrong in two
different directions, which is why one repro was not enough to see the class:

- **target sorts BEFORE the removed joker** → the pointer now addresses a
  *different live joker*, which animates something it was never asked to
  animate;
- **target sorts AFTER it** → the pointer addresses a *dead slot* past the live
  count, and the intended joker silently never animates at all.

The deterministic call sites need no frame-timing luck. `joker_independent.c:182`
queues an `event_add_juice` on `&jokers[joker_idx].draw`, and
`events_actions_shop_buy.c:733` queues a `dissolve` + `juice` on the sold
joker's draw while the rail is still live — then `SELL_JOKER_REMOVE` shifts it.
`joker_independent.c:188-189` is the sharpest: `event_add_pop_joker(joker_idx)`
on one line, `game_remove_joker(joker_idx)` on the next.

Auditing the audit turned up **two further defects in the same code**, both
confirmed broken by probe before the fix:

1. **A recycled slot leaked the previous event's targeting.**
   `event_get_empty_slot()` assigns only `seq`; every other field survives from
   whatever event last occupied that slot. `event_add_pop_item()` never clears
   `card_location`/`card_index`, so a POP ITEM queued into a dead POP JOKER's
   slot inherited joker location 3 / index 2 and animated **that joker** instead
   of its own `DrawObject`. Reachable with no game action at all — just slot
   reuse. It also means `#2122`'s `event_refresh_draw()` was itself a latent
   wrong-entity path for any unlocated family.
2. **`event_init_move_card()` dereferenced the resolver's NULL.** The `#2122`
   suite has a case named
   `test_move_card_init_ignores_an_out_of_range_joker_location` that seeds a
   move-card event with `card_index = 9` against `joker_count == 2` and asserts
   the rail is untouched — but it **never calls `event_init_move_card`**, so it
   passes vacuously. Calling it segfaults (exit 139). Fixed here, and the test
   now calls the function it names.

<!-- Why does this change need to happen? What problem does it solve? -->

## Approach

One rule, applied on top of the machinery `#2122` already put in place — the
removal-time index repair is the load-bearing part, because per-frame
re-resolution alone does not work (after the shift the index still names a valid
joker, just the wrong one).

**1. Record the index at add time.** `event_bind_joker_draw()` takes the
`DrawObject*` the caller already holds and scans the live rail for it, recording
`card_location = EVENT_CARD_LOCATION_JOKER` and the index. Every
`DrawObject*`-taking add path calls it. This keeps the existing call sites
(`event_add_juice(&jokers[i].draw, ...)`) **unchanged** — no signature churn
across ~40 call sites — and a caller holding a pointer to something that is not
a live joker (a shop item, a played card, `g_voucher_draw`) records nothing and
behaves exactly as before.

**2. Clear the targeting when a slot changes hands.** `event_slot_reset()` runs
inside `event_get_empty_slot()` — the single point a slot is handed out — and
zeroes `card_location` (`EVENT_NO_CARD_LOCATION`, a value no add path can mean,
since real locations start at 1), `card_index`, `draw` and `card`. Closing the
recycled-slot leak at the allocator rather than asking each add function to
remember is what keeps it closed as families are added later.

**3. Re-resolve before every write.** Every remaining `init`/`func` now calls
`event_refresh_draw()` and skips on NULL, matching the `#2122` shape.

Two bounds closed on the way, both reachable and both confirmed by probe:

- `event_init_move_card()` now honours the NULL from
  `event_location_draw_obj()`;
- `event_init_show_number()`'s joker arm now checks `< joker_count`, not just
  `>= 0`, so a floater aimed at a joker that a removal has since taken does not
  leave `score_number.joker` pointing at a slot past the rail.

`event_remove_joker_indexed()` needed no change: it already cancels events aimed
at the removed joker and decrements those sorted after it, and it keys off
`card_location`/`card_index`, which the bind now populates for every family.

<!-- How will this be implemented? Key decisions and trade-offs. -->

## Tasks

- [x] `event_bind_joker_draw()` — new: name the joker behind a `DrawObject*`
- [x] `event_slot_reset()` — new: clear targeting fields at slot hand-out,
      called from `event_get_empty_slot()` on both the free and the evicted path
- [x] `event_add_juice` / `_dissolve{,_dur}` / `_explode` / `_shatter` /
      `_pop_up_card` / `_pop_item` / `_shake_item` — bind the joker when the
      draw is one
- [x] `event_init_juice` / `_dissolve` / `_explode` / `_shatter` /
      `_pop_up_card` (+ matching funcs) — re-resolve before every write
- [x] `event_init_move_card()` — honour the resolver's NULL (was a segfault)
- [x] `event_init_show_number()` — bound the joker arm against `joker_count`
- [x] `events_api.h` — declare `event_bind_joker_draw`
- [x] `tests/unit/test_entity_event_draw_reresolve.c` — new suite, 36 cases
- [x] `tests/unit/test_score_floater_card.c` — the joker positive control needs
      a non-empty rail under the new upper bound
- [x] `tests/unit/Makefile` — `EEDR_SRCS` / `EEDR_TARGET` + build rule;
      `targets.mk` regenerated (109 suites)

<!-- The concrete steps, one per line. A record carrying unfilled placeholder
     boxes is scaffold, not a record, and check-chg-record.sh rejects it. -->

## Verification

New suite `test_entity_event_draw_reresolve`, linking the **real**
`entity_event.c` and `game_items.c` — so the removal-time repair is exercised,
not restated.

### RED first, per family, and the failure was the same shape every time

Pre-patch, all seven families fail and the diagnosis names the real defect:

```
FAIL[pop]:        wrote 0.863610 onto the joker at index 1 (type 2), which is not
                  the target (type 1, now at index 0) -- animating the WRONG entity
FAIL[shake]:      wrote 4.061154 onto ...
FAIL[juice]:      wrote 0.894325 onto ...
FAIL[dissolve]:   wrote 0.119048 onto ...
FAIL[explode]:    wrote 0.064103 onto ...
FAIL[shatter]:    wrote 0.238095 onto ...
FAIL[pop_up_card]:wrote 0.622235 onto ...
slot-reuse        FAIL   -- a POP ITEM wrote scale=1.343682 onto joker 2
move-init         FAIL   -- Segmentation fault (exit 139)
```

Each family fails **both** directions — wrong-entity when the target sorts
before the removal, dead-slot when it sorts after — and all four per-family
cases plus both standalone cases go green after the fix.

### Two harness traps worth recording

- **A stale pointer produces both symptoms at once**, so the "target never
  written" assertion fires first and reports the weaker of the two diagnoses.
  The wrong-entity check has to run first or the message lies about what went
  wrong. Reordered after the first RED run showed it.
- **The per-family table cannot be produced by the shipped suite**, which aborts
  at the first `assert`. It was generated by a scratch transform that counts
  failures instead, so all 7 families are witnessed rather than only the first
  one that trips.

### The #2122 test was passing vacuously

`test_move_card_init_ignores_an_out_of_range_joker_location` seeds the event and
then asserts without invoking `event_init_move_card`. Adding the call turns it
red on the pre-fix tree (`Segmentation fault: 11`) and green after. The case
name was accurate about the intended behaviour and silent about the fact that
nothing exercised it — a passing test that could not fail.

### Mutation table

| # | mutation | result |
|---|---|---|
| M1 | remove `event_slot_reset` from `event_get_empty_slot` | caught (slot-reuse) |
| M2 | `event_slot_reset` clears `draw` but not `card_location`/`card_index` | caught (slot-reuse) |
| M3 | drop `event_bind_joker_draw` from `event_add_juice` only | caught (juice) |
| M4 | drop `event_bind_joker_draw` from `event_add_shatter` only | caught (shatter) |
| M5 | `event_refresh_draw` stops re-resolving | **survived this suite — caught by the full lane** |
| M6 | remove the NULL check in `event_init_move_card` | caught (move-init, SIGSEGV) |
| M7 | `event_remove_joker_indexed` blanket-cancels instead of decrementing | caught (surviving-target) |
| M8 | `event_init_show_number` bound loosened to `>= 0` only | caught (show-number bound) |

**8 attempted, 8 caught — but not by the suite I wrote, and the first pass said
otherwise.** Two rounds:

**Round 1 — 6 caught, 2 survived.** M5 (`event_refresh_draw` no longer
re-resolves) and M8 (`event_init_show_number`'s bound loosened) both passed. M8
was a genuine gap: nothing asserted the floater's *upper* bound, only the `-1`
sentinel that `test_score_floater_card.c` covers. Added
`test_show_number_does_not_anchor_to_a_joker_outside_the_rail`, which seeds an
event at index == `joker_count` and asserts the anchor is NULL while the floater
still shows.

**Round 2 — M5 still survived, so it was settled with the whole lane, not a
judgement call.** The reason is structural: `event_remove_joker_indexed()`
already re-points `g_events[i].draw` *eagerly* at removal time, so once the
index repair is in place, per-frame re-resolution has no observable effect on
the rail. That reads like an equivalent mutant — and on this suite it is
behaviourally indistinguishable from one. So it was run against the full lane:

```
M5 applied. build rc=0 (errors: 0)
FULL LANE UNDER M5:  PASS=108 FAIL=1
FAILED: test_entity_event_joker_stale
```

`#2122`'s own suite fails. M5 is **not** an equivalent mutant — the eager
re-pointing in `event_remove_joker_indexed()` covers only the removal path, and
M5 removes the fallback for an index the repair does not cover. Recording this
as "equivalent, as expected" would have been a plausible claim backed by no
evidence, and the evidence said otherwise.

The production file was `cmp`-verified byte-identical after the run.

### A harness trap that reported success while being wrong

The first mutation run reported **8 caught, 0 survived**, with every mutation
"caught (build fails)". All eight failures were a *link* error — `make` was
given an **absolute** target path, and it then expanded the rule's
prerequisites in a context where `$(EEDR_SRCS)` was empty, so the link line
compiled the test `.c` alone. `8 caught` from 8 build failures is a number a
less careful table would have reported as a clean sweep, and nothing in the
output distinguished it from eight real behavioural catches.

Two fixes, both recorded because either one alone would still have lied:
the harness now names the target **bare** (`make -B test_entity_event_...`), and
a build failure is counted as its own outcome (`BUILD-FAILED`) rather than as a
catch. A rebuild also needs `-B`: the Makefile has no dependency edge from
`../../src/entity_event.c` to the already-built `.o`, so without it `make`
reuses the pristine object and the mutation never ships — which reports as a
*survivor* for the wrong reason.

### Also run

| suite | result |
|---|---|
| `test_entity_event_draw_reresolve` | PASS, 36 cases |
| `test_entity_event_joker_stale` (#2122) | PASS, 11 cases |
| `test_event_eviction`, `test_automated_events` | PASS |
| `test_events_actions*` (all 4 suites) | PASS |
| `test_juice`, `test_dissolve`, `test_explode`, `test_shatter` | PASS |
| `test_pop_up_card`, `test_flip_card`, `test_hover`, `test_draw_gameplay` | PASS |
| full host lane (`make -C tests/unit all`, 109 suites) | PASS |
| `make -C tests/unit check-test-targets` | 109 suites, every one wired |

### Unverified

- **No PPSSPP run** (MCP `:8000` down). The defect is visual — a joker popping,
  dissolving or shattering when it should not — and this is a host suite
  asserting `scale`/`angle`/`dissolve`/`juice_scale`. A Gros Michel / Cavendish
  round, or selling a joker mid-juice, would confirm it on screen.
- **`interpolate_value`, `flip_card`, `show_number` and `arrange_cards`** are
  listed in the issue as raw-pointer families but are **not** exposed to the
  rail-shift bug, and were deliberately not converted:
  - `interpolate_value` targets `float *` (a scalar, or a `DrawObject` field of
    a card or shop tag), never a joker's `DrawObject`;
  - `flip_card` owns a `struct Card *` (`event->card`), and cards are
    individually heap-allocated — the array-shift hazard does not exist;
  - `show_number` re-reads `card_location`/`card_index` per event and never
    stores a draw; the bound on its joker arm was the real gap, and is fixed;
  - `arrange_cards` re-targets positions from the live counts at init and its
    per-frame func touches no draw except the SHOP_SINGLES scale animation,
    which has no removal repair at all.
- The sell path's dissolve/juice on the sold joker (`shop_buy:733`) is fixed by
  the bind, but that event normally completes before the removal lands, so it is
  defence in depth there rather than a proven visible bug.

## Context sync

<!-- If this change alters file ownership, key paths, or architecture docs,
     update the relevant context files and check the boxes below. -->

- [ ] No — change is internal, no context update needed
- [x] No — change is internal, no context update needed
  - [ ] `docs/project/CONTEXT.md` (if key files or constraints changed)
  - [ ] `docs/project/REFERENCES.md` (if skills or docs added/removed)
  - [ ] `docs/project/WORKFLOWS.md` (if build/test/deploy commands changed)
  - [ ] `docs/ARCHITECTURE.md` (if layer structure changed)
  - [ ] Ran `bash scripts/check-context.sh` — passed

## Notes

`event_location_draw_obj()` is the fourth `card_location -> DrawObject`
resolver in the tree, after `aux_automated_event_get_card_draw()` (#2122 noted
the duplication). They still differ: the automated-event one covers only
HAND/PLAYED/JOKER, this one covers all six and bounds the joker arm. Collapsing
them is a separate cleanup and not this issue.

## See Also

- [[docs/changes/CHG-2122-event-joker-index-stale|the fix this extends]]
- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]