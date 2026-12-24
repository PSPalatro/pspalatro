---
type: doc
status: done
area: project
tags: [vouchers]
---

# Vouchers — Specification

**Current** — Vouchers — Specification.
**Purpose:** Defines all 32 vouchers (16 base + 16 upgraded), their effects, unlock conditions, spawn mechanics, data tables, and interaction with the shop system.

**Source:** `src/game_types.h`, `src/input/input_shop.c`, `src/events_actions_shop_buy.c` (the buy effects), `src/game_data.c`, `src/game_shop.c`, `src/screen/shop.c`, `src/util_shop.c`, `src/game_util.c` (voucher unlock checks and counters), `src/events_score.c` (Observatory), `src/save_profile.c` (profile v8), `src/joker_independent.c`, `src/events_actions.c`

**Reference:** local licensed Balatro 1.0.1n extraction — `game.lua:597-629`, `card.lua:369-384`, `1815-1973`, `1732-1757`, `2295-2303`, `functions/UI_definitions.lua:755-788`, `functions/common_events.lua:1097-1117`, `1901-2080`, `functions/button_callbacks.lua:2367-2373`, `2727-2765`, `functions/state_events.lua:877-905`, `1191-1203`, `functions/misc_functions.lua:1235-1247`, `1430`.

**Wiki reference:** https://balatrowiki.org/w/Vouchers

---

## 1. Voucher Basics

- **32 vouchers total** — 16 base vouchers (types 0–15) + 16 upgraded / "Plus" variants (types 16–31)
- **Cost:** **$10 for all base and upgraded vouchers** (`game.lua:597-629`). The Clearance Sale / Liquidation discount flows through the generic `Card:set_cost` path (`card.lua:369-384`), so a $10 voucher costs $7 under Clearance Sale and $5 under Liquidation in the reference as well.
- **Upgrade path:** a Plus voucher requires its base voucher used this run **and** its profile unlock condition met (see §6).
- **Appearance:** one voucher slot per shop; the slot restocks immediately after purchase and after each Boss Blind.
- **Probability:** uniform among eligible (not used this run, base requirement satisfied, unlocked, not challenge-banned) voucher keys.
- **Empty pool:** the reference `get_current_pool('Voucher')` fallback is `v_blank` (Blank), not an empty slot. Blank does nothing and can keep counting toward Antimatter.
- **No repeats:** used keys are recorded in `voucher_flags` (base) and `upgraded_voucher_flags` (Plus).

### 1a. Enum (`src/game_types.h`)

```c
#define VOUCHER_TYPE_OVERSTOCK        0
#define VOUCHER_TYPE_CLEARANCE_SALE   1
#define VOUCHER_TYPE_HONE             2
#define VOUCHER_TYPE_REROLL_SURPLUS   3
#define VOUCHER_TYPE_CRYSTAL_BALL     4
#define VOUCHER_TYPE_TELESCOPE        5
#define VOUCHER_TYPE_GRABBER          6
#define VOUCHER_TYPE_WASTEFUL         7
#define VOUCHER_TYPE_TAROT_MERCHANT   8
#define VOUCHER_TYPE_PLANET_MERCHANT  9
#define VOUCHER_TYPE_SEED_MONEY       10
#define VOUCHER_TYPE_BLANK            11
#define VOUCHER_TYPE_MAGIC_TRICK      12
#define VOUCHER_TYPE_HIEROGLYPH       13
#define VOUCHER_TYPE_DIRECTORS_CUT    14
#define VOUCHER_TYPE_PAINT_BRUSH      15

#define VOUCHER_TYPE_OVERSTOCK_PLUS       16
#define VOUCHER_TYPE_CLEARANCE_SALE_PLUS  17
#define VOUCHER_TYPE_HONE_PLUS            18
#define VOUCHER_TYPE_REROLL_SURPLUS_PLUS  19
#define VOUCHER_TYPE_CRYSTAL_BALL_PLUS    20
#define VOUCHER_TYPE_TELESCOPE_PLUS       21
#define VOUCHER_TYPE_GRABBER_PLUS         22
#define VOUCHER_TYPE_WASTEFUL_PLUS        23
#define VOUCHER_TYPE_TAROT_MERCHANT_PLUS  24
#define VOUCHER_TYPE_PLANET_MERCHANT_PLUS 25
#define VOUCHER_TYPE_SEED_MONEY_PLUS      26
#define VOUCHER_TYPE_BLANK_PLUS           27
#define VOUCHER_TYPE_MAGIC_TRICK_PLUS     28
#define VOUCHER_TYPE_HIEROGLYPH_PLUS      29
#define VOUCHER_TYPE_DIRECTORS_CUT_PLUS   30
#define VOUCHER_TYPE_PAINT_BRUSH_PLUS     31

#define VOUCHER_TYPE_COUNT           32
```

### 1b. Flag system

```c
uint32_t voucher_flags;          // bits 0–15: base voucher owned this run
uint32_t upgraded_voucher_flags; // bits 0–15: Plus form owned this run

#define VOUCHER_FLAG(vt) (1U << (vt))
#define VOUCHER_HAS_PLUS(vt) ((g_game_state.modifiers.upgraded_voucher_flags & (1U << (vt))) != 0)
```

The voucher key (`vt` 0–15 base, 16–31 Plus) is what the buy handler sees. Plus ownership is stored in `upgraded_voucher_flags` at the **base** bit (0–15).

### 1c. Data struct (`src/game_types.h`)

```c
#define HINT_VOUCHER_TYPE_LENGTH 4

struct VoucherType {
    uint8_t type;
    const char *name;
    int cost;          // all 32 rows are 10
    int u, v;          // atlas tile coordinates
    const char *hint_lines[HINT_VOUCHER_TYPE_LENGTH];
};
```

The table in `src/game_data.c` carries the reference names and en-us hint text; all 32 costs are $10.

### 1d. Shop state

```c
struct ShopState {
    int voucher_type;       // 0–15 base, 16–31 Plus, -1 none
    bool voucher_available;
};
```

---

## 2. Full Voucher Table

| # | Base Voucher | Cost | Effect | # | Upgraded Voucher | Cost | Unlock Condition | Effect |
|---|-------------|------|--------|---|-----------------|------|-----------------|--------|
| 0 | Overstock | $10 | +1 shop card slot (`change_shop_size(1)`) | 16 | Overstock Plus | $10 | Spend $2500 total at shop across all runs | +1 shop slot again (total +2 across both) |
| 1 | Clearance Sale | $10 | All shop cards and packs 25% off (`floor((price + 0.5) * 0.75)`, min $1) | 17 | Liquidation | $10 | Redeem 10 vouchers in one run | All shop cards and packs 50% off, same rounding |
| 2 | Hone | $10 | `edition_rate = 2`: Polychrome 0.9%, Holo 2.8%, Foil 4.0%; Negative stays 0.3% | 18 | Glow Up | $10 | Hold 5 Jokers with any edition | `edition_rate = 4`: Polychrome 2.1% (7× base), Holo 5.6%, Foil 8.0%; Negative stays 0.3% |
| 3 | Reroll Surplus | $10 | Rerolls cost $2 less (subtract 2, clamp 0) | 19 | Reroll Glut | $10 | Reroll the shop 100 times total | Rerolls cost another $2 less (stacking −$4 total) |
| 4 | Crystal Ball | $10 | +1 consumable slot | 20 | Omen Globe | $10 | Use 25 Tarot cards from Arcana Packs | No extra slot; each Arcana Pack card has a 20% chance to be Spectral instead of Tarot |
| 5 | Telescope | $10 | First Celestial Pack card is the Planet for the most-played visible poker hand (ties → higher hand tier) | 21 | Observatory | $10 | Use 25 Planet cards from Celestial Packs | Each held Planet matching the scoring hand gives X1.5 Mult during `joker_main` |
| 6 | Grabber | $10 | +1 hand per round | 22 | Nacho Tong | $10 | Play 2500 cards total | +1 hand per round again (total +2) |
| 7 | Wasteful | $10 | +1 discard per round | 23 | Recyclomancy | $10 | Discard 2500 cards total | +1 discard per round again (total +2) |
| 8 | Tarot Merchant | $10 | `tarot_rate = 9.6` (28.57% shop share) | 24 | Tarot Tycoon | $10 | Buy 50 Tarot cards | `tarot_rate = 32` (57.14% shop share) |
| 9 | Planet Merchant | $10 | `planet_rate = 9.6` (28.57% shop share) | 25 | Planet Tycoon | $10 | Buy 50 Planet cards | `planet_rate = 32` (57.14% shop share) |
| 10 | Seed Money | $10 | Interest cap $50 ($10 per $5 held) | 26 | Money Tree | $10 | 10 consecutive capped-interest rounds | Interest cap $100 ($20 per $5 held) |
| 11 | Blank | $10 | Does nothing; counts `v_blank` redeems | 27 | Antimatter | $10 | Redeem Blank 10 total times | +1 Joker slot |
| 12 | Magic Trick | $10 | Shop playing cards appear (`playing_card_rate = 4`, 14.29% share) | 28 | Illusion | $10 | Buy 20 playing cards from the shop | 40% Enhanced; 20% edition (Foil 50%, Holo 35%, Poly 15%, no Negative); reference adds no seal |
| 13 | Hieroglyph | $10 | −1 Ante, −1 hand per round | 29 | Petroglyph | $10 | Reach Ante 12 | −1 Ante, −1 discard per round (no hand penalty) |
| 14 | Director's Cut | $10 | Reroll Boss Blind once per Ante, $10 per roll | 30 | Retcon | $10 | Discover 25 Blinds | Unlimited Boss Blind rerolls per Ante, $10 per roll |
| 15 | Paint Brush | $10 | +1 hand size (`G.hand:change_size(1)`) | 31 | Palette | $10 | Reduce hand size to 5 | +1 hand size again (total +2) |

---

## 3. Special Mechanics

### 3a. Blank / Antimatter

- **Blank** (`v_blank`, key 11): no gameplay effect. Redeeming increments `voucher_usage['v_blank'].count` (C: `Profile.blank_redeems`) and marks the base key used.
- **Empty-pool fallback:** when no base/Plus voucher is eligible, `get_current_pool('Voucher')` returns `v_blank` (`common_events.lua:2038-2047`). A repeated fallback Blank remains a no-op, sets the used key again and increments the Blank counter; it is not treated as Antimatter.
- **Antimatter** (`v_antimatter`, key 27): requires `v_blank` used and 10 total Blank redeems; adds +1 Joker slot.

### 3b. Clearance Sale / Liquidation

- `Card:set_cost` (`card.lua:369-384`): `max(1, floor((base_cost + extra_cost + 0.5) * (100 - discount_percent) / 100))`, where `extra_cost` is edition extra + challenge inflation.
- Clearance Sale sets `discount_percent = 25`; Liquidation sets `50`. Liquidation replaces Clearance Sale (it does not stack).
- The discount applies to every shop purchase path — Jokers, Tarots, Planets, Spectrals, playing cards, Booster Packs and **vouchers themselves** (`shop.c` price labels and every `game_util_get_*_buy_price` call `shop_card_cost`). Examples: $5 Joker → $4 (25%) / $2 (50%); $10 voucher → $7 / $5; $6 Jumbo pack → $4 / $3.

### 3c. Telescope / Observatory

- **Telescope** (`card.lua:1739-1757`): in a Celestial Pack, card 1 is forced to the Planet matching the most-played visible hand. The reference scans `G.handlist` (highest tier first: Flush Five, Flush House, Five of a Kind, Straight Flush, Four of a Kind, Full House, Flush, Straight, Three of a Kind, Two Pair, Pair, High Card) and takes a strict `played > tally`, so a tie goes to the higher-tier hand. With no played hand the pack is unguided. It does not change shop Planet rates.
- **Observatory** (`card.lua:2295-2303`, `state_events.lua:877-905`): after all Jokers in the `joker_main` pass, every held Planet whose `hand_type` matches the scoring hand gives X1.5 Mult (multiplicative per copy: two matching Planets = X2.25). Nonmatching Planets and a missing Observatory do nothing. It does not change shop rates or consume the Planet.

### 3d. Hone / Glow Up

- `apply_to_run` sets `G.GAME.edition_rate = extra` (`card.lua:1902-1906`): Hone 2, Glow Up 4.
- `poll_edition` (`common_events.lua:2055-2080`) applies `edition_rate` only to the Polychrome / Holographic / Foil thresholds; Negative's threshold is `0.003 * mod` with no `edition_rate` factor. Effective per-card bands (including the Negative slice ahead of Polychrome):
  - Base: Negative 0.3%, Polychrome 0.3%, Holographic 1.4%, Foil 2.0%.
  - Hone: Negative 0.3%, Polychrome 0.9%, Holographic 2.8%, Foil 4.0%.
  - Glow Up: Negative 0.3%, Polychrome 2.1%, Holographic 5.6%, Foil 8.0%.
- Glow Up's Polychrome is therefore 7× the base rate even though the reference hint/localization says "4x more often"; the localization text is retained verbatim in `g_voucher_types`.
- Illusion's shop-card edition poll is a separate fixed ladder (`UI_definitions.lua:776-784`) and is **not** scaled by Hone/Glow Up.

### 3e. Omen Globe

- Base **Crystal Ball** adds +1 consumable slot (`card.lua:1914-1918`). **Omen Globe's** `apply_to_run` has no slot branch, so it adds **no** slot.
- While `v_omen_globe` is used, each generated Arcana Pack card checks `pseudorandom('omen_globe') > 0.8` (20%) and creates a Spectral card instead of a Tarot (`card.lua:1732-1737`). Normal Arcana 3 cards → ~48.8% chance of at least one Spectral; Jumbo/Mega 5 cards → ~67.2%; each card independent.
- Counter for its unlock is `c_tarot_reading_used`, incremented when an Arcana Pack run closes after its picks (`button_callbacks.lua:2224`).

### 3f. Magic Trick / Illusion

- `apply_to_run` sets `G.GAME.playing_card_rate = 4` for both Magic Trick and Illusion (`card.lua:1907-1911`). In the default rate table (joker 20 / tarot 4 / planet 4 / playing 0 / spectral 0, total 28) the shop playing-card share is 4/28 = **14.29%**.
- Shop playing cards (`functions/UI_definitions.lua:762-784`):
  - Without Illusion: Base card only, no enhancement/edition/seal.
  - With Illusion: `pseudorandom('illusion') > 0.6` → Enhanced (40%), else Base; independently `> 0.8` → edition (20%), then `edition_poll` gives Polychrome > 0.85 (15%), Holographic > 0.5 (35%), else Foil (50%) — no Negative. The reference code does **not** add a seal; its hint text mentions a Seal, but the port follows the code and the matrix records the discrepancy.
- Buying a shop playing card (`button_callbacks.lua:2367-2373`) has no slot limit, costs base $1 + edition extra ($2 Foil / $3 Holo / $5 Poly), is added to the deck/full deck, fires `playing_card_joker_effects` (Hologram +0.25×), and records `c_playing_cards_bought` / `cards_purchased`. It does not go to the consumables tray.
- The old port forced slot 0 to Tarot (Magic Trick) or Planet (Hieroglyph); that forcing is removed.

### 3g. Hieroglyph / Petroglyph

- **Hieroglyph:** `ease_ante(-1)` (C: `run.ante` floor 1) and `G.GAME.round_resets.hands -= 1` / `ease_hands_played(-1)` → C `run.total_hands--`.
- **Petroglyph:** `ease_ante(-1)` and `G.GAME.round_resets.discards -= 1` / `ease_discard(-1)` → C `run.total_discards--`. It does **not** subtract a hand and does not re-run Hieroglyph's hand penalty.
- The reference also carries `round_resets.blind_ante` alongside `ante`; the port's single `run.ante` drives blind scaling and ante progression.

### 3h. Director's Cut / Retcon

- **Director's Cut:** one Boss Blind reroll per Ante (`boss_rerolled = false` resets with `reset_blinds`, `common_events.lua:2326-2334`); buying it mid-Ante makes the current Ante's reroll available immediately (C sets `boss_rerolls_remaining = 1`).
- **Retcon:** `used_vouchers.v_retcon` bypasses the once-per-Ante flag (C uses the `boss_rerolls_remaining = 99` unlimited sentinel).
- Each reroll costs **$10** for both (`button_callbacks.lua:2727-2765`; C `input_game.c` deducts $10).
- Rerolling on Ante 8+ uses the Showdown pool; earlier Antes use the regular pool.

### 3i. Seed Money / Money Tree

- Interest formula: `interest_amount * min(floor(dollars / 5), interest_cap / 5)` with `interest_cap` = 25 default, 50 Seed Money, 100 Money Tree (`card.lua:1933-1936`; `state_events.lua:1191-1203`).
- Seed Money = $10 cap; Money Tree = $20 cap. To the Moon shares the same cap.
- Money Tree's unlock streak (`Profile.interest_cap_streak`) increments on a round with dollars ≥ $5 whose interest reaches the cap and resets to 0 on a sub-cap round (only unseeded, non-challenge runs track it).

### 3j. Tarot/Planet Merchant & Tycoon rates

- Base rates (`game.lua:1889-1893`): joker 20 / tarot 4 / planet 4 / playing card 0 / spectral 0; Ghost Deck sets spectral 2.
- Merchant sets the category rate to `4 * (9.6 / 4) = 9.6`; Tycoon sets `4 * (32 / 4) = 32`. Because the denominator grows too, the share is Tarot/Planet 9.6 / 33.6 = 28.57% (Merchant) and 32 / 56 = 57.14% (Tycoon). C scales all rates by 5 (joker 100, tarot/planet/playing 20, spectral 10; Merchant 48, Tycoon 160) so the integer shares are exact.

---

## 4. Voucher Spawn Mechanics

### 4a. Generation (`game_shop_set_voucher`)

```
1. Build the eligible list over base 0..15:
   - skip if challenge_is_banned(1, base)
   - if base bit not in voucher_flags: add base (base vouchers unlocked=true)
   - else if base bit set and Plus bit not in upgraded_voucher_flags
            and game_voucher_unlocked(base + 16): add base + 16
2. Set voucher_available = true.
3. If the list is empty: voucher_type = v_blank (reference pool fallback).
   Else: pick one uniformly.
```

This matches `get_next_voucher_key` + `get_current_pool('Voucher')` (`common_events.lua:1901-2049`): used keys are culled, Plus requires its `requires` base key used, locked Plus forms are excluded, and eligible keys are equal weight.

### 4b. Restock events

| Event | Action |
|-------|--------|
| Voucher purchased | `voucher_available = false` immediately; next shop restock draws a new eligible voucher (or Blank fallback). |
| Boss Blind defeated / next shop | `game_start_shop()` calls `game_shop_set_voucher()`. |
| Voucher Tag | After the normal voucher is picked, queues a second purchasable voucher (`voucher_type2`/`voucher_available2`); buying the first promotes the second into the voucher slot (`#2960`). |
| Reroll | Does not restock the voucher slot. |
| End of run | `voucher_flags` / `upgraded_voucher_flags` reset for the new run. |

### 4c. Challenge bans

Challenges ban voucher base types via `challenge_is_banned(1, base)`; the base and its Plus form are excluded from the pool when banned.

---

## 5. Purchase Flow

`game_shop_buy_voucher()` (`src/game_shop.c`) checks `0 <= voucher_type < 32`, checks `game_util_can_buy(price)`, deducts price, records shop spend, clears availability, marks the voucher discovered, dispatches `AUTOMATED_EVENT_BUY_VOUCHER`; `automated_event_buy_voucher()` (`src/events_actions_shop_buy.c`) applies the effect:

```
base_type = vt >= 16 ? vt - 16 : vt
flag_bit  = VOUCHER_FLAG(base_type)
already-fully-upgraded refund guard (except repeated fallback Blank)
is_upgrade = vt >= 16
if is_upgrade: upgraded_voucher_flags |= bit; voucher_flags |= bit
else:          voucher_flags |= bit
apply the base_type effect once (reference apply_to_run)
stats.cards_purchased++; profile.vouchers_bought++
```

Effect notes:
- Overstock / Overstock Plus each add one shop slot (`total_items++`, `item_count++`, generate the new slot).
- Reroll Surplus / Reroll Glut subtract 2 from live `shop.reroll_cost` (clamped 0).
- Crystal Ball adds +1 consumable slot only on the base purchase when not already deck-granted; Omen Globe adds none.
- Grabber/Nacho Tong each `total_hands++`; Wasteful/Recyclomancy each `total_discards++`; Paint Brush/Palette each `base_hand_size++`.
- Hieroglyph: `ante = max(1, ante-1)`, `total_hands--`; Petroglyph: `ante--`, `total_discards--`.
- Director's Cut / Retcon set `boss_rerolls_remaining` to 1 / 99 immediately.
- Blank increments `Profile.blank_redeems`; Antimatter `economy.joker_slots++`.
- Flag-driven effects (Clearance/Hone/Tarot/Planet/Seed/Magic/Telescope) are read at their use sites.

### 5b. Price calculation

`game_util_get_voucher_price()` = `shop_card_cost(g_voucher_types[voucher_type].cost, CARD_EDITION_BASE, false)`, i.e. `max(1, floor((10 + 0.5) * (100 - discount) / 100))`: $10 normal, $7 Clearance Sale, $5 Liquidation (plus challenge inflation before the discount).

---

## 6. Profile Tracking / Unlock Conditions

### 6a. Profile format v8 (`src/save_profile.c`, `struct Profile`)

Vouchers append their counters and unlock bitmask at the end of `struct Profile` (profile format **v8**, append-only; v7 payloads zero-fill the block via the `offsetof` migration trick):

```c
int shop_dollars_spent;   // c_shop_dollars_spent
int shop_rerolls;         // c_shop_rerolls
int tarot_reading_used;   // c_tarot_reading_used (Arcana pack completed)
int planetarium_used;     // c_planetarium_used (Celestial pack completed)
int playing_cards_bought; // c_playing_cards_bought
int interest_cap_streak;  // c_round_interest_cap_streak
int blank_redeems;        // voucher_usage['v_blank'].count
int min_hand_size;        // lowest effective hand size seen (0 = unset)
uint32_t voucher_unlocks; // bit i = Plus form of base voucher i unlocked
```

Existing profile fields `cards_played`, `cards_discarded`, `tarots_bought`, `planets_bought`, `high_score_ante`, and `discovered_blinds` also feed their conditions. Career counters follow `inc_career_stat` (`misc_functions.lua:1430`): seeded and challenge runs do not unlock new vouchers (`unlock_card` returns early for them).

### 6b. Unlock condition matrix (`game_voucher_unlocked`, `src/game_util.c`)

| Upgraded Voucher | Condition (reference `game.lua:614-629`) | C counter |
|---|---|---|
| Overstock Plus | Spend $2500 total at the shop | `Profile.shop_dollars_spent >= 2500` |
| Liquidation | Redeem 10 vouchers in one run | run `voucher_flags` + `upgraded_voucher_flags` popcount >= 10 |
| Glow Up | Hold 5 Jokers with any edition | held Jokers with `edition != BASE` >= 5 |
| Reroll Glut | Reroll the shop 100 times | `Profile.shop_rerolls >= 100` |
| Omen Globe | Use 25 Tarot cards from Arcana Packs | `Profile.tarot_reading_used >= 25` |
| Observatory | Use 25 Planet cards from Celestial Packs | `Profile.planetarium_used >= 25` |
| Nacho Tong | Play 2500 cards | `Profile.cards_played + stats.cards_played >= 2500` |
| Recyclomancy | Discard 2500 cards | `Profile.cards_discarded + stats.cards_discarded >= 2500` |
| Tarot Tycoon | Buy 50 Tarot cards | `Profile.tarots_bought >= 50` |
| Planet Tycoon | Buy 50 Planet cards | `Profile.planets_bought >= 50` |
| Money Tree | 10 consecutive capped-interest rounds | `Profile.interest_cap_streak >= 10` |
| Antimatter | Redeem Blank 10 times | `Profile.blank_redeems >= 10` |
| Illusion | Buy 20 playing cards from shop | `Profile.playing_cards_bought >= 20` |
| Petroglyph | Reach Ante 12 | `run.ante >= 12 || Profile.high_score_ante >= 12` |
| Retcon | Discover 25 Blinds | `count(Profile.discovered_blinds) >= 25` |
| Palette | Reduce hand size to 5 | `min_hand_size <= 5` (updated when checked) |

When a condition is met on an unseeded/non-challenge run, bit `1 << base` is set in `voucher_unlocks` and the profile is saved. Base vouchers are always unlocked (`unlocked = true` in `game.lua`).

---

## 7. Implementation Notes

### 7a. Source map

| Concern | File |
|---|---|
| VoucherType enum / struct / flags | `src/game_types.h` |
| Voucher names, costs ($10), hints | `src/game_data.c` |
| Pricing + discount rounding (`shop_card_cost`) | `src/util_shop.c` |
| Voucher pool + shop singles/playing cards | `src/game_shop.c` |
| Buy effects + unlock counters | `src/events_actions_shop_buy.c` |
| Unlock conditions + profile counters | `src/game_util.c` |
| Profile v8 persistence/migration | `src/save_profile.c` |
| Observatory scoring | `src/events_score.c` (`SCORE_CONSUMABLE`) |
| Arcana Omen Globe / Celestial Telescope | `src/game_shop.c` (`game_init_booster_items`) |
| Interest cap + streak | `src/events_actions.c`, `src/joker_independent.c` |
| Boss reroll | `src/game.c`, `src/input/input_game.c`, `src/screen/blinds.c` |
| Hints / draw | `src/draw_hints.c`, `src/draw_gameplay.c` |

### 7b. Reference ambiguity notes

- **Illusion Seal:** the reference hint says "Enhancement, Edition, and/or a Seal" but `create_card_for_shop` only rolls enhancement and edition; the port follows the code (no seal) and records this in the audit matrix.
- **Glow Up hint vs bands:** reference hint says 4×; `poll_edition` leaves Negative unscaled, so Polychrome ends at 2.1% (7× base) while Holo/Foil are 4× base. The port matches the code.
- **Voucher Tag second slot:** the reference shows both vouchers side by side; the port keeps one voucher UI slot and surfaces the second after the first is bought (`#2960`). Both voucher fields persist in SaveData v22.

---

## 8. Testing Checklist

- [x] All 32 voucher costs $10 and reference names/hints (`test_game_shop.c` — `test_voucher_costs_and_hints`).
- [x] All 16 base / 16 Plus pool eligibility, plus base-requirement, plus unlock culling, challenge bans, Blank fallback (`test_game_shop.c` — `test_voucher_pool_and_fallback`, `test_voucher_unlock_thresholds`).
- [x] Clearance Sale / Liquidation rounding across Jokers, packs, cards, vouchers (`test_game_shop.c` — `test_voucher_discount_rounding`).
- [x] Hone / Glow Up bands including unchanged Negative (`test_game_shop.c` — `test_joker_edition_bands`).
- [x] Reroll Surplus / Reroll Glut decrement and clamp (`test_events_actions_shop_buy.c` — `test_reroll_voucher_decrements`).
- [x] Crystal Ball +1 slot / Omen Globe no slot + 20% Arcana Spectral (`test_events_actions_shop_buy.c` — `test_crystal_ball_omen_globe_slots`; `test_game_shop.c` — `test_omen_globe_and_telescope_packs`).
- [x] Telescope first Celestial card + tie hierarchy (`test_game_shop.c` — `test_omen_globe_and_telescope_packs`).
- [x] Observatory X1.5 per matching held Planet (`test_events_score.c` — `test_observatory_planets_xmult`).
- [x] Grabber/Nacho Tong, Wasteful/Recyclomancy, Paint Brush/Palette per-purchase increments (`test_events_actions_shop_buy.c` — `test_hand_discard_and_size_vouchers`).
- [x] Tarot/Planet Merchant 9.6 and Tycoon 32 shares (`test_game_shop.c` — `test_merchant_and_tycoon_rates`).
- [x] Seed Money / Money Tree caps and interest streak (`test_events_cashout.c`).
- [x] Blank / Antimatter including repeated fallback (`test_events_actions_shop_buy.c` — `test_blank_antimatter_and_flags`).
- [x] Magic Trick / Illusion shop cards, rates, buy path, Hologram, coupon (`test_game_shop.c` — `test_magic_trick_illusion_shop_cards`).
- [x] Hieroglyph / Petroglyph ante, hand and discard effects (`test_events_actions_shop_buy.c` — `test_hand_discard_and_size_vouchers`).
- [x] Director's Cut / Retcon one vs unlimited boss rerolls and immediate availability (`test_events_actions_shop_buy.c` — `test_blank_antimatter_and_flags`).
- [x] Profile v8 migration and round-trip (`test_stats.c` — `test_v7_profile_migration`).
- [x] Voucher flags save/load (`test_save_load.c`).

---

## 10. Related Specs

- [`shop.md`](shop.md) — Shop layout and slot system
- [`shop-pricing.md`](shop-pricing.md) — Pricing, rates and discount formulas
- [`boss-blinds.md`](boss-blinds.md) — Director's Cut / Retcon reroll interaction
- [`booster-open.md`](booster-open.md) — Arcana/Celestial pack generation (Telescope, Omen Globe)

---

*Updated 2026-12-21 for #2932 (voucher parity sweep). Reference: local licensed Balatro 1.0.1n extraction.*

## See Also
- [[docs/design/specs/_template|Spec Template]]
- [[docs/architecture/game-systems|Game Systems]]
- [[docs/feature-parity|Feature Parity]]
