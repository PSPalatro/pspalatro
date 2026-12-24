---
type: doc
status: done
area: gameplay
tags: [parity, testing, audit]
---

# Plan: #2926 — audit matrix foundation + pilot card

**Current** — the plan being implemented for #2926; once merged it is the record of the decision.
**Issue:** [#2926](https://github.com/scotthawes/PSP-latro/issues/2926) (parent [#2925](https://github.com/scotthawes/PSP-latro/issues/2925))

## Goal

Give the card-effect mechanics parity sweep a durable, reference-backed audit record and a
reusable host-test fixture layer, proven end-to-end on one pilot card. No production hooks are
added; the foundation is docs plus test-side helpers and one regression test at the existing
event-coroutine seam.

## Deliverables

1. **Per-card audit matrix** — `docs/card-effect-audit-matrix.md`: one row per card/effect with
   class, reference citation, expected mechanism, verdict (`verified`, `mismatch`, `deviation`),
   and evidence link. Marked as a live reference document and linked from the docs map.
2. **Shared test-side fixture helper** — `tests/unit/card_effect_fixtures.h`: resets seeded game
   state and the automation event stack, builds played-hand cards and jokers, sets scoring
   inputs, and drains the real event coroutine. No production seam is introduced.
3. **Pilot card** — **Crafty Joker** (`JOKER_TYPE_CRAFTY_JOKER`), an independent table-driven
   joker:
   - Reference citation: licensed Balatro 1.0.1n extraction, `game.lua:387` (config
     `t_chips = 80`, `type = 'Flush'`) and `card.lua:3668-3673` (when `context.poker_hands` contains
     the configured type, return `chip_mod = t_chips`).
   - Expected mechanism: independent trigger; when the played hand contains a Flush, add **+80
     chips** and no mult; when it does not, do nothing.
   - Host regression test in `tests/unit/test_card_effect_audit.c`, driving
     `joker_run_independent_effect()` and the real event stack through the helper.
4. **Wire the suite** — register the new suite in `tests/unit/Makefile`, regenerate
   `tests/unit/targets.mk`, and regenerate the path map so the edit gate sees the new suite.

## Seams under test

The existing host event-coroutine seam only: seeded `g_game_state`, `g_joker_effects` rows, and
the real shipping `joker_run_independent_effect()` / `automated_event_run()` handlers linked as
the existing joker suites link them. The helper wraps setup/teardown, not the rule under test.

## Verification

- Red-first: the Crafty Joker test fails if the rule is removed or changed (mutation check:
  Crafty chip delta 80→79, predicate `JP_HAND_FLUSH`→`JP_NONE`, and predicate
  `JP_HAND_FLUSH`→`JP_HAND_STRAIGHT` each made `test_crafty_joker_flush_pays_80_chips` abort on
  `current_base_chips == 100.0`; restored tree exits 0). The positive hand is a non-straight
  flush (A K Q J 9 suited) and the negative hand is a straight, so the test pins Flush rather
  than Straight.
- `make -C tests/unit test_card_effect_audit` and `check-test-targets` green.
- `make edit-gate` green (or a named coverage gap if one applies).
- `make landing-gate` green on the final branch before handoff.
- Docs checks: `python3 scripts/check-doc-index.py` green, matrix and plan linked from
  `docs/README.md`.
