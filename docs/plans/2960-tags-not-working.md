---
type: doc
status: done
area: project
tags: [tags, parity, plan]
---

# Plan: #2960 — tags not working

**Current** — implemented for #2960; once landed it is the record of the decision.
**Issue:** [#2960](https://github.com/scotthawes/PSP-latro/issues/2960)

## Goal

A play report ("tags aren't working") was traced to systemic drift between the
port's tag wiring and the reference (`tag.lua`, `game.lua`,
`functions/state_events.lua`, `functions/button_callbacks.lua`,
`functions/UI_definitions.lua`, `functions/common_events.lua`). Reconcile
assignment, trigger dispatch and every tag effect with the reference, with
literal host regressions for each path.

## Root causes found

1. Blind tags were never assigned at run start, and were re-rolled on every
   blind advance instead of once per ante.
2. `TAG_TRIGGER_NEW_BLIND` had no caller, so Standard/Charm/Meteor/Buffoon/
   Ethereal packs and Boss Tag never fired.
3. Boss Tag was gated to `run.blind == BOSS`, which cannot be skipped.
4. Handy/Garbage used cashout rows and per-round counters; Investment was
   consumed on the first non-boss cashout; Skip hard-coded `$5 * skips` without
   the configured value.
5. Juggle permanently raised `base_hand_size` at shop start instead of adding
   a temporary +3 at round start.
6. Top-up ignored Joker slot capacity.
7. Uncommon/Rare and edition tags were consumed at shop entry without creating
   or freeing the Joker they promise.
8. Coupon Tag was consumed by the first purchase and excluded boosters.
9. D6 Tag made only the first reroll free at the normal $5 base, rather than
   starting the shop's rerolls at $0 and escalating from there.
10. Voucher Tag set `extra_voucher_slot` with no consumer; no second voucher
    was generated.
11. Ethereal Tag opened a Mega Spectral pack instead of a normal one.

## Changes

- **Assignment timing** — `game_start_run()` assigns Small/Big/Boss tags;
  `game_go_to_next_blind()` assigns only on the Boss→next-ante wrap and keeps
  the ante's tags across Small→Big→Boss.
- **Trigger dispatch** — skip fires `IMMEDIATE` then `NEW_BLIND`;
  `game_go_to_next_blind()` fires them on blind-select entry and opens a queued
  tag booster via `game_open_pending_tag_booster()`; `NEW_BLIND` stops after the
  first applying tag. `tag_get_blind_tag()` and `tag_take_pending()` support
  creation-time consumption.
- **Effects** — Handy/Garbage immediate from run totals
  (`run_hands_played_total`, `run_unused_discards`); Investment persists until
  boss defeat; Skip `$5 * skips`; Economy debt floor; Top-up honours slot room;
  Juggle uses `temp_hand_size` fired in `game_start_ingame()` and cleared at
  `SCORE_END_ROUND`; Boss Tag rerolls from any blind; booster tags queue packs
  (Ethereal normal); Coupon marks all current singles and boosters `couponed`;
  D6 base cost 0; Voucher Tag queues `voucher_type2`/`voucher_available2`,
  promoted into the voucher slot after the first purchase.
- **Shop Joker tags** — generation consumes `SHOP_JOKER_C` for a forced free
  Uncommon/Rare Joker and `SHOP_JOKER_E` for a free edition on the generated
  Joker.
- **Save format v22** — append `run_hands_played_total`,
  `run_unused_discards`, `voucher_type2`, `voucher_available2` to `SaveData`;
  older saves default to zero/-1/false.
- **Docs** — updated `docs/design/specs/tags.md`, `booster-packs.md`,
  `vouchers.md`, `shop-pricing.md` and `docs/feature-parity.md`.

## Verification approach

- Focused host suites: `test_tag_system`, `test_game_shop`,
  `test_events_actions_blind_booster`, `test_events_actions_shop_buy`,
  `test_game_state`, `test_save_load`, plus dependent event/voucher suites.
- `make edit-gate`, full host loop and docs/context/CHG/path-map checks.
- PSP build + headless QA smoke (no PPSSPP interactive run; goldens skipped per
  session direction).

## Record

- Change record: `docs/changes/CHG-2960-tags-not-working.md`.
- Spec: `docs/design/specs/tags.md`.
