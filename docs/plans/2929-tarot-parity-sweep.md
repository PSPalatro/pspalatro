---
type: doc
status: done
area: gameplay
tags: [parity, testing, audit, tarot]
---

# Plan: #2929 — tarot parity sweep

**Current** — implemented for #2929; once landed it is the record of the decision.
**Issue:** [#2929](https://github.com/scotthawes/PSP-latro/issues/2929) (parent [#2925](https://github.com/scotthawes/PSP-latro/issues/2925))

## Goal

Audit all 22 tarot effects, gates, pool/pricing interactions and debuff edges against the
local licensed Balatro 1.0.1n extraction, record a reference-backed verdict for every card in
`docs/card-effect-audit-matrix.md`, fix confirmed mechanics mismatches, and pin every fix with
a literal host regression test driving the real shipping handler/event path.

## Scope

Trigger conditions, target selection, conversions, creation pools, sell-value accounting,
run-global usage, debuff recomputation and event ordering. Presentation/art/animation stay
out of scope except where a hint/name stated the wrong rule.

## Confirmed mismatches fixed

- **Conversion boss debuffs**: converted cards now recompute `Blind:debuff_card` after every
  enhancement/rank/suit change; Tower's Stone clears suit debuffs, Wild matches every suit,
  The Plant checks face state after Strength, and full-deck cached counts refresh.
- **Death**: preserves the target's facing state across the copy (copy_card does not copy
  facing) while keeping its rank/suit/enhancement copy.
- **Hanged Man / Glass / Canio**: Canio ignores debuffed face cards; Glass Joker counts
  highlighted Glass Cards even if debuffed; held debuffed Steel/Gold/Glass Cards now score,
  pay and shatter nothing (events_score guards).
- **Central boss debuff helper**: suit checks use `is_suit(..., true)` semantics (Wild,
  Smeared and Stone), The Plant uses `is_face(true)` semantics (Pareidolia), and The Mark's
  stay-flipped check uses the same face helper.
- **The Fool**: copies the previous Tarot/Planet (including Planets), records itself as last,
  refuses a second Fool, requires consumable room unless owned in the tray, and its hint names
  the copy target or `None`.
- **High Priestess / Emperor / random pools**: enforce room-or-owned gates, discover created
  cards, cull live used cards (held/shelf/pack) unless Showman is active, keep the in-flight
  source known during Emperor's picks, and fall back to Strength/Pluto/Joker on empty pools.
- **The Wheel of Fortune**: name corrected to `The Wheel of Fortune`; gate requires an
  editionless Joker; edition poll uses the guaranteed Foil 50% / Holographic 35% / Polychrome
  15% bands (no Negative) and the chance respects Oops All 6s.
- **Temperance and sell values**: sell value uses the reference `set_cost` ladder (edition,
  rental, inflation, discount, extra_value from Egg/Gift Card) with the `$50` cap; planet
  sell price is 3-based (Astronomer makes it 1 + extra_value).
- **Judgement**: created Jokers are freshly initialized (edition poll, no stale rail slot
  edition/debuff), added through `game_add_joker` for discovery/used-mask/negative count, and
  pooled with live-used culling/Showman/fallback rules.
- **Fortune Teller**: reads the run-global Tarot-use total, including uses before acquisition
  and while debuffed; Blueprint copies its resolved parameter without double-counting the
  global total.
- **Save format v18**: appends live used-card masks, tarot-use total and last-used card;
  v17 saves load with empty masks / unknown last-used.
- **The Hermit** and the enhancement/suit tarots were audited and pinned to their reference
  rules (positive-only min(dollars, 20) gain; enhancement mappings; suit conversions).

## Verification approach

Literal reference-derived host regressions in `tests/unit/test_events_actions.c`,
`tests/unit/test_events_score.c`, `tests/unit/test_capacity_rules.c`,
`tests/unit/test_automated_events.c`, `tests/unit/test_save_load.c`,
`tests/unit/test_game_shop.c`, and `tests/unit/test_boss_effects.c`.

## Record

- Matrix: `docs/card-effect-audit-matrix.md` (22 `tarot` rows).
- Change record: `docs/changes/CHG-2929-tarot-parity-sweep.md`.
