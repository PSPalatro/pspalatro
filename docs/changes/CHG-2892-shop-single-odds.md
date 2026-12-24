---
type: doc
status: in-progress
area: project
tags: [shop,odds]
---

# CHG-2892-shop-single-odds

Issue: https://github.com/scotthawes/PSP-latro/issues/2892
Audit: `docs/audit/SHOP-ODDS-2026-12-12.md` §Shop singles

| Field | Value |
|-------|-------|
| Created | 2026-12-12 |
| Last updated | 2026-12-12 |
| Owner | build agent |

## Context

A base deck's shop offered planets 19.0 % of the time where the reference offers
14.29 %, and jokers 67.0 % against 71.43 %.

The port rolled `joker 67 / tarot 14 / spectral 0-or-6` and gave **the remainder** to
planets. The `// 13` beside it was correct once, when spectral singles were 6 on
every deck; PSP-4 made them Ghost-only and the remainder became 19 on a base deck.
Ghost Deck was already within 0.7 pp.

The reference's rate table is `joker 20 / tarot 4 / planet 4 / spectral 0`, raised to
spectral 2 on Ghost (`card.lua:1889-1892`), rolled over the sum.

## Approach

State all four weights and delete the remainder arithmetic:

| deck | joker | tarot | planet | spectral | shares |
|---|---|---|---|---|---|
| base | 71 | 14 | 14 | 0 | 71.7 / 14.1 / 14.1 / 0 |
| Ghost | 71 | 14 | 14 | 7 | 67.0 / 13.2 / 13.2 / 6.6 |

Both are within 0.35 pp of the reference's 71.43 / 14.29 / 14.29 / 0 and
66.67 / 13.33 / 13.33 / 6.67.

Stating planet also fixes the `no_shop_jokers` challenge path by accident: it zeroes
the joker weight, and the old remainder then handed 81 % of the shop to planets.
Removing a category now redistributes proportionally, which is what the reference
does when a challenge sets `joker_rate = 0` (`game.lua:2110`).

Both copies of the computation (fresh shop and the reroll path) are changed together;
they were already duplicated line for line.

## Tasks

- `src/game_shop.c`: four weight constants replace the three-plus-remainder shape;
  `planet_w` is `CHANCE_PLANET_SHOP_SINGLE_BASE` in both copies.
- `tests/unit/test_game_shop.c`: new `test_shop_single_shares` generates 20,000
  one-slot shops on each deck and asserts all four type shares within 1 pp of the
  reference.

## Verification

- [x] Build passes (`make edit-gate` — build ok)
- [x] Tests pass (`make edit-gate` suites)
- [ ] Visual verification — N/A, no rendered surface changes

## Context sync

- [x] No — change is internal, no context update needed

## Notes

Tarot/Planet Merchant multiply the stated weights, so their resulting shares also
move toward the reference (tarot 25.9 % → 24.8 % against 25.0 %); the merchant
behaviour itself is unchanged.

## See Also

- [[docs/audit/SHOP-ODDS-2026-12-12|The odds audit]]
- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
