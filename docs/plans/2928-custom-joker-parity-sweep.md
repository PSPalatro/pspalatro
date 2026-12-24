---
type: doc
status: done
area: gameplay
tags: [parity, testing, audit, jokers]
---

# Plan: #2928 — custom-case joker parity sweep

**Current** — implemented for #2928; once landed it is the record of the decision.
**Issue:** [#2928](https://github.com/scotthawes/PSP-latro/issues/2928) (parent [#2925](https://github.com/scotthawes/PSP-latro/issues/2925))

## Goal

Audit the 56 custom-case joker implementations (the non-table rows: pre-score/discard/
end-round/cashout/select-blind handlers and passive rules) against the local licensed
Balatro 1.0.1n extraction, record a reference-backed verdict for every card in
`docs/card-effect-audit-matrix.md`, fix confirmed mechanics mismatches, and pin every
fix with a host regression test driving the real shipping handler/event path.

## Scope

Trigger conditions, predicates, deltas, scaling, event ordering, target selection and
run-state interactions. Presentation/art/animation stay out of scope except where a
hint stated the wrong rule (corrected with the mechanics).

## Confirmed mismatches fixed

- **Wee Joker**: +8 Chips per scored 2 and pays its accumulated chips (was +10 on any
  2–10 and paid nothing).
- **Shoot the Moon**: +13 Mult per held Queen (was +40 Chips/+4 Mult); debuffed Queen ignored.
- **Seeing Double**: X2 requires a Club and another suit; one Wild fills only one suit.
- **Flower Pot**: one Wild fills only one missing suit (was satisfying all four).
- **Sixth Sense**: lone first-hand 6 is destroyed and creates a Spectral, with no
  X6 Mult (was adding X6 and leaving the 6 in the deck).
- **Mail-In Rebate**: pays $5 per discarded card matching the round's rank target
  (was $2 per played Four of a Kind); round target rerolled at round start.
- **Trading Card**: fires on the first discard when exactly one card is discarded, pays
  $3 and destroys it (the incremented `discards_used_in_round` had made the old check inert).
- **Burnt Joker**: first-discard hand evaluation now levels the actual discarded poker
  hand (was unreachable/inert and read the reset scoring hand).
- **Delayed Gratification**: pays $2 per remaining discard as a cashout bonus (was paid
  immediately into wealth/interest and used total discards).
- **Gift Card / Egg / sell value**: extra sell value lives in `joker->value` /
  consumable `extra_value` (`Card:set_cost` max(1, floor(cost/2)) + extra), Gift Card
  affects self, other Jokers and held consumables (was corrupting per-joker `param1` and
  skipping self/consumables); sell price includes extra value.
- **Invisible Joker**: ready after 2 rounds (was 3); ready sale duplicates a random other
  Joker, not the leftmost.
- **Cartomancer**: creates the Tarot when a Blind is selected (was at end of round).
- **Certificate**: adds the card + uniformly random seal on first hand drawn (was on
  blind select, stake-gated and 1-in-5 chance).
- **Matador**: pays $8 money (was +8 Chips).
- **Joker Stencil**: counts every Stencil copy in its XMult formula.
- **Raised Fist**: lowest-rank scan excludes Stone cards; a debuffed lowest card gives no Mult.
- **Superposition**: any qualifying straight including Straight Flush triggers the Tarot.
- **Blackboard**: matches the reference Stone/Wild/Smeared/debuff suit rules and empty-hand case.
- **Satellite**: $1 per unique Planet type used this run (was $2 per use), tracked by mask.
- **Bloodstone**: suit checked before the 1-in-2 roll so non-Hearts don't consume it.
- **Mr. Bones**: rescue at ≥25% of the blind now works through the early-loss guard,
  self-destructs the Joker and proceeds to cashout.
- **Ancient Joker**: suit rerolls to a different suit each round.
- **Midas Mask**: skips debuffed face cards.
- **Blueprint/Brainstorm**: copies respect reference `blueprint_compat` (incompatible
  Jokers such as Rocket/Showman/passives are not copied).
- **Showman / Oops / Smeared / Shortcut / Four Fingers / Pareidolia / Splash / Hiker /
  Face/Photograph/Baron/To Do List/To the Moon/Golden Joker/Rocket/Reserved Parking/
  Turtle Bean/Chicot** audited and pinned against reference rules; debuff guards added
  to discard/cashout/select-blind loops and passive joker queries.

## Verification approach

Literal reference-derived host regressions in `tests/unit/test_card_effect_audit.c`,
`test_events_cashout.c`, `test_events_score.c`, `test_events_actions.c`,
`test_game_shop.c`, `test_poker_evaluation.c`, `test_util_cards.c`,
`test_joker_parity_2138.c`, `test_joker_parity_2308.c`, `test_boss_effects.c`.

## Record

- Matrix: `docs/card-effect-audit-matrix.md` (56 `joker-custom` rows).
- Change record: `docs/changes/CHG-2928-custom-joker-parity-sweep.md`.
