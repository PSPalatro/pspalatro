---
type: doc
status: done
area: gameplay
tags: [parity, testing, audit, tarot]
---

# CHG-2929-tarot-parity-sweep

Issue: https://github.com/scotthawes/PSP-latro/issues/2929

| Field | Value |
|-------|-------|
| Created | 2026-12-18 |
| Last updated | 2026-12-18 |
| Owner | build agent |

## Context

The card-effect sweep (#2925) audits every effect-bearing card against the local licensed
Balatro 1.0.1n extraction. #2927 audited the 94 table-driven joker rows, #2928 the 56
custom-case joker rows, and #2926 built the matrix and shared host fixtures. This batch audits
all 22 Tarot cards, fixes confirmed mechanics mismatches, and records a verdict, citation and
evidence for every one in `docs/card-effect-audit-matrix.md`.

## Approach

- Compare each Tarot handler, gate, hint/name and pricing rule against `card.lua`,
  `functions/common_events.lua`, `functions/misc_functions.lua`, `game.lua` and
  `localization/en-us.lua`.
- Fix confirmed mismatches in the shipping event handler, gates, central debuff helper,
  pool selection, sell prices and save fields.
- Pin every fix with literal host regressions driving the real event handler/scoring path.
- Extend `SaveData` with v18 fields and a version boundary so v17 saves remain loadable.

## Tasks

- [x] Audit all 22 Tarot rows and record matrix verdicts/citations/evidence.
- [x] Fix confirmed mechanics mismatches (conversion debuffs and full-deck counts, Death
      facing, Hanged Man debuff edges, held debuffed Steel/Gold/Glass guards, central boss
      debuff helper, Fool, High Priestess/Emperor creation and pools, Wheel name/gate/edition
      bands/Oops, Temperance sell values, Judgement fresh add/discovery/pools, Fortune Teller
      global total, save v18).
- [x] Add/adjust host regression tests for every fixed rule and the gate boundaries.
- [x] Update the matrix and feature-parity record; add this change record and plan.

## Verification

- [x] Focused host suites pass: `test_events_actions`, `test_events_score`,
      `test_capacity_rules`, `test_automated_events`, `test_save_load`, `test_game_shop`,
      `test_boss_effects`, `test_card_effect_audit`. Full host loop: 120 binaries, 119 pass
      (only pre-existing `test_subpage_chrome` fails on stale #2883 labels).
- [x] `python3 scripts/check-doc-index.py` — docs corpus ok; `check-context.sh` and
      `check-chg-record.sh origin/main` pass.
- [x] `make edit-gate EDIT_GATE_ARGS="--base origin/main --budget 240"` — OK: build ok,
      74 suites in 26 s of 240 s.
- [x] PSPSDK build: `make -j8 EBOOT.PBP EBOOT_QA.PBP` rc=0. Headless QA smoke
      (`QA_CASE_NO_KILL=1`, no PSPLink): `boot_menu`, `run_arc_shop_exit`,
      `blinds_select_to_ingame`, `ingame_play_hand` all PASS; goldens skipped per user
      direction.

## Notes

The licensed reference extraction is local-only/untracked; matrix citations name its line
numbers without committing game-derived files. The used-card masks follow the reference
`G.GAME.used_jokers` level (live held + shelf/pack cards, cleared by removal, bypassed by
Showman), not a permanent ever-seen history; `tarot_uses_total` is the run-global
`consumeable_usage_total.tarot` counter.
