---
type: doc
status: in-progress
area: project
tags: [shop,editions,odds]
---

# CHG-2894-standard-pack-editions

Issue: https://github.com/scotthawes/PSP-latro/issues/2894
Audit: `docs/audit/SHOP-ODDS-2026-12-12.md` §Adjacent: editions

| Field | Value |
|-------|-------|
| Created | 2026-12-12 |
| Last updated | 2026-12-12 |
| Owner | build agent |

## Context

Standard-pack playing cards carried an edition six times as often as the reference
at the foil band: foil 25 % against 4 %, holo 17 % against 2.8 %, poly 8 % against
1.2 % — half the cards in a pack.

The reference gives these cards their own poll: `poll_edition(..., edition_rate = 2,
no_neg = true)` (`card.lua:1762-1763`), so the shared edition ladder is scaled by 2
and Negative never appears.

## Approach

Reuse the ladder #2893 introduced rather than keep a second distribution:
`game_util_get_random_booster_card_edition()` becomes
`shop_roll_edition(2.0, false)`.

The function's Hone / Glow Up branches go with it. They had their own invented
curves (Hone: 25 % base; Glow Up: 10 % base) which were not multiples of anything in
the reference — the voucher multiplier now applies through `shop_edition_rate()` like
every other caller.

## Tasks

- `src/util_shop.c`: `game_util_get_random_booster_card_edition` delegates to the
  ladder with `mod = 2` and Negative forbidden; the hand-built voucher distributions
  are deleted.
- `tests/unit/test_game_shop.c`: new `test_standard_pack_edition_bands` draws
  200,000 cards and asserts Polychrome 1.2 %, Holographic 2.8 %, Foil 4.0 % within
  0.2 pp and Negative 0 %.

## Verification

- [x] Build passes (`make edit-gate` — build ok)
- [x] Tests pass (`make edit-gate` suites)
- [ ] Visual verification — N/A, no rendered surface changes

## Context sync

- [x] No — change is internal, no context update needed

## Notes

A card carrying an edition is also how the edition gets discovered (#897), so this
also slows edition discovery to the reference's pace; nothing about the discovery
bookkeeping changed.

## See Also

- [[docs/audit/SHOP-ODDS-2026-12-12|The odds audit]]
- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
