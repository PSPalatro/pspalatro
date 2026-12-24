---
type: doc
status: done
area: gameplay
tags: [parity, testing, audit, vouchers]
---

# CHG-2932-voucher-parity-sweep

Issue: https://github.com/scotthawes/PSP-latro/issues/2932

| Field | Value |
|-------|-------|
| Created | 2026-12-21 |
| Last updated | 2026-12-21 |
| Owner | build agent |

## Context

The card-effect sweep (#2925) audits every effect-bearing card against the local licensed
Balatro 1.0.1n extraction. #2927–#2931 covered Jokers, Tarots, Planets and Spectrals. This
batch audits all 32 Vouchers (16 base + 16 Plus), fixes confirmed mechanics, pricing,
generation, pack, scoring, unlock and persistence mismatches, and records a verdict,
citation and evidence for every one in `docs/card-effect-audit-matrix.md`.

## Approach

- Compare the voucher table, buy handler, shop rate/generation helpers, pack
  initialization, scoring coroutine, pricing helper, profile counters and unlock
  conditions against `game.lua`, `card.lua`, `functions/UI_definitions.lua`,
  `functions/common_events.lua`, `functions/button_callbacks.lua`,
  `functions/state_events.lua`, `functions/misc_functions.lua` and `globals.lua`.
- Route every buy price through one `Card:set_cost` helper (`shop_card_cost`) and
  every shop-item weight through one scaled reference rate table.
- Add shop playing-card generation and buy path for Magic Trick/Illusion, Omen Globe's
  Arcana Spectral replacement, Telescope's handlist tie scan, and Observatory's
  consumable `joker_main` phase after Jokers.
- Implement the reference eligible-voucher pool and all 16 Plus unlock conditions driven
  by immediate career counters; append the counters and unlock bitmask to `Profile` as
  format v8 with a v7 offsetof migration.
- Pin every fixed rule with literal host regressions driving the real handler, generator,
  pack initializer, scoring/cashout coroutine and profile loader.

## Tasks

- [x] Audit all 32 voucher rows and record matrix verdicts/citations/evidence.
- [x] Fix costs/hints, discount rounding, Overstock slots, reroll decrement, Crystal
      Ball/Omen Globe slots and Arcana replacement, Telescope/Observatory,
      Hone/Glow Up Negative bands, Merchant/Tycoon rates, Magic Trick/Illusion shop
      cards, Hieroglyph/Petroglyph, Paint Brush/Palette, Blank/Antimatter,
      Director's Cut/Retcon and the voucher pool.
- [x] Add Profile v8 counters + 16 unlock conditions and v7 migration.
- [x] Add/adjust literal host regressions for every fixed rule and update old
      expectations (costs, Grabber+ +1, Magic Trick no forced tarot, profile v8).
- [x] Update matrix, plan, change record, feature parity, architecture/persistence note
      and voucher/shop-pricing specs.

## Verification

- [x] Focused host suites pass: `test_events_actions_shop_buy`, `test_game_shop`,
      `test_events_score`, `test_events_cashout`, `test_voucher_pipeline`,
      `test_stats`, `test_save_load`.
- [x] Full host loop: 120 binaries; only pre-existing `test_subpage_chrome` failure.
- [x] `python3 scripts/check-doc-index.py` (174 documents), `check-context.sh`,
      `check-chg-record.sh origin/main` pass.
- [x] `make edit-gate EDIT_GATE_ARGS="--base origin/main --budget 240"` — OK:
      build ok, 73 suites in 37 s of 240 s.
- [x] PSPSDK build: `make -j8 EBOOT.PBP EBOOT_QA.PBP` rc=0. Headless QA smoke
      (`QA_CASE_NO_KILL=1`, no PSPLink): `boot_menu`, `run_arc_shop_exit`,
      `blinds_select_to_ingame`, `ingame_play_hand` PASS; goldens skipped per direction.

## Notes

The reference extraction is local-only/untracked; matrix citations name its line numbers
without committing game-derived files. Profile format v8 appends the voucher career
counters, minimum hand size and `voucher_unlocks` mask after `deck_stake_wins`; v7 saves
zero-fill the block via the existing `offsetof` migration. Illusion's reference hint
mentions a Seal but the reference `create_card_for_shop` code does not add one; the port
follows the code and records the discrepancy in the matrix/spec.
