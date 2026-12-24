---
type: doc
status: done
area: gameplay
tags: [parity, testing, audit, jokers]
---

# Plan: #2927 — table-driven joker parity sweep

**Current** — the plan implemented for #2927; once merged it is the record of the decision.
**Issue:** [#2927](https://github.com/scotthawes/PSP-latro/issues/2927) (parent [#2925](https://github.com/scotthawes/PSP-latro/issues/2925))

## Goal

Audit all 94 table-driven joker rows in `g_joker_effects[]` against the local licensed
Balatro 1.0.1n extraction, record a reference-backed verdict for every row in
`docs/card-effect-audit-matrix.md`, fix confirmed mechanics mismatches, pin every fix
with a host regression test driving the real shipping handler/event path, and smoke-test
wiring/ordering fixes in PPSSPP/headless.

## Scope

For each table row: trigger bitmask, predicate, predicate arguments, delta/scaling, and
event wiring/ordering. Card art, animation and presentation stay out of scope except where
a hint text stated a wrong rule (corrected alongside the mechanics).

## Confirmed mismatches fixed

- **Misprint** rolled 0 always (args 0/0); now 0–23.
- **Hack** init repeat depended on `param1` (never set); now repeat=1.
- **Seltzer** lasted 3 hands; now reference 10 hands and self-destructs after 10.
- **Runner** gained +5 Chips; now +15.
- **Flash Card** gained +3 per reroll; now +2 on both normal and free D6 paths.
- **Fortune Teller** gained +4 Mult per Tarot; now +1.
- **Bootstraps** paid 4 Mult per $5 of capped interest; now +2 per full $5, ignoring
  `no_interest` and the interest cap.
- **Erosion** used hardcoded 52; now the run-start deck size, persisted as save v17.
- **Steel Joker** used X(0.2 × count); now X(1 + 0.2 × count).
- **Hologram** stopped after the first copy and ignored debuff; every active copy gains +0.25x.
- **Cloud 9** was a scoring chip effect based on full-deck 9s; now pays $1 per rank 9
  (non-Stone) at end of round.
- **Perkeo** was an X0.4-per-empty-slot scoring multiplier; now creates a Negative copy of
  one held consumable at shop exit (+1 consumable slot returned when it leaves play;
  persisted in save v17; no scoring).
- **Ramen** decayed per hand played; now loses 0.01x per discarded card and self-destructs
  at X1.01.
- **Castle** gained +5 on any discard; now +3 per discarded card matching a suit rerolled
  each round from non-Stone full-deck cards.
- **Madness** fired at end of round; now fires on non-Boss blind selection (+0.5x, destroys
  a random other non-eternal Joker).
- **Burglar** was overwritten by the round reset; reapplied after reset (+3 hands, zero
  discards per active copy).
- **Troubadour / Merry Andy** hand/discard modifiers were swapped/missing; now Troubadour
  -1 hand and +2 hand size, Merry Andy +3 discards and -1 hand size.
- **Vampire** gained +0.1x once regardless of card count; now +0.1x per non-debuffed
  enhanced scoring card removed.
- **Lucky Cat** gained on debuffed copies; debuff now suppresses the gain.
- **Glass Joker** gained +0.5x per shatter; now +0.75x (scoring shatter and Hanged Man).
- **Canio** Hanged Man destruction hook added (+1.0x per face card destroyed); scoring
  shatter pinned.
- **Campfire** gained +0.5x and ignored consumable sales; now +0.25x per card sold
  (jokers and consumables, other copies), debuff-suppressed.
- **Red Card** did nothing on Booster Pack skip; now +3 Mult per skip.
- **Credit Card** debt allowance did not stack; now -$20 per active copy, debuffed excluded.
- **Astronomer** only zeroed Planet cards; now also Celestial Packs, active real copies only.
- **Hallucination** rolled once for all copies; now each active copy independently rolls
  1-in-2.
- **Full house / Two Pair**: reference `evaluate_poker_hand` marks a full house as Two Pair,
  fixing Spare Trousers, Mad Joker and Clever Joker.
- **Sell price floor** is max(1, floor(cost/2)); **Swashbuckler** sums other jokers' sell
  prices; **Baseball Card** compounds X1.5 per other Uncommon Joker.
- Display names and hint text corrected where they stated the wrong rule (Driver's License,
  Riff-raff, Troubadour, Chaos the Clown, Misprint, Seltzer, Runner, Red Card, Madness,
  Cloud 9, Fortune Teller, Flash Card, Ramen, Castle, Campfire, Glass Joker, Astronomer,
  Bootstraps, Perkeo and the hint-value providers).

## Verification approach

- Literal reference-derived expectations in host suites that drive real shipping handlers:
  `test_card_effect_audit.c` (94-row table contract plus targeted fixes),
  `test_events_score.c`, `test_events_actions.c`, `test_events_cashout.c`,
  `test_game_shop.c`, `test_save_load.c`, `test_poker_evaluation.c`, `test_util_cards.c`,
  `test_events_actions_blind_booster.c`, `test_input_matrix.c`, `test_joker_parity_2138.c`,
  `test_joker_parity_2308.c`.
- `make edit-gate` / `make landing-gate` on the final tree; goldens skipped per user direction.
- PPSSPP headless QA smoke for the shop exit / blind select / scoring wiring.

## Record

- Matrix: `docs/card-effect-audit-matrix.md` (94 rows).
- Change record: `docs/changes/CHG-2927-table-joker-sweep.md`.
