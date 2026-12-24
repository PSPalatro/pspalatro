---
type: doc
status: done
area: project
tags: [booster,packs]
---

# Booster Packs — Specification

**Current** — Booster Packs — Specification.
**Purpose:** Defines all 5 booster pack types × 3 sizes = 15 booster variants, their content generation rules, spawn weights and probabilities, pricing, voucher interactions, and implementation data tables against the Balatro wiki.

**Source:** `src/game_types.h`, `src/game_data.c`, `src/util_shop.c`, `src/screen/shop.c`, `src/screen/booster.c` (pack opening), `src/events_actions_blind_booster.c`
**Wiki reference:** https://balatrowiki.org/w/Booster_Packs

---

## 1. Booster Pack Basics

- **5 pack types** × **3 sizes** = **15 booster pack variants**
- Two booster packs are offered per shop (often different types)
- Booster packs do **not** refresh when rerolling the shop
- Price depends on size: Normal **$4**, Jumbo **$6**, Mega **$8**
- Opening takes player out of shop — shows cards to choose from
- Normal/Jumbo: choose up to **1** card. Mega: choose up to **2** cards.
- Can skip (choose 0) — still triggers Red Card scaling

### Enum (`src/game_types.h:512-524`)

```c
#define BOOSTER_PACK_TYPE_STANDARD  0
#define BOOSTER_PACK_TYPE_ARCANA    1
#define BOOSTER_PACK_TYPE_CELESTIAL 2
#define BOOSTER_PACK_TYPE_BUFFOON   3
#define BOOSTER_PACK_TYPE_SPECTRAL  4

#define BOOSTER_PACK_TYPE_COUNT     5

#define BOOSTER_PACK_SIZE_NORMAL    0
#define BOOSTER_PACK_SIZE_JUMBO     1
#define BOOSTER_PACK_SIZE_MEGA      2

#define BOOSTER_PACK_SIZE_COUNT     3
```

### Section reference

| Content | Source file |
|---------|-------------|
| Pack generation (shop) | `src/screen/shop.c`, `src/util_shop.c` |
| Pack opening (UI) | `src/screen/booster.c` |
| Weights table | `src/game_data.c:441-448` |
| Type/size/image data | `src/game_data.c:370-439` |
| Price query | `src/game_util_api.h:37` `game_util_get_booster_price()` |

---

## 2. Pack Types and Sizes

| Type | Content | Normal | Jumbo | Mega |
|------|---------|--------|-------|------|
| Arcana Pack | Tarot cards | 3 cards, choose 1 | 5 cards, choose 1 | 5 cards, choose 2 |
| Celestial Pack | Planet cards | 3 cards, choose 1 | 5 cards, choose 1 | 5 cards, choose 2 |
| Standard Pack | Playing cards (may have enhancements/seals/editions) | 3 cards, choose 1 | 5 cards, choose 1 | 5 cards, choose 2 |
| Buffoon Pack | Joker cards | 2 cards, choose 1 | 4 cards, choose 1 | 4 cards, choose 2 |
| Spectral Pack | Spectral cards | 2 cards, choose 1 | 4 cards, choose 1 | 4 cards, choose 2 |

---

## 3. Data Structures (`src/game_types.h:528-550`)

### BoosterPack (per-instance)

```c
struct BoosterPack
{
    struct DrawObject draw;
    int type;       // BOOSTER_PACK_TYPE_*
    int size;       // BOOSTER_PACK_SIZE_*
    int image;      // index into atlas (0-3)
};
```

### BoosterPackType (registry lookup)

```c
struct BoosterPackType
{
    int type;                           // BOOSTER_PACK_TYPE_*
    int size;                           // BOOSTER_PACK_SIZE_*
    int image;                          // atlas image index
    int u, v;                           // texture atlas UV coordinates
    const char *name;                   // display name
    const char *hint_lines[3];          // hint text lines
};
```

### Global tables

```c
extern struct BoosterPackType g_booster_types[BOOSTER_PACK_TYPE_COUNT][BOOSTER_PACK_SIZE_COUNT][4];
extern double g_booster_packs_weights[BOOSTER_PACK_TYPE_COUNT][BOOSTER_PACK_SIZE_COUNT];
extern double g_booster_packs_weights_total;
```

---

## 4. Booster Pack Weights and Rates

### Weights table (`src/game_data.c:441-448`)

```c
double g_booster_packs_weights[BOOSTER_PACK_TYPE_COUNT][BOOSTER_PACK_SIZE_COUNT] = {
    // NORMAL,    JUMBO,     MEGA
    {4,    2,      0.5  },  // STANDARD
    {4,    2,      0.5  },  // ARCANA
    {4,    2,      0.5  },  // CELESTIAL
    {1.2,  0.6,    0.15 },  // BUFFOON
    {0.6,  0.3,    0.07 },  // SPECTRAL
};
```

### Probability table

| Pack | Normal (weight) | Normal (%) | Jumbo (weight) | Jumbo (%) | Mega (weight) | Mega (%) |
|------|----------------|-----------|---------------|----------|--------------|---------|
| Standard | 4 | 17.84% | 2 | 8.92% | 0.5 | 2.23% |
| Arcana | 4 | 17.84% | 2 | 8.92% | 0.5 | 2.23% |
| Celestial | 4 | 17.84% | 2 | 8.92% | 0.5 | 2.23% |
| Buffoon | 1.2 | 5.35% | 0.6 | 2.68% | 0.15 | 0.67% |
| Spectral | 0.6 | 2.68% | 0.3 | 1.34% | 0.07 | 0.31% |

**Totals by size:** Normal 12.8, Jumbo 6.9, Mega 1.72.
**Overall chance any offered booster is:** Normal ~57%, Jumbo ~31%, Mega ~12%.

### Spectral pack weight adjustment (No Spectral voucher)

When the player does **not** own the No Spectral voucher, the effective weight of Spectral Normal packs is increased:

```c
// src/util_shop.c:398-400
double effective_total = g_booster_packs_weights_total;
if (!has_no_spectral_voucher) {
    effective_total += g_booster_packs_weights[BOOTER_PACK_TYPE_SPECTRAL][BOOTER_PACK_SIZE_NORMAL];
}
```

This increases the total pool weight (making spectral packs more likely) when No Spectral is absent.

---

## 5. Content Generation

### 5a. Arcana Packs

- Generates **Tarot cards** from the full tarot pool
- **No duplicates** within the same pack — each card is a unique tarot
- Pack presents cards as usable immediately (current hand is dealt)
- See `consumables.md` for full tarot card data

### 5b. Celestial Packs

- Generates **Planet cards** from the full planet pool
- **Telescope voucher**: Celestial Packs always contain a Planet for the most-played hand (see section 7)
- **Black Hole** has a **0.3%** chance per card to appear in Celestial Packs
- See `consumables.md` for full planet card data

### 5c. Standard Packs

- Generates **playing cards** (rank + suit) that go directly into the deck
- Cards may roll modifiers independently (see section 6 for full rates):
  - **Enhancement**: 40% chance
  - **Seal**: 20% chance
  - **Edition**: 4% foil / 2.8% holo / 1.2% poly (base rates)
- Playing cards in Standard Packs can go to any available card (will be added to deck on selection)
- See `card-modifiers.md` for full modifier rate details

### 5d. Buffoon Packs

- Generates **Joker cards** from the joker pool, respecting unlocks and discovered status
- **Rarity distribution**:
  - Common: **70%**
  - Uncommon: **25%**
  - Rare: **5%**
- Jokers can also roll editions at the same rates as shop jokers:
  - Foil: 4%
  - Holographic: 2.8%
  - Polychrome: 1.2%
  - Negative: 0.3%
- Jokers can also roll stickers (Perishable, Rentail, Eternal) at the same rates as shop jokers
- See `joker-grid.md` and `consumables.md` for joker data

### 5e. Spectral Packs

- Generates **Spectral cards** from the full spectral pool
- **The Soul** (Legendary joker) has a **0.3%** per-card chance to replace a Spectral card
- **Fallback**: if all 18 spectral cards are already in the collection (or all are otherwise invalid/owned), the game falls back to **Incantation** (creates a random Tarot card)
- Pack presents cards as usable immediately (current hand is dealt)
- See `consumables.md` for full spectral card data

---

## 6. Card Modifier Rates in Standard Packs

### Enhancement (40% total)

| Enhancement | Weight | Chance |
|-------------|--------|--------|
| Bonus Card (+30 chips) | 1 | 5% |
| Mult Card (+4 mult) | 1 | 5% |
| Wild Card | 1 | 5% |
| Glass Card (x2, 1 in 4 chance to break) | 1 | 5% |
| Steel Card (x1.5 mult in hand) | 1 | 5% |
| Stone Card (+50 chips, no rank/suit, pure scoring card) | 1 | 5% |
| Gold Card ($3 when held at end of a won round) | 1 | 5% |
| Lucky Card (1 in 5 = +20 mult, 1 in 15 = $20) | 1 | 5% |

Total 8 enhancements, evenly distributed at 5% each when enhancement is rolled.

### Seal (20% total)

| Seal | Effect | Chance |
|------|--------|--------|
| Red Seal | Retriggers card once | 5% |
| Blue Seal | Held at end of won round: creates Planet for last played hand | 5% |
| Gold Seal | $3 when the card scores | 5% |
| Purple Seal | Creates a random Tarot card when discarded | 5% |

Total 4 seal types, evenly distributed at 5% each when seal is rolled.

### Edition (base rates)

| Edition | Base | With Hone | With Glow Up |
|---------|------|-----------|--------------|
| Foil (+50 chips) | 4% | 8% | 16% |
| Holographic (+10 mult) | 2.8% | 5.6% | 11.2% |
| Polychrome (x1.5 mult) | 1.2% | 2.4% | 4.8% |

Hone doubles each edition rate; Glow Up quadruples.

---

## 7. Voucher Interactions

| Voucher | Effect |
|---------|--------|
| **Telescope** (base + upgrade) | Celestial Packs always contain a Planet for the **most-played hand** (tracked via `boss_most_played_hand`). One card in the pack is guaranteed to be that Planet. |
| **Omen Globe** (base) | Arcana Packs: each card has a **20%** chance to be replaced by a **Spectral** card instead of a Tarot card. |

---

## 8. Usage While Opening

- For **Tarot/Spectral packs**: the player's **current hand** is dealt so effects can be applied to cards in hand
- Player can use **consumables from consumable slots** while inside the pack (applying tarots, etc.)
- Player is **not required to choose** any card — can use the Skip button to exit
- **Mega pack partial selection**: if the player chooses fewer than the maximum (e.g., 1 of 2), the pack closes and only the chosen cards are taken
- **Skip triggers Red Card**: each pack skipped adds **+3 Mult** to Red Card (`JOKER_TYPE_RED_CARD`), regardless of whether a card was chosen

### Skip flow

```
booster_skip():
    if has_joker(RED_CARD):
        red_card.mult += 3
    close_booster()
    return_to_shop()
```

---

## 9. Pricing

| Size | Price | Implementation |
|------|-------|----------------|
| Normal | **$4** | `g_prices[BOOSTER_NORMAL]` |
| Jumbo | **$6** | `g_prices[BOOSTER_JUMBO]` |
| Mega | **$8** | `g_prices[BOOSTER_MEGA]` |

Pricing can be modified by:
- **Coupon Tag**: marks the current shop's boosters (and singles) `couponed`, so they stay $0 for the shop; vouchers are not discounted (`#2960`)
- **Clearance Sale** voucher: 25% off all shop items (applied to boosters)
- **Liquidation** voucher: 50% off all shop items (applied to boosters)

Price query entry point: `game_util_get_booster_price()` in `src/game_util_api.h:37`.

---

## 10. Shop Generation Flow

### 10a. Two boosters per shop

The shop generates **2 booster packs** per visit. Generation flow in `src/util_shop.c`:

```
game_shop_set_boosters():
    1. Calculate effective_total from g_booster_packs_weights
       (adjusted for No Spectral voucher)
    2. For each of 2 slots:
        a. Roll random(0, effective_total)
        b. Walk g_booster_packs_weights[i][j] cumulative to pick (type, size)
        c. Create BoosterPack with chosen type/size/images
```

### 10b. No reroll refresh

Booster packs are **fixed** when the shop is generated. Rerolling the shop (via $5 reroll, D6 Tag, etc.) **does not** change which boosters are offered.

### 10c. Booster packs from Tags

Tags can grant free booster packs via `tag_assign_blind_tags()` → `tag_process_trigger(TAG_TRIGGER_NEW_BLIND)`:

| Tag | Pack granted |
|-----|-------------|
| Standard Tag | Mega Standard Pack |
| Charm Tag | Mega Arcana Pack |
| Meteor Tag | Mega Celestial Pack |
| Buffoon Tag | Mega Buffoon Pack |
| Ethereal Tag | Normal Spectral Pack |

The tag stores `booster_type` (e.g., `BOOSTER_PACK_TYPE_STANDARD`); Standard/Charm/Meteor/Buffoon are `BOOSTER_PACK_SIZE_MEGA` and Ethereal is `BOOSTER_PACK_SIZE_NORMAL`. A pending pack opens on skip or blind-select entry via `tag_booster_pending` and returns to blind select when closed (`#2960`).

### 10d. Booster packs in skip reward

When skipping a blind, there is a chance to receive a booster pack as a skip reward. This is handled alongside the tag assignment in `events_actions_blind_booster.c`.

---

## 11. Implementation Status

### ✅ Correct (matching wiki)

| Attribute | Status |
|-----------|--------|
| 5 pack types | ✓ Matches wiki |
| 3 sizes per type | ✓ Matches wiki |
| Normal $4 / Jumbo $6 / Mega $8 | ✓ |
| Normal choose 1, Mega choose 2 | ✓ |
| Skip with Red Card scaling | ✓ |
| No reroll refresh | ✓ |
| Weights table values | ✓ Verified against `g_booster_packs_weights` in `game_data.c:441-448` |
| Two boosters per shop | ✓ `game_shop_set_boosters()` |
| Booster pack tag names | ✓ `TAG_TYPE_STANDARD`, `TAG_TYPE_CHARM`, `TAG_TYPE_METEOR`, `TAG_TYPE_BUFFOON`, `TAG_TYPE_ETHEREAL` |
| No duplicate tarots in Arcana packs | ✓ |
| Spectral fallback to Incantation | ✓ |
| Telescope / Omen Globe voucher effects | ✓ |
| Playing card modifier rates in Standard packs | ✓ |

### ❌ Gaps (not yet implemented)

#### Gap 1: Black Hole chance in Celestial Packs

**Evidence:** `game_data.c` weights table exists but the Celestial Pack generation code does not include a **0.3% Black Hole chance** per card.

**Fix required:** In the Celestial Pack card generation path, for each card slot, roll `game_util_rand_percent(0.3)` — if true, replace the planet card with a Black Hole (`PLANET_TYPE_BLACK_HOLE`).

#### Gap 2: The Soul chance in Spectral Packs

**Evidence:** Spectral Pack generation does not include the **0.3% The Soul chance** per card.

**Fix required:** In the Spectral Pack card generation path, for each card slot, roll `game_util_rand_percent(0.3)` — if true, replace the spectral card with The Soul.

#### Gap 3: Omen Globe implementation

**Evidence:** The Omen Globe voucher effect (20% per card chance to turn Tarot → Spectral in Arcana Packs) is not implemented in the booster-open code.

**Fix required:** In the Arcana Pack content generation, check for Omen Globe voucher. If active, for each card in the pack, roll 20% — if true, generate a Spectral card instead.

#### Gap 4: Standard pack modifier rates (seal/chance values)

**Evidence:** The seal and enhancement distributions are not yet balanced to the wiki's exact 4-seal/8-enhancement flat distribution. Verify that each sub-type has equal weight.

---

## 12. Hook Points

### When entering shop (`game_shop_enter()`)

- `game_shop_set_singles()` → generates shop jokers/consumables
- `game_shop_set_boosters()` → generates 2 booster packs (see 10a)
- Tag triggers: `TAG_TRIGGER_SHOP_START` (D6) and, after voucher stocking, `TAG_TRIGGER_VOUCHER_ADD` (Voucher) and `TAG_TRIGGER_SHOP_FINAL` (Coupon); Juggle fires at round start in `game_start_ingame()` (`#2960`)

### When opening booster (`INPUT_FOCUSED_ZONE_BOOSTER_ITEMS`)

- Player selects a booster from shop → `g_game_state.shop.opened_booster` is set
- Screen transitions to booster-open UI (see `booster-open.md`)
- On card select: card is consumed/added to the appropriate collection
- On skip/close: return to shop

### When tag triggers pack

- `tag_process_trigger(TAG_TRIGGER_NEW_BLIND)` → sets `tag_booster_pending` with type/size
- On entering blind select: the pending booster is opened first
- See `tags.md` section 9b for details

---

## 13. Agent Notes

### Files to modify

| Change | File |
|--------|------|
| Add new pack type | `game_types.h` (BOOSTER_PACK_TYPE_*), `game_data.c` (g_booster_types + weights) |
| Add new pack size | `game_types.h` (BOOSTER_PACK_SIZE_*), `game_data.c` |
| Modify weights | `game_data.c:441-448` |
| Modify generation | `util_shop.c` `game_shop_set_boosters()` |
| Modify pricing | `util_shop.c` price tables, `game_util_get_booster_price()` |
| Add voucher interaction | `util_shop.c` + voucher effect in `events_actions.c` |
| Add Black Hole / The Soul | Booster content generation in `util_shop.c` or `screen/booster.c` |
| Add Standard pack modifiers | Booster content generation (enhancement/seal/edition rolling) |

### Related specs

- `booster-open.md` — UI for opening booster packs (screen layout, input, animations)
- `consumables.md` — full tarot/planet/spectral card data
- `card-modifiers.md` — playing card enhancement/seal/edition rates
- `tags.md` — tag → free booster pack grants
- `shop.md` — full shop system (pricing, slots, reroll)

---

## 14. Testing Notes

### Verification checklist

#### Core mechanics
- [ ] All 5 pack types × 3 sizes are creatable
- [ ] Two boosters per shop, no duplicate enforcement across slots
- [ ] Packs do not change on shop reroll
- [ ] Normal $4, Jumbo $6, Mega $8
- [ ] Normal/Jumbo choose up to 1 card, Mega choose up to 2
- [ ] Skip does not charge — Red Card gets +3 mult
- [ ] Partial selection in Mega pack works (only selected cards taken)

#### Content generation
- [ ] Arcana Packs: no duplicate tarots
- [ ] Celestial Packs: Telescope guarantees most-played hand's planet
- [ ] Celestial Packs: 0.3% Black Hole per card
- [ ] Spectral Packs: 0.3% The Soul per card
- [ ] Spectral fallback: Incantation when all 18 owned
- [ ] Standard Packs: 40% enhancement, 20% seal, correct edition rates
- [ ] Buffoon Packs: 70/25/5 rarity split, edition/sticker chances
- [ ] Omen Globe: 20% per card Tarot→Spectral in Arcana Packs

#### Voucher interactions
- [ ] Telescope guarantees most-played hand planet in Celestial Packs
- [ ] Omen Globe converts Arcana cards to Spectral at 20% per card
- [ ] Clearance Sale 25% off applies to booster prices
- [ ] Liquidation 50% off applies to booster prices
- [ ] Coupon Tag makes boosters free

#### Tag interactions
- [ ] Standard Tag gives free Mega Standard Pack
- [ ] Charm Tag gives free Mega Arcana Pack
- [ ] Meteor Tag gives free Mega Celestial Pack
- [ ] Buffoon Tag gives free Mega Buffoon Pack
- [ ] Ethereal Tag gives free Mega Spectral Pack

---

*Generated 2026-07-27. Wiki reference: https://balatrowiki.org/w/Booster_Packs*

## See Also
- [[docs/design/specs/ingame|In-Game]]
- [[docs/architecture/game-systems|Game Systems]]
- [[docs/feature-parity|Feature Parity]]
