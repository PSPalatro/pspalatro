---
type: change
status: archived
area: project
tags: [chg, cashout,total,tween]
created: |
---

# CHG-1621-cashout-total-tween

| Field | Value |
|-------|-------|
| Created | 2026-09-19 |
| Last updated | 2026-09-19 |
| Owner | build agent |

## Context

The cashout panel's `TOTAL: $N` snapped between values while the sidebar money beside it counted up
(#1591). #1604 filed it, and #1617 pinned the panel with a golden — while measuring that the golden
**cannot** catch the fix: mutating one seeded value (`cash_out_blind` 3 → 4) gives 49 px over
tolerance against a 652-px budget, a PASS. So this change needed a verification path of its own, and
that is half of what it is.

## Approach

**The tween is generalised, not copied.** #1591 wrote the glide inline for the sidebar money. The
TOTAL needed the identical logic against a different float, so it is now
`ui_tween_to(TweenF *, float *display, float target, float duration)` and
`ui_tween_snap(TweenF *, float *display, float target)` in `src/ui/sidebar.c`, and
`ui_sidebar_money_tween_update()` is a thin caller of the same helper. A second copy would have been
free to drift from the first, which is the defect #1591 itself was fixing.

`display` is a **pointer**, not a struct field, and that is load-bearing: `anim_track` writes through
a pointer for the life of the tween, so the animation has to target the value the label already
formats. A struct-owned display would need the caller to mirror it per frame, and the mirror is what
goes stale. `ui_sidebar_money_tween_update` therefore passes `&g_shop_display_wealth` directly — one
float, not two that could disagree.

**The panel's label binds the float, not the total** (`src/ui/ui_cashout.c`): `UI_REF_FLOAT` on
`g_cashout_total_display` with `"TOTAL: $%.0f"`, replacing `UI_REF_INT` on
`g_game_state.cashout.cash_out_value` with `"TOTAL: $%d"`. The float lives at file scope because the
tween holds its address. `%.0f` renders the same integer as `%d` for every payout, and that
equivalence is asserted rather than assumed (see Verification).

**Display-only, deliberately.** The wallet credit is untouched: `events_actions.c` still does
`economy.wealth += g_game_state.cashout.cash_out_value` with the integer total. Nothing but the drawn
string reads the float.

**Snap on entry.** `ui_tween_snap` fires when `cash_out_value == 0`, so a fresh payout does not count
up from the previous round's settled figure. It drops the track as well, because a panel that is
re-entered would otherwise resume an old tween.

## A guard bug the tests caught

`ui_tween_to`'s first form only skipped when `target == t->target && track active`. After a snap the
display already equals the target but no track is active, so the next per-frame call started a
zero-distance 0→0 tween — a pointless track sitting in the pool for 18 frames, every frame the panel
draws. `test_tween_snap_sets_and_clears` failed on `active_track_count() == 0` and named it. The guard
now checks the display value first and returns without starting anything.

## Verification

- `tests/unit/test_sidebar.c` — five new cases: glides monotonically and lands exactly on the target;
  a repeated target never stacks a second track (the per-frame caller case); a mid-flight change
  retargets the one track and resumes; snap sets the value, drops the track and does not restart; and
  **the format equivalence** — `"TOTAL: $%d"` and `"TOTAL: $%.0f"` are compared for every payout
  0..60, plus a settled tween displaying exactly its accumulated total. That last one is what makes
  "display-only" a checked claim rather than a comment.
- The `#1591` money-tween cases still pass unchanged beside them, which is the evidence that
  generalising the helper did not regress the sidebar.
- `make test`: 76 PASS, 0 FAIL.
- The cashout golden, re-captured on this tree after the label binding changed:
  `GOLDEN PASS [cashout]`, `pixel_ratio_over_tolerance 0.0` — **byte-exact**, so the panel draws
  the same pixels with the float binding as it did with the integer one. The frame was also
  inspected: it still shows `CASH OUT / Blind: $3 / Hands: $2 / Interest: $5 / TOTAL: $10`. That is
  the rendering half of "display-only"; the format equivalence above is the arithmetic half.

## A build error the host suite could not see

The first version declared `g_cashout_total_display` **after** the def table, and the PSP build
failed with `'g_cashout_total_display' undeclared here (not in a function)` — a file-scope
initializer cannot take the address of a variable declared later. `make test` was green throughout,
because `ui_cashout.c` is in no suite's link set (its draw path needs the licensed archive), so no
host suite compiles the file at all. Building the EBOOT is the only local check for anything in
`ui_cashout.c`; a green host suite says nothing about it. The declaration now sits above the table,
with the reason recorded there.

## What the golden still cannot do

Unchanged by this change, and stated so nobody reads a green gate as "the count-up works": the dump
fires at frame 120 (~2 s in) against a 0.3 s tween, so a settled frame is blind to the motion, and a
one-digit value change measures 49 px against a 652-px budget. The count-up's properties are pinned
by the host cases above; the frame pins that the panel still draws correctly. Those are two different
claims and neither covers the other.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
