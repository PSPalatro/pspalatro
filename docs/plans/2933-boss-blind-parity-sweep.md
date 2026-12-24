---
type: doc
status: done
area: gameplay
tags: [parity, testing, audit, bosses]
---

# Plan: #2933 — boss blind parity sweep

**Current** — implemented for #2933; once landed it is the record of the decision.
**Issue:** [#2933](https://github.com/scotthawes/PSP-latro/issues/2933) (parent [#2925](https://github.com/scotthawes/PSP-latro/issues/2925))

## Goal

Audit all 28 reference Boss Blinds plus the five documented custom-boss deviations
against the local licensed Balatro 1.0.1n extraction, record a reference-backed
verdict for every boss in `docs/card-effect-audit-matrix.md`, fix confirmed
mechanics mismatches, and pin every fix with a literal host regression driving the
real shipping handler/state path.

## Scope

Blind selection eligibility and avoidance, rewards, score multipliers and the
`Blind:disable` state, `set_blind` / `press_play` / `debuff_hand` / `modify_hand` /
`drawn_to_hand` / `stay_flipped` / `debuff_card` / `defeat` hooks, card/Joker
interactions (Matador, Luchador, Chicot, Verdant Leaf sale, static Joker
modifiers), and save persistence for boss counters and Pillar flags.

## Confirmed mismatches fixed

- **Selection pool and avoidance:** replaced the custom ante-8 showdown pool and the
  min-10 real showdown / max-10 regular windows with reference `get_new_boss`
  (real Showdown bosses at `ante % 8 == 0`, regular min-ante eligibility, no max
  cutoff), fewest-used counters persisted in SaveData v21, and custom types 28–32
  never selected (kept for save compatibility as deviations).
- **Rewards / score multiplier:** Showdown bosses pay $8 (blind-select display,
  sidebar and cashout) instead of $5; `Blind:disable` effective mults (Wall 2x,
  Violet Vessel 2x, Needle 1x) applied to the live score target.
- **Lifecycle timing:** `set_blind` effects apply at round start (Manacle, Water,
  Needle, Amber Acorn, Crimson prep), so rerolls no longer leak or skip effects;
  boss cleanup/defeat runs before the shop; Pillar's `played_this_ante` flags are
  set for every played card, survive Small/Big, clear on boss defeat, and persist in
  SaveData v21.
- **Blind:disable:** Luchador/Chicot/Verdant Leaf disable the blind in place instead
  of clearing `current_boss`: restores Water discards, Needle hands, Manacle hand
  size (+ draw 1), reveals face-down cards/Jokers, clears forced selection/debuffs,
  and suppresses all abilities/restrictions/scores.
- **Hook / Tooth:** Hook discards 2 random held (unselected) cards with hook=true
  without spending a discard; Tooth charges $1 per played card with no $0 floor.
- **Eye / Mouth / Arm / Ox:** record state and apply effects at play/score start
  instead of `END_ROUND` after `current_poker_hand` was reset to NONE; Arm levels
  the hand down before scoring; Ox uses the round most-played hand recomputed after
  Boss defeats (tie goes to the higher-tier hand).
- **Flint:** runs after pre-score Jokers with reference rounding
  `floor(x*0.5+0.5)` and arms Matador.
- **Matador:** armed only by real triggers (debuffed scoring card, Flint, Arm
  level-down, Ox match), stays armed for every Matador copy in the hand, and does
  not falsely fire for always-on abilities.
- **Crimson Heart:** preps the initial draw, excludes the previously disabled Joker
  when 2+ are held, and disabling Jokers removes their static add-to-deck modifiers
  (Juggler etc).
- **Amber Acorn:** flips a single Joker face down too (shuffle only when >1).
- **Serpent / Wheel:** Serpent draw override respects disable; Wheel chance uses
  non-debuffed Oops copies and stays on the dedicated stream.
- **Cerulean Bell:** draws clear non-forced highlights, recompute the hand preview,
  and forced selection clears on play/discard/disable.
- **Boss Tag:** rerolls through the new pool without applying boss effects and
  consumes Director's Cut's once-per-ante reroll (Retcon exempt).

## Verification approach

Literal reference-derived host regressions in `tests/unit/test_boss_effects.c`,
`test_events_score.c`, `test_events_cashout.c`, `test_events_actions.c`,
`test_save_load.c`, `test_stats.c`, `test_sidebar.c` and `test_tag_system.c`,
driving the real apply/disable/press/draw/score/cashout/save handlers.

## Record

- Matrix: `docs/card-effect-audit-matrix.md` (28 `boss` rows + 5 custom deviation rows).
- Change record: `docs/changes/CHG-2933-boss-blind-parity-sweep.md`.
