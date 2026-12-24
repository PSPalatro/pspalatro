---
type: doc
status: done
area: gameplay
tags: [parity, testing, audit, modifiers]
---

# CHG-2934-enhancement-edition-seal-sweep

Issue: https://github.com/scotthawes/PSP-latro/issues/2934

| Field | Value |
|-------|-------|
| Created | 2026-12-21 |
| Last updated | 2026-12-21 |
| Owner | build agent |

## Context

The card-effect sweep (#2925) audits every effect-bearing card against the local licensed
Balatro 1.0.1n extraction. #2927–#2933 covered Jokers, Tarots, Planets, Spectrals, Vouchers
and Boss Blinds. This batch audits all 8 enhancements, 5 editions (Base/Foil/Holographic/
Polychrome/Negative) and 4 seals, fixes confirmed mechanics/wiring mismatches, and records a
verdict, citation and evidence for every one in `docs/card-effect-audit-matrix.md`.

## Approach

- Compare `card.lua` scoring helpers, `eval_card`, held-card/end-of-round/discard state
  events and util predicates against the C scoring coroutine and discard flow.
- Fix Gold Seal (scored `p_dollars`), Purple Seal (discard-time Tarot), Blue Seal (exact
  last-hand Planet at end of won round), Gold enhancement (end-of-round only with Red/Mime),
  Red Seal (per-card scoring and held/end-of-round retrigger), Reserved Parking/Raised Fist
  held-card placement, Stone pure-card append, debuffed Wild flush calculation, and Joker
  edition ordering (Foil/Holo before ability; Polychrome after).
- Pin every fix with literal reference-derived host regressions driving the real shipping
  scoring/discard/cashout handlers.

## Tasks

- [x] Audit all 8 enhancements, 5 editions and 4 seals; record matrix verdicts/citations/evidence.
- [x] Fix Gold/Red/Blue/Purple seal mechanics and end-of-round held-card effects.
- [x] Fix Gold enhancement timing, Lucky/Lucky Cat, Stone pure scoring, debuffed Wild, Joker edition ordering.
- [x] Move Reserved Parking and Raised Fist to held-card individual scoring; fix Glass + Sixth Sense; recompute Midas/Vampire debuff.
- [x] Add/adjust literal host regressions and update old expectations.
- [x] Update matrix, plan, change record, card-modifiers/booster-packs/jokers specs and feature parity.

## Verification

- [x] Focused host suites pass (`test_card_effect_audit`, `test_events_score`,
      `test_events_cashout`, `test_events_actions`, `test_poker_evaluation`,
      `test_automated_events`, `test_card_clock`, `test_hand_sequence`,
      `test_save_load`, `test_seal_pipeline`, `test_game_shop`, `test_capacity_rules`,
      `test_joker_negative_invariant`).
- [x] Full host loop: `make -C tests/unit all -j8`, then 120 suite binaries with
      Python 3.12 on PATH; only pre-existing `test_subpage_chrome` failure
      (`headers == 5` stale #2883 labels). `test_swizzle_parity` passes with Python 3.12.
- [x] `python3 scripts/check-doc-index.py` (176 documents), `check-context.sh`,
      `check-chg-record.sh origin/main`, `scripts/gates/gen_path_map.py --check` pass.
- [x] `make edit-gate EDIT_GATE_ARGS="--base origin/main --budget 240"` — OK: build ok,
      40 suites pass in 16 s of 240 s.
- [x] PSPSDK build: `make -j8 EBOOT.PBP EBOOT_QA.PBP` rc=0. Headless QA smoke
      (`QA_CASE_NO_KILL=1`, no PSPLink): `boot_menu`, `run_arc_shop_exit`,
      `blinds_select_to_ingame`, `ingame_play_hand` PASS (one emulator-load retry);
      goldens skipped per direction.

## Notes

The reference extraction is local-only/untracked; matrix citations name its line numbers
without committing game-derived files. No save format change was needed:
`last_poker_hand` is set on every played hand before a round can end, so Blue Seal always
sees the current round's last hand; existing SaveData v17–v21 fields already persist
enhancement/edition/seal and consumable edition/slot state.

Corrected rules that had drifted in canonical specs: Gold Seal pays while scored (not at
end of round), Purple Seal fires on discard and is silent when debuffed, Blue Seal copies
the exact last-hand Planet (not random), Red Seal is silent when debuffed, Glass shatters
once per scoring card after scoring (not per Red Seal repeat), Reserved Parking is a
held-card scoring effect (not cashout/discard), and Joker Foil/Holographic apply before
the Joker's ability while Polychrome applies after.
