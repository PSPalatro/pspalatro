---
type: doc
status: done
area: gameplay
tags: [parity, testing, audit, modifiers]
---

# Plan: #2934 — enhancement, edition and seal parity sweep

**Current** — implemented for #2934; once landed it is the record of the decision.
**Issue:** [#2934](https://github.com/scotthawes/PSP-latro/issues/2934) (parent [#2925](https://github.com/scotthawes/PSP-latro/issues/2925))

## Goal

Audit all 8 enhancements, 5 edition values (Base, Foil, Holographic, Polychrome,
Negative) and 4 seals against the local licensed Balatro 1.0.1n extraction, record a
reference-backed verdict for every one in `docs/card-effect-audit-matrix.md`, fix
confirmed mechanics mismatches, and pin every fix with a literal host regression
driving the real shipping scoring/discard/end-of-round handler.

## Scope

Enhancement scoring and card predicates (Bonus, Mult, Wild, Glass, Steel, Stone,
Gold, Lucky), edition scoring order on playing cards and Jokers, Negative slot
accounting, seal triggers (Gold scoring money, Red retrigger on scoring/held/end of
round, Blue end-of-round exact Planet, Purple discard-time Tarot), debuff gating,
Midas Mask/Vampire enhancement transitions, and the end-of-round held-card loop.

## Confirmed mismatches fixed

- **Gold Seal timing:** was paid $3 per held Gold-sealed card at cashout. Reference
  `p_dollars` (`card.lua:1069-1074`) pays $3 each time a non-debuffed Gold-sealed card
  scores, including Red Seal retriggers. Removed the cashout row; payment is folded
  into `SCORE_ENHANCEMENTS`.
- **Purple Seal timing:** was triggered at end of round on held cards. Reference fires
  on discard (`card.lua:2255-2270`, `state_events.lua:399-400`) for non-debuffed
  discarded cards, creating one Tarot per card while room remains. Added to the real
  discard coroutine; removed the end-of-round loop.
- **Blue Seal planet:** created a random Planet at end of round without debuff/repeat
  rules. Now creates the exact Planet for `G.GAME.last_hand_played` (`last_poker_hand`,
  set in `game_set_scoring_cards_in_played_hand`) at the end of a won round, debuffed
  cards skipped, Mime repeats the effect and each pass rechecks room.
- **Gold enhancement timing:** paid $3 after every hand (including losses) via the
  old `SCORE_HAND_2` phase. Reference `get_end_of_round_effect` pays $3 only at the
  end of a won round (`card.lua:1034-1040`, `state_events.lua:171-233`), with Red Seal
  and Mime repetition. Moved to `SCORE_END_ROUND`; removed the per-hand loop.
- **Red Seal retriggers:** a persisted repeat flag meant only the first red-sealed
  scoring card retriggered; held-in-hand effects (Steel/Baron/Shoot the Moon/Reserved
  Parking/Raised Fist) and end-of-round Gold never retriggered. Reset the flag per
  card and added held/end-of-round repetition gated on the card producing an effect.
- **Reserved Parking placement:** was a cashout row paid once per held face card.
  Reference is a held-in-hand individual scoring effect (`card.lua:3304-3321`) rolled
  every played hand and repeatable by Red Seal/Mime. Moved to held-card scoring.
- **Raised Fist repetition:** independent Joker pass paid once. Moved to held-card
  individual scoring (last lowest non-Stone held card, debuffed gives none) so Red
  Seal/Mime repeat it.
- **Lucky:** kept its two independent rolls and Lucky Cat trigger on either roll; added
  literal coverage of all four outcomes and Lucky Cat +0.25x on either.
- **Stone pure-card scoring:** played Stone cards were only appended by some hand
  detectors. Now every played Stone is appended to the scoring hand (reference
  `state_events.lua:580-599`, including Four Fingers Flush etc.).
- **Wild debuffed flush calculation:** `game_util_are_2_cards_same_suit` treated a
  debuffed Wild as every suit. Reference flush_calc only grants wildcard status when
  not debuffed; debuffed Wild falls back to its base suit (Smeared grouping intact).
- **Joker edition ordering:** Foil/Holographic were applied after the Joker's ability
  alongside Polychrome. Reference applies Foil/Holographic before the ability and
  Polychrome after (`state_events.lua:880-943`), so e.g. Holographic Cavendish scores
  `(Mult + 10) * 3`. Split into `SCORE_JOKER_EDITION_PRE` and `SCORE_JOKER_EDITIONS`.
- **Midas Mask / Vampire debuff recompute:** enhancement changes now recompute boss
  debuff state like reference `set_ability`.
- **Glass + Sixth Sense:** a Glass 6 destroyed by Sixth Sense now fires Glass Joker,
  matching the reference `destroying_card` / `shattered` flow.

## Verification approach

Literal reference-derived host regressions in `tests/unit/test_card_effect_audit.c`
(`test_enhancement_literal_values`, `test_sixth_sense_glass_still_fires_glass_joker`,
`test_stone_always_scores_as_pure_card`, `test_wild_debuff_flush_calc`,
`test_lucky_independent_rolls_and_cat`, `test_gold_seal_scoring_and_not_end_round`,
`test_red_seal_retriggers_every_card`, `test_red_and_mime_held_card_retriggers`,
`test_reserved_parking_held_scoring`, `test_edition_values_and_joker_order`,
`test_gold_blue_seals_end_of_round`, `test_purple_seal_discard`,
`test_negative_edition_slot`), plus updated `test_events_score.c` (Gold round-boundary),
`test_events_cashout.c` (no Gold Seal / Reserved Parking cashout rows) and
`test_seal_pipeline.c`, driving the real scoring/discard/cashout handlers.

## Record

- Matrix: `docs/card-effect-audit-matrix.md` (8 `enhancement`, 5 `edition`, 4 `seal`
  rows).
- Change record: `docs/changes/CHG-2934-enhancement-edition-seal-sweep.md`.
