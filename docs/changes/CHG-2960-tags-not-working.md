---
type: doc
status: done
area: project
tags: [tags, parity, bugfix]
---

# CHG-2960-tags-not-working

Issue: https://github.com/scotthawes/PSP-latro/issues/2960

| Field | Value |
|-------|-------|
| Created | 2026-12-23 |
| Last updated | 2026-12-23 |
| Owner | build agent |

## Context

A play report ("tags aren't working") traced to systemic drift between the port
and the reference tag system (`tag.lua`, `game.lua`,
`functions/state_events.lua`, `functions/button_callbacks.lua`,
`functions/UI_definitions.lua`, `functions/common_events.lua`):

- Blind tags were never assigned at run start and were re-rolled on every blind
  advance instead of once per ante.
- `TAG_TRIGGER_NEW_BLIND` had no caller; booster tags and Boss Tag never fired.
- Boss Tag was gated to `run.blind == BOSS`, which cannot be skipped.
- Handy/Garbage used per-round counters and cashout rows instead of immediate
  run totals; Investment was consumed on non-boss cashouts; Skip did not use
  its configured value.
- Juggle permanently changed `base_hand_size` at shop entry instead of a
  round-scoped +3 at round start; Top-up ignored Joker slot capacity.
- Uncommon/Rare and edition tags were consumed at shop entry without creating
  or freeing the promised Joker.
- Coupon Tag was consumed by the first purchase and excluded boosters; D6 made
  only the first reroll free at the normal base; Voucher Tag had no consumer;
  Ethereal opened a Mega pack instead of normal.

## Approach

- Assign blind tags in `game_start_run()` and on the Boss→next-ante wrap in
  `game_go_to_next_blind()`; preserve them across ordinary advances.
- Fire `IMMEDIATE` then `NEW_BLIND` on skip and blind-select entry, stopping the
  `NEW_BLIND` loop after the first applying tag (`tag.lua` new_blind_choice).
  Open a queued tag booster in `game_open_pending_tag_booster()` and return to
  blind select when it closes. Add `tag_take_pending()` for creation-time
  consumption.
- Apply tag effects per reference: Handy/Garbage immediate run totals,
  Investment boss-only with persistence, Skip `$5 * skips`, Economy debt floor,
  Top-up slot-aware, Juggle `temp_hand_size` fired in `game_start_ingame()` and
  cleared at `SCORE_END_ROUND`, Boss Tag reroll from any blind, Ethereal normal
  Spectral, Coupon marking all current singles/boosters `couponed`, D6 reroll
  base 0, Voucher Tag queuing a second voucher promoted after the first
  purchase, and shop Joker/edition tags consuming on Joker generation.
- Persist run tag counters and the second voucher in SaveData v22
  (`save_struct_size` boundary kept so v21 and older saves still load).
- Update `docs/design/specs/tags.md`, `booster-packs.md`, `vouchers.md`,
  `shop-pricing.md`, `docs/feature-parity.md`, and add the plan row.

## Tasks

- [x] Fix blind tag assignment timing and ante persistence.
- [x] Wire `NEW_BLIND` dispatch on skip and blind select; open pending tag booster.
- [x] Reconcile Handy/Garbage/Investment/Skip/Economy/Top-up/Orbital/Juggle/Boss/booster effects.
- [x] Fix shop Joker/edition tags, Coupon, D6 and Voucher Tag (second voucher).
- [x] Add SaveData v22 fields and loader migration.
- [x] Add literal host regressions across tag, shop, blind/booster, shop-buy, game-state and save suites.
- [x] Update tag/booster/voucher/pricing/parity docs and plan/CHG records.

## Verification

- [x] Focused host suites pass: `test_tag_system` (78 PASS), `test_game_shop`,
      `test_events_actions_blind_booster`, `test_events_actions_shop_buy`,
      `test_game_state`, `test_save_load`, `test_voucher_pipeline`,
      `test_events_cashout`, `test_events_score`.
- [x] `make edit-gate` with Python 3.12 on PATH: build ok, 63 touched suites
      passed in 29s (budget 600s).
- [x] Full host loop: all 120 suite binaries ran with Python 3.12 on PATH — 119 pass;
      only the known pre-existing `test_subpage_chrome` failure (`headers == 5`,
      `test_subpage_chrome.c:272`). The `make test` check phase still reports four
      unrelated pre-existing failures on this base: `check-clean-tree-build`
      (`tex_geometry.h` header edge), `check-golden-fixtures` and its selftest
      (`src/booster_row.h` unbucketed in the golden map), and `check-pre-push-hook`
      (temp export omits `guard_rules`); this diff touches none of those paths.
- [x] PSPSDK build `make -j8 EBOOT.PBP EBOOT_QA.PBP` rc=0. Headless QA smoke
      (`QA_CASE_NO_KILL=1`, no PSPLink, goldens skipped per direction): `boot_menu`
      PASS, `run_arc_shop_exit` PASS, `blinds_select_to_ingame` PASS,
      `ingame_play_hand` PASS (all 4 cases passed).
- [x] `python3 scripts/check-doc-index.py` (180 documents, all links resolve),
      `python3 scripts/check-docs-portable.py`, `python3 scripts/doc-status.py --check`,
      `bash scripts/check-context.sh`, `bash scripts/check-chg-record.sh` and
      `python3 scripts/gates/gen_path_map.py --check` all rc=0.

## Context sync

- [x] No — internal gameplay fix; specs, feature parity and ARCHITECTURE save
      version updated, no architecture/file-ownership change. Ran
      `bash scripts/check-context.sh` — passed.

## Notes

- Voucher Tag keeps the port's single voucher UI slot and surfaces the queued
  second voucher after the first is bought, rather than adding a side-by-side
  voucher slot UI. Both fields persist so a mid-shop resume keeps the queue.
- Save format v22 appends under the v21 boundary; older saves default the run
  tag counters to zero and the second voucher to absent.
- `pending_tag_jokers`/`pending_tag_joker_rarity`/`pending_tag_edition` remain
  in `GameState` but are no longer read by shop generation.
- Goldens were skipped per session direction.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
