---
type: change
status: archived
area: project
tags: [chg, cashout,golden]
created: |
---

# CHG-1604-cashout-golden

| Field | Value |
|-------|-------|
| Created | 2026-09-19 |
| Last updated | 2026-09-19 |
| Owner | build agent |

## Context

#1604 records that the cashout panel's `TOTAL: $N` line still jumps while the sidebar money
counts up (the latter landed in #1591). Filing it surfaced a second problem that has to be
solved first: **nothing could witness this screen at all.**

The golden gate selects a screen by `RENDER_TEST_SCREEN`, whose values are stage numbers plus a
few menu substages (`src/main.c`). The cashout panel is `GAME_SUBSTAGE_INGAME_WON`, a substage of
`GAME_STAGE_INGAME`, so no warp number landed on it — the panel was the one screen in the run
with no rendering coverage. #1604 says so in as many words: "a warp that reaches it is probably a
prerequisite for calling any fix here verified rather than merely plausible."

## Approach

A seventh selector, `RENDER_TEST_SCREEN == 7`, plus `cashout:7` in `GOLDEN_ALL_SCREENS`.

The warp goes through `game_go_to_stage(GAME_STAGE_INGAME, GAME_SUBSTAGE_INGAME_WON)` — the same
call `automated_event_cash_out()`'s `CASHOUT_RISE` stage makes (`events_actions.c`) — rather than
assigning `sub_stage` directly. That matters here more than for the menu-substage screens: the
stage differs, so `game_go_to_stage` defers through the real fade and `game_switch_stage()` applies
`transition_target_substage` at the end of it. Verified by reading that path
(`game_state.c:550-596`): it sets `sub_stage` from the transition target and maps it to
`LAYER_CASH_OUT`, so the substage survives the fade instead of being reset. `ingame:2` passes
substage 0 and could not have shown this either way.

Four display fields are seeded, because a fresh boot has every one of them zero and a zeroed panel
is a state no player reaches — the panel only exists after a won round:

| Field | Value | Why |
|-------|-------|-----|
| `cash_out_blind` | 3 | the small-blind reward, the commonest non-zero case |
| `cash_out_hands` | 2 | exercises the hands row |
| `cash_out_interest` | 5 | exercises the interest row |
| `cash_out_value` | 10 | the `TOTAL:` line #1604 is about |
| `misc.cash_out_panel_y` | 160.0 | the settled end of `CASHOUT_RISE`'s 100→160 over 24 frames; 100 would pin the panel mid-slide |

`ingame:2` seeds a hand of cards for the same reason, so this follows the established pattern.

## What this golden can and cannot see

**It cannot witness the tween.** The dump fires at frame 120 of the render-test loop (~2 s in), and
the animation is 0.3 s — so by the dump the value has long settled and the frame is identical with
or without the animation. A settled-frame golden is a rendering regression witness, not an
animation witness, and reading a PASS here as "the count-up works" would be exactly the false green
the repo's golden notes warn about.

**It does witness the panel**, which had no coverage before: the layout, the backdrop, the sidebar
alongside it, and — for the follow-up — any *layout* change made to the panel while animating it.

**Measured limitation, and it is the one that matters for the follow-up.** Mutating one seeded value
(`cash_out_blind = 3` → `4`, i.e. one digit of one row) and re-running the gate:

    pixels_over_tolerance        49
    pixel_ratio_over_tolerance   0.000375
    GOLDEN PASS [cashout]

49 pixels against a 652-pixel budget — a one-digit change is ~13x inside tolerance and passes. So
this golden catches a *layout* change, a missing row, the wrong screen, or a recolour over a large
area, but it does **not** catch a value change of the class the tween fix makes. That is not a defect
in this change; it is the tolerance band doing what it was designed to do, and it means the follow-up
cannot be verified by this golden alone however carefully it is written.

## Follow-up

The tween itself is still open, and it needs a mechanism this change does not add: a way to sample
the frame *during* the 0.3 s animation rather than 2 s after it, or a host-side assertion on the
tween's own value. The mutation above sharpens the choice — a settled frame is the wrong instrument
even for the *value*, not just for the motion, so the tween needs one of:

- a `RENDER_TEST_FRAME` override (one new selector, no new concept) so the dump can land inside the
  0.3 s window; or
- a host-side assertion on the panel's displayed value, which needs it in a TU a suite already links.

Recorded rather than guessed at, because choosing between them is a harness decision and not part of
pinning the screen.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
