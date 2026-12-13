# CHG-1786-wheel-rng-stream

| Field | Value |
|-------|-------|
| Created | 2026-09-22 |
| Last updated | 2026-09-22 |
| Owner | build agent |

## Context

#1786: The Wheel boss 1-in-7 rolled on the shared gameplay stream while
the reference uses a dedicated `pseudoseed('wheel')` stream — every Wheel
card shifted all downstream rolls vs the reference. Follow-up to the #853
cosmetic split, same pattern.

## Change

- New `g_wheel_rng` stream (`game_types.h` extern, defined in
  `game_state.c`), seeded per run from the run hash (`^ 0x5BD1E995u`) and
  in the test/golden seeder (`game_util_rng_seed`).
- `game_util_wheel_rand` / `game_util_wheel_chance_occurs` (`util_deck.c`,
  declared in `game_util_api.h`): Oops All 6s doubling mirrors
  `game_util_chance_occurs` verbatim.
- `THE_WHEEL` case in `game_util_stay_flipped` rolls the wheel stream.

## Verification

Extended `test_rng_determinism.c` (the #853 decider pattern):

- PASS 5: 64 wheel rolls bit-identical across reseeds; 11/64 flip at the
  fixed seed (live 1-in-7, not stuck).
- PASS 6: 3 Oops → always true; 0 Oops → 11/64. Real joker state.
- PASS 7 (the decider the jev table asked for): 80 wheel rolls
  interleaved between shared draws leave the shared sequence
  bit-identical (16/16).
- Mutant control: same procedure with shared-stream rolls → 0/16
  identical, aborts. The test bites.
- Full `make all` unit loop: green (see PR).

## Notes

- Deliberately not asserted: exact per-key reseed cadence vs the Lua
  reference (per-run seeding matches `pseudoseed` persistence as far as
  the port models runs; ante-level reseeds, if any, are a deeper
  deviation for the rng-streams tracking row).
