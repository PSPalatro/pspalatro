---
type: doc
status: done
area: gameplay
tags: [parity, testing, audit, planets]
---

# Plan: #2930 — planet parity sweep

**Current** — implemented for #2930; once landed it is the record of the decision.
**Issue:** [#2930](https://github.com/scotthawes/PSP-latro/issues/2930) (parent [#2925](https://github.com/scotthawes/PSP-latro/issues/2925))

## Goal

Audit all 12 Planet cards against the local licensed Balatro 1.0.1n extraction,
record a reference-backed verdict for every card in `docs/card-effect-audit-matrix.md`,
fix confirmed hand-level and consumable wiring mismatches, and pin every fix with a
literal host regression driving the real shipping handler.

## Scope

Planet table values, `level_up_hand` growth formula, hand base chips/mult derivation,
consumable use/cleanup wiring, unique-planet run accounting, softlocked Planet pool
gating, and persistence across save/load. UI/art/animation stay out of scope except for a
wrong rule in the hint value.

## Confirmed mismatches fixed

- **Saturn**: Straight growth Mult was `+4` per level; the reference hand table
  (`game.lua:1997`) has `l_mult = 3`, so level 2 is 60 Chips / 7 Mult.
- **Hand-level growth formula**: the port added flat values from callers and never
  derived `chips`/`mult` from the level. Added `game_util_level_up_hand()` /
  `game_util_sync_poker_hand_level()` implementing `level = max(0, level+amount)`,
  `mult = max(s_mult + l_mult*(level-1), 1)`, `chips = max(s_chips + l_chips*(level-1), 0)`
  (common_events.lua:464-468), and routed planets, Space Joker, Burnt Joker, The Arm,
  Black Hole and Orbital Tag through it.
- **Black Hole**: leveled all hands by fixed +5 Chips/+2 Mult (including the non-hand
  `NONE` row); now levels each of the 12 real hands with its own growth.
- **Save/load hand upgrades**: only hand levels were restored, leaving chips/mult at
  defaults after Continue. Load now derives chips/mult from restored levels.
- **Unique planets used**: `run_planets_used` was not directly persisted (only rebuilt
  from a held Satellite's `param1` on load). Added SaveData v19 `run_planets_used`, reset
  it at new run and `game_init_logic`, reconstruct legacy v18 saves from Satellite mirrors,
  and made the Satellite hint read the run-global mask.
- **Planet softlock pool flags** reset on a new run alongside the fresh hand-played state.

## Verification approach

Literal reference-derived host regressions in `tests/unit/test_consumable_effects.c`,
`tests/unit/test_events_actions.c`, `tests/unit/test_events_score.c`,
`tests/unit/test_card_effect_audit.c`, `tests/unit/test_tag_system.c`,
`tests/unit/test_save_load.c`, and `tests/unit/test_stats.c`.

## Record

- Matrix: `docs/card-effect-audit-matrix.md` (12 `planet` rows).
- Change record: `docs/changes/CHG-2930-planet-parity-sweep.md`.
