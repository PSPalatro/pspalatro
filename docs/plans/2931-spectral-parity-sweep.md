---
type: doc
status: done
area: gameplay
tags: [parity, testing, audit, spectrals]
---

# Plan: #2931 — spectral parity sweep

**Current** — implemented for #2931; once landed it is the record of the decision.
**Issue:** [#2931](https://github.com/scotthawes/PSP-latro/issues/2931) (parent [#2925](https://github.com/scotthawes/PSP-latro/issues/2925))

## Goal

Audit all 18 Spectral cards against the local licensed Balatro 1.0.1n extraction,
record a reference-backed verdict for every card in `docs/card-effect-audit-matrix.md`,
fix confirmed mechanics mismatches, and pin every fix with a literal host regression
driving the real shipping handler/event path.

## Scope

Spectral effect rules, creation/destruction zones, hand/deck edge cases, edition and
seal changes, Joker pools and room gates, cumulative Ectoplasm hand-size state,
save/load persistence, and consumable use wiring. UI/art/animation stay out of scope
except where the hint text stated the wrong rule.

## Confirmed mismatches fixed

- **Familiar / Grim / Incantation**: destroyed a non-debuffed tail card from `full_deck`
  and created fixed Bonus cards in the full deck/draw pile; now destroy 1 random HAND
  card (any/debuffed included), remove it from hand + full deck, feed Glass Joker/Canio,
  and create 3/2/4 cards into HAND with rank family rules and a random non-Stone Enhanced
  enhancement.
- **Immolate**: removed 5 non-debuffed `full_deck` tail cards; now shuffles the hand,
  destroys up to 5 hand cards (including debuffed), feeds removal hooks, and pays $20.
- **Talisman**: set the Gold enhancement and enabled Golden Ticket; now adds the Gold Seal
  (`CARD_SEAL_GOLD`), preserving enhancement, and does not touch Golden Ticket.
- **Aura**: uniform 1/3 edition choice and no editionless target; now uses the reference
  guaranteed bands (Foil 50%, Holographic 35%, Polychrome 15%) and requires exactly one
  selected editionless card.
- **Wraith / The Soul**: ignored pool culling, unlock/challenge/enhancement gates, room
  gates and Joker edition polls, and Soul wasn't filtered; added the shared fixed-rarity
  Joker pool helper (live used culling + Showman, bans, gates, `j_joker` fallback) and
  edition poll, with room gates.
- **Ankh**: cleared the whole joker array including eternal jokers and kept only one copy;
  now chooses from all jokers, keeps eternals plus the chosen original, adds the copy, and
  strips Negative from the copy while preserving other editions/stickers.
- **Hex**: could target an editioned joker and cleared eternals; now requires/picks an
  editionless joker, adds Polychrome to it, destroys other non-eternal jokers, and keeps
  the chosen original + all eternal jokers (no copy).
- **Ectoplasm**: allowed fallback to an editioned joker and always cost -1; now targets
  only editionless jokers and applies cumulative `ecto_minus` penalties (1, 2, 3, …)
  persisted through SaveData v20.
- **Cryptid**: copied to `full_deck` + shuffled draw pile; now creates 2 copies into HAND
  and full deck (not draw pile), preserving edition/seal/enhancement/debuff and triggering
  the Hologram hook.
- **Sigil / Ouija**: now recompute boss debuffs and full-deck counts after changing
  suit/rank; Ouija retains -1 hand size.
- **Spectral use gates**: added reference `can_use_consumeable` gates for all 18 types
  (hand >1 for create/destroy/convert spectrals, editionless target for Aura/Ectoplasm/Hex,
  Ankh limit/room, Wraith/Soul room) at the shared helper and use path.

## Verification approach

Literal reference-derived host regressions in `tests/unit/test_events_actions.c`,
`tests/unit/test_capacity_rules.c`, `tests/unit/test_save_load.c`,
`tests/unit/test_stats.c`, `tests/unit/test_game_state.c` and
`tests/unit/test_game_shop.c`, driving the real shipping handlers/events.

## Record

- Matrix: `docs/card-effect-audit-matrix.md` (18 `spectral` rows).
- Change record: `docs/changes/CHG-2931-spectral-parity-sweep.md`.
