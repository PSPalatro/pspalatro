---
type: doc
status: done
area: gameplay
tags: [parity, testing, audit, vouchers]
---

# Plan: #2932 — voucher parity sweep

**Current** — implemented for #2932; once landed it is the record of the decision.
**Issue:** [#2932](https://github.com/scotthawes/PSP-latro/issues/2932) (parent [#2925](https://github.com/scotthawes/PSP-latro/issues/2925))

## Goal

Audit all 32 vouchers (16 base + 16 Plus forms) against the local licensed
Balatro 1.0.1n extraction, record a reference-backed verdict for every voucher
in `docs/card-effect-audit-matrix.md`, fix confirmed mechanics mismatches, and
pin every fix with a literal host regression driving the real shipping
handler/state path.

## Scope

Voucher costs/names/hints, run-level modifiers, shop generation and pool
eligibility, upgrade requirements and profile unlock conditions, pricing and
discount rounding, shop playing-card generation/buy path, Arcana/Celestial pack
wiring, Observatory scoring, hand/discard/slot modifiers, boss reroll wiring,
and the profile counter block that feeds the unlock gates. UI/art/animation
stay out of scope except hint text that stated the wrong rule.

## Confirmed mismatches fixed

- **All 32 costs:** data table used $4–$12 placeholder costs; now every voucher
  is $10 (`game.lua:597-629`) and the reference en-us names/hints replace stale
  invented text (Telescope, Observatory, Omen Globe, Magic Trick, Illusion,
  Hieroglyph/Petroglyph, Reroll Glut, Overstock Plus).
- **Discount rounding:** ad-hoc `price*3/4` / `price/2` integer math gave $5
  Joker → $3 instead of reference $4; every buy price now uses `Card:set_cost`
  `max(1, floor((base + extra + 0.5) * (100-discount)/100))`, applied to
  Jokers, cards, packs, consumables and vouchers themselves.
- **Overstock / Overstock Plus:** base added +1 and Plus added +2 extra
  (total +3); both call `change_shop_size(1)` so each purchase adds +1
  (2 → 3 → 4), including the newly generated slot and `item_count`.
- **Reroll Surplus / Reroll Glut:** absolute `5-2`/`5-4` assignments; now each
  subtracts $2 from the live reroll cost, clamped at 0.
- **Crystal Ball / Omen Globe:** Crystal Ball +1 slot only on its own purchase
  when not deck-granted; Omen Globe adds no slot. Added the missing Arcana
  Pack 20%-per-card Spectral replacement (`card.lua:1732-1737`).
- **Telescope / Observatory:** removed wrong shop-rate hints; Telescope first
  Celestial Pack card picks the most-played hand using `G.handlist` highest-tier
  tie order; Observatory's X1.5 per matching held Planet was entirely missing
  and now runs in a consumable `joker_main` phase after Jokers.
- **Hone / Glow Up:** Negative was scaled by `edition_rate` (making Glow Up
  Negative 1.2% and Poly only 1.2%); reference scales only Poly/Holo/Foil, so
  Negative stays 0.3% and Glow Up bands are Poly 2.1%, Holo 5.6%, Foil 8.0%.
- **Tarot/Planet Merchant & Tycoon:** weights were multiplied by 2/4 instead of
  setting reference rates 9.6 / 32; shop rates are now scaled ×5 for exact
  shares (Merchant 28.57%, Tycoon 57.14%), removing the old slot-0 consumable
  forcing.
- **Magic Trick / Illusion:** flags only forced the first shop item to Tarot;
  added shop `playing_card_rate=4` generation (Base/Enhanced 40% + fixed
  20% Foil/Holo/Poly edition poll under Illusion, no Negative/no Seal per
  reference code), reference pricing incl. edition, and the deck-buy path
  (full deck, Hologram hook, stats, coupon, `c_playing_cards_bought`).
- **Hieroglyph / Petroglyph:** Petroglyph applied a second −1 hand; now
  Hieroglyph applies −1 hand and Petroglyph applies −1 discard (no hand
  penalty), both −1 Ante.
- **Paint Brush / Palette:** both now add exactly +1 hand size per purchase
  (total +2 across both), not +2 on Palette.
- **Blank / Antimatter:** Blank now counts `blank_redeems`; repeated fallback
  Blank remains a no-op instead of being misread as Antimatter.
- **Director's Cut / Retcon:** buying mid-Ante now enables the reroll for the
  current Ante (`remaining = 1` / `99`), not only from the next Ante.
- **Voucher pool + unlocks:** replaced random base + upgrade-if-owned with the
  reference eligible-pool (cull used, require base for Plus, gate Plus by
  profile unlock condition, challenge bans, `v_blank` empty-pool fallback).
  Implemented all 16 Plus unlock conditions with immediate career counter
  wiring (shop spend/rerolls, Arcana/Celestial pack completion, playing cards
  bought, interest cap streak, Blank redeems, hand-size floor, etc.) and
  Profile format v8 append-only fields + v7 migration.

## Verification approach

Literal reference-derived host regressions in
`tests/unit/test_events_actions_shop_buy.c`, `tests/unit/test_game_shop.c`,
`tests/unit/test_events_score.c`, `tests/unit/test_events_cashout.c`,
`tests/unit/test_voucher_pipeline.c`, `tests/unit/test_stats.c` and
`tests/unit/test_save_load.c`, driving the real buy handler, shop generator,
pack initializer, scoring coroutine, cashout coroutine and profile loader.

## Record

- Matrix: `docs/card-effect-audit-matrix.md` (32 `voucher` rows).
- Change record: `docs/changes/CHG-2932-voucher-parity-sweep.md`.
