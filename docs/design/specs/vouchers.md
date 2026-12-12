---
type: doc
status: done
area: project
tags: [vouchers]
---

# Vouchers — Specification

**Current** — Vouchers — Specification.
**Purpose:** Defines all 32 vouchers (16 base + 16 upgraded), their effects, unlock conditions, spawn mechanics, data tables, and interaction with the shop system.

**Source:** `src/game_types.h`, `src/input/input_shop.c`, `src/events_actions_shop_buy.c` (the buy effects), `src/game_data.c`, `src/game_shop.c`, `src/screen/shop.c`, `src/util_shop.c` and `src/game_util.c` (voucher effect checks, dispersed — there is no single modifiers file), `src/save.c`, `src/joker_independent.c`, `src/events_actions.c`

**Wiki reference:** https://balatrowiki.org/w/Vouchers

---

## 1. Voucher Basics

- **32 vouchers total** — 16 base vouchers (types 0–15) + 16 upgraded / "Plus" variants (types 16–31)
- **Cost:** $10 for all base vouchers and all upgraded vouchers (constant, unaffected by Clearance Sale discount in the base game, though code applies the discount)
- **Upgrade path:** Upgraded voucher requires base version purchased first *and* an unlock condition met (profiled, cross-run achievement)
- **Appearance:** One voucher slot per shop, restocks immediately on purchase and after boss blind defeat
- **Probability:** Equal weight among eligible (unlocked + not-yet-purchased-this-run) vouchers
- **Fully bought out:** When every unlocked voucher has been purchased in the current run, Blank fills the slot. If Blank itself is purchased and Antimatter is unlocked, Antimatter appears next. If all 16 pairs exhausted, the voucher slot stays empty.
- **No repeats:** Same voucher cannot be purchased twice in one run (patrolled by `voucher_flags` bitmask)

### 1a. Enum (`src/game_types.h:367-401`)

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

### 1b. Flag system (`src/game_types.h:980-981, 1006, 1347`)

```c
// ── Run-state flags ──
uint32_t voucher_flags;             // bitmask: bit = VOUCHER_TYPE_* base (0–15), 1 = owned this run
uint32_t upgraded_voucher_flags;    // bits 0–15 = Plus version owned

// ── Macros ──
#define VOUCHER_FLAG(vt) (1U << (vt))
#define VOUCHER_HAS_PLUS(vt) ((g_game_state.modifiers.upgraded_voucher_flags & (1U << (vt))) != 0)
```

### 1c. Data struct (`src/game_types.h:408-423`)

```c
#define HINT_VOUCHER_TYPE_LENGTH     4

struct VoucherType {
    uint8_t type;                                  // VOUCHER_TYPE_* enum
    const char *name;                              // Display name
    int cost;                                      // Price (note: actual wiki price is $10 for all, code uses varied placeholder costs)
    int u, v;                                      // Atlas tile coordinates
    const char *hint_lines[HINT_VOUCHER_TYPE_LENGTH]; // Hint text lines (color-tagged)
};

extern struct VoucherType g_voucher_types[VOUCHER_TYPE_COUNT];
```

### 1d. Shop state (`src/game_types.h:1102-1119`)

```c
struct ShopState {
    // ...
    int voucher_type;           // 0–15 = base, 16–31 = Plus, -1 = none
    bool voucher_available;     // whether voucher slot is populated
};
```

---

## 2. Full Voucher Table

### Enum order (0–15 base, 16–31 Plus)

| # | Base Voucher | Cost | Effect | # | Upgraded Voucher | Cost | Unlock Condition | Effect |
|---|-------------|------|--------|---|-----------------|------|-----------------|--------|
| 0 | Overstock | $10 | +1 card slot in shop (to 3) | 16 | Overstock Plus | $10 | Spend $2500 total at shop across all runs | +1 slot (to 4) |
| 1 | Clearance Sale | $10 | 25% off all items and packs in shop | 17 | Liquidation | $10 | Redeem 10 vouchers total across all runs | 50% off, banker's rounding (half down) |
| 2 | Hone | $10 | Foil / Holographic / Polychrome cards appear 2× more often | 18 | Glow Up | $10 | Have 5+ Foil / Holographic / Polychrome / Negative Jokers total across all runs | Foil/Holo 4×, Polychrome 7× (not 4×) |
| 3 | Reroll Surplus | $10 | Rerolls cost $2 less | 19 | Reroll Glut | $10 | Reroll shop 100 times total across all runs | Additional $2 less ($4 total off) |
| 4 | Crystal Ball | $10 | +1 consumable slot | 20 | Omen Globe | $10 | Use 25 Tarot cards from packs across all runs | +1 consumable slot; Spectral may appear in Arcana Packs (20% per card) |
| 5 | Telescope | $10 | Celestial Packs always contain Planet card for most-played hand | 21 | Observatory | $10 | Use 25 Planet cards from packs across all runs | Planet cards in consumable area give X1.5 Mult (multiplicative per card) |
| 6 | Grabber | $10 | +1 hand per round | 22 | Nacho Tong | $10 | Play 2500 cards total across all runs | Additional +1 hand per round |
| 7 | Wasteful | $10 | +1 discard per round | 23 | Recyclomancy | $10 | Discard 2500 cards total across all runs | Additional +1 discard per round |
| 8 | Tarot Merchant | $10 | Tarot cards appear 2× more often in shop | 24 | Tarot Tycoon | $10 | Buy 50 Tarot cards from shop across all runs | Tarot 4× more often in shop |
| 9 | Planet Merchant | $10 | Planet cards appear 2× more often in shop | 25 | Planet Tycoon | $10 | Buy 50 Planet cards from shop across all runs | Planet 4× more often in shop |
| 10 | Seed Money | $10 | Interest cap raised to $10 | 26 | Money Tree | $10 | Earn max interest for 10 consecutive rounds across all runs | Interest cap raised to $20 |
| 11 | Blank | $10 | Does nothing (placeholder for fully-bought-out state) | 27 | Antimatter | $10 | Redeem Blank 10 total times across all runs | +1 Joker slot |
| 12 | Magic Trick | $10 | Playing cards can be purchased from shop | 28 | Illusion | $10 | Buy 20 playing cards from shop across all runs | Shop playing cards may have Enhancement / Edition / Seal |
| 13 | Hieroglyph | $10 | -1 Ante, -1 hand per round | 29 | Petroglyph | $10 | Reach Ante 12 | -1 Ante again, -1 discard per round (replaces -1 hand) |
| 14 | Director's Cut | $10 | Reroll Boss Blind 1 time per ante, $10 per reroll | 30 | Retcon | $10 | Discover 25 Blinds total across all runs | Reroll Boss Blind unlimited times per ante, still $10 |
| 15 | Paint Brush | $10 | +1 hand size | 31 | Palette | $10 | Reduce hand size to 5 cards at any point across all runs | +1 hand size again |

### VoucherType data table (`src/game_data.c:303-336`)

Current code-registered names and hints (some hints are inaccurate vs wiki — see Implementation Notes):

```c
struct VoucherType g_voucher_types[VOUCHER_TYPE_COUNT] = {
    // Base vouchers (0–15)
    { VOUCHER_TYPE_OVERSTOCK,       "Overstock",       4, 0, 0, { "+1 shop slot", "", "", "" } },
    { VOUCHER_TYPE_CLEARANCE_SALE,  "Clearance Sale",  4, 3, 0, { "All shop items are", "25% off!", "", "" } },
    { VOUCHER_TYPE_HONE,            "Hone",            4, 4, 0, { "Foil, Holographic,", "and Polychrome cards", "appear 2x more often", "" } },
    { VOUCHER_TYPE_REROLL_SURPLUS,  "Reroll Surplus",  4, 0, 2, { "Rerolls cost $2 less", "", "", "" } },
    { VOUCHER_TYPE_CRYSTAL_BALL,    "Crystal Ball",    6, 2, 2, { "+1 consumable slot", "", "", "" } },
    { VOUCHER_TYPE_TELESCOPE,       "Telescope",        4, 3, 2, { "Planet cards appear", "2x more frequently", "in the shop", "" } },        // **bug: wrong hint**
    { VOUCHER_TYPE_GRABBER,         "Grabber",          6, 5, 0, { "+1 hand every round", "", "", "" } },
    { VOUCHER_TYPE_WASTEFUL,        "Wasteful",         6, 6, 0, { "+1 discard every round", "", "", "" } },
    { VOUCHER_TYPE_TAROT_MERCHANT,  "Tarot Merchant",   4, 1, 0, { "Tarot cards appear", "2x more frequently", "in the shop", "" } },
    { VOUCHER_TYPE_PLANET_MERCHANT, "Planet Merchant",  4, 2, 0, { "Planet cards appear", "2x more frequently", "in the shop", "" } },
    { VOUCHER_TYPE_SEED_MONEY,      "Seed Money",       10, 1, 2, { "Raise the interest cap", "to $10 per $5 held", "", "" } },
    { VOUCHER_TYPE_BLANK,           "Blank",            5, 7, 0, { "Does nothing?", "", "", "" } },                                               // **bug: wrong cost**
    { VOUCHER_TYPE_MAGIC_TRICK,     "Magic Trick",      4, 4, 2, { "Playing cards in shop", "may have an Edition", "", "" } },                  // **bug: wrong hint**
    { VOUCHER_TYPE_HIEROGLYPH,      "Hieroglyph",       4, 5, 2, { "-1 Ante, -1 hand", "every round", "", "" } },
    { VOUCHER_TYPE_DIRECTORS_CUT,   "Director's Cut",   4, 6, 2, { "Reroll boss blind", "1 time per ante", "($10 per reroll)", "" } },
    { VOUCHER_TYPE_PAINT_BRUSH,     "Paint Brush",      4, 7, 2, { "+1 hand size", "", "", "" } },

    // Upgraded vouchers (16–31)
    { VOUCHER_TYPE_OVERSTOCK_PLUS,       "Overstock Plus",       8, 0, 0, { "+2 shop slots", "", "", "" } },
    { VOUCHER_TYPE_CLEARANCE_SALE_PLUS,  "Liquidation",          8, 3, 0, { "All shop items are", "50% off!", "", "" } },
    { VOUCHER_TYPE_HONE_PLUS,            "Glow Up",              8, 4, 0, { "Foil, Holographic,", "Polychrome appear", "4x more often", "" } },    // **bug: wrong mult**
    { VOUCHER_TYPE_REROLL_SURPLUS_PLUS,  "Reroll Glut",          8, 0, 2, { "Rerolls cost $4 less", "", "", "" } },
    { VOUCHER_TYPE_CRYSTAL_BALL_PLUS,    "Crystal Ball Plus",   10, 2, 2, { "+2 consumable slot", "", "", "" } },                                  // **bug: wrong name**
    { VOUCHER_TYPE_TELESCOPE_PLUS,       "Observatory",          8, 3, 2, { "Planet cards appear", "4x more frequently", "in the shop", "" } },    // **bug: wrong hint**
    { VOUCHER_TYPE_GRABBER_PLUS,         "Grabber Plus",        10, 5, 0, { "+2 hands every round", "", "", "" } },                                // **bug: wrong name**
    { VOUCHER_TYPE_WASTEFUL_PLUS,        "Wasteful Plus",       10, 6, 0, { "+2 discards every round", "", "", "" } },                            // **bug: wrong name**
    { VOUCHER_TYPE_TAROT_MERCHANT_PLUS,  "Tarot Tycoon",         8, 1, 0, { "Tarot cards appear", "4x more frequently", "in the shop", "" } },
    { VOUCHER_TYPE_PLANET_MERCHANT_PLUS, "Planet Tycoon",        8, 2, 0, { "Planet cards appear", "4x more frequently", "in the shop", "" } },
    { VOUCHER_TYPE_SEED_MONEY_PLUS,      "Money Tree",          12, 1, 2, { "Raise the interest cap", "to $20 per $5 held", "", "" } },
    { VOUCHER_TYPE_BLANK_PLUS,           "Antimatter",          12, 7, 0, { "+1 joker slot", "", "", "" } },                                      // **bug: wrong cost**
    { VOUCHER_TYPE_MAGIC_TRICK_PLUS,     "Omen Globe",           8, 4, 2, { "Plus: Tarot cards", "always appear in", "Celestial Packs", "" } },   // **bug: wrong hint, wrong name**
    { VOUCHER_TYPE_HIEROGLYPH_PLUS,      "Petroglyph",           8, 5, 2, { "-1 Ante, -2 hands", "every round", "", "" } },                        // **bug: wrong hint**
    { VOUCHER_TYPE_DIRECTORS_CUT_PLUS,   "Retcon",               8, 6, 2, { "Reroll boss blind", "unlimited per ante", "($10 per reroll)", "" } },
    { VOUCHER_TYPE_PAINT_BRUSH_PLUS,     "Paint Brush Plus",     8, 7, 2, { "+2 hand size", "", "", "" } },                                        // **bug: wrong name**
};
```

> **Note:** The data table above reflects *current code* ($4–$12 placeholder costs, some wrong names/hints). The spec / wiki says *all* vouchers cost **$10**. Hints tagged `**bug**` need correction. See §7 Implementation Notes.

---

## 3. Special Mechanics

### 3a. Blank / Antimatter

- **Blank** (VOUCHER_TYPE_BLANK = 11): When purchased, sets `voucher_flags` bit but produces no gameplay effect. It *does* increment the profile-wide unlock counter.
- **Antimatter unlock:** Redeem Blank **10 times total** across all runs (profile counter `vouchers_bought` tracked across run state — Blank purchases increment this).
- Once Antimatter is unlocked and the base Blank has been purchased in the current run, Antimatter appears in the voucher slot.
- **Antimatter effect:** `g_game_state.economy.joker_slots++` (+1 Joker slot permanently for the run).
- After all 16 voucher pairs are exhausted in a run, Blank fills the voucher slot. If Blank itself is also bought out, no voucher appears.

### 3b. Clearance Sale / Liquidation

- **Clearance Sale:** All items in the shop (including vouchers themselves) have their price multiplied by 0.75, rounded using **banker's rounding (half down)** — i.e., `floor(price * 0.75 + 0.5)` but `.5` rounds toward even.
- **Liquidation:** All items at 50% off: `floor(price * 0.5 + 0.5)` with banker's rounding half-down.
- **Interaction:** Liquidation replaces Clearance Sale (the upgraded flag sets the base flag too). Liquidation does NOT stack with Clearance Sale.
- **Voucher cost affected?** The Balatro wiki states "Voucher prices themselves are *not* affected" — but in practice the code applies `game_util_get_voucher_price()`, which checks `VOUCHER_FLAG(VOUCHER_TYPE_CLEARANCE_SALE)` and applies the discount. The shop display `shop.c:290-296` shows `game_util_get_voucher_price()` for the price label. **Current code applies the discount to voucher prices** — confirm desired behavior.

### 3c. Telescope / Observatory

- **Telescope:** Celestial Packs generate the Planet card for the player's **most-played poker hand** (tracked by `round_hand_play_count[]` in BossState, accumulated during scoring in `events_score.c`). When multiple hands are tied for most-played, picks the **higher-tier hand** (e.g., Flush over Pair).
- **Observatory:** Any Planet card sitting in the consumable slot area applies **X1.5 Mult** during scoring. This is **multiplicative per Planet card** — two Planet cards in consumables = X2.25 Mult. Does not consume the card.
- **Code current bug:** The data table hints for Telescope and Observatory say "Planet cards appear Xx more in the shop" — this is incorrect. The actual effects are Celestial Pack manipulation and consumable Multi, not shop rates.

### 3d. Hone / Glow Up

- **Hone:** Foil, Holographic, and Polychrome editions appear at **2×** their normal rates on cards generated in the shop and booster packs (code: weighted rate multiplier).
- **Glow Up:** Foil and Holographic at **4×**, Polychrome at **7×** (not 4× — Polychrome is rarer and gets a higher multiplier).
- **Unlock condition:** Have 5+ edition Jokers **total** in the collection (Foil, Holographic, Polychrome, or Negative — any combination) across all runs.

### 3e. Omen Globe

- **Omen Globe** (upgraded Crystal Ball): Gives +1 consumable slot (same as base). Additionally, each individual card slot in an opened Arcana Pack has a **20% chance** to be replaced with a Spectral card instead of a Tarot.
  - For a Normal Arcana Pack (3 cards): ~51% chance at least one Spectral appears.
  - For a Jumbo Arcana Pack (5 cards): ~67% chance.
  - For a Mega Arcana Pack (5 cards × 2 picks): each of the 5 generated cards independently.
- **Unlock condition:** Use 25 total Tarot cards that came *from packs* (across all runs). Cards bought directly from the shop do not count.

### 3f. Magic Trick / Illusion

- **Magic Trick:** Playing cards appear as purchasable items in the shop (alongside jokers/tarots/planets). The shop slot generation includes `ITEM_TYPE_PLAYING_CARD` when this voucher is owned.
- **Illusion:** In addition to base playing cards from Magic Trick, shop playing cards may spawn with a random Enhancement, Edition, or Seal (each rolled independently).

### 3g. Hieroglyph / Petroglyph

- **Hieroglyph:** `-1 Ante` (regresses to previous Ante, minimum Ante 1), `-1 hand per round` (permanent reduction).
- **Petroglyph:** `-1 Ante` (additional regression), **-1 discard per round** (NOT -1 hand — replaces the hand penalty with a discard penalty). `automated_event_buy_voucher()` in `src/events_actions_shop_buy.c` shows Hieroglyph applying `-1 hand` (`case VOUCHER_TYPE_HIEROGLYPH:`) then Petroglyph applying another `-1 hand` (`case VOUCHER_TYPE_HIEROGLYPH_PLUS:`) — this is **incorrect per wiki**; Petroglyph should be `-1 discard`.
- **"Free" retrigger bug:** Hieroglyph gives `-1 hand` on purchase; Petroglyph then gives `-2 hands` — its purchase routes through `case VOUCHER_TYPE_HIEROGLYPH:` as an upgrade, where the `is_upgrade` branch applies the hand penalty a second time (the dedicated `case VOUCHER_TYPE_HIEROGLYPH_PLUS:` is unreachable, as the switch is on `base_type`). Buying both therefore removes 3 hands in total, not the wiki's -1 hand (Hieroglyph) + -1 discard (Petroglyph).

### 3h. Director's Cut / Retcon

- See `boss-blinds.md` §9 for reroll system details.
- **Director's Cut:** `boss_rerolls_remaining = 1` per ante (one reroll).
- **Retcon:** `boss_rerolls_remaining = 99` (effectively unlimited).
- **Cost:** Always $10 per reroll for both vouchers.
- **Interaction:** Rerolling on Ante 8+ always rolls the Showdown pool; rerolling on other antes rolls the regular pool.

### 3i. Seed Money / Money Tree

- Interest formula: `MIN(wealth / 5, cap)` where cap is 25 (default), 50 (Seed Money = $10 cap), or 100 (Money Tree = $20 cap).
  - Code at `joker_independent.c:36` and `events_actions.c:470`:
    ```c
    int icap = VOUCHER_HAS_PLUS(VOUCHER_TYPE_SEED_MONEY) ? 100
             : (g_game_state.modifiers.voucher_flags & VOUCHER_FLAG(VOUCHER_TYPE_SEED_MONEY)) ? 50
             : 25;
    ```
- **Seed Money:** $10 cap = 50 interest max (at $250 held).
- **Money Tree:** $20 cap = 100 interest max (at $500 held).
- Money Tree requires **10 consecutive rounds** across all runs where interest was capped (i.e., you held enough money to hit the current cap each round).

---

## 4. Voucher Spawn Mechanics

### 4a. Generation algorithm (`game_shop.c:527-551`)

```
game_shop_set_voucher():
  1. Set voucher_available = true
  2. Pick random base voucher vt from 0..15
  3. If challenge_active:
       Skip banned vouchers (linear scan, tries 16 slots)
  4. If base already owned (voucher_flags has bit vt):
       a. If Plus already owned too (upgraded_voucher_flags has bit vt):
            → voucher_available = false, voucher_type = -1 (fully bought out)
            → Return (no voucher this shop)
       b. Else:
            → vt += 16 (show Plus version)
  5. Set voucher_type = vt
```

### 4b. Restock events

| Event | Action |
|-------|--------|
| Voucher purchased | `voucher_available = false` immediately. Next `game_shop_set_voucher()` call picks new voucher. |
| Boss blind defeated (shop transition) | `game_start_shop()` → `game_shop_set_voucher()` called. Voucher slot refreshes. |
| Voucher Tag (tag trigger) | `extra_voucher_slot = true` — second voucher slot populated after main voucher. |
| Reroll | Does NOT reroll voucher — only shop items are rerolled. |
| End of run | `voucher_flags` and `upgraded_voucher_flags` reset to 0 for new run. |

### 4c. Eligibility rules

- Only vouchers whose base (0–15) has **not** been purchased this run are eligible for the random pick.
- If a base has been purchased but the upgraded version is unlocked, the upgraded version is eligible.
- If both base and upgraded have been purchased, the pair is fully bought out and skipped.
- If all unlocked vouchers are fully bought out, Blank appears (or nothing if Blank itself is bought out).
- **Equal weight** among eligible types. No rarity tiers, no behind-the-scenes weighted pools.

### 4d. Challenge mode banning

Challenges can ban specific voucher types via `challenge_is_banned(1, vt)` (second parameter group 1 = voucher bans). The algorithm still picks randomly from 0..15 but linear-seeks to the next unbanned voucher if the initial pick is banned.

---

## 5. Purchase Flow

### 5a. Buy handler (`input/input_shop.c:272-535`)

```
On R-trigger press with focus on voucher slot:
  1. Check vt >= 0 && vt < VOUCHER_TYPE_COUNT
  2. Check game_util_can_buy(price) — enough money
  3. Deduct price from wealth
  4. Increment money_spent stat
  5. Play SFX_COIN sound
  6. Set voucher_available = false (slot consumed)

  7. Resolve base type:
     base_type = vt >= 16 ? vt - 16 : vt
     flag_bit = VOUCHER_FLAG(base_type)

  8. If upgraded_voucher_flags already has it:
       → Already fully upgraded. Refund price. Skip effects. (edge case guard)

  9. Determine upgrade vs first purchase:
     If voucher_flags has base_type || vt >= 16:
       → Upgrade: set upgraded_voucher_flags |= flag_bit
                     voucher_flags |= flag_bit (ensure base)
     Else:
       → First buy: voucher_flags |= flag_bit

  10. Apply effects (switch on base_type):
      (See §2 table for per-voucher effects)

  11. Increment profile vouchers_bought counter
```

### 5b. Price calculation

```c
int game_util_get_voucher_price() {
    int base_price = g_voucher_types[g_game_state.shop.voucher_type].cost;
    // TODO: wiki says all vouchers are $10 — data table costs are placeholders
    if (g_game_state.modifiers.voucher_flags & VOUCHER_FLAG(VOUCHER_TYPE_CLEARANCE_SALE))
        return apply_discount(base_price, ...); // 25% or 50%
    return base_price;
}
```

> **Note:** Currently the data table has varied costs ($4–$12). The wiki specifies $10 for *all* vouchers. The `game_util_get_voucher_price()` function should return a fixed $10, optionally discounted by Clearance Sale/Liquidation.

---

## 6. Profile Tracking / Unlock Conditions

### 6a. Profile counters (`save.h` / `save.c`)

The save file tracks profile-level unlock progress. Relevant fields from `struct SaveData`:

```c
struct Profile {
    // ...
    int vouchers_bought;             // Total vouchers bought across all runs (Blank unlock counter)
};
```

### 6b. Unlock condition matrix

| Upgraded Voucher | Unlock Condition | Tracker Type | Tracking Method |
|-----------------|-----------------|-------------|-----------------|
| Overstock Plus | Spend $2500 at shop | Profile stat | `money_spent` accumulator |
| Liquidation | Redeem 10 vouchers in one run | Profile stat | `vouchers_bought` per run (or lifetime) |
| Glow Up | Have 5+ edition Jokers | Profile collection | `edition_joker_count` in collection |
| Reroll Glut | Reroll shop 100 times | Profile stat | `times_rerolled` accumulator |
| Omen Globe | Use 25 Tarot cards from packs | Profile stat | `tarots_used_from_packs` |
| Observatory | Use 25 Planet cards from packs | Profile stat | `planets_used_from_packs` |
| Nacho Tong | Play 2500 cards | Profile stat | `cards_played` accumulator |
| Recyclomancy | Discard 2500 cards | Profile stat | `cards_discarded` accumulator |
| Tarot Tycoon | Buy 50 Tarot cards from shop | Profile stat | `tarots_bought` accumulator |
| Planet Tycoon | Buy 50 Planet cards from shop | Profile stat | `planets_bought` accumulator |
| Money Tree | Max interest 10 consecutive rounds | Run tracking | `consecutive_max_interest_rounds` |
| Antimatter | Redeem Blank 10 total times | Profile stat | `vouchers_bought[Blank]` or lifetime blank count |
| Illusion | Buy 20 playing cards from shop | Profile stat | `playing_cards_bought` |
| Petroglyph | Reach Ante 12 | Profile stat | `max_ante_reached >= 12` |
| Retcon | Discover 25 Blinds | Profile stat | `blinds_discovered` |
| Palette | Reduce hand size to 5 cards | Profile stat | `min_hand_size_reached <= 5` |

> **Note:** Most unlock conditions are **not yet implemented** in the current codebase. The shop spawn logic (`game_shop_set_voucher()`) does not filter by unlock state — all upgrades are equally eligible if the base is owned. See §8 Gaps.

### 6c. Upgrade tracking (`src/game_types.h:985-986`, `:1674-1677`)

Both flags are bitsets on the run's modifier state and are persisted by the generic
`save_blob()` payload rather than by field-wise save code, so there is no per-voucher
read/write site to cite:

```c
// src/game_types.h:985-986 — the live run state
uint32_t voucher_flags;          // ponytail: bitmask, bit = VOUCHER_TYPE_* value
uint32_t upgraded_voucher_flags; // bits 0-15 = Plus version owned

// src/game_types.h:1674-1677 — the same fields as the save payload carries them
// v7 fields
uint32_t voucher_flags;
// v11 fields
uint32_t upgraded_voucher_flags;
```

`VOUCHER_HAS_PLUS(vt)` (`src/game_types.h:1455`) reads the upgraded mask.

---

## 7. Implementation Notes

### 7a. Source file map

| Concern | File |
|---------|------|
| VoucherType enum and struct | `src/game_types.h:367-423` |
| VoucherType data table | `src/game_data.c:303-336` |
| Modifier flags struct | `src/game_types.h:980-981` |
| Shop voucher slot generation | `src/game_shop.c:527-551` |
| Voucher buy + effect application | `game_input_update_shop_voucher()` in `src/input/input_shop.c` (the input), `game_shop_buy_voucher()` in `src/game_shop.c` (charges and dispatches `AUTOMATED_EVENT_BUY_VOUCHER`), `automated_event_buy_voucher()` in `src/events_actions_shop_buy.c` (every effect) |
| Voucher price | `src/screen/shop.c:290-296` via `game_util_get_voucher_price()` |
| Voucher hint drawing | `src/draw_hints.c:185-191` |
| Voucher tile/draw | `src/draw_gameplay.c:195-213` |
| Voucher save/load | `src/save.c:110-111, 369-379` |
| Interest cap check (Seed Money) | `src/joker_independent.c:36`, `src/events_actions.c:470` |
| Shop item generation (Tarot/Planet merchant) | `src/game_shop.c:385-387` |
| Boss reroll (Director's Cut/Retcon) | `src/util_boss.c`, `src/screen/blinds.c:329` |
| Challenge bans | `src/challenge.c` |

### 7b. Known code bugs vs wiki

| Bug | File | Current Code | Wiki Spec |
|-----|------|-------------|-----------|
| Wrong voucher costs | `game_data.c:303-336` | $4–$6 for base, $8–$12 for upgraded | All $10 |
| Telescope hint wrong | `game_data.c:309` | "Planet cards appear 2x more..." | "Celestial Packs contain Planet for most-played hand" |
| Observatory hint wrong | `game_data.c:325` | "Planet cards appear 4x more..." | "Planets in consumables give X1.5 Mult" |
| Crystal Ball Plus name | `game_data.c:324` | "Crystal Ball Plus" | Should be "Omen Globe" |
| Grabber Plus name | `game_data.c:326` | "Grabber Plus" | Should be "Nacho Tong" |
| Wasteful Plus name | `game_data.c:327` | "Wasteful Plus" | Should be "Recyclomancy" |
| Paint Brush Plus name | `game_data.c:335` | "Paint Brush Plus" | Should be "Palette" |
| Magic Trick Plus name | `game_data.c:332` | "Omen Globe" (wrong name here) | Should be "Illusion" |
| Crystal Ball name | `game_data.c:308` | (correct) | — |
| Crystal Ball Plus hint | `game_data.c:324` | "Plus: Tarot cards always appear in Celestial Packs" | "+1 consumable slot; Spectral may appear in Arcana Packs (20%)" |
| Magic Trick Plus hint | `game_data.c:332` | "Plus: Tarot cards always appear in Celestial Packs" | "Shop cards may have Enhancement/Edition/Seal" |
| Petroglyph effect | `src/events_actions_shop_buy.c` (`automated_event_buy_voucher()`) | -2 hands (not -1 discard; see §3g) | Should be -1 discard (not -1 hand) |
| Glow Up multiplier | `game_data.c:322` hint | "4x more often" | Foil/Holo 4x, Polychrome 7x |
| Blank cost | `game_data.c:315` | $5 | $10 |
| Antimatter cost | `game_data.c:331` | $12 | $10 |
| Unlock conditions | Not implemented | All upgrades equally available | Per-condition profile tracking required |

### 7c. VOUCHER_FLAG macro (`game_types.h:1006`)

```c
#define VOUCHER_FLAG(vt) (1U << (vt))
```

For base voucher types (0–15): bit position = VOUCHER_TYPE_* value.
For Plus types (16–31): `VOUCHER_FLAG(base_type)` is used (indexed by the base, not the Plus enum value).

Example:
- `VOUCHER_FLAG(VOUCHER_TYPE_OVERSTOCK)` → `1U << 0` → bit 0 in `voucher_flags`
- `VOUCHER_FLAG(VOUCHER_TYPE_OVERSTOCK_PLUS)` → `1U << 16` → **(does this work?)** — No, `VOUCHER_FLAG` uses a 32-bit mask but `voucher_flags` only uses bits 0–15. Plus ownership uses `upgraded_voucher_flags` with the *base type bit* (0–15), not the Plus enum value.

**The codebase uses both fields consistently:**
- `voucher_flags`: bits 0–15 = base voucher owned
- `upgraded_voucher_flags`: bits 0–15 = Plus version of base voucher owned

So `VOUCHER_HAS_PLUS(VOUCHER_TYPE_OVERSTOCK)` checks bit 0 of `upgraded_voucher_flags`, correctly.

---

## 8. Gaps (Not Yet Implemented)

### Gap 1: Unlock conditions

Voucher unlock conditions (e.g., "Spend $2500 at shop" for Overstock Plus) are **not tracked or enforced** in the current codebase. `game_shop_set_voucher()` at `game_shop.c:527-551` does not filter by unlock state — if base voucher is owned, the upgraded version is equally eligible regardless of whether the unlock condition has been met.

**Required:** Profile-level achievement counters, and a lookup function `voucher_is_unlocked(int base_type)` that checks the corresponding profile stat against the threshold.

### Gap 2: Telescope effect (most-played hand) — missing

The Telescope voucher flag is set on purchase, but the effect (`game_shop.c:247`) references a `bool telescope_active` check that only affects Planet rate in shop, not the Celestial Pack content override. The actual logic to determine the most-played hand and force that Planet into Celestial Packs is **not implemented**.

**Required:** In `game_util_generate_planet_from_pack()` (or equivalent), query `round_hand_play_count[]` to find most-played hand (with higher-tier tiebreaker).

### Gap 3: Observatory effect (X1.5 Mult per planet in consumables)

The Observatory flag is set but the scoring pipeline does **not** check for Planet cards in the consumable area for the X1.5 Mult bonus.

**Required:** In the `SCORE_*` calculation pipeline, iterate consumable slots; for each Planet card found, multiply chips/mult by 1.5.

### Gap 4: Omen Globe — Spectral replacement in Arcana Packs

The 20%-per-card replacement of Tarot → Spectral in Arcana Packs is **not implemented**. The `VOUCHER_TYPE_CRYSTAL_BALL_PLUS` case only adds a consumable slot.

**Required:** In the Arcana Pack generation code, when `upgraded_voucher_flags` has the Crystal Ball bit, each generated card has a 20% chance to be Spectral-type instead of Tarot.

### Gap 5: Reroll Glut — the cost is right, the `*_PLUS` case is dead code

The cost is applied on both paths: `automated_event_buy_voucher()` in `src/events_actions_shop_buy.c` sets
`reroll_cost = is_upgrade ? 5 - 4 : 5 - 2` in `case VOUCHER_TYPE_REROLL_SURPLUS:`, so buying Reroll Surplus
leaves rerolls at $3 and the upgrade to Reroll Glut drops them to $1 — the wiki's two figures. What is left
is dead code. The switch is on `base_type = vt >= 16 ? vt - 16 : vt`, so a Plus enum value (16–31) can never
select a `*_PLUS` case: `case VOUCHER_TYPE_REROLL_SURPLUS_PLUS:` in the same function is unreachable, and a
direct purchase of Reroll Glut (`vt` 19) lands on `case VOUCHER_TYPE_REROLL_SURPLUS:` exactly as an upgrade
does. It repeats the same assignment and re-sets `voucher_flags`/`upgraded_voucher_flags`, which the generic
upgrade block above the switch already set.

**No functional bug — the case can be deleted.**

### Gap 6: Magic Trick + Illusion — playing card shop generation missing

The flags for `VOUCHER_TYPE_MAGIC_TRICK` are checked in `game_shop.c:399-402` but only to force tarot/planet generation in slot 0, not to actually generate playing cards as purchasable items. The playing card shop type (`ITEM_TYPE_PLAYING_CARD`) may not exist in the item type enum.

**Required:** Add `ITEM_TYPE_PLAYING_CARD` handling in shop generation and buy flow.

### Gap 7: Hieroglyph + Petroglyph — Petroglyph applies wrong penalty

As noted in §3g, `automated_event_buy_voucher()` in `src/events_actions_shop_buy.c` applies `-1 hand` for Petroglyph (should be `-1 discard`) — and, because the purchase routes through `case VOUCHER_TYPE_HIEROGLYPH:` with `is_upgrade` set, `-2 hands` rather than one. The wiki effect: Hieroglyph = -1 hand, Petroglyph = -1 discard.

### Gap 8: Hone/Glow Up — edition rate multiplier incomplete

The flags are set but the edition generation code (`game_util_get_shop_joker_edition()`, `game_util_get_edition()`) does not check `VOUCHER_FLAG(VOUCHER_TYPE_HONE)` or `VOUCHER_HAS_PLUS(VOUCHER_TYPE_HONE)` to adjust rates. The edition rates are static.

**Required:** In edition roll functions, multiply Foil/Holo/Polychrome weights by 2× / 4× / 7× based on voucher flags.

---

## 9. Testing Checklist

### Core Mechanics
- [ ] All 16 base vouchers appear in the shop slot at $10
- [ ] All 16 upgraded vouchers appear after purchasing the base (if unlocked)
- [ ] Purchasing a base voucher restocks the slot (immediately new voucher)
- [ ] Voucher slot refreshes after boss blind defeat
- [ ] Cannot buy the same voucher twice
- [ ] Blank appears when all unlocked vouchers are bought
- [ ] Blank does nothing (no effect on game state)
- [ ] Blank + Antimatter unlock track across runs

### Individual Voucher Effects
- [ ] Overstock / Overstock Plus: increases shop item count
- [ ] Clearance Sale / Liquidation: discounts apply correctly with banker's rounding
- [ ] Hone / Glow Up: edition rates scale correctly (2×/4×/7×)
- [ ] Reroll Surplus / Reroll Glut: reroll cost reduced ($3/$1)
- [ ] Crystal Ball / Omen Globe: +1/+2 consumable slots
- [ ] Telescope: most-played hand Planet forced in Celestial Packs
- [ ] Observatory: Planet cards in consumables give X1.5 Mult
- [ ] Grabber / Nacho Tong: +1/+2 hands per round
- [ ] Wasteful / Recyclomancy: +1/+2 discards per round
- [ ] Tarot Merchant / Tarot Tycoon: Tarot cards 2×/4× shop frequency
- [ ] Planet Merchant / Planet Tycoon: Planet cards 2×/4× shop frequency
- [ ] Seed Money / Money Tree: interest cap 50/100
- [ ] Blank / Antimatter: does nothing / +1 joker slot
- [ ] Magic Trick / Illusion: playing cards in shop with/without enhancements
- [ ] Hieroglyph / Petroglyph: -1 ante, -1 hand / -1 ante, -1 discard
- [ ] Director's Cut / Retcon: 1 / unlimited boss rerolls at $10
- [ ] Paint Brush / Palette: +1/+2 hand size

### Edge Cases
- [ ] Maximum interest cap interaction (Seed Money + Money Tree)
- [ ] Voucher discount applied to vouchers themselves (Clearance Sale + Liquidation)
- [ ] Challenge mode voucher bans enforced
- [ ] Save/load preserves voucher_flags and upgraded_voucher_flags
- [ ] Profile vouchers_bought counter persists across saves
- [ ] Re-buying a fully upgraded pair refunds money
- [ ] Empty voucher slot when all 16 pairs fully bought out

---

## 10. Related Specs

- [`shop.md`](shop.md) — Shop layout and slot system
- [`boss-blinds.md`](boss-blinds.md) — Director's Cut / Retcon reroll interaction (§9)
- [`booster-open.md`](booster-open.md) — Arcana/Celestial pack generation (Telescope, Omen Globe)

---

*Generated 2026-07-27. Wiki reference: https://balatrowiki.org/w/Vouchers*

## See Also
- [[docs/design/specs/_template|Spec Template]]
- [[docs/architecture/game-systems|Game Systems]]
- [[docs/feature-parity|Feature Parity]]
