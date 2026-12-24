---
type: doc
status: done
area: game
tags: [shop, boosters, events, bugfix, plan]
---

# Plan: #2876 — the surviving shop pack stays visible

**Current** — implemented and landed for #2876.
**Issue:** [#2876](https://github.com/scotthawes/PSP-latro/issues/2876)

## Fault

After using an item from one opened pack and returning to the shop, the other
pack was not drawn. The pack state was correct (`available == true`, live count
and shelf compaction already fixed by #2817/#2886), so the fault was in the
draw path.

Opening a pack starts `EVENT_EXPLODE` on
`&g_game_state.shop.boosters[opened].booster.draw`. The game loop runs
`automated_event_run()` before `event_run()`. On the final frame of
`BOOSTER_EXPLODE_WAIT`, `BLIND_OPEN_SUBSTAGE` compacts `boosters[]`, shifting the
survivor into the opened slot, and then `event_run()` runs the explode event's
completion on that same address. `event_func_explode()` sets the survivor's
`alpha` to 0, so the pack is on the shelf but transparent on return to the shop.

`event_add_explode()` is a no-op under `reduced_motion`, which is why the
existing shelf tests never hit the ordering.

## Changes

- **Cancel shifted-target events.** Add
  `event_cancel_draws_in_range(const void *base, size_t bytes)` to
  `src/entity_event.c` (declared in `src/events_api.h`). It deactivates active
  events whose `DrawObject *` falls inside the range, clears `draw`/`card`, and
  updates `g_event_count`. This is the same invariant
  `event_remove_joker_indexed()` enforces for the joker rail, applied to a
  value array that shifts in place.
- **Call before compaction.** In `src/events_actions_blind_booster.c`, cancel
  events aimed into `g_game_state.shop.boosters` immediately before
  `game_util_consume_shop_booster()` shifts the survivors, then call
  `game_set_shop_card_positions()` to re-centre the surviving pack on the live
  `booster_count` and initialise its draw state for the shop return.
- **Regression.** Extend `tests/unit/test_events_actions_blind_booster.c` with
  an interleaved `automated_event_run()` + `event_run()` frame loop under
  `reduced_motion = false`: open the first of two packs, assert the survivor is
  available, alpha 1, dissolve 0, layout called, and no active event points into
  the shelf array.

## Out of scope

- The unrelated draw-path reports #2868/#2875 — they are separate missing-tile
  investigations and do not share this stale-pointer cause.

## Record

- Change record: `docs/changes/CHG-2876-shop-pack-survivor.md`.
- Spec updated: `docs/design/specs/shop.md` (§8 shelf compaction rule).
