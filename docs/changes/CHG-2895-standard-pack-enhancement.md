---
type: doc
status: in-progress
area: project
tags: [shop,standard-pack,odds]
---

# CHG-2895-standard-pack-enhancement

Issue: https://github.com/scotthawes/PSP-latro/issues/2895
Audit: `docs/audit/SHOP-ODDS-2026-12-12.md` §Adjacent: editions

| Field | Value |
|-------|-------|
| Created | 2026-12-12 |
| Last updated | 2026-12-12 |
| Owner | build agent |

## Context

Two divergences in one Standard-pack generation loop:

- **Enhancement.** The reference picks Enhanced or Base at 40 / 60 (`card.lua:1761`).
  The port rolled `game_util_rand(-3, CARD_ENHANCEMENT_COUNT-1)` and clamped negatives
  to zero — twelve outcomes, four of which clamp to "none", so **67 %** of cards were
  enhanced. Clamping noise into a probability is the whole bug.
- **Seals.** The reference gives every Standard-pack card a flat 20 % seal chance at
  every stake (`card.lua:1765-1767`). The port applied 20 % only at Green Stake and
  above, so below that a Standard pack could never hold a seal. That gate was a port
  invention, not a reference rule.

## Approach

Both rules become named seams the suite can drive directly, the same shape
#2893/#2894 used for editions — but in `game_shop.c`, beside their one caller, not in
`util_shop.c`: the edition ladder is shared by two callers, these two are not, and
`test_debug_warp`, `test_endless` and `test_game_state` link `game_shop.c` without
`util_shop.c` (the first attempt there failed all three at link time).

- `game_shop_standard_pack_enhancement()` — 40 % enhanced, then uniform over the
  eight enhancements.
- `game_shop_standard_pack_seal()` — 20 % sealed, then uniform over the four seals,
  with no stake test.

**Decision recorded:** the owner chose to follow the reference and drop the stake
gate, so a Standard pack below Green Stake now carries seals where it could not
before. That is a visible behaviour change in play, not a refactor.

## Tasks

- `src/game_shop.c`: the two seam functions, and the Standard branch calls both; the
  clamp and the stake gate are gone from the generation loop.
- `src/game_api.h`: their declarations.
- `tests/unit/test_game_shop.c`: `test_standard_pack_enhancement_rate` (40.0 % ± 0.5
  pp, each enhancement within 10 % of even) and `test_standard_pack_seal_rate`
  (20 % ± 0.5 pp and four ~5 % seals, with the stake deliberately set *below* Green
  so the old gate would have failed the test).

## Verification

- [x] Build passes (`make edit-gate` — build ok)
- [x] Tests pass (`make edit-gate` suites)
- [ ] Visual verification — N/A, no rendered surface changes

## Context sync

- [x] No — change is internal, no context update needed

## Notes

This closes the odds audit's findings. What the audit listed and where each landed:
#2891 and #2897 (pack weights and total), #2893 and #2894 (edition bands), #2892
(single-item rates), and this one.

## See Also

- [[docs/audit/SHOP-ODDS-2026-12-12|The odds audit]]
- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
