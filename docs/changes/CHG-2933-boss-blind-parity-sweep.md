---
type: doc
status: done
area: gameplay
tags: [parity, testing, audit, bosses]
---

# CHG-2933-boss-blind-parity-sweep

Issue: https://github.com/scotthawes/PSP-latro/issues/2933

| Field | Value |
|-------|-------|
| Created | 2026-12-21 |
| Last updated | 2026-12-21 |
| Owner | build agent |

## Context

The card-effect sweep (#2925) audits every effect-bearing card against the local licensed
Balatro 1.0.1n extraction. #2927–#2932 covered Jokers, Tarots, Planets, Spectrals and
Vouchers. This batch audits all 28 reference Boss Blinds plus the five port-only custom-boss
deviations, fixes confirmed mechanics/wiring mismatches, and records a verdict, citation and
evidence for every boss in `docs/card-effect-audit-matrix.md`.

## Approach

- Compare the P_BLINDS table, `get_new_boss`, `blind.lua` hooks, state_events packaging,
  Matador/Luchador/Chicot/Verdant Leaf/Joker interactions and SaveData against the reference.
- Run boss start effects at round start (`Blind:set_blind`), `Blind:disable` through one
  state helper (Chicot/Luchador/Verdant Leaf), and score-time rules in the real scoring
  coroutine at the reference stages (debuff_hand before pre-score Jokers, modify_hand after).
- Persist boss-use counters and Pillar ante flags as an append-only SaveData v21 tail; keep
  the existing BossState most-played field and write/read it.
- Pin every fixed rule with literal host regressions driving the real shipping handlers.

## Tasks

- [x] Audit all 28 reference bosses and 5 custom deviations; record matrix verdicts/citations/evidence.
- [x] Fix reference selection pool/avoidance, $8 Showdown rewards, effective disabled mults.
- [x] Fix set_blind/disable/defeat lifecycle, Hook/Tooth/Amber/Crimson/Serpent/Wheel/Cerulean rules.
- [x] Fix Eye/Mouth/Arm/Ox/Flint ordering and Matador triggers/payout.
- [x] Add SaveData v21 counters + Pillar flags + v20 migration.
- [x] Add/adjust literal host regressions and update old expectations.
- [x] Update matrix, plan, change record, boss-blinds spec, boss-hand-rule-parity, feature parity and ARCHITECTURE.

## Verification

- [x] Focused host suites pass (`test_boss_effects`, `test_events_score`,
      `test_events_actions`, `test_events_cashout`, `test_save_load`, `test_stats`,
      `test_sidebar`, `test_tag_system`, `test_card_effect_audit`).
- [x] Full host loop: 120 binaries; only pre-existing `test_subpage_chrome` failure.
- [x] `python3 scripts/check-doc-index.py` (175 documents), `check-context.sh`,
      `check-chg-record.sh origin/main`, `gen_path_map.py --check` pass.
- [x] `make edit-gate EDIT_GATE_ARGS="--base origin/main --budget 240"` — OK: build ok,
      75 suites in 134 s of 240 s.
- [x] PSPSDK build: `make -j8 EBOOT.PBP EBOOT_QA.PBP` rc=0. Headless QA smoke
      (`QA_CASE_NO_KILL=1`, no PSPLink): `boot_menu`, `run_arc_shop_exit`,
      `blinds_select_to_ingame`, `ingame_play_hand` PASS; goldens skipped per direction.

## Notes

The reference extraction is local-only/untracked; matrix citations name its line numbers
without committing game-derived files. `SaveData` v21 appends `boss_uses[BOSS_TYPE_COUNT]`
and `card_played_ante_bits[(MAX_CARDS+7)/8]` after `ecto_minus`; v20 and earlier migrate
boss uses from the old `seen_bosses` mask and default most-played to High Card.
Deliberate deviations (pre-play refusal of hand-rule bosses, custom boss types retained but
never selected) are recorded in `docs/feature-parity.md`.
