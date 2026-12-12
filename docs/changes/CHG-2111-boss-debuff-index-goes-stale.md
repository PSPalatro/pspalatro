---
type: doc
status: done
area: project
tags: [template]
---

# CHG-2111-boss-debuff-index-goes-stale

<!-- The id above is the issue this branch serves — scaffolded by
     scripts/workflow/chg-new.sh, never typed by hand. Never take the next number
     from INDEX.md: a local max+1 cannot see a sibling branch. -->

| Field | Value |
|-------|-------|
| Created | 2026-10-03 |
| Last updated | 2026-10-03 |
| Owner | build agent |

## Context

Crimson Heart and Eclipse store the **slot number** of a debuffed joker and
dereference it later under a `>= 0` guard that never consults `joker_count`.
`game_remove_joker()` shifts the rail left to close a gap, so any removal
between the debuff and the clear re-indexes the array underneath the stored
number. Selling a joker that sorts before the debuffed one leaves the stored
index pointing at a slot past the live rail, and
`game_clear_boss_effects()` writes `white_factor = 0.0f` through it.

`MAX_JOKERS` is a fixed 1024 array, so the stray write does not fault — it
lands inside the array on a joker that is not in play. The symptom a player
sees is the other half: the joker that *was* debuffed is never cleared, so its
`white_factor` stays `1.0f` and it renders permanently face-down for the rest
of the run. The issue framed this as a bounds violation; the reachable
behaviour is a stuck debuff plus a write outside the rail.

The invariant was already known to the codebase — `game_util_is_joker_debuffed()`
(`util_boss.c:338`) bounds-checks before dereferencing. The eight write sites
missed it.

Two staleness sources exist, not one:

- **a removal** — the case the issue describes;
- **a save** — `save_run.c:187,394-395` restores all three fields straight from
  disk, so a save written with a larger rail than the one loaded carries a
  stale index that never passed through `game_remove_joker` at all. A fix that
  only guards reads would still be wrong for this path.

Both are covered. Two further sites the issue did not list
(`util_boss.c:722-745`, a second copy of the re-enable block) had the same
shape and are fixed too; the eight sites were found structurally rather than
from the issue's line numbers.

<!-- Why does this change need to happen? What problem does it solve? -->

## Approach

Two parts, because either alone leaves a path open.

**1. Invalidate at the source — `game_remove_joker()` (`game_items.c:385`).**
A removal is the one event that invalidates every outstanding boss reference,
so it resets all three fields to `-1` at the point they go stale. This is the
issue's proposal 2 and it fixes the class rather than each read site: the eight
guards become defence in depth rather than the only defence.

Both Eclipse slots are reset together, not just crimson. They are set as a pair
(`util_boss.c:623-624`) and cleared as a pair, so resetting one would leave the
other dangling.

**2. Bounds-check every read site — 8 sites.** All eight `if (<field> >= 0)`
guards that dereference that field as a joker index gained a `&& <field> <
joker_count`. Five in `util_boss.c` (585, 604, 610, 736, 742), three in
`game.c` (730, 738, 744).

Part 2 is what covers the save path, which never reaches part 1. Both were kept
because each covers a route the other does not — M1 and M3 in the table below
each survive with only one half present.

Stored identity (issue proposal 3) was not done: it needs a joker UID that does
not exist yet, and the rail is shift-only today, so it would be speculative.

<!-- How will this be implemented? Key decisions and trade-offs. -->

## Tasks

- [x] `game_remove_joker()` — reset `boss_crimson_debuffed_joker`,
      `boss_eclipse_debuffed_1`, `boss_eclipse_debuffed_2` to `-1` after the
      shift and decrement (`game_items.c:385`)
- [x] `game_clear_boss_effects()` — bounds-check the crimson and both Eclipse
      slots before dereferencing (`game.c:730,738,744`)
- [x] `game_util_drawn_to_hand_boss_effects()` — bounds-check the crimson and
      both Eclipse slots in both re-enable blocks (`util_boss.c:585,604,610`
      and `736,742`)
- [x] `tests/unit/test_boss_effects_2111.c` — new suite, 11 cases
- [x] `tests/unit/Makefile` — `BE2111_SRCS` / `BE2111_TARGET` plus its build
      rule, declared beside `BE`; `targets.mk` regenerated (103 suites)

<!-- The concrete steps, one per line. A record carrying unfilled placeholder
     boxes is scaffold, not a record, and check-chg-record.sh rejects it. -->

## Verification

New suite `test_boss_effects_2111`, linking the **real** `game.c`,
`game_items.c` and `util_boss.c` (`BE2111_SRCS`, the same source set as `BE`).

The bug is reproduced before the fix:

```
FAIL: game_clear_boss_effects after a sale wrote white_factor=0.000000 to
      slot 2, which is past the live rail (joker_count=2)
exit 134
```

Two assertions, because the stray write and the stuck debuff are different
failures and either alone would let the other through:

- `assert_no_write_past_live_rail` — every slot at or past `joker_count` must
  still hold its sentinel. Every slot in the 1024-entry array is seeded to
  `SENTINEL`, so a write outside the rail is visible rather than plausible.
- `assert_no_joker_left_debuffed` — no live joker may remain above 0.5 after the
  clear. This is the player-visible symptom.

`reseed_dead_tail()` re-seeds the slots past the rail immediately after each
removal. `game_remove_joker` leaves stale *copies* of live jokers there — the
shift writes `jokers[j-1] = jokers[j]` without clearing the tail — so those are
not writes by the code under test. Without the re-seed the assertion fired on
the shift's own leftovers, which is how the first run of this suite failed for
the wrong reason.

### Mutation table: 7 attempted, 7 caught, 0 survivors

| # | mutation | result |
|---|---|---|
| M1 | no invalidation in `game_remove_joker` (part 2 alone) | caught |
| M2 | only crimson invalidated, Eclipse's two slots forgotten | caught |
| M3 | `util_boss.c` read sites unguarded (part 1 alone) | caught |
| M4 | `game.c` clear path unguarded | caught |
| M5 | off-by-one: `<= joker_count` | caught |
| M6 | crimson bound dropped from both files | caught |
| M7 | invalidated before the shift rather than after | caught |

All three production files `cmp`-verified byte-identical after the run.

### The two survivors that mattered

**M5 survived the first pass.** The bounds were `<= joker_count`, which permits
the write exactly one past the rail. No test produced `index == joker_count`:
the stale-index case used a far index (5, 4, 7), which only a badly wrong guard
reaches. `index == joker_count` is precisely what selling joker 0 produces, so
the boundary case was added to `test_stale_index_from_a_save_is_bounds_checked`.

**M3 then survived, and it was the more interesting one.** With the
`game_remove_joker` fix in place, reverting the `util_boss.c` bounds changed
nothing observable — every test reached those sites only *after* a removal, and
the removal had already reset the fields. Part 1 was masking part 2, so half
the fix was untested. Two cases were added that hand
`game_util_drawn_to_hand_boss_effects()` a stale index which never passed
through a removal — the shape a save can restore — which is exactly the route
part 1 cannot cover. That is why both halves are kept.

### Also run

| suite | result |
|---|---|
| `test_boss_effects` (the existing 32-case suite, untouched) | PASS |
| `test_boss_effects_2111` | PASS, 11 cases |
| `test_joker_negative_invariant` | PASS |
| `test_joker_effects` | PASS |
| `test_events_score` | PASS |
| `test_stickers` | PASS |
| `make -C tests/unit check-test-targets` | 102 suites, every one wired |

### Unverified

- **No PPSSPP run.** The stuck-debuff symptom is visual — a joker rendering
  face-down for the rest of the run — and this is a host-side suite, so the
  symptom is asserted through `white_factor` rather than seen on a frame. A
  Crimson Heart round with a joker sold mid-round should be played to confirm
  the joker is no longer stuck after the blind clears.
- `make golden-test` was not run; no rendered frame changes, but the gate does
  not compare frames either way.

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
