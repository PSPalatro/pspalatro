# CHG-1846-next-round-live-lock

## Next Round live-locks on the blinds screen

## Symptom

Pressing Next Round in the shop does not take you into the round. The blinds
screen appears, but the controls are dead: the arrows do not move a selection,
and nothing progresses.

## Mechanism

Three defects compose into a live-lock. None is visible in isolation.

**1. `GAME_STAGE_BLINDS` had no stage-entry zone default.**
`game_default_input_zone()` (src/game_state.c) grew a `GAME_STAGE_SHOP` case in
#1831 and delegated to `game_util_get_default_focus_zone()`. It has no
`GAME_STAGE_BLINDS` case, so it fell through to `return false` and left
`input_focused_zone` untouched on entry.

**2. The stale zone was a shop zone.** Arriving from the shop, the field still
held `INPUT_FOCUSED_ZONE_SHOP_NEXT_ROUND`.

**3. Dispatch trusts that one field.** `game_input_update()`
(src/game_input.c:136) selects a handler from `input_focused_zone` alone, with no
check that the zone belongs to the current stage.
`game_input_update_shop_next_round()` (src/input/input_shop.c:5) binds TRIANGLE
to `game_go_to_stage(GAME_STAGE_BLINDS, ...)` with no stage check. So on the
blinds screen the shop's next-round handler ran and sent the player straight
back to the blinds — indefinitely. The screen looked correct because the
*drawing* is driven by the stage, while the *input* was still driven by the shop.

## Fix

`game_default_input_zone()` now claims `GAME_STAGE_BLINDS`, delegating to
`game_util_get_default_focus_zone()` exactly as the shop case does. That helper
already encoded `GAME_STAGE_BLINDS` to `INPUT_FOCUSED_ZONE_BLIND`
src/util_shop.c:370-356), so nothing new is encoded here and the two defaults
cannot drift.

Delegating rather than hardcoding is deliberate: an earlier draft of this fix
wrote `*out = INPUT_FOCUSED_ZONE_BLIND` under a comment claiming delegation.
Same value, no drift protection — the comment would have been a lie the next
refactor could rely on.

## A test that asserted the bug

`test_shop_focus_zone.c` contained `test_blinds_still_has_no_stage_default()`,
added in #1831. It asserted that `GAME_STAGE_BLINDS` had **no** stage default,
explicitly guarding against the shop fix "over-reaching" into a stage that set
its own zone. That reasoning was correct when written and wrong in fact: blinds
does not set its own zone on entry. The test is inverted to
`test_blinds_claims_its_own_default_zone()`.

## Test note: the transition is deferred

`game_go_to_stage()` only *records* the intent and returns
(src/game_state.c:951-953). The stage write and the zone default happen later in
`game_switch_stage()`, which `game_transition_advance()` calls once the outgoing
screen has faded. A test that asserts immediately after `game_go_to_stage()`
is testing the fade bookkeeping, not this bug — it fails with the stage still
set to the previous value. The regression test drives `game_switch_stage()`
explicitly and says why.

Reaching the real `game_switch_stage()` in this target required weak no-op
stubs for `game_go_to_next_blind()` and `game_start_shop()` in
`tests/unit/test_stubs.c`; neither symbol is on the shop-to-blinds path. The
test therefore exercises a stubbed stage switch — see #1840, which tracks the
missing draw-path coverage.

## Scope

This fixes the live-lock only. It does not add a stage check to the input
dispatcher. A zone from a previous stage being honoured on the current stage is
a general hazard, and three separate defects this cycle (#1831, #1846, #1853)
have come from trusting a field without validating it. That invariant is
recorded in the issue, not fixed here: a dispatcher-level check is a larger
change than this bug warrants and would need its own evidence.

## Evidence

- Full unit suite: 42/42, exit 0.
- Mutation control: making the new branch unreachable fails three checks in
  `test_shop_focus_zone`, exit 1.
- Not yet play-verified on device.
