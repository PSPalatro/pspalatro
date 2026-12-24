---
type: doc
status: in-progress
area: project
tags: [shop,boosters,odds]
---

# CHG-2891-spectral-pack-weights

Issue: https://github.com/scotthawes/PSP-latro/issues/2891
Audit: `docs/audit/SHOP-ODDS-2026-12-12.md` §Booster packs

| Field | Value |
|-------|-------|
| Created | 2026-12-12 |
| Last updated | 2026-12-12 |
| Owner | build agent |

## Context

The odds audit found the port's Spectral row in `g_booster_packs_weights` is exactly
the Buffoon row, twice the reference: `{1.2, 0.6, 0.15}` against `{0.6, 0.3, 0.07}`.
That put a pack slot on Spectral 8.33 % of the time against the reference's 4.33 %,
and on a jumbo Spectral pack 2.56 % against 1.34 % — the "I always get a jumbo
spectral" half of the owner's report.

The reference numbers are the sums of its duplicate art variants (`game.lua:685-688`):
two normal centres at 0.3, one jumbo at 0.3, one mega at 0.07.

## Approach

Change the one row and pin the resulting shares in a host test, so a future nudge to
Spectral frequency has to argue with a number rather than with a feeling.

Nothing else moves: the other four kinds already match the reference to the weight,
and the pack contents, pick counts and prices are unchanged.

## Tasks

- `src/game_data.c`: Spectral row `{1.2, 0.6, 0.15}` → `{0.6, 0.3, 0.07}`, with the
  reference line recorded beside it.
- `tests/unit/test_game_shop.c`: new `test_booster_kind_shares` computes each kind's
  share of the pack-slot draw from the table and asserts it against the audit's
  reference figures (28.99 / 28.99 / 28.99 / 8.70 / 4.33 %) within 0.05 pp.

## Verification

- [x] Build passes (`make edit-gate` — build ok)
- [x] Tests pass (`test_game_shop`, `make edit-gate` suites)
- [ ] Visual verification — N/A, no rendered surface changes

## Context sync

- [x] No — change is internal, no context update needed

## Notes

**A larger fault found while writing the test**: `g_booster_packs_weights_total` is
*accumulated* in `game_init_logic()` with no reset, and that function runs again on
every `game_restart_game()`. The pack roll then falls through to Spectral Mega for
`1 - 1/N` of slots. That is filed as #2897 and is the dominant cause of the symptom;
this branch fixes the weights, which are wrong independently of it.

## See Also

- [[docs/audit/SHOP-ODDS-2026-12-12|The odds audit]]
- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
