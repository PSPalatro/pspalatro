# CHG-1682-skip-blind-routing

| Field | Value |
|-------|-------|
| Created | 2026-09-21 |
| Last updated | 2026-09-21 |
| Owner | build agent |

## Context

#1682: skipping a blind routed to the shop instead of blind selection. The
reference flow is skip → next blind shown in blind selection → player
proceeds when ready; a skip bypasses the shop (shops are visited after
*beating* a blind, via cashout).

## Approach

One-line fix in `SKIP_BLIND_TRANSITION`
(src/events_actions_blind_booster.c): call `game_go_to_next_blind()` instead
of `game_go_to_stage(GAME_STAGE_SHOP, GAME_SUBSTAGE_SHOP_MAIN)`. The helper
advances `run.blind` (ante rollover, boss-effect application, pending
tag-booster routing included) and lands in `GAME_STAGE_BLINDS` with the
BLIND focus zone — exactly the reference post-skip state. No new mechanism;
the skip event's own reward/tag/Throwback work is untouched.

Note on double-advance: entering `GAME_STAGE_BLINDS` from another stage
re-invokes `game_go_to_next_blind()` (game_state.c), but from within blinds
`previous_stage == BLINDS` so the guard skips it — one advance total.

## Tasks

- [x] Route skip transition through `game_go_to_next_blind()`
- [x] Update the two skip cases in `test_events_actions_blind_booster.c` to
      the new contract (blind advances SMALL→LARGE→BOSS, lands BLINDS select)
- [x] Neighbour suite (`test_events_actions`) still green

## Verification

- `./tests/unit/test_events_actions_blind_booster` → all 5 PASS, RC=0
  (skip SMALL → blind=LARGE; skip LARGE → blind=BOSS; both land BLINDS
  select; discovery/reward/skips unchanged)
- `./tests/unit/test_events_actions` → all passed, RC=0
- clang-format clean on both edited files
- Visual verification: n/a (stage-routing change; golden shop/blinds frames
  unaffected — no pixels moved, only which screen shows after skip)

## Context sync

- [x] No — change is internal, no context update needed

## Notes

- No test pins skip→shop anywhere else (grep over tests/unit clean).
- Push/commit used the documented skips: corpus gate red on main (#1700),
  zero failures naming this diff.
