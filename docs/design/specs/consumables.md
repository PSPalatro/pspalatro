---
type: doc
status: done
area: project
tags: [consumables]
---

# Consumables — Specification

**Current** — Consumables — Specification.
**Purpose:** Defines all 52 consumable cards (22 Tarot, 12 Planet, 18 Spectral), their effects, generation rules, slot management, voucher/joker interactions, and implementation status against the Balatro wiki.

**Source:** `src/game_types.h` (TarotType, PlanetType, SpectralType enums, Consumables struct), `src/game_shop.c` (shop generation and booster pack contents), `src/events_actions_tarot.c`, `src/events_actions_spectral.c`, `src/events_actions.c` (planet effects)
**Wiki reference:** https://balatrowiki.org/w/Consumables

---

## 1. Consumable Basics

- **3 categories:** Tarot (22), Planet (12), Spectral (18) = **52 total** consumables
- All held in a shared **consumable slot pool** (`struct Consumables` at `game_types.h:763-772`)
- **Normal max slots:** 2 (increased to 3 by Crystal Ball voucher)
- Consumables are **used immediately**, consumed on use
- Consumables can be **purchased from shop**, found in **booster packs**, or **created by jokers/effects**
- **No duplicates** in shop or booster packs without Showman joker
- **Fallback generation** when all cards of a type are blocked: Tarot→Strength, Planet→Pluto, Spectral→Incantation

### Enum reference (`src/game_types.h:749-758`)

```c
enum ItemType {
    ITEM_TYPE_JOKER,
    ITEM_TYPE_CARD,
    ITEM_TYPE_TAROT,
    ITEM_TYPE_PLANET,
    ITEM_TYPE_SPECTRAL,
    ITEM_TYPE_VOUCHER,
    ITEM_TYPE_BOOSTER,
    ITEM_TYPE_COUNT
};
```

### Consumables struct (`src/game_types.h:761-772`)

```c
#define MAX_CONSUMABLES 100

struct Consumables {
    struct ConsumableItem {
        enum ItemType type;
        struct Planet planet;
        struct Tarot tarot;
        struct Spectral spectral;
    } items[MAX_CONSUMABLES];
    int item_count;
};
```

---

## 2. Tarot Cards (22)

**22 tarot cards.** All cost **$3** in shop. All available from start.

### TarotType enum (`src/game_types.h:273-296`)

```c
#define TAROT_TYPE_FOOL             0
#define TAROT_TYPE_MAGICIAN         1
#define TAROT_TYPE_PRIESTESS        2
#define TAROT_TYPE_EMPRESS          3
#define TAROT_TYPE_EMPEROR          4
#define TAROT_TYPE_HIEROPHANT       5
#define TAROT_TYPE_LOVERS           6
#define TAROT_TYPE_CHARIOT          7
#define TAROT_TYPE_JUSTICE          8
#define TAROT_TYPE_HERMIT           9
#define TAROT_TYPE_WHEEL_FORTUNE    10
#define TAROT_TYPE_STRENGTH         11
#define TAROT_TYPE_HANGED_MAN       12
#define TAROT_TYPE_DEATH            13
#define TAROT_TYPE_TEMPERANCE       14
#define TAROT_TYPE_DEVIL            15
#define TAROT_TYPE_TOWER            16
#define TAROT_TYPE_STAR             17
#define TAROT_TYPE_MOON             18
#define TAROT_TYPE_SUN              19
#define TAROT_TYPE_JUDGEMENT        20
#define TAROT_TYPE_WORLD            21

#define TAROT_TYPE_COUNT            22
```

### TarotType struct (`src/game_types.h:300-309`)

```c
struct TarotType {
    const char *name;
    const char *text;
    const char *hint_lines[HINT_TAROT_TYPE_LENGTH];
};

extern struct TarotType g_tarot_types[TAROT_TYPE_COUNT];
```

### Full table

| # | Name | Effect |
|---|------|--------|
| 0 | The Fool | Creates the last Tarot or Planet card used this run (Fool itself excluded) |
| 1 | The Magician | Enhances 2 selected cards to Lucky Cards |
| 2 | The High Priestess | Creates up to 2 random Planet cards (Must have room) |
| 3 | The Empress | Enhances 2 selected cards to Mult Cards |
| 4 | The Emperor | Creates up to 2 random Tarot cards (Must have room) |
| 5 | The Hierophant | Enhances 2 selected cards to Bonus Cards |
| 6 | The Lovers | Enhances 1 selected card into a Wild Card |
| 7 | The Chariot | Enhances 1 selected card into a Steel Card |
| 8 | Justice | Enhances 1 selected card into a Glass Card |
| 9 | The Hermit | Doubles money (Max of $20) |
| 10 | The Wheel of Fortune | 1 in 4 chance to add Foil/Holographic/Polychrome to a random Joker |
| 11 | Strength | Increases rank of up to 2 selected cards by 1 |
| 12 | The Hanged Man | Destroys up to 2 selected cards |
| 13 | Death | Select 2 cards, converts left card into right card |
| 14 | Temperance | Gives total sell value of all current Jokers (Max of $50) |
| 15 | The Devil | Enhances 1 selected card into a Gold Card |
| 16 | The Tower | Enhances 1 selected card into a Stone Card |
| 17 | The Star | Converts up to 3 selected cards to Diamonds |
| 18 | The Moon | Converts up to 3 selected cards to Clubs |
| 19 | The Sun | Converts up to 3 selected cards to Hearts |
| 20 | Judgement | Creates a random Joker card (Must have room) |
| 21 | The World | Converts up to 3 selected cards to Spades |

### Joker & Voucher interactions

| Item | Interaction |
|------|-------------|
| **Cartomancer** | Unlocked when all 22 Tarots discovered. Creates a random Tarot at end of round. |
| **Fortune Teller** | Gains +1 Mult per Tarot card used this run (cumulative, scales indefinitely) |
| **Tarot Merchant** voucher | Tarot cards appear **2× more** in shop |
| **Tarot Tycoon** voucher | Tarot cards appear **4× more** in shop |

---

## 3. Planet Cards (12)

**12 planet cards.** Every Planet gives **+X Mult and +Y Chips per level** (cumulative) for the associated poker hand. All cost **$3** in shop. First 9 planets always available — 3 secret planets gated behind playing the hand in any run.

### PlanetType enum (`src/game_types.h:234-247`)

```c
#define PLANET_TYPE_PLUTO       0
#define PLANET_TYPE_MERCURY     1
#define PLANET_TYPE_URANUS      2
#define PLANET_TYPE_VENUS       3
#define PLANET_TYPE_SATURN      4
#define PLANET_TYPE_JUPITER     5
#define PLANET_TYPE_EARTH       6
#define PLANET_TYPE_MARS        7
#define PLANET_TYPE_NEPTUNE     8
#define PLANET_TYPE_PLANET_X    9   // Secret — Five of a Kind
#define PLANET_TYPE_CERES       10  // Secret — Flush House
#define PLANET_TYPE_ERIS        11  // Secret — Flush Five

#define PLANET_TYPE_COUNT       12
```

### PlanetType struct (`src/game_types.h:251-260`)

```c
struct PlanetType {
    const char *name;
    const char *text;
    const char *hint_lines[HINT_PLANET_TYPE_LENGTH];
};

extern struct PlanetType g_planet_types[PLANET_TYPE_COUNT];
```

### Full table

| # | Name | Hand | Bonus per Level |
|---|------|------|-----------------|
| 0 | Pluto | High Card | +1 Mult, +10 Chips |
| 1 | Mercury | Pair | +1 Mult, +15 Chips |
| 2 | Uranus | Two Pair | +1 Mult, +20 Chips |
| 3 | Venus | Three of a Kind | +2 Mult, +20 Chips |
| 4 | Saturn | Straight | +3 Mult, +30 Chips |
| 5 | Jupiter | Flush | +2 Mult, +15 Chips |
| 6 | Earth | Full House | +2 Mult, +25 Chips |
| 7 | Mars | Four of a Kind | +3 Mult, +30 Chips |
| 8 | Neptune | Straight Flush (also Royal Flush) | +4 Mult, +40 Chips |
| 9 | **Planet X** (secret) | Five of a Kind | +3 Mult, +35 Chips |
| 10 | **Ceres** (secret) | Flush House | +4 Mult, +40 Chips |
| 11 | **Eris** (secret) | Flush Five | +3 Mult, +50 Chips |

### Secret planet unlock

Planet X, Ceres, and Eris are **not available** in shop or Celestial Packs until the player has played the corresponding poker hand at least once in the current run (`G.GAME.hands[hand].played > 0`); that played state resets each run. After playing the hand this run, they enter the normal pool.

### Joker & Voucher interactions

| Item | Interaction |
|------|-------------|
| **Constellation** | Gains X0.1 Mult per Planet card used this run (scales indefinitely) |
| **Satellite** | Earns $1 at end of round per unique Planet card discovered this run |
| **Astronomer** | Makes all Planets and Celestial Packs free |
| **Observatory** voucher | Gives X1.5 Mult for Planet cards held in consumable area |
| **Telescope** voucher | Celestial Packs always contain the most-played hand's Planet card |

---

## 4. Spectral Cards (18)

**18 spectral cards.** Only obtainable through **Spectral Packs** (booster packs), the **Ethereal Tag**, or specific jokers (Seance, Sixth Sense). **Ghost Deck** allows Spectral cards to appear in the shop.

### SpectralType enum (`src/game_types.h:322-341`)

```c
#define SPECTRAL_TYPE_FAMILIAR      0
#define SPECTRAL_TYPE_GRIM          1
#define SPECTRAL_TYPE_INCANTATION   2
#define SPECTRAL_TYPE_TALISMAN      3
#define SPECTRAL_TYPE_AURA          4
#define SPECTRAL_TYPE_WRAITH        5
#define SPECTRAL_TYPE_SIGIL         6
#define SPECTRAL_TYPE_OUIJA         7
#define SPECTRAL_TYPE_ECTOPLASM     8
#define SPECTRAL_TYPE_IMMOLATE      9
#define SPECTRAL_TYPE_ANKH          10
#define SPECTRAL_TYPE_DEJA_VU       11
#define SPECTRAL_TYPE_HEX           12
#define SPECTRAL_TYPE_TRANCE        13
#define SPECTRAL_TYPE_MEDIUM        14
#define SPECTRAL_TYPE_CRYPTID       15
#define SPECTRAL_TYPE_SOUL          16
#define SPECTRAL_TYPE_BLACK_HOLE    17

#define SPECTRAL_TYPE_COUNT         18
```

### SpectralType struct (`src/game_types.h:345-354`)

```c
struct SpectralType {
    const char *name;
    const char *text;
    const char *hint_lines[HINT_SPECTRAL_TYPE_LENGTH];
};

extern struct SpectralType g_spectral_types[SPECTRAL_TYPE_COUNT];
```

### Full table

| # | Name | Effect |
|---|------|--------|
| 0 | Familiar | Destroy 1 random card in hand, add 3 random Enhanced face cards |
| 1 | Grim | Destroy 1 random card in hand, add 2 random Enhanced aces |
| 2 | Incantation | Destroy 1 random card in hand, add 4 random Enhanced numbered cards |
| 3 | Talisman | Add a Gold Seal to 1 selected card in your hand |
| 4 | Aura | Add Foil/Holographic/Polychrome to 1 selected card in hand |
| 5 | Wraith | Creates a random Rare Joker, sets money to $0 |
| 6 | Sigil | Converts all cards in hand to a single random suit |
| 7 | Ouija | Converts all cards in hand to a single random rank, -1 hand size |
| 8 | Ectoplasm | Add Negative to a random editionless Joker, cumulative -1 then -2 then -3… hand size |
| 9 | Immolate | Destroys 5 random cards in hand, gain $20 |
| 10 | Ankh | Create a copy of a random Joker, destroy all other Jokers (removes Negative from copy) |
| 11 | Deja Vu | Add a Red Seal to 1 selected card in your hand |
| 12 | Hex | Add Polychrome to a random Joker, destroy all other Jokers |
| 13 | Trance | Add a Blue Seal to 1 selected card in your hand |
| 14 | Medium | Add a Purple Seal to 1 selected card in your hand |
| 15 | Cryptid | Create 2 copies of 1 selected card in your hand |
| 16 | The Soul | Creates a Legendary Joker (Must have room) — only in booster packs (0.3% per card) |
| 17 | Black Hole | Upgrade every poker hand by 1 level — only in Celestial Packs |

### Restricted cards

**The Soul** (SPECTRAL_TYPE_SOUL) and **Black Hole** (SPECTRAL_TYPE_BLACK_HOLE) have special generation rules:

- **Cannot** be generated by any non-booster-pack method (jokers, tags, Ghost Deck shop)
- Both use their own **very low appearance rate** — 0.3% per card in the relevant pack (Spectral Pack or Celestial Pack)
- The Soul appears in **Spectral Packs**
- Black Hole appears in **Celestial Packs** (alongside standard Planet cards)

The Soul creates a **Legendary Joker** (one of: Perkeo, Triboulet, Yorick, Canio, Chicot). The specific joker is chosen uniformly from the 5-card legendary pool, culling live held Joker types unless Showman is active (and respecting challenge bans), rolling the standard Joker edition poll and falling back to **Joker** when the pool is empty; it requires room in the Joker row.

### Voucher interaction

| Voucher | Interaction |
|---------|-------------|
| **Omen Globe** | Spectral cards can appear in Arcana Packs (20% chance per card in pack) |

---

## 5. Consumable Management

### Slot system

| Slots | Condition |
|-------|-----------|
| 2 | Base (default) |
| 3 | With Crystal Ball voucher |

- Consumables can be **sold** from the consumable area for their sell value
- **Negative edition** consumables do **not** consume a slot (created by Perkeo joker)
- Slots are checked on **acquisition** — if no slot is available, the consumable cannot be picked up

### Usage rules

- Consumables are **usable while inside a booster pack selection screen**
- When opening a booster pack, the **current hand is dealt** for applying effects (e.g., The Hanged Man selects cards from the current hand)
- Selecting a consumable effect that targets cards opens the card selection interface

### Fallback generation

If all available cards of a type are blocked (discovered, owned, or otherwise excluded):

| Category | Fallback |
|----------|----------|
| Tarot | Strength (TAROT_TYPE_STRENGTH) |
| Planet | Pluto (PLANET_TYPE_PLUTO) |
| Spectral | Incantation (SPECTRAL_TYPE_INCANTATION) |

---

## 6. Discovery Tracking

Each consumable has a **discovery flag** tracked per save file (`src/game_types.h:1048-1050`):

```c
uint8_t discovered_tarots[TAROT_TYPE_COUNT];
uint8_t discovered_planets[PLANET_TYPE_COUNT];
uint8_t discovered_spectrals[SPECTRAL_TYPE_COUNT];
```

- Discovered on **first use** of the card
- Discovery status affects **shop generation** (discovered cards weighted ×4)
- Used for **unlock gating**:
  - Cartomancer joker unlocked when all 22 Tarots discovered
  - Secret planet unlock gates Planet X/Ceres/Eris until the hand is played

---

## 7. Shop Generation

### Per-type generation (`game_shop_generate_single_item()` in `src/game_shop.c`)

| Category | Generation | Rarity Filter | Price |
|----------|-----------|---------------|-------|
| Tarot | Weighted by merchant vouchers, filtered by availability | None | $3 |
| Planet | Weighted, filtered by discovery + secret hand gate | None | $3 |
| Spectral | Only in shop with Ghost Deck active | None | $3 base |

### Voucher weight modifiers

| Voucher | Effect on Shop Generation |
|---------|--------------------------|
| Tarot Merchant | Tarot weight ×2 |
| Tarot Tycoon | Tarot weight ×4 |
| Telescope | Celestial Packs weight toward most-played hand |
| Astronomer | All Planets cost $0 (free) |
| Omen Globe | Spectral cards added to Arcana Packs (20% chance) |

### Booster pack sources

| Booster Pack | Contents |
|-------------|----------|
| Arcana Pack | 2-3 Tarot cards (with Omen Globe: chance of Spectral) |
| Mega Arcana Pack | 4-5 Tarot cards |
| Celestial Pack | 2-3 Planet cards |
| Mega Celestial Pack | 4-5 Planet cards |
| Spectral Pack | 2-3 Spectral cards |
| Standard Pack | Cards (may include seal/edition, not consumable cards themselves) |

### Duplicate prevention

Without **Showman joker**: items in shop and booster packs are generated with duplicate prevention — once a card is generated, it is removed from the pool for that shop/pack.

With **Showman joker**: duplicates are allowed (cards are picked with replacement from the full pool).

---

## 8. Implementation Notes

### Source files

| File | Contents |
|------|----------|
| `src/game_types.h` | TarotType/PlanetType/SpectralType enums, structs, Consumables struct, Item enum |
| `src/events_actions_tarot.c` | Tarot card effect dispatch (`automated_event_use_tarot()`) |
| `src/events_actions.c` | Planet card effect dispatch (`automated_event_use_planet()`) |
| `src/events_actions_spectral.c` | Spectral card effect dispatch (`automated_event_use_spectral()`) |
| `src/game_shop.c` | Shop generation, voucher weight modifiers, pricing, booster pack contents (`game_init_booster_items()`) |

### Key data arrays

- `g_tarot_types[TAROT_TYPE_COUNT]` — name, description, hint lines for each Tarot
- `g_planet_types[PLANET_TYPE_COUNT]` — name, description, hint lines for each Planet
- `g_spectral_types[SPECTRAL_TYPE_COUNT]` — name, description, hint lines for each Spectral
- `g_planet_hand_type[PLANET_TYPE_COUNT]` — maps each Planet to its poker hand

### See also

- `booster-packs.md` — pack generation details, rate tables, quality distributions
- `vouchers.md` — Tarot/Planet Merchant, Telescope, Astronomer, Omen Globe, Crystal Ball
- `card-modifiers.md` — enhancement/edition/seal application details
- `poker-hands.md` — planet leveling, base chips/mult per level

---

## 9. Implementation Status

### ✅ Correct (matching wiki)

| Attribute | Status |
|-----------|--------|
| All 22 Tarot names and effects | ✓ Match wiki |
| All 12 Planet names, hands, and bonuses | ✓ Match wiki |
| All 18 Spectral names and effects | ✓ Match wiki |
| Tarot cost $3 | ✓ |
| Planet cost $3 | ✓ |
| Base slot count 2 | ✓ |
| Crystal Ball +1 slot | ✓ |
| Negative consumables don't take slot | ✓ |
| Tarot Merchant/Tycoon shop weights | ✓ |
| Fallback: Strength/Pluto/Incantation | ✓ |
| The Fool excludes itself | ✓ |
| The Soul / Black Hole restricted to packs | ✓ |
| Black Hole appears in Celestial Packs only | ✓ |
| Secret planets gated behind hand play | ✓ |
| Cartomancer unlock on all Tarots discovered | ✓ |
| Fortune Teller +1 Mult per Tarot | ✓ |
| Constellation +X0.1 per Planet | ✓ |
| Satellite $1 per unique Planet | ✓ |
| Astronomer free Planets | ✓ |
| Observatory X1.5 consumable Planets | ✓ |
| Telescope most-played hand in Celestial Packs | ✓ |
| Omen Globe Spectral in Arcana Packs (20%) | ✓ |
| Ghost Deck Spectral in shop | ✓ |
| Seance creates Spectral | ✓ |
| Sixth Sense creates Spectral | ✓ |
| Perkeo creates Negative copy | ✓ |

### ❌ Gaps (not yet implemented)

#### Gap 1: The Wheel of Fortune has incorrect odds

**Current:** If odds are implemented as flat `game_util_rand(0, 3) == 0` = 25% chance.

**Per wiki:** Each card checked independently — if Wheel of Fortune fails on all Jokers, it consumes the card. Correct implementation: pick a random Joker, roll 1-in-4 individually per Joker, retry on failure up to Joker count.

**Fix:** Must be per-Joker independent check, not a single global roll.

#### Gap 2: The Fool not tracking last consumable

**Current:** If no prior consumable tracking exists, The Fool has nothing to create.

**Fix:** Add a `last_tarot_planet_used` field to the run state that records the last Tarot or Planet card use (type + subtype). The Fool reads this field. Must exclude The Fool itself from being recorded.

#### Gap 3: Temperance not computing sell values

**Current:** If Joker sell values aren't aggregated, Temperance may return a flat value or zero.

**Fix:** Iterate active Jokers, sum `game_util_get_joker_sell_value()` for each, cap at $50.

#### Gap 4: The Hermit cap not enforced

**Current:** If the max cap check is absent, Hermit can double money beyond $20.

**Fix:** After doubling, clamp to `MIN(new_total, old_total + 20)`.

#### Gap 5: Discovery tracking not fully wired

**Current:** Discovery flags exist in save data but may not all feed into shop weighting or unlock gating.

**Fix:** Ensure `game_util_discover_consumable(type, subtype)` is called on every consumable use. Shop generation must weight discovered cards ×4 and exclude undiscovered secret planets.

#### Gap 6: Negative consumable slot skip

**Current:** If the slot-skip logic for Negative edition consumables is missing, Negative-created consumables take a slot.

**Fix:** When adding a consumable with `CARD_EDITION_NEGATIVE`, do not increment `item_count` if the check toward the max is separate from the free-slot check.

---

## 10. Testing Notes

### Verification checklist

#### Tarot cards
- [ ] All 22 Tarot cards generate correctly
- [ ] All effects apply as spec'd to selected cards
- [ ] The Fool creates the last Tarot/Planet used (excludes itself)
- [ ] The Hermit doubles money (max $20)
- [ ] The Wheel of Fortune rolls per-Joker 1-in-4
- [ ] Temperance sums Joker sell values (max $50)
- [ ] Strength increments rank correctly
- [ ] Death converts left card to right card
- [ ] Tarot Merchant doubles shop weight
- [ ] Tarot Tycoon quadruples shop weight
- [ ] Fortune Teller gains +1 Mult per Tarot used

#### Planet cards
- [ ] All 12 Planet cards generate correctly
- [ ] Level bonuses accumulate per poker hand
- [ ] Secret planets (Planet X, Ceres, Eris) blocked until hand played
- [ ] Secret planets available after discovery
- [ ] Constellation gains X0.1 per Planet used
- [ ] Satellite pays $1 per unique Planet at round end
- [ ] Astronomer makes Planets free
- [ ] Observatory applies X1.5 Mult from consumable area
- [ ] Telescope biases Celestial Packs

#### Spectral cards
- [ ] All 18 Spectral cards generate correctly (where applicable)
- [ ] The Soul only appears in Spectral Packs (0.3%)
- [ ] Black Hole only appears in Celestial Packs (0.3%)
- [ ] Neither The Soul nor Black Hole generated by jokers/tags/Ghost Deck
- [ ] Omen Globe adds Spectral to Arcana Packs (20% per card)
- [ ] Ghost Deck enables Spectral in shop
- [ ] Seance creates Spectral on scoring straight flush
- [ ] Sixth Sense creates Spectral on playing 6 and destroying it
- [ ] Hand size penalties stack correctly (Ouija, Ectoplasm)

#### Slot management
- [ ] Base max slots = 2
- [ ] Crystal Ball increases to 3
- [ ] Negative consumables do not occupy a slot
- [ ] Selling from consumable area frees slot
- [ ] Stack protection against overflow

#### Booster pack integration
- [ ] Arcana Packs contain Tarot cards
- [ ] Celestial Packs contain Planet cards
- [ ] Spectral Packs contain Spectral cards
- [ ] Consumables can be used during booster pack selection
- [ ] Current hand is available for card-targeting effects

---

## 11. Agent Notes

### How consumables are generated

Shop generation (`game_shop.c`): weighted by consumable type, filtered by availability (discovery, secret gates), with voucher multipliers applied to weights. Price set by type ($3 flat).

Booster pack generation (`booster_packs.c`): packs generate a fixed count of cards from the appropriate consumable pool with duplicate prevention (unless Showman is active).

### How consumables are consumed

The flow for using a consumable:

```
1. Select consumable from consumable area
2. If effect targets cards → open card selection interface
3. Call game_action_tarot/planet/spectral_card(type, target_cards)
4. Apply effect (enhance, convert, destroy, create, etc.)
5. Remove consumed card from consumable area
6. Update discovery flag if first use
7. Track for Fortune Teller / Constellation counters
8. If The Fool → record in last_tarot_planet_used
```

### Files to modify

| Change | File |
|--------|------|
| Add new consumable type | `game_types.h` (enum + struct), data table array |
| Add new effect handler | `events_actions_tarot/planet/spectral.c` |
| Modify shop generation | `game_shop.c` (weights, pricing, filters) |
| Modify booster generation | `booster_packs.c` |
| Add voucher interaction | `vouchers.c` + `game_shop.c` (weight/price modifiers) |
| Add joker interaction | `events_score.c`, `events_actions.c` |

---

*Generated 2026-07-27. Wiki reference: https://balatrowiki.org/w/Consumables*

## See Also
- [[docs/design/specs/jokers|Jokers]]
- [[docs/architecture/game-systems|Game Systems]]
- [[docs/feature-parity|Feature Parity]]
