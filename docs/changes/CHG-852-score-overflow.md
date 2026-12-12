---
type: change
status: archived
area: gameplay
tags: [chg, score,overflow]
created: |
---

# CHG-852-score-overflow

| Field | Value |
|-------|-------|
| Created | 2026-08-08 |
| Last updated | 2026-08-08 |
| Owner | <agent> |
## Context

Issue #852: score arithmetic overflows uint32 mid-run. chips×mult wraps at
4.29e9 (false win/lose verdicts by ante ~9-10), x-mult chains wrap at 4.3e9
(score collapses past ante ~12), and `max_score`/`high_score_hand` stored as
int corrupts stats/high-score table at Balatro-scale scores (e30+). Blocks
#821 (endless mode).

## Approach

1. Widen `ScoringState.current_base_chips/mult` to `double` (all product
   sites become exact), `HandScoreDisplay` mirrors to `double`.
2. Plasma path: `sqrt((double)product)` clamped, no `(uint32_t)inf` UB.
3. Save format v13 + profile v3: append `double max_score` /
   `double high_score_hand` at struct end; legacy int fields kept at their
   original offsets so old saves read byte-identically. Version-gated load
   migrates int → double exactly.
4. Display/debug paths widened to double (`%g`, UI_REF_DOUBLE).

## Tasks

- [x] Widen scoring accumulators to double
- [x] Plasma sqrt clamp, no UB
- [x] SAVE_VERSION 13 + save migration (back-compat verified)
- [x] PROFILE_VERSION 3 + migration
- [x] Display formats (sidebar, ingame, stats, debug)
- [x] Unit tests: 63 PASS (overflow, x-mult chain, plasma clamp, save/profile migration)

## Verification

- `make` PSP build exit 0, zero new warnings
- `make run` unit tests 63 PASS, 0 FAIL

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
