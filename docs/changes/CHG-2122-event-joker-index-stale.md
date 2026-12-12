---
type: doc
status: done
area: project
tags: [template]
---

# CHG-2122-event-joker-index-stale

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-03 |
| Last updated | 2026-10-03 |
| Owner | build agent |

## Context

`event_add_shake_joker()` and `event_add_pop_joker()` take a raw `joker_index`,
dereference `g_game_state.jokers.jokers[]` with no range check, and **store the
`DrawObject*` for the event's whole lifetime**. `event_func_shake()` and
`event_func_pop()` then write `angle` and `scale` through that stored pointer
on every frame.

`game_remove_joker()` shifts the rail left to close a gap, so the stored pointer
ends up addressing a different joker's `DrawObject` while the animation is still
running. The array is static, so this is not a use-after-free — the animation
simply plays on the wrong entity.

The issue rated this "reachable but weaker than #2110/#2111" because the
`events_score.c` path depends on frame timing. **It does not.** There is a
deterministic path, on two consecutive lines:

```c
// src/joker_independent.c:181-182
if (destroy_flag == 1)
    event_add_pop_joker(joker_idx, SCORE_TIMESPAN);
game_remove_joker(joker_idx);
```

The pop is queued, then the joker it points at is removed on the next line. No
timing luck involved. That is what the test reproduces.

The invariant was known nearby — `aux_automated_event_get_card_draw()`
(`automated_events.c:140-156`) range-checks the equivalent card index — and
`event_location_draw_obj()` (`entity_event.c:423`, added by #830) is the shared
resolver these events should have used but did not: SHAKE and POP bypass it and
keep a raw pointer instead.

<!-- Why does this change need to happen? What problem does it solve? -->

## Approach

**Re-resolving the index per frame does not work, and the first attempt proved
it.** After the shift, index 0 still names a *valid* joker — just the wrong one —
so a bounds check and a re-resolve both pass while the animation plays on the
wrong entity. The test failed even with per-frame re-resolution in place.

So the index itself is repaired **at removal time**, in
`event_remove_joker_indexed()`, called from `game_remove_joker()` right after the
shift:

- an event aimed at the joker that just went is **deactivated** — there is
  nothing left to animate;
- an event aimed at a joker that sorted **after** the removed one has its
  `card_index` **decremented** and its `draw` re-pointed, because that is where
  its joker now lives.

Decrementing rather than blanket-cancelling is the load-bearing choice: a blanket
cancel would fix the wrong-entity bug by making every pop in a removal frame
silently vanish. `test_surviving_target_still_animates` exists to hold that
line — it fails if the fix is implemented by cancelling everything.

Three supporting pieces:

- both `event_add_*_joker()` reject an index outside `[0, joker_count)` and
  return `-1`, as the other `event_add_*` paths already do;
- `event_add_pop_joker()` now records `card_location`/`card_index` so a running
  event can re-resolve its `draw`. `event_add_pop_item()` takes a bare pointer
  and cannot express that;
- `event_location_draw_obj()` bounds-checks the joker arm. `jokers[]` is the
  only compactable value array among the locations it resolves, so it is the
  only arm that can hand back a pointer the shift has moved. This is the
  shared accessor the issue asked for (proposal 3) rather than a fourth
  reimplementation.

The four event funcs (`init`/`func` for both SHAKE and POP) call
`event_refresh_draw()` before writing and skip when it resolves to NULL, so an
index the repair did not cover cannot cause an out-of-range write.

<!-- How will this be implemented? Key decisions and trade-offs. -->

## Tasks

- [x] `event_remove_joker_indexed()` — new: deactivate events aimed at the
      removed joker, decrement the index of events aimed at jokers that moved
      (`entity_event.c`)
- [x] `game_remove_joker()` — call it right after the shift and decrement
      (`game_items.c`)
- [x] `event_add_shake_joker()`, `event_add_pop_joker()` — reject an index
      outside `[0, joker_count)`; the pop records `card_location`/`card_index`
- [x] `event_location_draw_obj()` — bounds-check the joker arm
- [x] `event_refresh_draw()` — re-point `event->draw` from the (repaired) index;
      four event funcs skip on NULL
- [x] `events_api.h` — declare `event_remove_joker_indexed`
- [x] `tests/unit/test_entity_event_joker_stale.c` — new suite, 11 cases
- [x] `tests/unit/test_stubs.c` — weak `event_remove_joker_indexed` stub, so the
      three suites that link `game_items.c` without `entity_event.c`
      (`JNEG`, `BE`, `TAG`) still link
- [x] `tests/unit/Makefile` — `EEJS_SRCS` / `EEJS_TARGET` plus build rule;
      `targets.mk` regenerated (103 suites), stray `BE2111_TARGET` removed

<!-- The concrete steps, one per line. A record carrying unfilled placeholder
     boxes is scaffold, not a record, and check-chg-record.sh rejects it. -->

## Verification

New suite `test_entity_event_joker_stale`, linking the **real**
`entity_event.c` and `game_items.c`.

Both halves are shown failing on `github/main` before the fix, independently:

**the out-of-range half** — `event_add_pop_joker(-1, 30)` returned a slot
instead of `-1` (exit 134).

**the stale half** — with the range cases removed so the run reaches them, the
pop animates the wrong joker:

```
FAIL: pop wrote scale=0.863610 onto joker 0, which is the joker that shifted
      into the removed slot -- the event is animating the wrong entity
exit 134
```

Two things had to be right for that to be a real test rather than a passing one:

- **`tick_pop`/`tick_shake` respect `event.active`.** The engine only ticks
  active events. A helper that ignored that would exercise a path nothing
  reaches, and would make a correctly-cancelled event look like it was still
  animating. This was a genuine bug in the test: it reported a failure against
  correct code because it drove a cancelled event by hand.
- the removal is followed by `game_remove_joker()` with **no** frame timing, so
  the stale state is deterministic rather than frame-dependent.

### Mutation table: 8 attempted, 8 caught, 0 survivors

| # | mutation | result |
|---|---|---|
| M1 | no range check in either add function | caught |
| M2 | range check in shake only | caught |
| M3 | no `event_remove_joker_indexed` call from `game_remove_joker` | caught |
| M4 | repair helper is a no-op | caught |
| M5 | survivors not re-pointed (blanket cancel only) | caught |
| M6 | off-by-one: `> joker_count` | caught |
| M7 | resolver's `joker_count` bound removed | caught |
| M8 | NULL guard removed from `event_func_pop` | caught |

Both production files `cmp`-verified byte-identical after the run. The suite
binary is deleted before each rebuild — without that, `make` reused a cached
binary and the final control ran a *mutated* build, which reported a false
failure. Worth knowing: a "control failed after restore" result is more likely
a stale build than a real regression.

### The first fix attempt did not work, and the test said so

The first implementation re-resolved `event->draw` from `card_index` on every
frame, which is what `event_init_move_card` does. The stale tests **still
failed**. After the shift the index names a valid joker, so re-resolution and a
bounds check both succeed while the animation plays on the wrong entity. That is
why the repair happens at removal time. A fix that read plausibly and satisfied
every bound check was still wrong; the test caught it.

### The two survivors

M7 and M8 survived the first pass: with the removal-time repair in place, a joker
event is either re-pointed or cancelled, so the resolver's bound and the NULL
guard are **unreachable through any removal**. They survived because the only
tests driving them went through `game_remove_joker`.

Both are defence in depth, and both still matter for an index the repair does
not cover — an event whose `card_index` was never valid against the live rail.
Three cases were added that empty the rail *without* calling
`game_remove_joker`, plus one pinning the shared resolver directly. M7 and M8
now fail.

### Also run

| suite | result |
|---|---|
| `test_entity_event_joker_stale` | PASS, 11 cases |
| `test_events_score` | PASS |
| `test_automated_events` | PASS |
| `test_joker_effects` | PASS |
| `test_scoring` | PASS |
| `test_save_load` | PASS |
| `test_boss_effects` | PASS |
| `make -C tests/unit check-test-targets` | 103 suites, every one wired |

### Two defects the full gate caught, both from `pre-merge-check` and not from the suite

Neither was visible while running the new suite or its neighbours — both only
appeared once the whole lane ran, and both were **my** errors, not pre-existing.

**1. A stale generated `targets.mk` broke `make test` outright.**

```
make[2]: *** No rule to make target `test_boss_effects_2111.c', needed by `test_boss_effects_2111'.  Stop.
```

`tests/unit/targets.mk` on this branch still listed `BE2111_TARGET` — the suite
added for #2111 — but this branch is based on `github/main`, which has neither
that target nor its source file. The Makefile carried the `BE2111_SRCS` /
`BE2111_TARGET` block and its build rule across a branch switch, and
`gen_targets_mk.sh` faithfully regenerated a list that named a file this branch
does not have.

This is the same failure mode as the #2099 revert: **a generated target file is
never the source of truth.** Comparing my `targets.mk` against main's, sorted,
showed exactly one extra entry (`BE2111_TARGET`) and nothing missing. Removed
the `BE2111` declaration and rule, regenerated: 103 suites, every one wired.

**2. A new dependency from `game_items.c` broke three suites at link time.**

```
Undefined symbols: "_event_remove_joker_indexed", referenced from _game_remove_joker
```

Three suites link `game_items.c` without `entity_event.c` — `JNEG` (#2090's),
`BE`, and `TAG` — so calling into `entity_event` from `game_remove_joker` left
them with an undefined symbol. `JNEG` in particular is a suite whose whole point
is the joker rail, so it must keep building.

Fixed with a **weak** stub in `test_stubs.c`, matching the pattern already there
for `game_get_current_profile` and `game_go_to_stage`. Weak rather than adding
`entity_event.c` to three `_SRCS` lines: those suites exercise
`game_remove_joker()` with no events queued, so a no-op is their correct
behaviour rather than a stub hiding a real dependency. Verified the strong
definition still wins where `entity_event.c` *is* linked —
`test_entity_event_joker_stale` passes, so the stub is not shadowing the real
repair.

### Rebase: resolving the `targets.mk` conflict

This branch's first push conflicted on `tests/unit/Makefile` and
`tests/unit/targets.mk` — the shared-file pileup `gen_targets_mk.sh` was
written to remove (#2052). Resolved by that design's route, which is
generator-first and not hand-merge:

- **`tests/unit/Makefile` is the source of truth**, so it was resolved by hand:
  main's file plus this branch's `EEJS_SRCS` / `EEJS_TARGET` declaration block
  and its one build rule. The diff against main is pure addition.
- **`tests/unit/targets.mk` was never hand-edited.** Main's copy was restored
  and the file regenerated from the resolved Makefile with
  `make -C tests/unit targets` (104 suites). Regeneration is byte-identical to
  what shipped, which is the check that the two files agree.
- The regenerated `TEST_TARGETS` adds exactly `$(EEJS_TARGET)` to main's 103,
  inserted between `$(ECO_TARGET)` and `$(ENDLESS_TARGET)`. The line stays
  literal and sorted by target-variable name, so `check_test_targets.sh` can
  still read the `$(..._TARGET)` references off it and catch a suite that is
  DEFINED but never WIRED (#1550, #1565, #1310) — the reason #2052 rejected a
  wildcard here. Main's concurrently-added `BLD_TARGET` is intact.

Verified as a set rather than by eye: main had 103 targets, the resolved file
had 104, `main - mine` was empty, and `mine - main` was exactly `[EEJS_TARGET]`.

One trap worth recording: `git checkout --theirs` during a rebase resolves to
the branch being replayed, not to upstream. Taking "theirs" here would have
kept this branch's stale content and discarded main's. Main's blobs were fetched
explicitly by SHA.

### What the resolution was checked against

A conflict resolution that quietly drops an assertion fails silently, so the
rebased tree was re-checked behaviourally rather than trusted:

- All 11 cases present and named; the count is identical before and after the
  rebase (11 → 11).
- The suite **fails** against the pre-fix source (exit 134) and **passes**
  against the fixed source.
- Dropping the three index-range cases still fails on the removal-repair
  assertion, so that half is load-bearing independently of the other three.
- Mutation table on the rebased tree: 7 of 8 caught. The survivor (removing the
  NULL guard from `event_func_pop`) is an equivalent mutant — that guard's only
  effect is to skip `event->draw->scale`, and `event->draw` is only NULL when
  the resolver returned NULL, so the resolver is already the defence at that
  call site. Both production files restored byte-identical afterwards.

Two harness traps are kept here because both *report success while being
wrong*. `git clang-format` reflowed these guards across lines during the
rebase, which broke every literal-string mutation anchor and made the first
post-rebase run describe mutations as impossible rather than stale. And an
unscoped `count=1` stripped the identical guard in `event_init_shake` instead of
the one under test, producing a false survivor. The harness now matches
structurally and scopes each mutation to its own function.

### Unverified

- **No PPSSPP run.** The wrong-entity animation is visual — a joker popping when
  it should not — and this is a host-side suite asserting `scale`/`angle`. A
  Gros Michel / Cavendish / Popcorn round in PPSSPP would confirm it visually.
- **`event_refresh_draw` on the ~20 other event families was not audited.** The
  four funcs changed are SHAKE and POP; the other `event->draw` users
  (`juice`, `dissolve`, `explode`, `shatter`, `interpolate_value`) still hold
  pointers into the rail and are equally exposed. `event_add_juice()` is called
  two lines above `game_remove_joker()` at `joker_independent.c:174`/`182`, so
  the class is not closed beyond these two functions. Filed as a follow-up
  rather than fixed here, because each family has its own lifetime semantics
  and the repair would need auditing per type.

- [ ] Build passes (`make clean && make`)
- [ ] Tests pass (`make test`)
- [ ] Visual verification (if UI change)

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

<!-- Anything else worth recording: gotchas, alternatives considered, follow-ups. -->

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
