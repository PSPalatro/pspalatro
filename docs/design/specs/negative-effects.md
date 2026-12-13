---
type: doc
status: done
area: project
tags: [negative,effects]
---

# Negative Effects — Specification

**Current** — Negative Effects — Specification.
**Purpose:** Defines debuffed cards, debuffed jokers, face-down cards, face-down jokers, and force-selected cards — the mechanics that restrict, disable, or obscure game objects.

**Source:** `src/util_boss.c`, `src/game_types.h`, `src/game.c`, `src/events_score.c`, `src/events_actions.c`, `src/screen/blinds.c`
**Wiki reference:** https://balatrowiki.org/w/Debuffed_Cards

---

## 1. Debuffed Cards

A debuffed card has its special properties and enhancements disabled (marked with red X).

### What a debuffed card LOSES

- **Chips and multipliers:** no base chip/mult contribution, no bonus from enhancements
- **Special card abilities:** editions, enhancements, seals — all nullified
- **Joker triggers:** jokers that trigger on played/discarded/held cards won't activate from a debuffed card
- **Wild cards** revert to base suit (but still debuffed by any-suit effects)
- **Stone cards:** don't restore original suit/rank after debuff

### What a debuffed card KEEPS

- Base suit and rank for forming scoring hands
- Hand-independent joker effects (e.g., hand-type checks like Zany Joker, Mad Joker)
- Some special effects can still target debuffed cards (e.g., DNA can copy a debuffed card)

### Removing debuffs

- Rank/suit-specific debuffs: converting to another rank/suit removes it
- The Pillar / Double or Nothing debuff: modifying the enhancement via tarot card removes it
- Changing suit/rank does NOT remove these debuffs
- Adding editions/seals does NOT remove these debuffs

### Boss blinds that debuff

| Boss | Effect |
|------|--------|
| The Club | All Clubs debuffed |
| The Goad | All Spades debuffed |
| The Head | All Hearts debuffed |
| The Window | All Diamonds debuffed |
| The Plant | All face cards debuffed |
| The Pillar | Cards played this ante debuffed |
| Verdant Leaf | All cards debuffed until 1 joker sold |

### Challenge with debuff

- **Double or Nothing:** all played cards become debuffed after scoring

---

## 2. Debuffed Jokers

### Causes

- **Crimson Heart** (Showdown): random joker debuffed each hand
- **Perishable sticker:** debuffed after 5 rounds

### What a debuffed joker does NOT do

- No original function
- No edition effect (Foil/Holo/Poly)
- Cannot be targeted by Crimson Heart again (already debuffed)

### What a debuffed joker still does

- Retains full sell value
- Can be used for sell-value-based calculations (Swashbuckler, Temperance)
- Counts toward Abstract Joker (+3 mult per joker)
- Triggers Baseball Card (uncommon jokers each give X1.5 mult even if debuffed)
- Receives sell value increase from Gift Card
- Can be targeted by Madness / The Wheel of Fortune
- If held at end of Ante 8, still gains stake sticker

### Negative edition and debuffed jokers

- If a Negative joker is debuffed, the added slot still counts
- If a debuffed joker gains Negative while debuffed (e.g., Crimson Heart), the slot does NOT increase (selling it causes permanent slot loss — likely a bug)

---

## 3. Face-Down Cards

Cards drawn face-down hide rank and suit from the player.

### Mechanics

- Cards still sort correctly by rank/suit when ordering (can be used to guess)
- Played hand with face-down cards shows "???" as hand type
- Scoring and effects still work normally
- Using tarot/spectral cards on face-down cards briefly uncovers them
- Face-down is card-bounded: using Strength on a face-down face card doesn't permanently remove face-down

### Boss blinds that cause face-down

| Boss | Effect |
|------|--------|
| The House | First hand drawn face-down |
| The Fish | After each hand played, redraw face-down |
| The Mark | All face cards drawn face-down |
| The Wheel | 1 in 7 per card drawn face-down |

### Challenge with face-down

- **X-ray Vision:** 1 in 4 cards drawn face-down

---

## 4. Face-Down Jokers (Amber Acorn)

When Amber Acorn flips and shuffles jokers:

- Impossible to know which joker is which without observing during play
- Selling prices shown as "$?"
- Eternal jokers still distinguishable (cannot be sold)
- Square Joker, Half Joker, Wee Joker, Photograph distinguishable by unique shape
- DNA, Trading Card, Loyalty Card distinguishable by shaking when condition met
- Strategy: play low-level hand, identify jokers by trigger order, rearrange

---

## 5. Force-Selected Cards (Cerulean Bell)

Cerulean Bell forces 1 card to always be selected:

- Cannot deselect the forced card
- Must be included when playing/discarding/using consumables
- Modifying the card (Death, enhancement changes) does NOT release it
- Only destroying the card removes force-selection (Hanged Man, etc.)

---

## 6. Implementation Notes

- Source file: `src/util_boss.c` for per-boss debuff checking
- Card debuff check: `game_util_is_card_debuffed_by_boss()`
- Joker debuff check: per-joker debuff tracking in `g_game_state`
- Face-down state: per-card flag in card struct
- Force-selected: per-card flag in card struct, set by Cerulean Bell in `game_util_drawn_to_hand_boss_effects()`
- See also: `boss-blinds.md` for boss blind details
- See also: `card-modifiers.md` for enhancement/edition interactions
## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
