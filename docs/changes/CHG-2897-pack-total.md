---
type: doc
status: in-progress
area: project
tags: [shop,boosters,state]
---

# CHG-2897-pack-total

Issue: https://github.com/scotthawes/PSP-latro/issues/2897
Found while fixing #2891; audit: `docs/audit/SHOP-ODDS-2026-12-12.md`

| Field | Value |
|-------|-------|
| Created | 2026-12-12 |
| Last updated | 2026-12-12 |
| Owner | build agent |

## Context

The owner reported that the shop "always" offers jumbo Spectral packs. The weight
audit (#2887) found the Spectral row doubled and that was fixed in #2891 — but the
weights were not the main cause.

`g_booster_packs_weights_total` was **accumulated** in `game_init_logic()`
(`game_state.c:97-101`) with no reset, and `game_init_logic()` runs again on every
`game_restart_game()` — menu PLAY, challenge select, run setup, and the in-game quit
paths. From the first restart the total was 2x the real sum.

`game_util_get_new_booster_pack` rolls `random_double(0, total)` and returns the first
bucket whose cumulative weight passes it; when nothing does, it falls through to the
last cell — `*type = SPECTRAL, *size = MEGA`. So after N inits, `1 - 1/N` of booster
slots were Mega Spectral packs: over half after one restart.

`test_events_score.c` had already recorded the non-idempotence as a hazard and worked
around it by never calling init twice, which is why no suite caught it.

## Approach

Delete the cache. The generator derives the total from the table on each call (15
double adds per pack slot), so there is no state that an extra init can corrupt and
no reset to forget. The global is removed from `game_data.c`, `game_types.h`,
`game_state.c` and `test_stubs.c`.

The new test drives the real generator and checks the outcome distribution, not the
table: an inflated total is exactly the failure mode a table-shaped test misses.

## Tasks

- `src/util_shop.c`: `game_util_get_new_booster_pack` sums `g_booster_packs_weights`
  itself; the comment records why the cache existed and why it went.
- `src/game_state.c`: the accumulation loop is gone.
- `src/game_data.c`, `src/game_types.h`, `tests/unit/test_stubs.c`: the
  `g_booster_packs_weights_total` declaration and definition are removed.
- `tests/unit/test_game_shop.c`: new `test_booster_draw_matches_shares` draws 4,000
  packs through the real generator and asserts each kind's frequency within 2 pp of
  the reference share. A fall-through shows up as 100 % Spectral, which the old
  table-only assertions could not see.
- `tests/unit/test_events_score.c`: its note about the accumulator is updated to say
  the cache no longer exists, keeping the profile-reload reason intact.

## Verification

- [x] Build passes (`make edit-gate` — build ok)
- [x] Tests pass (`make edit-gate` suites)
- [ ] Visual verification — N/A, no rendered surface changes

## Context sync

- [x] No — change is internal, no context update needed

## Notes

The derive-don't-cache shape is deliberately chosen over "reset the total in init":
a reset fixes today's call site and leaves the next one to rediscover the bug, while a
derived sum cannot disagree with the table it is derived from.

## See Also

- [[docs/audit/SHOP-ODDS-2026-12-12|The odds audit]]
- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
