---
type: doc
status: done
area: project
tags: [game,mechanics]
---

# Game Mechanics — Specification

**Current** — Game Mechanics — Specification.
**Purpose:** Covers the small mechanical systems that govern every run: Chips, Mult, Listed Probability, Hand Size, Hands, Discards, Consumable Slots, Joker Slots, and Activation Types. These underlie scoring, resource management, and effect dispatch.

**Source:** `src/game_types.h` (RunState, EconomyState, ScoringState, DeckConfig), `src/game_state.c` (init), `src/events_score.c` (scoring pipeline), `src/game_util.c` (RNG), `src/joker_effect_table.c` (effect dispatch), `src/challenge.c` (challenge overrides)
**Wiki reference:** https://balatrowiki.org/w/Game_Mechanics

---

## 1. Chips

**Purpose:** Chips are the base quantity multiplied by Mult to produce the final score for a played hand.

- **Card rank values:**
  - Ace = 11 chips
  - Face (Jack, Queen, King) = 10 chips
  - Number cards (2–10) = rank value in chips

- **Increased by:**
  - Planet cards: raise base chips per hand level (per poker hand, cumulative)
  - Chip-enhancing jokers (e.g., Bull, Square Joker, etc.)
  - Bonus enhancement (+30 chips per card scored)
  - Stone enhancement (+50 chips; Stone cards are scored by suit but contribute only chips, no rank)
  - Foil edition (+50 chips per scored card)

- See `scoring.md` for the full scoring pipeline — chips accumulate in the additive phase before Mult is applied.

---

## 2. Mult (Multiplier)

**Purpose:** Mult multiplies total chips to produce the final score. Two types exist: Additive (+Mult) and Multiplicative (XMult). Arrangement order matters.

### 2a. Scoring formula

```
total_chips = sum of all chip contributions (planet base + card rank + enhancements + editions + joker effects)
total_mult  = base mult + all +Mult contributions

score = total_chips × total_mult

foreach XMult source (left to right):
    score = score × xmult_factor
```

For optimal scoring, +Mult jokers should be positioned to the left of XMult jokers so their additive bonus is part of the base mult before multiplication.

### 2b. Sources

| Source | Type | Value |
|--------|------|-------|
| Planet cards | +Mult | Raises base mult per hand level |
| Mult jokers (e.g., Scary Face, Spare Trousers) | +Mult | Varies by joker |
| Mult card enhancement | +Mult | +4 mult per scored card |
| Glass card enhancement | XMult | X2 mult (scored) |
| Steel card enhancement | XMult | X1.5 mult (held in hand) |
| Lucky card enhancement (1 in 5 proc) | +Mult | +20 mult |
| Holographic edition | +Mult | +10 mult |
| Polychrome edition | XMult | X1.5 mult |

### 2c. Additive → multiplicative ordering

+Mult jokers fire first (leftmost), then XMult jokers. Within each category, jokers fire left to right. The player rearranges jokers to maximize score.

---

## 3. Listed Probability

**Purpose:** Green-highlighted numbers in effect tooltips (e.g., "1 in 4") provide a player-visible chance-of-effect mechanic. The joker Oops! All 6s modifies these probabilities.

### 3a. Oops! All 6s mechanic

- Doubles all listed probabilities (the denominator is halved, clamped to a minimum of 1)
- Examples: 1 in 3 → 2 in 3, 1 in 4 → 1 in 2, 1 in 6 → 1 in 3
- Two Oops! All 6s jokers quadruple probabilities (multiplicative, not additive: ×2 per joker)
- Exception: X-ray Vision challenge's "1 in 4" is unaffected by Oops! All 6s

### 3b. Items with listed probabilities

| Category | Item | Base Probability |
|----------|------|-----------------|
| **Jokers** | Bloodstone | 1 in 2 |
| | Business Card | 1 in 2 |
| | Hallucination | 1 in 2 |
| | Reserved Parking | 1 in 2 |
| | 8 Ball | 1 in 4 |
| | Space Joker | 1 in 4 |
| | Gros Michel | 1 in 6 |
| | Cavendish | 1 in 1000 |
| **Enhancements** | Glass card (destroy on scored) | 1 in 4 |
| | Lucky card (+20 mult proc) | 1 in 5 |
| | Lucky card ($20 proc) | 1 in 15 |
| **Other** | The Wheel of Fortune | 1 in 4 |
| | The Wheel boss blind | 1 in 7 |

### 3c. Implementation

The RNG check function in `game_util.c` applies the Oops! All 6s modifier. When an effect asks "roll 1 in N", the code:

```c
int effective_n = n;
for (int i = 0; i < g_game_state.modifiers.oops_all_6s_count; i++)
    effective_n = MAX(effective_n / 2, 1);
// then roll random(0, effective_n - 1) == 0
```

---

## 4. Hand Size

**Purpose:** Hand size governs how many cards the player holds at the start of a round and after playing/discarding. It is a primary resource constraint.

### 4a. Default and minimum

- Default: **8 cards**
- Minimum: 0 or below causes **instant game over** when entering a blind

### 4b. Card draw rules

- If cards in hand ≥ hand size, no cards are drawn after play or discard
- Exception: The Serpent boss blind always forces the player to draw 3 cards, regardless of hand size
- Cards in hand can temporarily exceed hand size via stacking effects:
  - Spectral cards: Familiar, Grim, Incantation, Cryptid
  - Jokers: DNA, Certificate

### 4c. Modifier summary

| Source | Modifier | Duration |
|--------|----------|----------|
| **Decks** | | |
| Painted Deck | +2 | Permanent |
| Luxury Tax | -1 per $5 held | While condition holds |
| Five-Card Draw | -3 | Permanent |
| **Vouchers** | | |
| Paint Brush | +1 | Permanent |
| Palette | +1 | Permanent |
| **Jokers** | | |
| Turtle Bean | +5 (decays -1/round) | Per round |
| Troubadour | +2 | While held |
| Juggler | +1 | While held |
| Merry Andy | -1 | While held |
| Stuntman | -2 | While held |
| **Spectral cards** | | |
| Ectoplasm | -1 (penalty stacks: 1+2+3...) | Permanent |
| Ouija | -1 | Permanent |
| **Boss Blinds** | | |
| The Manacle | -1 | This round |
| **Tags** | | |
| Juggle Tag | +3 for 1 round | One round |

### 4d. Stacking penalty (Ectoplasm)

```c
// Each Ectoplasm use increments ectoplasm_count
// penalty = (ectoplasm_count * (ectoplasm_count + 1)) / 2
// Applied as: base_hand_size -= penalty
```

---

## 5. Hands

**Purpose:** Hands are the number of plays the player gets per round. Each played hand consumes one play.

### 5a. Default and minimum

- Default: **4 per round**
- Minimum: Always at least 1. Effects that would reduce below 1 floor to 1.
- Remaining hands at round end: **$1 each** ($2 with Green Deck, $0 with Mad World challenge / The Omelette challenge)

### 5b. Modifier summary

| Source | Modifier | Duration |
|--------|----------|----------|
| **Decks** | | |
| Blue Deck | +1 | Permanent |
| Black Deck | -1 | Permanent |
| Blast Off challenge | -2 | Permanent |
| Golden Needle challenge | -3 (to 1) | Permanent |
| **Vouchers** | | |
| Grabber | +1 | Permanent |
| Nacho Tong | +1 | Permanent |
| Hieroglyph | -1 | Permanent (retroactively) |
| **Jokers** | | |
| Burglar | +3 per round | Per round |
| Troubadour | -1 | While held |
| **Boss Blinds** | | |
| The Needle | Sets to 1 | This round |

---

## 6. Discards

**Purpose:** Discards allow the player to replace unwanted cards from hand. Each discard costs 1 discard and replaces up to 5 cards.

### 6a. Default and minimum

- Default: **3 per round** (2 on Blue Stake+)
- Discarding triggers:
  - Purple Seal: creates a Tarot card when the sealed card is discarded
  - Trading Card: activated on first discard of round (removes a card permanently)
  - Burnt Joker: activated on first discard of round (levels up poker hand)

### 6b. Modifier summary

| Source | Modifier | Duration |
|--------|----------|----------|
| **Decks** | | |
| Red Deck | +1 | Permanent |
| Five-Card Draw | +3 (to 6) | Permanent |
| Golden Needle | +3 (to 6) | Permanent |
| Blast Off | -1 (to 2) | Permanent |
| **Vouchers** | | |
| Wasteful | +1 | Permanent |
| Recyclomancy | +1 | Permanent |
| Petroglyph | -1 | Permanent |
| **Stakes** | | |
| Blue Stake | -1 | Permanent |
| **Jokers** | | |
| Drunkard | +1 | While held |
| Merry Andy | +3 | While held |
| Burglar | Sets to 0 | While held |
| **Boss Blinds** | | |
| The Water | Sets to 0 | This round |

---

## 7. Consumable Slots

**Purpose:** Slots that hold Tarot, Planet, and Spectral cards for one-time use.

### 7a. Default and minimum

- Default: **2 slots**
- Slots are shared across all consumable types (Tarot, Planet, Spectral)

### 7b. Modifier summary

| Source | Modifier | Duration |
|--------|----------|----------|
| Crystal Ball voucher | +1 | Permanent |
| Nebula Deck | -1 | Permanent |
| Negative edition consumables | Don't take a slot | Generated by Perkeo (copied as negative) |

### 7c. Edge case

If Emperor or High Priestess Tarot cards would create 2 consumables but only 1 slot remains, they create just 1 consumable. If 0 slots remain, they create 0.

---

## 8. Joker Slots

**Purpose:** Slots that hold Joker cards. Each joker must occupy a slot unless it has Negative edition.

### 8a. Default and minimum

- Default: **5 slots**
- Minimum: While effects can reduce to 0 or even negative (Typecast sets to 0 after ante 4; Jokerless is 0), the game handles negative slots by preventing joker purchases.

### 8b. Modifier summary

| Source | Modifier | Duration |
|--------|----------|----------|
| **Decks** | | |
| Black Deck | +1 | Permanent |
| Painted Deck | -1 | Permanent |
| Blast Off challenge | -1 (to 4) | Permanent |
| Cruelty challenge | -2 (to 3) | Permanent |
| Five-Card Draw | +2 (to 7) | Permanent |
| Typecast challenge | Sets to 0 after ante 4 | From ante 4 |
| Jokerless | 0 | Permanent |
| **Vouchers** | | |
| Antimatter | +1 | Permanent |
| **Edition** | | |
| Negative | +1 per Negative joker held | Temporary (slot lost if sold/destroyed) |

### 8c. Negative slot behavior

Each Negative joker adds 1 temporary slot. When the joker is sold or destroyed, the slot is reclaimed. The slot calculation is:

```c
int total_slots = base_joker_slots + negative_joker_count;
```

---

## 9. Activation Types

**Purpose:** Brief cross-reference of joker activation categories. Full documentation in `scoring.md`.

| Type | Abbrev | Behavior |
|------|--------|----------|
| **Independent** | Indep | Fires after all cards are scored, per trigger condition |
| **On Scored** | Scored | Triggered once per scored card (card passes scoring position) |
| **On Held** | Held | Triggered once per card held in hand (not played) |
| **On Played** | Played | Fires when card is selected to play, before scoring begins |
| **On Discard** | Discard | Fires when cards are discarded |
| **On Blind Select** | Blind | Fires when entering a blind (before the round starts) |
| **On Other** | Other | Depends on other jokers (e.g., Baseball Card triggers when other jokers are sold) |
| **N/A** | N/A | Passive stat bonuses or one-time effects |

See `scoring.md` sections 4–10 for the full trigger phase ordering within each category.

---

## 10. Implementation Notes

### 10a. Source structs

| Quantity | Struct | Field(s) |
|----------|--------|----------|
| Hand size (base) | `struct RunState` in `game_types.h:820` | `base_hand_size` |
| Hand size (runtime) | Computed from `base_hand_size + modifiers` | Via `game_util.c:394` |
| Total hands (per round config) | `struct RunState` in `game_types.h:818` | `total_hands` |
| Current hands (remaining) | `struct ScoringState` in `game_types.h:906` | `current_hands` |
| Total discards (per round config) | `struct RunState` in `game_types.h:819` | `total_discards` |
| Current discards (remaining) | `struct ScoringState` in `game_types.h:907` | `current_discards` |
| Joker slots (max) | `struct EconomyState` in `game_types.h:864` | `joker_slots` |
| Joker slot mod (deck config) | `struct DeckConfig` in `game_types.h:1436` | `joker_slot_mod` |
| Consumable slots (max) | `struct EconomyState` in `game_types.h:865` | `consumable_slots` |
| Challenge modifier overrides | `struct ChallengeModifierEntry` in `game_types.h:458-466` | `hands, discards, hand_size, joker_slots, consumable_slots` |
| Hand size (save/load) | `struct SaveData` in `game_types.h:1499` | `hand_size` |

### 10b. Key functions

| Operation | File | Function |
|-----------|------|----------|
| Hand size calc | `src/game_util.c:394` | Computes effective hand size from base + modifiers |
| Oops! All 6s probability | `src/game_util.c` | RNG function halves denominator per Oops count |
| Game over on hand size ≤ 0 | `src/game_state.c` | Check before entering blind |
| Slot calculation | `src/game_state.c` | Derived from deck config + negative count |
| Scoring pipeline | `src/events_score.c` | Full chip → mult → xmult sequence |

### 10c. Related documents

- `scoring.md` — full activation sequence, trigger phase ordering, joker effect dispatch
- `decks.md` — deck config modifiers for hands/discards/hand size/joker slots/consumable slots
- `vouchers.md` — voucher effects on hands/discards/hand size/joker slots
- `card-modifiers.md` — enhancement/edition chip/mult values
- `challenges.md` — challenge-specific override values

---

*Generated 2026-07-27. Wiki reference: https://balatrowiki.org/w/Game_Mechanics*
## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
