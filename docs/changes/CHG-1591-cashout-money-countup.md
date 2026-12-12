---
type: change
status: archived
area: project
tags: [chg, cashout,money,countup]
created: |
---

# CHG-1591-cashout-money-countup

| Field | Value |
|-------|-------|
| Created | 2026-09-19 |
| Last updated | 2026-09-19 |
| Owner | build agent |

## Context

The cashout panel's sidebar money jumped to its new value instead of counting up, while the
shop screen (and, during a round, the in-game HUD) already counted up — the reference game
treats the payout as a reward beat, not a number swap (#1591).

The cause was duplication, not a missing call. `g_shop_display_wealth` is the single float the
sidebar's money label formats (`ui/sidebar.c:429`, userdata 11), and it was tweened by *two*
private copies of the same `static` track plus last-target guard:

- `src/screen/shop.c:210-219` — 0.3s, `EASE_OUT_CUBIC`
- `src/screen/ingame.c:308-320` — 0.3s × `g_current_speedup`, same easing

`src/ui/ui_cashout.c` had no copy at all, which is why only cashout was wrong. So the defect
and the fix are the same thing: the value has one owner, and a screen that shows money calls
that owner.

Two things this change does *not* claim, both measured rather than assumed:

- **The panel's `TOTAL:` line is a different value** (`g_game_state.cashout.cash_out_value`,
  `ui_cashout.c:209`), accumulated line by line as the cashout coroutine runs and credited to
  `economy.wealth` at `END_ROUND` (`events_actions.c:664`). It is not the sidebar money and is
  not tweened here. See "Follow-ups".
- **The old duplication was not producing a visible glitch.** Two tracks on the one float both
  stay active and the last one updated wins: measured on the host, the value went
  70.370 → 75.039 and never backwards. What was actually wrong is that *which* easing applied
  depended on track allocation order rather than on the screen that should own the tween.

## Approach

`ui_sidebar_money_tween_update(float duration)` in `src/ui/sidebar.c`, declared in
`src/ui/sidebar.h`, owns the track. The three screens call it:

| Screen | Call | Duration |
|--------|------|----------|
| `screen/shop.c` | replacing its static block | `0.3f` (unchanged) |
| `screen/ingame.c` | replacing its static block | `0.3f * g_current_speedup` (unchanged) |
| `ui/ui_cashout.c` | new call, beside `ui_update_sidebar_data()` | `0.3f` (matches the shop) |

`duration` is a parameter because the phases genuinely differ — the in-game HUD scales with
`g_current_speedup` like the `VARIABLE_TIME` scoring waits — so folding it into the helper
would have dragged `g_current_speedup` into every caller's link.

The definition of `g_shop_display_wealth` deliberately stays in `screen/shop.c`: `test_shop_screen`
links `shop.c` **without** `sidebar.c`, so moving the definition to the sidebar would have broken
that target's link. The helper reaches it with `extern` — the same pattern the sidebar already
used at line 428.

`anim_start()` re-reads the target (`anim_track.c`), so retargeting mid-flight resumes from
wherever the count-up currently is rather than restarting from a stale value; that property is
pinned by a test.

## Verification

- `tests/unit/test_sidebar.c` — four new cases: counts up monotonically to the wallet and lands
  exactly on it, never stacks a second track while the wallet is unchanged, retargets mid-flight
  from the current value, and honours the caller's duration. `tests/unit/Makefile` gains
  `src/anim_track.c` to that target's `SRCS` (the tests count active tracks).
- `make golden-test` on this branch — shop, ingame and cashout-adjacent screens are the ones
  whose drawing this touches, so the six-screen gate is the control arm for the refactor:
  shop and ingame must be byte-identical to their goldens, which is only true if the shared
  helper reproduces the old per-screen behaviour exactly.
- `make test` — full host suite.
- Cashout's panel `TOTAL:` line has no host test and no golden screen (the gate's warp numbers
  cannot reach `GAME_SUBSTAGE_INGAME_WON`; see the follow-up), so that part rests on the
  `sidebar.c` tests plus review, and is called out rather than implied.

## Follow-ups

- The panel's `TOTAL: $N` is a *second* uncounted money value, and the one the player watches
  during the beat the issue describes. Tweening it needs either a new float beside
  `cash_out_value` or a warp that lands on `GAME_SUBSTAGE_INGAME_WON` so a golden can witness
  the panel. Filed separately rather than folded in, because it is a different value with a
  different owner.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
