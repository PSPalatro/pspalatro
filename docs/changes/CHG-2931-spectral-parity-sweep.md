---
type: doc
status: done
area: gameplay
tags: [parity, testing, audit, spectrals]
---

# CHG-2931-spectral-parity-sweep

Issue: https://github.com/scotthawes/PSP-latro/issues/2931

| Field | Value |
|-------|-------|
| Created | 2026-12-19 |
| Last updated | 2026-12-19 |
| Owner | build agent |

## Context

The card-effect sweep (#2925) audits every effect-bearing card against the local licensed
Balatro 1.0.1n extraction. #2927-#2930 covered jokers, tarots and planets. This batch audits
all 18 Spectral cards, fixes confirmed mechanics, targeting, creation/destruction,
edition/seal, Joker pool, persistence and gate mismatches, and records a verdict, citation
and evidence for every one in `docs/card-effect-audit-matrix.md`.

## Approach

- Compare the Spectral table, handler switch, card creation/destruction helpers, Joker
  creation pools, edition/seal paths, hand-size state, and gates against `game.lua`,
  `card.lua`, `functions/common_events.lua`, `functions/misc_functions.lua` and
  `functions/state_events.lua`.
- Route fixed-rarity Spectral Joker creation (Wraith rare, The Soul legendary) through one
  shared pool helper and the existing edition poll helper.
- Turn the known hand-card removal hooks into one Spectral helper driving Glass Joker and
  Canio, and add shared helpers for hand creation, editionless-joker selection and
  non-eternal Joker compaction.
- Persist the cumulative Ectoplasm penalty counter as an append-only SaveData v20 field
  with a v19 default of 1.
- Pin every fixed rule with literal host regressions driving the real event handler and
  real use path.

## Tasks

- [x] Audit all 18 Spectral rows and record matrix verdicts/citations/evidence.
- [x] Fix Familiar/Grim/Incantation, Immolate, Talisman, Aura, Wraith, The Soul, Ankh,
      Hex, Ectoplasm, Cryptid, Sigil/Ouija and all Spectral use gates.
- [x] Add SaveData v20 `ecto_minus` persistence, v19 fallback, and new-run reset.
- [x] Update hints for the corrected Talisman/Ectoplasm/Immolate rules.
- [x] Add/adjust literal host regression tests for every fixed rule and gate.
- [x] Update matrix, plan, change record, feature-parity, architecture save-version note
      and consumables spec.

## Verification

- [x] Focused host suites pass: `test_events_actions`, `test_capacity_rules`,
      `test_save_load`, `test_stats`, `test_game_state`, `test_game_shop`,
      `test_consumable_effects`, `test_events_score`, `test_card_effect_audit`.
- [x] Full host loop: 120 binaries; only pre-existing `test_subpage_chrome` failure.
- [x] `python3 scripts/check-doc-index.py`, `check-context.sh`,
      `check-chg-record.sh origin/main` pass (173 documents).
- [x] `make edit-gate EDIT_GATE_ARGS="--base origin/main --budget 240"` — OK: build ok,
      74 suites in 35 s of 240 s.
- [x] PSPSDK build: `make -j8 EBOOT.PBP EBOOT_QA.PBP` rc=0. Headless QA smoke
      (`QA_CASE_NO_KILL=1`, no PSPLink): `boot_menu`, `run_arc_shop_exit`,
      `blinds_select_to_ingame`, `ingame_play_hand` all PASS; goldens skipped per direction.

## Notes

The reference extraction is local-only/untracked; matrix citations name its line numbers
without committing game-derived files. SaveData v20 appends `ecto_minus` after
`run_planets_used`; v19 and older saves default the counter to 1, while
`save.hand_size` continues to restore the already-applied hand-size total.
