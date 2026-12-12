---
type: doc
status: done
area: project
tags: [shop,pricing]
---

# Shop Pricing — Specification

**Current** — Shop Pricing — Specification.
**Purpose:** Defines pricing formulas, item generation weights, discounts, sell values, reroll mechanics, and special-case overrides for the shop system. Covers the economic model — NOT the UI layout (see `shop.md` for that).

**Source:** `src/game_shop.c`, `src/game_items.c`, `src/game_types.h`, `src/events_actions.c`
**Wiki reference:** https://balatrowiki.org/w/Shop

---

## 1. Item Generation Weights

The shop sells 2 random card slots (3 with Overstock, 4 with Overstock Plus), 2 booster packs, and 1 voucher slot.

### Default weights for random card slots

| Item Type | Weight | Percentage |
|-----------|--------|------------|
| Joker | 20 | 71.4% |
| Tarot | 4 | 14.3% |
| Planet | 4 | 14.3% |

### Special modifications

| Condition | Change |
|-----------|--------|
| Tarot Merchant voucher | Tarot weight → 9.6 |
| Tarot Tycoon voucher | Tarot weight → 32 |
| Planet Merchant voucher | Planet weight → 9.6 |
| Planet Tycoon voucher | Planet weight → 32 |
| Ghost Deck | Add Spectral with weight 2, recalc percentages |
| Magic Trick voucher | Add Playing Card with weight 4 |
| Overstock voucher | 3 card slots |
| Overstock Plus voucher | 4 card slots |

### Joker rarity weights

| Rarity | Weight |
|--------|--------|
| Common | 70% |
| Uncommon | 25% |
| Rare | 5% |

---

## 2. Base Costs

| Item | Base Cost |
|------|-----------|
| Joker (Common) | $1–6 |
| Joker (Uncommon) | $4–8 |
| Joker (Rare) | $7–10 |
| Joker (Legendary) | $20 |
| Playing card | $1 |
| Tarot card | $3 |
| Planet card | $3 |
| Spectral card | $4 |
| Booster Pack (Normal) | $4 |
| Booster Pack (Jumbo) | $6 |
| Booster Pack (Mega) | $8 |
| Voucher | $10 |

---

## 3. Edition Cost Additives

| Edition | Added Cost (Jokers) | Added Cost (Playing Cards) |
|---------|-------------------|---------------------------|
| Foil | +$2 | +$2 |
| Holographic | +$3 | +$3 |
| Polychrome | +$5 | +$5 |
| Negative | +$5 | N/A |

Consumables can only have Negative edition (via Perkeo) — +$5.

---

## 4. Discounts

- **Clearance Sale** voucher: ×0.75 (25% off)
- **Liquidation** voucher: ×0.50 (50% off)
- Banker's rounding: half-down (e.g., 8.5 → 8, 7.5 → 7, 4.0 → 4)
- Discount applies after base cost + edition cost + inflation are summed
- Minimum price after discount: $1

---

## 5. Sell Value

```
sell_value = floor(buy_cost / 2)
```

- Minimum sell value: $1
- **Egg** joker: +$3 per round to sell value
- **Gift Card** joker: +$1 per round per card to sell value
- Extra sell value is added **after** all other calculations
- Extra sell value is **NOT** affected by discount vouchers
- `floor()` rounding: 3.75 → 3, 4.0 → 4

---

## 6. Special Cases

| Case | Effect |
|------|--------|
| **Rental sticker** | Buy cost forced to $1, sell value calculated normally from $1 |
| **Astronomer** joker | Planets and Celestial Packs set to $0 |
| **Coupon Tag** | All items in next shop set to $0 (except Vouchers — they retain normal pricing) |
| **Inflation** challenge | +$1 per purchase, applied before discount calculation |
| **Reroll Surplus** voucher | −$2 per reroll |
| **Reroll Glut** voucher | Additional −$2 per reroll (stacks with Reroll Surplus) |
| **Chaos the Clown** joker | First reroll each shop is free |
| **D6 Tag** | Next shop rerolls start at $0 |

---

## 7. Full Buy Cost Formula

```
base = item_base_cost + edition_cost + inflation_total
discounted = base * discount_multiplier
rounded = round_half_down(discounted)
if rounded < 1: rounded = 1
final = apply_special_cases(rounded)  // Rental → $1, Astronomer → $0, Coupon Tag → $0
```

**Where:**
- `discount_multiplier` = 1.0 (normal), 0.75 (Clearance Sale), 0.50 (Liquidation)
- `inflation_total` = number of prior purchases this shop × 1 (Inflation challenge only)
- `round_half_down()`: 4.0 → 4, 4.25 → 4, 4.5 → 4, 4.75 → 5, 8.5 → 8

---

## 8. Full Sell Value Formula

```
buy = recalculate_full_buy_cost()
base_sell = floor(buy / 2)
if base_sell < 1: base_sell = 1
final = base_sell + egg_bonus + gift_card_bonus
```

**Where:**
- `recalculate_full_buy_cost()` recomputes the final buy cost using the formula in section 7
- `egg_bonus` = `g_game_state.run.rounds * 3` per Egg joker owned
- `gift_card_bonus` = `g_game_state.run.rounds * 1` per Gift Card joker owned per card
- Extra sell value from Egg/Gift Card is additive, not multiplicative
- Extra sell value ignores discount vouchers

---

## 9. Reroll Mechanics

- Unlimited rerolls per shop visit
- Cost starts at $5, increases by $1 each reroll
- Resets to $5 on new shop entry
- Rerolls do **NOT** restock booster packs or voucher
- Only random card slots are rerolled

### Reroll cost modifiers

| Modifier | Effect |
|----------|--------|
| Reroll Surplus voucher | −$2 per reroll |
| Reroll Glut voucher | Additional −$2 per reroll |
| Chaos the Clown joker | First reroll each shop free (cost set to $0) |
| D6 Tag | Reroll base cost starts at $0 for next shop |

**Stacking example** (Reroll Surplus + Reroll Glut):
- Reroll 1: $5 − $2 − $2 = $1 (minimum $0 if Chaos also active)
- Reroll 2: $6 − $2 − $2 = $2
- Reroll N: ($5 + N − 1) − $2 − $2

---

## 10. Key Constants

| Constant | Value | Location |
|----------|-------|----------|
| `SHOP_REROLL_BASE_COST` | 5 | `src/game_shop.c` |
| `SHOP_REROLL_INCREMENT` | 1 | `src/game_shop.c` |
| `SHOP_DEFAULT_SLOTS` | 2 | `src/game_shop.c` |
| `SHOP_BOOSTER_SLOTS` | 2 | `src/game_shop.c` |
| `SHOP_VOUCHER_SLOTS` | 1 | `src/game_shop.c` |
| `SHOP_MAX_ITEMS` | (varies by vouchers) | `src/game_types.h` ShopState |

---

## 11. State Structure

```c
struct ShopState {
    // Items
    struct Item items[SHOP_MAX_ITEMS];     // card slots
    struct Item boosters[SHOP_BOOSTER_SLOTS];
    struct Item voucher_slot;
    int item_count;                        // active card slot count
    int booster_count;

    // Reroll
    int reroll_cost;
    int rerolls;                           // rerolls performed this shop

    // Pricing overrides
    bool coupon_active;                    // Coupon Tag: items free
    bool d6_active;                        // D6 Tag: rerolls start at $0
    bool chaos_free_reroll_used;           // Chaos the Clown: first reroll consumed
    int inflation_count;                   // Inflation challenge: purchases this shop

    // Discount
    float discount_multiplier;             // 1.0, 0.75, or 0.50
};
```

---

## 12. Implementation Notes

### Source files

| File | Role |
|------|------|
| `src/game_shop.c` | Shop state management, buy/sell/reroll handlers, item slot generation |
| `src/game_items.c` | Item creation, pricing, base cost tables, edition cost lookup |
| `src/game_types.h` | `ShopState` struct, `Item` struct, pricing-related enums |
| `src/events_actions.c` | Cashout coroutine, sell value computation during sell events |

### Key functions

| Function | Location | Purpose |
|----------|----------|---------|
| `game_shop_set_singles()` | `game_shop.c` | Generate items for random card slots |
| `game_shop_reroll()` | `game_shop.c` | Reroll card slots, increment reroll cost |
| `game_shop_buy_item()` | `game_shop.c` | Buy handler, applies pricing, increments inflation |
| `game_shop_sell_item()` | `game_shop.c` | Sell handler, computes sell value |
| `game_items_get_base_cost()` | `game_items.c` | Look up base cost for item type/rarity |
| `game_items_get_edition_cost()` | `game_items.c` | Look up edition cost additive |
| `game_items_get_final_price()` | `game_items.c` | Full buy cost formula (section 7) |
| `game_items_get_sell_value()` | `game_items.c` | Sell value formula (section 8) |

### See also

| Document | Content |
|----------|---------|
| `shop.md` | Shop UI layout, element coordinates, focus zones |
| `vouchers.md` | Clearance Sale, Liquidation, Reroll Surplus, Reroll Glut, Overstock, Overstock Plus, Tarot Merchant, Tarot Tycoon, Planet Merchant, Planet Tycoon, Magic Trick |
| `stakes.md` | Rental sticker (buy cost forced to $1) |
| `tags.md` | Coupon Tag, D6 Tag |
| `booster-packs.md` | Booster pack generation and pricing |
| `challenges.md` | Inflation challenge (+$1 per purchase) |
| `joker-grid.md` | Joker inventory, sell interactions |

---

## 13. Testing Notes

### Verification checklist

#### Generation weights
- [ ] Default: ~71% joker, ~14% tarot, ~14% planet (over many samples)
- [ ] Tarot Merchant adjusts tarot weight to 9.6
- [ ] Tarot Tycoon adjusts tarot weight to 32
- [ ] Planet Merchant adjusts planet weight to 9.6
- [ ] Planet Tycoon adjusts planet weight to 32
- [ ] Ghost Deck adds Spectral (weight 2), percentages recalculated
- [ ] Magic Trick adds Playing Card (weight 4)
- [ ] Overstock: 3 card slots
- [ ] Overstock Plus: 4 card slots
- [ ] Joker rarity: ~70% common, ~25% uncommon, ~5% rare

#### Base costs
- [ ] Joker common costs $1–6 randomly
- [ ] Joker uncommon costs $4–8 randomly
- [ ] Joker rare costs $7–10 randomly
- [ ] Joker legendary costs $20
- [ ] Playing card costs $1
- [ ] Tarot/planet cost $3
- [ ] Spectral costs $4
- [ ] Booster packs cost $4 (normal), $6 (jumbo), $8 (mega)
- [ ] Voucher costs $10

#### Edition costs
- [ ] Foil adds $2 (jokers and playing cards)
- [ ] Holographic adds $3
- [ ] Polychrome adds $5
- [ ] Negative adds $5 (jokers only)
- [ ] Perkeo consumables get Negative +$5

#### Discounts
- [ ] Clearance Sale: ×0.75, half-down rounding (8.5 → 8)
- [ ] Liquidation: ×0.50, half-down rounding
- [ ] Minimum price $1 after discount
- [ ] Discount applied after base + edition + inflation sum

#### Sell value
- [ ] `floor(buy_cost / 2)`, minimum $1
- [ ] Egg adds +$3 per round
- [ ] Gift Card adds +$1 per round per card
- [ ] Extra sell value unaffected by discount vouchers
- [ ] Multiple Eggs stack

#### Special cases
- [ ] Rental: buy cost = $1, sell value = $0 (`floor(1/2)`)
- [ ] Astronomer: planets and celestial packs = $0
- [ ] Coupon Tag: items free, vouchers normal price
- [ ] Inflation challenge: +$1 per purchase, before discount

#### Rerolls
- [ ] Starts at $5, +$1 each reroll
- [ ] Resets to $5 on new shop
- [ ] Reroll Surplus: −$2 per reroll
- [ ] Reroll Glut: additional −$2 per reroll
- [ ] Chaos the Clown: first reroll free
- [ ] D6 Tag: next shop rerolls start at $0
- [ ] Rerolls do not restock boosters or voucher
- [ ] Unlimited rerolls per shop

---

*Generated 2026-07-27. Wiki reference: https://balatrowiki.org/w/Shop*

## See Also
- [[docs/design/specs/jokers|Jokers]]
- [[docs/design/specs/consumables|Consumables]]
- [[docs/architecture/game-systems|Game Systems]]
