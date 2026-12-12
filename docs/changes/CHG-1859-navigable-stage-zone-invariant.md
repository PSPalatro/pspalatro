# CHG-1859-navigable-stage-zone-invariant

## Every navigable stage must claim a focus zone

## Purpose

#1831 added a `GAME_STAGE_SHOP` case to `game_default_input_zone()` and #1846
added `GAME_STAGE_BLINDS`. Both were correct in themselves, and neither
prevented the next one. This adds the guard that does.

## The gap

`game_default_input_zone()` returns `false` for a stage it has no case for, and
the caller then leaves `input_focused_zone` untouched. So a missing case does
not fail — it **silently carries the previous stage's zone into the new one**.

That silence is precisely what #1846 was: `GAME_STAGE_BLINDS` had no case, the
shop's `SHOP_NEXT_ROUND` zone stayed focused, and the blinds screen was
unfocusable. Three defects in one cycle (#1831, #1846, #1853) share the shape
*trust a field without validating it*.

A hand-written case per stage cannot hold the property on its own, because
forgetting one is indistinguishable from a deliberate "no default". The test
closes that loop: a new navigable stage without a default fails here, and the
failure names the stage.

## Exclusions, each reasoned

- **`GAME_STAGE_MENU`** assigns `INPUT_FOCUSED_ZONE_MENU` directly
  (`game_state.c:731`) rather than through `game_default_input_zone()`.
- **`GAME_SUBSTAGE_INGAME_PICK_HAND`** deliberately claims nothing:
  `game_switch_stage()` calls `game_start_ingame()`, which assigns the zone
  itself (`game.c:548`). Asserting a claim here would assert the wrong
  mechanism and push the code toward a duplicate assignment.
- **`GAME_STAGE_GAME_OVER` / `GAME_STAGE_YOU_WIN`** are terminal. The player
  never navigates out of them, so the zone focused on arrival is never used to
  leave and a stale one is harmless.

## A false positive worth recording

The first draft asked every stage with `GAME_SUBSTAGE_SHOP_MAIN` and reported
`GAME_STAGE_INGAME` as violating the invariant. It was not a violation — it was
a meaningless question. Substage values are **per-stage**:
`GAME_SUBSTAGE_SHOP_MAIN` and `GAME_SUBSTAGE_INGAME_PICK_HAND` are both `0`.
The test now pairs each stage with its own default substage.

This is the same shape as the class of bug being guarded against: a value
trusted without checking that it is valid in its context. The guard has to hold
itself to the standard it enforces.

## Scope

No production change. This is a test and a comment. The dispatcher-level stage
check discussed in #1846 is still not built — the invariant is that no
navigable stage is *left without* a zone, not that a stale zone is *rejected*
at dispatch time. Those are different guarantees, and only the first is claimed
here.

## Evidence

- Full unit suite: 42/42, exit 0.
- Mutation control: making the #1846 branch unreachable fails 8 checks,
  exit 1. This test's own assertion was confirmed firing **independently** of
  the #1846-specific tests, so it is a guard rather than decoration.
