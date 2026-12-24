---
type: doc
status: done
area: gameplay
tags: [parity, testing, audit, jokers]
---

# CHG-2928-custom-joker-parity-sweep

Issue: https://github.com/scotthawes/PSP-latro/issues/2928

| Field | Value |
|-------|-------|
| Created | 2026-12-18 |
| Last updated | 2026-12-18 |
| Owner | build agent |

## Context

The card-effect sweep (#2925) audits every effect-bearing card against the local licensed
Balatro 1.0.1n extraction. #2926 built the matrix and host fixtures; #2927 audited the 94
table-driven rows. This batch audits the remaining 56 custom-case joker handlers
(pre-score, discard, end-round, cashout, blind-select, passive rules and copy effects) and
records a verdict, citation and evidence for every one in `docs/card-effect-audit-matrix.md`.

## Approach

- Compare each custom-case handler and passive rule against `game.lua` config and
  `card.lua` / `functions/*.lua` call sites; record expected mechanism and reference
  citation in the matrix.
- Fix confirmed mismatches (wrong constants, missing triggers, wrong timing, debuff leaks,
  stale-param state, copy compatibility) in the shipping handlers and data.
- Pin every fix with a literal reference-derived host regression driving the real
  scoring/discard/cashout/select-blind/draw event or handler seam; avoid production test
  hooks.
- Keep the sweep's shared seams compatible with #2927: Castle is owned by the table sweep;
  the custom sweep reuses `game_util_reset_round_card_targets` only for Mail-In Rebate.

## Tasks

- [x] Audit all 56 custom-case jokers and record matrix verdicts/citations/evidence.
- [x] Fix confirmed mechanics mismatches (Wee Joker, Shoot the Moon, Seeing Double,
      Flower Pot, Sixth Sense, Mail-In Rebate, Trading Card, Burnt Joker, Delayed
      Gratification, Gift Card/Egg/sell value, Invisible Joker, Cartomancer, Certificate,
      Matador, Joker Stencil, Raised Fist, Superposition, Blackboard, Satellite,
      Bloodstone, Mr. Bones, Ancient Joker, Midas Mask, Blueprint/Brainstorm).
- [x] Add/adjust host regression tests for every fixed rule and the passive/debuff edges.
- [x] Update the matrix and feature-parity record; add this change record and plan.

## Verification

- [x] Focused host suites pass: `test_card_effect_audit` (full #2927 + #2928 regressions),
      `test_events_cashout`, `test_events_score`, `test_events_actions`,
      `test_events_actions_blind_booster`, `test_joker_effects`,
      `test_joker_parity_2138`, `test_joker_parity_2308`, `test_game_util`,
      `test_stickers`, `test_save_load`, `test_juice_until`, `test_poker_evaluation`,
      `test_util_cards`, `test_game_shop`, `test_boss_effects`.
- [x] `python3 scripts/check-doc-index.py` — docs corpus ok.
- [x] `PATH=/usr/local/bin:$PATH make edit-gate EDIT_GATE_ARGS="--base origin/main --budget 240"` — OK:
      76 suites in 29 s (build ok). Added `src/util_joker.c` to the path-map
      textual-includes list so its unity inclusion through `game_util.c` is covered.
- [x] PPSSPP/headless QA smoke (`make qa-case CASES=...`, `QA_CASE_NO_KILL=1`, no PSPLink):
      `boot_menu` PASS, `blinds_select_to_ingame` PASS, `ingame_play_hand` PASS
      (`[QA_HAND] played`). Goldens and the landing-gate pixel half skipped per
      user direction.

## Notes

The licensed reference extraction is local-only/untracked; matrix citations name its line
numbers without committing game-derived files. All 150 joker matrix rows (94 table + 56
custom) now carry reference-backed verdicts and host evidence.
