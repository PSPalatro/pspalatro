---
type: doc
status: done
area: project
tags: [jokers]
---

# Jokers — Specification

**Current** — Jokers — Specification.
**Purpose:** Defines the 150 Jokers, their rarity distribution, classification system, cost ranges, activation types, unlock mechanisms, and activation sequence integration. Covers structural overview — NOT individual joker descriptions (those are in `src/joker_effect_table.c`).

**Source:** `src/joker_effect_table.c`, `src/game_types.h`, `src/events_joker_table.c`, `src/joker_predicates.c`, `src/events_score.c`, `src/events_joker_table.h`, `src/game_shop.c`
**Wiki reference:** https://balatrowiki.org/w/Jokers

---

## 1. Joker Basics

| Attribute | Value |
|-----------|-------|
| Total Jokers | **150** (61 Common, 64 Uncommon, 20 Rare, 5 Legendary) |
| Available from start | **105** |
| Requires unlock | **40** |
| Legendary (The Soul only) | **5** |
| Default joker slots | 5 |
| Black Deck bonus | +1 slot (total 6) |
| Painted Deck penalty | −1 slot (total 4) |
| Negative edition | +1 slot per joker |

### Rarity weights (shop generation)

| Rarity | Weight |
|--------|--------|
| Common | 70% |
| Uncommon | 25% |
| Rare | 5% |
| Legendary | — (only from The Soul Spectral card, 0.3% per pack card) |

### Rarity distribution

| Rarity | Count | % of Total |
|--------|-------|------------|
| Common | 61 | 40.7% |
| Uncommon | 64 | 42.7% |
| Rare | 20 | 13.3% |
| Legendary | 5 | 3.3% |

---

## 2. Classification System

The wiki sorts Jokers into 7 types by function, denoted by symbols:

| Symbol | Name | Description | Count |
|--------|------|-------------|-------|
| `+c` | Chips Jokers | Add chips to scoring | 19 |
| `+m` | Additive Mult Jokers | Add to mult total | 33 |
| `Xm` | Multiplicative Mult Jokers | Multiply mult total | 35 |
| `++` | Chips & Additive Mult | Add both chips and mult | 2 |
| `!!` | Effect Jokers | Special effects (create, destroy, transform) | 37 |
| `...` | Retrigger Jokers | Retrigger card effects | 6 |
| `+$` | Economy Jokers | Generate money | 18 |

**Total: 150**

---

## 3. Cost Ranges (Base)

Actual cost distribution from the wiki table across the 145 jokers with listed shop costs (5 legendary jokers have no shop cost):

| Cost | Count | Typical Rarity |
|------|-------|----------------|
| $1 | 1 | Common |
| $2 | 1 | Common |
| $3 | 2 | Common |
| $4 | 26 | Common, Uncommon |
| $5 | 25 | Common, Uncommon |
| $6 | 29 | Common, Uncommon |
| $7 | 13 | Uncommon, Rare |
| $8 | 16 | Uncommon, Rare |
| $9 | 1 | Rare |
| $10 | 2 | Rare |
| N/A | 5 | Legendary (The Soul only, no shop cost) |

### Cost ranges by rarity

| Rarity | Cost Range |
|--------|-----------|
| Common | $1–$6 |
| Uncommon | $4–$8 |
| Rare | $7–$10 |
| Legendary | — (The Soul only, $0) |

### Edition costs (additive on top of base)

| Edition | Cost Add |
|---------|----------|
| Foil | +$2 |
| Holographic | +$3 |
| Polychrome | +$5 |
| Negative | +$5 |

### Rental stiacker cost

Rental jokers cost $1 (base) regardless of rarity or edition.

---

## 4. Activation Types

From the wiki table (`Act` column) and `scoring.md` sequence. Each joker has one of the following activation types:

| Type | Timing | Count | Examples |
|------|--------|-------|----------|
| Indep. (Independent) | After all cards scored, per joker left to right | **56** | Joker, Banner, Mystic Summit, Bull, Fortune Teller, Card Sharp, The Duo, The Trio, Yorick, Canio |
| N/A (Passive) | Always active or one-time effect | **33** | Four Fingers, Splash, Pareidolia, Shortcut, Smeared Joker, Showman, Credit Card, Chaos the Clown, Perkeo, Blueprint, Brainstorm |
| On Scored | Per scored card, left to right | **28** | Greedy Joker, Fibonacci, Scholar, Smiley Face, Triboulet, Bloodstone, Ancient Joker, Hiker, Walkie Talkie |
| Mixed | Combination (e.g., Indep. + On Played) | **14** | Ride the Bus, Runner, Spare Trousers, Castle, Canio, Yorick |
| On Blind Select | When a blind is entered | **5** | Marble Joker, Burglar, Riff-Raff, Luchador, Chicot |
| On Held | Per card held in hand | **5** | Raised Fist, Baron, Shoot the Moon, Reserved Parking, Mime |
| On Played | When hand is played (before scoring, once per hand) | **4** | Space Joker, DNA, Seance, Sixth Sense |
| On Discard | When cards are discarded | **3** | Faceless Joker, Mail-In Rebate, Burnt Joker |
| On Other Jokers | Depends on other jokers' rarity/status | **1** | Baseball Card (Uncommon jokers give ×1.5 Mult) |

### Activation type → code trigger mapping

| Activation Type | `JokerTrigger` Enum | Code Stage |
|----------------|---------------------|------------|
| On Blind Select | — (separate hook) | `game_util_press_play_boss_effects()` or blind entry |
| On Played | `JE_TRIGGER_PRE_SCORE` | Before card scoring, once per hand |
| On Scored | `JE_TRIGGER_ON_SCORED_CARD` | Per scoring card, in card scoring loop |
| On Held | `JE_TRIGGER_ON_HAND_CARD` | Per held-in-hand card, after scoring loop |
| Independent | `JE_TRIGGER_INDEPENDENT` | After all cards scored, per joker left to right |
| End of Hand | `JE_TRIGGER_END_HAND` | After hand ends, before draw |
| End of Round | `JE_TRIGGER_END_ROUND` | End of round (hand limit or blind beaten) |
| Retrigger | `JE_TRIGGER_ON_SCORED_CARD` + `JE_TRIGGER_INIT` | Repeat card's full scoring sequence |
| N/A (Passive) | — | Always active, no trigger needed |
| Mixed | Multiple triggers | Depends on joker |

---

## 5. Unlock Mechanisms

### Available from start

**105 jokers** are immediately available on the first run.

### Locked jokers (40)

Unlock conditions fall into these categories:

#### Collection discovery (3)
| Joker | Condition |
|-------|-----------|
| Cartomancer | Discover every Tarot card |
| Astronomer | Discover every Planet card |
| Satellite | Have at least $400 at any point |

#### Run completion (8)
| Joker | Condition |
|-------|-----------|
| Blueprint | Win a run (any stake) |
| Wee Joker | Win a run in 18 or fewer rounds |
| Merry Andy | Win a run in 12 or fewer rounds |
| The Duo | Win a run without playing a Pair |
| The Trio | Win a run without playing a Three of a Kind |
| The Family | Win a run without playing a Four of a Kind |
| The Order | Win a run without playing a Straight |
| The Tribe | Win a run without playing a Flush |
| Invisible Joker | Win a run without ever having more than 4 Jokers |

#### Ante milestone (2)
| Joker | Condition |
|-------|-----------|
| Showman | Reach Ante level 4 |
| Flower Pot | Reach Ante level 8 |

#### Accumulation (6)
| Joker | Condition |
|-------|-----------|
| Acrobat | Play 200 hands |
| Sock and Buskin | Play a total of 300 Face cards |
| Swashbuckler | Sell a total of 20 Joker cards |
| Burnt Joker | Sell 50 cards |
| Driver's License | Enhance 16 cards in your deck |
| Mr. Bones | Lose 5 runs |

#### In-hand achievement (7)
| Joker | Condition |
|-------|-----------|
| Golden Ticket | Play a 5-card hand containing only Gold cards |
| Oops! All 6s | Earn at least 10,000 chips in one hand |
| The Idol | Earn at least 1,000,000 chips in one hand |
| Stuntman | Earn at least 100,000,000 chips in one hand |
| Seeing Double | Play a hand containing four 7 of Clubs |
| Brainstorm | Discard a Royal Flush |
| Hit the Road | Discard 5 Jacks at the same time |
| Shoot the Moon | Play every Heart card in your deck in one round |

#### Deck composition (7)
| Joker | Condition |
|-------|-----------|
| Rough Gem | Have at least 30 Diamond cards in your deck |
| Bloodstone | Have at least 30 Heart cards in your deck |
| Arrowhead | Have at least 30 Spade cards in your deck |
| Onyx Agate | Have at least 30 Club cards in your deck |
| Glass Joker | Have at least 5 Glass cards in your deck |
| Certificate | Have a Gold card with a Gold Seal |
| Smeared Joker | Have at least 3 Wild cards in your deck |

#### Win streak (1)
| Joker | Condition |
|-------|-----------|
| Troubadour | Win 5 consecutive rounds by playing only 1 hand each |

#### Run continuation (1)
| Joker | Condition |
|-------|-----------|
| Throwback | Continue a saved run from the main menu |

#### Challenge-specific (1)
| Joker | Condition |
|-------|-----------|
| Bootstraps | Have at least 2 Polychrome Jokers at the same time |

### Legendary jokers (5) — The Soul

No unlock condition visible. Discovered exclusively via **The Soul** Spectral card (0.3% chance in Spectral/Arcana Packs). Shown as `?????` in Collection until discovered.

---

## 6. Legendary Jokers

| # | Joker | Type | Activation | Effect | Source |
|---|-------|------|------------|--------|--------|
| 146 | Canio | Xm | Mixed | Gains ×1 Mult when a face card is destroyed | The Soul |
| 147 | Triboulet | Xm | On Scored | Played Kings and Queens each give ×2 Mult when scored | The Soul |
| 148 | Yorick | Xm | Mixed | Gains ×1 Mult every 23 cards discarded | The Soul |
| 149 | Chicot | !! | On Blind Select | Disables the Boss Blind (deactivates boss ability) | The Soul |
| 150 | Perkeo | !! | N/A (Passive) | Creates Negative copy of 1 random consumable at end of shop | The Soul |

Note: All 5 legendary jokers have no shop cost (N/A in table) — they are only obtainable via The Soul Spectral card.

---

## 7. Activation Sequence Integration

Joker effects fire in this order within the scoring pipeline (see `scoring.md` for full sequence):

```
1. On Blind Select → before entering blind
   Marble Joker, Burglar, Riff-Raff, Cartomancer, Luchador, Chicot

2. On Played (Pre-score) → before card scoring, once per hand
   DNA, Vampire, Midas Mask, Green Joker, Ride the Bus, To Do List,
   Runner, Square Joker, Spare Trousers, Sixth Sense, Space Joker,
   Obelisk, Superposition, Seance, Vagabond

3. On Scored → per card, left to right
   Smiley Face, Triboulet, Bloodstone, Ancient Joker, Hiker,
   Photograph, Golden Ticket, 8 Ball, Wee Joker, The Idol,
   Walkie Talkie, Rough Gem, Arrowhead, Onyx Agate, Seltzer

4. On Held → per card in hand, left to right
   Baron (Kings), Shoot the Moon (Queens), Raised Fist, Reserved Parking, Mime

5. Independent → after all cards scored, per joker left to right
   Fortune Teller, The Duo, The Trio, The Family, The Order,
   The Tribe, Blackboard, Flowerpot, Seeing Double, Matador,
   Bull, Joker Stencil, Stuntman, Ice Cream, Lava,
   Hit the Road, Yorick, Card Sharp, Troubadour

6. Retrigger → as part of each card's scoring sequence
   Hack (2–5), Sock and Buskin (face cards), Dusk (final hand),
   Hanging Chad (first card ×2)

7. End of Hand → after hand ends, before next draw
   Business Card

8. End of Round → after round ends
   Gros Michel (1/6 break), Cavendish (1/1000 break),
   Popcorn (decay), Rocket (+$2 on boss),
   Delayed Grat ($2/discard), Egg (+$3 sell),
   Madness (+×0.5), Gift Card (+$1 sell),
   Turtle Bean (−1 hand size), To Do List (reroll),
   Ancient Joker (reroll suit)

9. N/A (Passive) → always active, no trigger
   Splash, Pareidolia, Four Fingers, Shortcut,
   Smeared Joker, Showman, Credit Card, Chaos the Clown,
   Blueprint, Brainstorm, Perkeo
```

### Edition timing

- Card editions fire during card scoring: Foil (+50 chips), Holographic (+10 mult), Polychrome (×1.5)
- Joker editions: Foil (+50 chips) and Holographic (+10 mult) apply BEFORE the joker's main ability (so Holographic is multiplied by the Joker's own XMult); Polychrome (×1.5) applies AFTER the ability. Debuffed Jokers get neither. (#2934)

---

## 8. Implementation Notes

### Source files

| File | Purpose |
|------|---------|
| `src/joker_effect_table.c` | Main joker effect dispatch table `g_joker_effects[]` |
| `src/events_joker_table.c` | `joker_run_card_effect()`, `joker_run_hand_card_effect()`, `joker_run_independent_effect()`, `joker_run_end_hand_effect()`, `joker_run_again()` |
| `src/joker_predicates.c` | `joker_eval_predicate()` — hand-contains, suit, rank, etc. |
| `src/events_score.c` | Scoring coroutine, joker trigger stages |
| `src/events_joker_table.h` | `JokerTrigger` enum (trigger bitmask) |
| `src/game_types.h` | Joker state types, Joker struct |
| `src/game_shop.c` | Joker generation in shop, rarity weights |

### Joker state

Jokers are stored in the game state array:

```c
// Each joker in g_game_state.jokers.jokers[]
struct {
    uint8_t type;              // JOKER_TYPE_* (0–149)
    uint8_t edition;           // CARD_EDITION_* (base, foil, holographic, polychrome, negative)
    uint8_t eternal;           // 0 or 1
    uint8_t perishable;        // 0 or 1
    uint8_t rental;            // 0 or 1
    uint8_t perishable_timer;  // rounds remaining (perishable only)
    int16_t param1;            // Joker-specific parameter (e.g., current value)
    uint8_t repeat;            // retrigger repeat counter
    int16_t value;             // Joker-specific value
};
```

### Key data tables

| Array | File | Description |
|-------|------|-------------|
| `g_joker_effects[]` | `joker_effect_table.c` | Dispatch table mapping `JOKER_TYPE_*` to triggers, predicates, and scale functions |
| `g_joker_rarity[]` | `joker_effect_table.c` | Maps joker type to rarity class |
| `g_joker_costs[]` | (generated) | Cost = base cost from rarity + edition modifier + rental flag |

### Joker creation

- Runtime creation: `game_init_joker(type, edition)` — allocates from joker pool, sets type/edition
- Shop generation: `game_shop.c` — rarity-weighted random selection, edition/sticker application
- Discovery tracking: `g_game_state.discoveries.jokers_discovered[]` bitfield

### Related specs

| Spec | Connection |
|------|-----------|
| `scoring.md` | Full activation sequence, trigger stage details |
| `shop-pricing.md` | Joker costs, edition pricing, rental costs |
| `card-modifiers.md` | Editions (Foil/Holo/Poly/Negative), stickers (Eternal/Perishable/Rental) |
| `stakes.md` | Sticker appearance rates by stake level |

---

## 9. Design Constraints

- Maximum joker slots: hardware-limited to 10–12 (32 MB RAM, each joker has state + optional UI)
- Joker filter/avoidance: only 1 copy of each joker per run (except with Showman)
- Duplicate protection: if all jokers of a rarity exist on screen, subsequent generation defaults to "Joker" (+4 Mult common)
- **Left-to-right ordering matters** for scoring: additive before multiplicative, on-scored before independent
- Joker UI: scrollable row in play area, detailed tooltip on select, sorting by rarity/value/name

---

*Generated 2026-07-27. Wiki reference: https://balatrowiki.org/w/Jokers. Data extracted from wiki table (150 entries) and source code analysis.*

## See Also
- [[docs/feature-parity|Feature Parity]]
- [[docs/architecture/game-systems|Game Systems]]
- [[docs/architecture/c-api-reference|C API Reference]]
