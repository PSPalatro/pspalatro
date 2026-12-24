---
type: doc
status: done
area: gameplay
tags: [parity, testing, audit, planets]
---

# CHG-2930-planet-parity-sweep

Issue: https://github.com/scotthawes/PSP-latro/issues/2930

| Field | Value |
|-------|-------|
| Created | 2026-12-18 |
| Last updated | 2026-12-18 |
| Owner | build agent |

## Context

The card-effect sweep (#2925) audits every effect-bearing card against the local licensed
Balatro 1.0.1n extraction. #2927, #2928 and #2929 covered jokers and tarots. This batch audits
all 12 Planet cards, fixes confirmed hand-level and wiring mismatches, and records a verdict,
citation and evidence for every one in `docs/card-effect-audit-matrix.md`.

## Approach

- Compare the Planet table, handler, pool gating, usage tracking and persistence against
  `game.lua`, `card.lua`, `functions/common_events.lua` and `functions/misc_functions.lua`.
- Implement the reference `level_up_hand` formula as one shared helper and route all
  hand-level mutations through it.
- Persist the unique-planet run mask directly with a v19 append-safe save field; derive
  hand chips/mult from saved levels on load.
- Pin every fix with literal host regressions driving the real planet/event/save paths.

## Tasks

- [x] Audit all 12 Planet rows and record matrix verdicts/citations/evidence.
- [x] Fix Saturn growth Mult, hand-level formula callers (planets, Space Joker, Burnt
      Joker, The Arm, Black Hole, Orbital Tag), save/load hand derivation, unique-planet
      persistence and new-run resets.
- [x] Add/adjust host regression tests for every fixed rule.
- [x] Update matrix, feature parity, architecture save-version note, plan and change record.

## Verification

- [x] Focused host suites pass: `test_consumable_effects`, `test_events_actions`,
      `test_events_score`, `test_save_load`, `test_card_effect_audit`, `test_tag_system`,
      `test_events_cashout`, `test_stats`, `test_game_state`.
- [x] Full host loop: 120 binaries; only pre-existing `test_subpage_chrome` failure.
- [x] `python3 scripts/check-doc-index.py`, `check-context.sh`,
      `check-chg-record.sh origin/main` pass (172 documents).
- [x] `make edit-gate EDIT_GATE_ARGS="--base origin/main --budget 240"` — OK: build ok,
      75 suites in 27 s of 240 s.
- [x] PSPSDK build: `make -j8 EBOOT.PBP EBOOT_QA.PBP` rc=0. Headless QA smoke
      (`QA_CASE_NO_KILL=1`, no PSPLink): `boot_menu`, `run_arc_shop_exit`,
      `blinds_select_to_ingame`, `ingame_play_hand` all PASS; goldens skipped per direction.

## Notes

The reference extraction is local-only/untracked; matrix citations name its line numbers
without committing game-derived files. v18 saves rebuild the run planet mask from held
Satellite `param1` values (the only copy v18 stored); v19 stores the mask directly.
