---
type: doc
status: in-progress
area: project
tags: [shop,editions,odds]
---

# CHG-2893-joker-edition-bands

Issue: https://github.com/scotthawes/PSP-latro/issues/2893
Audit: `docs/audit/SHOP-ODDS-2026-12-12.md` §Adjacent: editions

| Field | Value |
|-------|-------|
| Created | 2026-12-12 |
| Last updated | 2026-12-12 |
| Owner | build agent |

## Context

Shop jokers and Buffoon-pack jokers rolled editions 2-4x too often: Holographic 6 %
against the reference's 1.4 %, Polychrome 1 % against 0.3 %, Foil 4 % against 2 %.

The reference does not roll independent dice per edition. `poll_edition`
(`functions/common_events.lua:2055-2075`) draws one number and reads four nested
bands off the top of it: Negative 0.3 %, Polychrome 0.3 %, Holographic 1.4 %, Foil
2 %, all scaled by `G.GAME.edition_rate` (1 base, 2 Hone, 4 Glow Up —
`card.lua:1903-1905`). The port's own comments claimed those were "the original"
rates; the four separate `random_int` tests reproduced neither the bands nor the
scaling exactly.

## Approach

One ladder instead of four dice: `shop_roll_edition(mod, allow_negative)` draws a
uniform `q` and walks the cumulative edges. It takes a per-caller `mod` so the
Standard-pack caller (#2894) can pass the reference's `2` and forbid Negative
through the same function rather than a second copy.

`shop_edition_rate()` keeps the port's voucher mapping (Hone 2, Hone Plus/Glow Up 4),
which is the reference's `edition_rate`.

## Tasks

- `src/util_shop.c`: `game_util_get_shop_joker_edition` now calls
  `shop_roll_edition(1.0, true)`; the four-dice body and its comments are gone.
- `tests/unit/test_game_shop.c`: new `test_joker_edition_bands` draws 200,000 jokers
  and asserts each band within 0.15 pp of the reference, then asserts Glow Up
  quadruples Polychrome to 1.2 %.

## Verification

- [x] Build passes (`make edit-gate` — build ok)
- [x] Tests pass (`make edit-gate` suites, including `test_voucher_pipeline`'s Hone
      doubling case)
- [ ] Visual verification — N/A, no rendered surface changes

## Context sync

- [x] No — change is internal, no context update needed

## Notes

The same function is what #2894 needs for Standard-pack cards (`mod = 2`,
`allow_negative = false`); that ticket changes the caller, not the ladder.

## See Also

- [[docs/audit/SHOP-ODDS-2026-12-12|The odds audit]]
- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
