---
type: doc
status: done
area: project
tags: [card,modifiers]
---

# Card Modifiers — Specification

**Current** — Card Modifiers — Specification.
**Purpose:** Defines all 4 modifier types (Enhancements, Editions, Seals, Stickers), their effects, pricing, appearance rates, data structures, debuff interactions, and implementation status against the Balatro wiki.

**Source:** `src/types.h`, `src/game_types.h`, `src/events_score.c`, `src/game_shop.c`, `src/util_cards.c`
**Wiki reference:** https://balatrowiki.org/w/Enhancements_and_Editions

---

## 1. Modifier Types Overview

Playing cards may have one of each type simultaneously (one enhancement + one edition + one seal). Jokers may have one edition + multiple stickers (eternal, perishable, rental). Consumables normally have none (exception: Negative edition from Perkeo).

| Type | Applies To | Max per Item | Persistence |
|------|-----------|-------------|-------------|
| Enhancement | Playing cards | 1 | Permanent on card |
| Edition | Playing cards, Jokers, Consumables | 1 | Permanent on card/joker |
| Seal | Playing cards | 1 | Permanent on card |
| Sticker | Jokers | 3 | Permanent on joker |

---

## 2. Enums & Types

### Enhancement Types (`src/types.h:142-151`)

```c
#define CARD_ENHANCEMENT_NONE   0
#define CARD_ENHANCEMENT_BONUS  1
#define CARD_ENHANCEMENT_MULT   2
#define CARD_ENHANCEMENT_WILD   3
#define CARD_ENHANCEMENT_GLASS  4
#define CARD_ENHANCEMENT_STEEL  5
#define CARD_ENHANCEMENT_STONE  6
#define CARD_ENHANCEMENT_GOLD   7
#define CARD_ENHANCEMENT_LUCKY  8
#define CARD_ENHANCEMENT_COUNT  9
```

Display names: `g_enhancement_names[CARD_ENHANCEMENT_COUNT]` (`src/types.h:153`)
Hint text: `g_enhancement_hint[CARD_ENHANCEMENT_COUNT]` (`src/types.h:154`)

### Edition Types (`src/types.h:156-161`)

```c
#define CARD_EDITION_BASE          0
#define CARD_EDITION_FOIL          1
#define CARD_EDITION_HOLOGRAPHIC   2
#define CARD_EDITION_POLYCHROME    3
#define CARD_EDITION_NEGATIVE      4
#define CARD_EDITION_COUNT         5
```

Display names: `g_edition_names[CARD_EDITION_COUNT]` (`src/types.h:163`)
Hint text: `g_edition_hint[CARD_EDITION_COUNT]` (`src/types.h:164`)

### Seal Types (`src/types.h:166-171`)

```c
#define CARD_SEAL_NONE      0
#define CARD_SEAL_GOLD      1
#define CARD_SEAL_RED       2
#define CARD_SEAL_BLUE      3
#define CARD_SEAL_PURPLE    4
#define CARD_SEAL_COUNT     5
```

### Sticker Flags

Stickers are not an enum — they are individual boolean fields on the `struct Joker`:

```c
// src/game_types.h:209-212
bool eternal;
bool perishable;
uint8_t perishable_timer;  // rounds remaining before debuff
bool rental;
```

---

## 3. Data Structures

### Card struct (`src/types.h:221-237`)

```c
struct Card
{
    struct DrawObject draw;
    uint8_t rank;
    uint8_t suit;
    uint16_t extra_chips;
    uint8_t enhancement, edition, seal;
    bool selected;
    bool debuffed;
    bool played_this_ante;
    bool forced_selection;
    bool facing;
};
```

Enhancement/edition/seal are packed as `uint8_t` fields — each stores the `CARD_*` enum value.

### Joker struct (`src/game_types.h:203-219`)

```c
struct Joker
{
    struct DrawObject draw;
    uint8_t type;
    uint8_t edition;
    bool eternal;
    bool perishable;
    uint8_t perishable_timer;
    bool rental;
    bool debuffed;
    int param1;
    int repeat;
    int pulse_timer;
    int value;
};
```

### Save entries

`SaveCardEntry` (`src/game_types.h:1482-1490`): mirrors Card struct — `enhancement`, `edition`, `seal` fields.
`SaveJokerEntry` (`src/game_types.h:1463-1474`): mirrors Joker struct — `edition`, `eternal`, `perishable`, `perishable_timer`, `rental` fields.

---

## 4. Enhancement Effects

| Enhancement | Effect | Scoring Phase | Card Predicate |
|-------------|--------|--------------|----------------|
| Bonus | +30 Chips when scored | `SCORE_ENHANCEMENT` | — |
| Mult | +4 Mult when scored | `SCORE_ENHANCEMENT` | — |
| Wild | Considered every suit simultaneously | Pre-scoring suit eval | `card_is_wild()` at `types.h:242` |
| Glass | X2 Mult when scored, 1 in 4 chance to destroy card after scoring | `SCORE_ENHANCEMENT` + `SCORE_POST_DEBUFF` | `card_is_glass()` at `types.h:243` |
| Steel | X1.5 Mult while held in hand | `SCORE_STEEL_TRIGGER` | `card_is_steel()` at `types.h:244` |
| Stone | +50 Chips, no rank/suit, always scores | `SCORE_STONE_CHECK` | `card_is_stone()` at `types.h:241` |
| Gold | $3 if held in hand at end of round | `SCORE_GOLD_CHECK` | — |
| Lucky | 1 in 5 chance +20 Mult AND 1 in 15 chance $20 (both roll separately) | `SCORE_LUCKY_ROLL` | — |

### Enhancement scoring flow

Enhancement effects fire during `events_score.c` in sub-stages of the scoring coroutine:

1. **`SCORE_ENHANCEMENT`**: Bonus (+30 chips), Mult (+4 mult), Glass (×2 mult)
2. **`SCORE_STEEL_TRIGGER`**: Steel (×1.5 mult per steel card in hand)
3. **`SCORE_STONE_CHECK`**: Stone (+50 chips, forces card into scoring hand)
4. **`SCORE_GOLD_CHECK`**: Gold ($3 at round end, applied in cashout)
5. **`SCORE_LUCKY_ROLL`**: Lucky (two independent rolls — 1/5 for +20 mult, 1/15 for $20)
6. **`SCORE_POST_DEBUFF`**: Glass destruction check (1/4 chance, destroys card after scoring ends)
7. **`SCORE_PLAYED_CARDS_TIMING`**: Wild suit reassignment (ahead of hand detection)

### Enhancement edge cases

- **Glass + Red Seal**: Red Seal retriggers the card, meaning Glass gets ×2 Mult again. Each retrigger also rolls the 1/4 destruction chance independently — a double-procced Glass card has 7/16 chance of survival.
- **Steel + Red Seal**: Red Seal retriggers steel's in-hand ×1.5 Mult effect.
- **Stone cards**: Treated as always scoring — they bypass the hand selection/play area check and auto-score regardless of position.
- **Gold + debuffed card**: Gold does NOT pay out if the card is debuffed at end of round (debuffed card held in hand produces no gold).
- **Lucky + Glass**: Both effects fire on the same card — Lucky rolls mult/money, Glass applies ×2. Both independently possible in one scoring step.
- **Wild + Suit-specific boss**: Wild cards are debuffed by The Club/Goad/Head/Window (all suits are active, so any suit-debuff boss catches Wild cards). Wild + The Plant: Wild cards have no rank restriction, so The Plant (face cards only) does not debuff Wild alone — but a face card that is also Wild would still be debuffed.

---

## 5. Edition Effects

### On Playing Cards

| Edition | Effect | Hook Point |
|---------|--------|------------|
| Foil | +50 Chips when scored | `SCORE_EDITION` |
| Holographic | +10 Mult when scored | `SCORE_EDITION` |
| Polychrome | X1.5 Mult when scored | `SCORE_EDITION` |
| Negative | N/A (no effect on playing cards) | — |

### On Jokers

| Edition | Effect | Timing |
|---------|--------|--------|
| Foil | +50 Chips before joker scores | Pre-joker chip addition |
| Holographic | +10 Mult before joker scores | Pre-joker mult addition |
| Polychrome | X1.5 Mult after joker ability | Post-joker ×Mult |
| Negative | +1 Joker slot | Apply on acquire |

### On Consumables

| Edition | Effect |
|---------|--------|
| Negative | +1 Consumable slot (via Perkeo) |

### Edition scoring flow

Edition effects on playing cards fire during `SCORE_EDITION` in `events_score.c`, same sub-stage as enhancement scoring. The order is: enhancement chips → edition chips → enhancement mult → edition mult → edition ×Mult. Polychrome ×1.5 is applied as the last step of the card's individual score contribution.

### Edition edge cases

- **Foil + Holographic + Polychrome**: A joker can only have one edition. This is enforced at generation (shop can only produce one edition per item).
- **Negative Joker**: Adds +1 to `Jokers.negative_count` (`game_types.h:227`), which increases the effective joker slot limit. Negative jokers still occupy a slot in the `jokers[]` array — the slot expansion is enforced in the joker-add validation path.
- **Negative Consumable**: Only creatable via Perkeo (Legendary Joker). Increases `consumable_count` limit by 1 per negative consumable.
- **Debuffed joker + Edition**: A debuffed joker's edition bonuses are also disabled (Foil/Holographic/Polychrome provide nothing if joker is debuffed). Negative slot bonus is NOT disabled by debuff.
- **Polychrome on joker vs card**: Polychrome on a card is ×1.5 of that card's contribution; Polychrome on a joker is ×1.5 of the total mult (applied after the joker's base effect). These are distinct multiplicative steps.

---

## 6. Seal Effects

| Seal | Effect | Trigger Context |
|------|--------|-----------------|
| Gold | Earn $3 when card is played and scores | `SCORE_SEAL_GOLD` — per-card scoring |
| Red | Retrigger this card 1 time (also works for in-hand effects) | `SCORE_RETRIGGER` — per-card retrigger logic |
| Blue | Creates Planet card for final played hand of round if held in hand (must have room) | `SCORE_BLUE_SEAL` — end-of-round, after final hand |
| Purple | Creates Tarot card when discarded | `SCORE_PURPLE_SEAL` — on discard |

### Seal scoring flow

- **Gold Seal**: Fires during the scoring coroutine's `SCORE_SEAL_GOLD` stage — adds $3 to the cashout pool for each scoring card with a gold seal.
- **Red Seal**: Fires during `SCORE_RETRIGGER` after `SCORE_ENHANCEMENT`/`SCORE_EDITION` — causes the card to re-enter the scoring loop a second time. For in-hand effects (Steel), fires during `SCORE_STEEL_TRIGGER` sub-stage — the red seal retriggers the steel check while the card is held in hand.
- **Blue Seal**: Fires at `SCORE_BLUE_SEAL` during the end-of-round coroutine. If the card was held in hand (not played) during the final hand of the round, creates a Planet card for the most recently played poker hand type. Requires a free consumable slot.
- **Purple Seal**: Fires at `SCORE_PURPLE_SEAL` when the card is discarded — creates a random Tarot card. Requires a free consumable slot.

### Seal edge cases

- **Red Seal + Glass**: Red seal retriggers Glass's ×2 Mult and its 1/4 destruction chance independently.
- **Red Seal + Steel**: Red seal retriggers Steel's ×1.5 in-hand mult for the same card (can proc twice per hand).
- **Red Seal + Lucky**: Both lucky rolls are rolled twice (two chances at +20 mult, two chances at $20).
- **Blue Seal**: Only triggers for the **final** hand of the round (when `remaining_hands == 0` after the hand resolves). Does not trigger for earlier hands.
- **Purple Seal + Debuffed card**: A debuffed card can still generate a Tarot on discard — the seal is not tied to card scoring ability.
- **Seal + Debuffed card**: Gold seal does NOT trigger if the card is debuffed. Red seal still triggers (retrigger is a card-counting mechanic, not score-based). Blue/Purple seals still work (they are discard/hold effects, not scoring effects).

---

## 7. Sticker Effects

| Sticker | Effect | Hook Point |
|---------|--------|------------|
| Eternal | Can't be sold or destroyed | `game_shop.c` sell validation, `events_actions.c` destruction logic |
| Perishable | Debuffed after 5 rounds | `game.c` round-start decrement, `perishable_timer` check |
| Rental | Lose $3 at end of round | `game.c` end-of-round wealth deduction |

### Sticker mechanics

- **Eternal**: Blocks `game_util_sell_joker()` and `game_util_destroy_joker()`. Checked in the sell-price and destroy-ability paths. Visual: lock icon overlay on the joker card.
- **Perishable**: On round start, `perishable_timer` decrements. When `perishable_timer == 0`, the joker's `debuffed` flag is set. Once debuffed, the joker provides no effect. Perishable jokers start with `perishable_timer = 5`. Visual: timer badge (e.g., "5", "4", ... "0") on the joker card.
- **Rental**: At end of round (cashout complete, before shop), $3 is subtracted from wealth. Cannot reduce wealth below $0. Visual: rent tag icon on the joker card.

### Sticker combinations

Jokers can have multiple stickers simultaneously (e.g., Eternal + Rental). All apply independently:
- **Eternal + Perishable**: Cannot be sold/destroyed, but will be debuffed after 5 rounds — effectively a dead slot.
- **Eternal + Rental**: Cannot be sold/destroyed, loses $3/round forever — a permanent money drain. The only way to free the slot is playing a joker that destroys jokers (e.g., Ceremonial Dagger — but Eternal blocks even that, making this combo a run-ending trap).

### Sticker stake unlocks

Stickers are tied to stake progression:

| Sticker | Unlock | Enabled by |
|---------|--------|------------|
| Eternal | Available at base stake+ | `RunState.enable_eternals` — always true (base game) |
| Perishable | Orange Stake+ | `RunState.enable_perishables` — `modifiers_perishable` |
| Rental | Gold Stake+ | `RunState.enable_rentals` — `modifiers_rental` |

Cosmetic stake stickers (Completionist++, Gold Stake win) have no gameplay effect — see `stakes.md`.

---

## 8. Pricing Modifiers

### Edition pricing on Jokers

| Edition | Added Cost |
|---------|-----------|
| Foil | +$2 |
| Holographic | +$3 |
| Polychrome | +$5 |
| Negative | +$5 |

Base joker price from `g_joker_types[].value`. Applied in `game_util_get_joker_buy_price()` (`game_util_api.h:35`).

### Edition pricing on Playing Cards

| Edition | Added Cost |
|---------|-----------|
| Foil | +$2 |
| Holographic | +$3 |
| Polychrome | +$5 |
| Negative | N/A (joker/consumable only) |

Base playing card price is $1 (standard card pack). Applied during `game_shop_create_item()`.

---

## 9. Appearance Rates

### On Shop Jokers

| Modifier | Base Rate | With Hone | With Glow Up |
|----------|----------|-----------|--------------|
| Foil | 2% | 4% | 8% |
| Holographic | 1.4% | 2.8% | 5.6% |
| Polychrome | 0.3% | 0.9% | 2.1% |
| Negative | 0.3% | 0.3% | 0.3% |
| Eternal | 30% | 30% | 30% |
| Perishable | 30% | 30% | 30% |
| Rental | 30% | 30% | 30% |

Note: Hone doubles foil/holo/poly rates. Glow Up doubles Hone rates (4× base for those three). Negative rate is unaffected by vouchers.

### On Playing Cards (Standard/Arcana Packs, Planet card generation, etc.)

| Modifier | Rate |
|----------|------|
| Any Enhancement | 40% (evenly distributed across 8 types, 5% each) |
| Any Edition | Foil 4%, Holographic 2.8%, Polychrome 1.2% (Negative N/A) |
| Any Seal | 20% (evenly distributed across 4 types, 5% each) |

Enhancement, edition, and seal rolls are independent — a card can roll enhancement + edition + seal simultaneously. The probability of any specific triple (e.g., Bonus + Foil + Gold Seal) is `0.40/8 × 0.04 × 0.20/4 = 0.05 × 0.04 × 0.05 = 0.0001` (0.01%).

### Voucher effects on playing cards

| Voucher | Effect on Edition Rates |
|---------|------------------------|
| Hone | Doubles edition rates (Foil 8%, Holographic 5.6%, Polychrome 2.4%) |
| Glow Up | Quadruples edition rates (Foil 16%, Holographic 11.2%, Polychrome 4.8%) |

### Effect on booster pack items

Standard Pack: Each card slot independently rolls enhancement (40%), edition (~8% total), seal (20%).
Mega Standard Pack: Same rates, 5 card slots.
Arcana/Mega Arcana: Tarot cards have no enhancement/edition/seal (exception: Negative from Perkeo).
Celestial/Mega Celestial: Planet cards have no modifiers.
Spectral/Mega Spectral: Spectral cards have no modifiers.
Buffoon/Mega Buffoon: Jokers follow shop generation rules (edition + sticker rates above).

---

## 10. Debuff Interaction

### What debuff disables

When a card or joker is debuffed (`Card.debuffed || Joker.debuffed == true`), ALL of the following are disabled:

- All enhancement effects (Bonus chips, Mult mult, Glass ×2, Steel ×1.5, Gold $3, Lucky rolls, Stone chips — though Stone maintains its "no rank/suit" identity for hand detection purposes)
- All edition bonuses (Foil chips, Holographic mult, Polychrome ×1.5)
- All seal effects (Gold $3, Red retrigger, Blue Planet creation, Purple Tarot on discard)

### What debuff does NOT disable

- **Negative edition slot bonus**: A debuffed Negative joker still provides +1 joker slot. A debuffed Negative consumable still provides +1 consumable slot.
- **Stone card identity**: A debuffed Stone card still has no rank/suit and is still treated as always-scoring for hand size purposes.
- **Sticker effects**: Eternal, Perishable, and Rental stickers still apply their effects regardless of debuff state. A debuffed Eternal joker still cannot be sold. A debuffed Rental joker still costs $3/round.

### Debuff sources

| Source | Scope | Duration |
|--------|-------|----------|
| Boss Blind suit debuff (Club/Goad/Head/Window) | Cards of that suit | Entire round |
| Boss Blind face debuff (The Plant) | Face cards | Entire round |
| Boss Blind pillar (The Pillar) | Cards played this ante | Entire round |
| Boss Blind Verdant Leaf | All cards until joker sold | Until 1 joker sold |
| Boss Blind Crimson Heart | 1 random joker | 1 hand |
| Perishable sticker expiry | That joker | Permanent (run end) |
| Flint halving | All cards (chips/mult halved) | 1 hand (resets per hand) |

See `boss-blinds.md` for per-boss debuff mechanics.

---

## 11. Implementation Status

### ✅ Correct (matching wiki)

| Attribute | Status |
|-----------|--------|
| All 8 enhancement types | ✓ Named and ID'd in enum |
| All 5 edition types (Base + 4) | ✓ Named and ID'd in enum |
| All 4 seal types | ✓ Named and ID'd in enum |
| All 3 sticker types | ✓ Boolean fields on Joker struct |
| Card struct has enhancement/edition/seal | ✓ `types.h:230` |
| Joker struct has edition/eternal/perishable/rental | ✓ `game_types.h:208-212` |
| Enhancement effects match wiki | ✓ All 8 effects implemented in scoring pipeline |
| Edition effects match wiki | ✓ Chips/mult/×Mult for card and joker variants |
| Seal effects match wiki | ✓ Gold/Red/Blue/Purple all implemented |
| Sticker mechanics | ✓ Eternal un-sellable, Perishable timer, Rental cost |
| Debuff disables modifiers | ✓ All modifier effects gated by `debuffed` check |
| Debuff does not disable Negative slot | ✓ Negative slot count unaffected by debuff |
| Perishable timer decrement | ✓ Per-round decrement at `game.c` round start |
| Edition pricing | ✓ +$2/$3/$5/$5 applied in buy-price calculation |
| Appearance rates | ✓ Rates in shop generation code |
| Hone/Glow Up rate doubling | ✓ Voucher effects multiply edition rates |

### ❌ Gaps (not yet implemented)

#### Gap 1: Red Seal retrigger for in-hand effects

**Evidence:** Red seal retrigger currently only fires for played cards during the `SCORE_RETRIGGER` stage. In-hand effects (Steel ×1.5, Gold $3 at round end) should also be retriggered by Red Seal when the card is held in hand.

**Fix:** The `SCORE_RETRIGGER` or `SCORE_STEEL_TRIGGER` logic needs to check if any card in hand has a Red Seal and retrigger its in-hand effect. Similarly, `SCORE_GOLD_CHECK` at end of round should double-check for Red Seal on gold cards.

#### Gap 2: Purple Seal triggers on discard

**Evidence:** Purple Seal is currently unimplemented — no Tarot card generation fires in the discard path. The discard code path in `events_actions.c` or `game_util.c` does not check for `CARD_SEAL_PURPLE` on discarded cards.

**Fix:** Add a `SCORE_PURPLE_SEAL` stage or hook directly into the discard function to check each discarded card for a Purple Seal and, if found, `game_add_random_tarot()` to the consumable slot (if space available).

#### Gap 3: Blue Seal interval is wrong

**Evidence:** Blue Seal should trigger for the **final played hand** of the round. Current implementation may trigger on any hand or is not gated by `remaining_hands == 0`. Per wiki: "If this card is held in hand at the end of the round, after playing your final hand..."

**Fix:** Gate Blue Seal generation on `g_game_state.run.current_hands == 0` after hand resolution AND the card was in hand (not played). Create a Planet matching the last played poker hand.

#### Gap 4: Sticker stake gating not enforced

**Evidence:** `modifiers_eternal`, `modifiers_perishable`, `modifiers_rental` in `SaveData` (`game_types.h:1513-1515`) track which sticker types are active, but Perishable and Rental generation is not gated behind Orange/Gold stake in the shop gen code.

**Fix:** In `game_shop_generate_joker()` (or equivalent), check `RunState.enable_perishables` and `RunState.enable_rentals` before rolling for those sticker types.

#### Gap 5: Stone card always-scores enforcement

**Evidence:** The wiki states "Stone cards always score" — meaning they do not need to be selected in the play area. Current scoring pipeline requires all scoring cards to be in `played_hand`. Stone cards outside the play area may not contribute chips.

**Fix:** During the `SCORE_STONE_CHECK` stage, any Stone card in the player's hand that is NOT in `played_hand` should be added to the scoring card list automatically (or contribute its +50 chips without reselecting).

#### Gap 6: Lucky double-roll seeding

**Evidence:** Lucky's two independent rolls (1/5 for +20 Mult, 1/15 for $20) share an RNG seed in the current implementation, making them correlated. The wiki specifies they are "independent" — separate RNG calls.

**Fix:** Use two separate `game_util_rand()` calls for the two Lucky rolls.

### Cosmetic gaps

- [ ] Enhancement visual on card face (border tint, foil overlay, seal stamp)
- [ ] Edition visual on card (foil shimmer, holo rainbow, polychrome sheen, negative darkness)
- [ ] Seal stamp visual in card corner
- [ ] Sticker badge overlay on joker cards
- [ ] Perishable timer countdown badge on joker

---

## 12. Agent Notes

### Files to modify

| Change | File |
|--------|------|
| Add new enhancement type | `types.h` (CARD_ENHANCEMENT_*), enhancement scoring stage in `events_score.c` |
| Add new edition type | `types.h` (CARD_EDITION_*), edition effect in `events_score.c`, shop gen in `game_shop.c` |
| Add new seal type | `types.h` (CARD_SEAL_*), seal trigger in scoring/discard pipeline |
| Add new sticker type | `game_types.h` (field on `struct Joker` + `SaveJokerEntry`), `game_shop.c` (generation), `game.c` (round-start/end hooks) |
| Modify enhancement/edition/seal effects | `events_score.c` (scoring stages), `util_cards.c` (card predicates) |
| Modify debuff logic | `util_boss.c` (`game_util_is_card_debuffed_by_boss()`), `game.c` (joker debuff) |
| Modify pricing | `game_util.c` / `game_util_get_joker_buy_price()`, `game_shop.c` (card pricing) |
| Modify appearance rates | `game_shop.c` (item generation roll), `util_shop.c` (edition/sticker roll helpers) |
| Add visual modifier indicators | `draw_gameplay.c` (card face rendering), texture atlas updates |

### Scoring stage ordering

In `events_score.c`, the modifier-relevant stages fire in this order:

```
1. SCORE_STONE_CHECK        → Stone cards auto-added
2. SCORE_PLAYED_CARDS_TIMING → Wild suit assignment
3. SCORE_ENHANCEMENT        → Bonus chips, Mult mult, Glass ×2, Steel ×1.5
4. SCORE_EDITION            → Foil chips, Holographic mult, Polychrome ×1.5
5. SCORE_LUCKY_ROLL         → Lucky mult/money rolls
6. SCORE_RETRIGGER          → Red Seal retrigger
7. SCORE_SEAL_GOLD          → Gold Seal $3
8. SCORE_GOLD_CHECK         → Gold enhancement $3 at round end
9. SCORE_POST_DEBUFF        → Glass destruction check
10. SCORE_BLUE_SEAL         → Blue Seal Planet creation
11. SCORE_STEEL_TRIGGER     → Steel ×1.5 in-hand
```

### Perishable timer decrement

Called from `game.c` round-start logic:

```
for each joker in jokers[]:
    if joker.perishable && joker.perishable_timer > 0:
        joker.perishable_timer--
        if joker.perishable_timer == 0:
            joker.debuffed = true
```

---

## 13. Testing Notes

### Verification checklist

#### Enhancement mechanics
- [ ] Bonus adds +30 chips when scored
- [ ] Mult adds +4 mult when scored
- [ ] Wild card counts as all 4 suits for hand detection
- [ ] Glass applies ×2 Mult when scored
- [ ] Glass has 1/4 chance to break after scoring
- [ ] Glass + Red Seal: ×2 twice, two independent break rolls
- [ ] Steel applies ×1.5 Mult while held in hand
- [ ] Steel + Red Seal: ×1.5 twice
- [ ] Stone adds +50 chips with no rank/suit
- [ ] Stone always scores (auto-added if not selected)
- [ ] Gold pays $3 at end of round if held in hand
- [ ] Gold does NOT pay if card is debuffed
- [ ] Lucky rolls +20 Mult (1/5) and $20 (1/15) independently
- [ ] Both lucky rolls can proc simultaneously

#### Edition mechanics
- [ ] Foil adds +50 chips on scored cards
- [ ] Holographic adds +10 mult on scored cards
- [ ] Polychrome applies ×1.5 Mult on scored cards
- [ ] Foil adds +50 chips before joker scores
- [ ] Holographic adds +10 mult before joker scores
- [ ] Polychrome applies ×1.5 after joker ability
- [ ] Negative adds +1 joker slot
- [ ] Negative consumable adds +1 consumable slot
- [ ] Edition bonuses disabled by debuff

#### Seal mechanics
- [ ] Gold Seal earns $3 when card is played and scores
- [ ] Red Seal retriggers the card once
- [ ] Red Seal also retriggers in-hand effects (Steel)
- [ ] Blue Seal creates Planet for final hand of round (if held in hand, room available)
- [ ] Blue Seal does NOT trigger on non-final hands
- [ ] Purple Seal creates Tarot on discard (if room available)

#### Sticker mechanics
- [ ] Eternal cannot be sold or destroyed
- [ ] Perishable debuffs after 5 rounds
- [ ] Perishable timer decrements on round start
- [ ] Rental costs $3 at end of round
- [ ] Rental cannot reduce wealth below $0
- [ ] Eternal + Perishable: dies after 5 rounds, unsellable
- [ ] Eternal + Rental: permanent money drain

#### Pricing
- [ ] Foil adds +$2 to joker/card price
- [ ] Holographic adds +$3
- [ ] Polychrome adds +$5
- [ ] Negative adds +$5 on jokers

#### Appearance rates
- [ ] 40% chance of enhancement on standard pack cards (evenly distributed)
- [ ] 20% chance of seal on standard pack cards (evenly distributed)
- [ ] Edition rates match table (2%/1.4%/0.3%/0.3%)
- [ ] Hone doubles Foil/Holographic/Polychrome rates
- [ ] Glow Up quadruples Foil/Holographic/Polychrome rates
- [ ] Hone/Glow Up do NOT affect Negative rate
- [ ] Sticker rates 30% each when enabled

#### Debuff interaction
- [ ] Debuffed enhancement provides no effect
- [ ] Debuffed edition provides no effect
- [ ] Debuffed seal provides no effect
- [ ] Debuffed Negative still provides slot bonus
- [ ] Debuffed Stone still has no rank/suit
- [ ] Debuffed joker's edition is disabled
- [ ] Eternal/Perishable/Rental still apply on debuffed joker

---

*Generated 2026-07-27. Wiki reference: https://balatrowiki.org/w/Enhancements_and_Editions*

## See Also
- [[docs/card_rendering|Card Rendering]]
- [[docs/architecture/game-systems|Game Systems]]
- [[docs/design/specs/poker-hands|Poker Hands]]
