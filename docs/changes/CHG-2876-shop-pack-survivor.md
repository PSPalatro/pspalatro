---
type: doc
status: done
area: project
tags: [shop, boosters, events, bugfix]
---

# CHG-2876-shop-pack-survivor

Issue: https://github.com/scotthawes/PSP-latro/issues/2876
Plan: `docs/plans/2876-shop-pack-survivor.md`

| Field | Value |
|-------|-------|
| Created | 2026-12-24 |
| Last updated | 2026-12-24 |
| Owner | build agent |

## Context

Play-testing reported that after using an item from one opened booster pack and
returning to the shop, the other pack was no longer drawn. State was already
correct: the survivor keeps `available == true`, and `booster_count` / the
compaction added in #2817/#2886 are right. The fault was in the draw state
written by an animation event.

Opening a pack queues an `EVENT_EXPLODE` aimed at the opened pack's
`DrawObject`. Those draw objects live inside `g_game_state.shop.boosters[]`.
On the frame the `BOOSTER_EXPLODE_WAIT` wait finishes, the game loop runs
`automated_event_run()` before `event_run()`: the coroutine compacts the shelf,
shifting the survivor down onto the opened pack's address, and then the same
frame's `event_run()` completes the explode on that stale pointer, setting the
survivor's `alpha` to 0. The pack was still on the shelf, with correct
availability, but drew transparent.

The existing #2817/#2886 shelf tests enabled `reduced_motion`, which makes
`event_add_explode()` a no-op, so they never exercised the real event ordering.

## Approach

- Add `event_cancel_draws_in_range(const void *base, size_t bytes)` in
  `src/entity_event.c`: deactivate every active event whose target `DrawObject`
  address lies inside the range, clear its `draw`/`card` pointers and decrement
  the active event count. This is the value-array analogue of
  `event_remove_joker_indexed()`: an array shift must not leave an event aimed
  at a different occupant of the same address.
- In `src/events_actions_blind_booster.c`, cancel shelf-targeted events before
  `game_util_consume_shop_booster()` shifts `boosters[]`, then call
  `game_set_shop_card_positions()` so the surviving pack is re-centred in the
  live-count row and its draw state is initialised cleanly for the return to
  the shop.
- Add a host regression in `tests/unit/test_events_actions_blind_booster.c`
  that drives `automated_event_run()` then `event_run()` per frame with
  `reduced_motion = false`, opens the first of two packs, and asserts the
  survivor stays available, at `alpha == 1.0`, with the layout recomputed and no
  active event still pointing into the shelf array.

## Tasks

- [x] Add `event_cancel_draws_in_range()` and declare it in `src/events_api.h`.
- [x] Cancel shelf events around booster compaction and re-layout the shop.
- [x] Add non-reduced-motion interleaved-frame regression for #2876.
- [x] Record the shelf behaviour in the shop spec and add plan/CHG records.

## Verification

- [x] Host regressions pass:
  `test_events_actions_blind_booster`, `test_game_shop`, `test_explode`,
  `test_entity_event_draw_reresolve`, `test_draw_shop`, `test_shop_screen`.
  The new test fails before the fix at the survivor's `alpha` assertion.
- [x] `make edit-gate` against `origin/main`: build ok, 41 diff-linked suites
  passed in 102s of a 600s budget.
- [x] PSP build: `make -j8 EBOOT.PBP PSP_BASE=psCARD/PSPalatroD1 DISC_ID=PSPA66366`
  rc=0.
- [x] Docs checks: `check-doc-index.py`, `check-docs-portable.py`,
  `doc-status.py --check`, `check-context.sh`, `check-chg-record.sh`.
- [x] Goldens skipped per session direction.

## Context sync

- [x] No — internal shop/event fix; updated the shop spec for the shelf rule,
  no architecture or file-ownership change. Ran `bash scripts/check-context.sh`
  — passed.

## Notes

- `game_util_consume_shop_booster()` itself stays a pure array/count rule; the
  event cancellation and re-layout belong to the coroutine that owns the shelf
  transition, since only it knows an animation event may still name the shifted
  elements.
- The existing `reduced_motion = true` tests remain as state/compaction coverage;
  the new test covers the real frame ordering and the explode animation.

## See Also

- [[docs/plans/2876-shop-pack-survivor|Plan: 2876]]
- [[docs/design/specs/shop|Screen: Shop]]
- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
