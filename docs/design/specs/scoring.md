---
type: doc
status: done
area: project
tags: [scoring]
---

# Scoring / Activation Sequence — Specification

**Current** — Scoring / Activation Sequence — Specification.
**Purpose:** Defines the exact order of operations when a hand is scored — the complete activation sequence for Boss Blinds, played cards, held-in-hand cards, Joker effects, editions, consumables, and the final score calculation. Understanding this order is essential for correct Joker implementation and player strategy.

**Source:** `src/events_score.c`, `src/events_joker_table.h`, `src/joker_effect_table.c`, `src/events_joker_table.c`, `src/joker_predicates.c`, `src/game_types.h`
**Wiki reference:** https://balatrowiki.org/w/Scoring

---

## 1. Overview

When a hand is played, the scoring system processes effects in a strict, layered order. Each step is a stage in the `automated_event_score()` coroutine (`src/events_score.c`). Joker arrangement (left-to-right position) matters — within each category, Jokers fire from left to right.

The full pipeline follows: `move → boss effects → pre-score jokers → per-card scoring → held-in-hand → independent jokers → joker editions → score calculation → glass check → end-hand/end-round jokers`.

---

## 2. Full Activation Sequence

### Stage enum (`src/events_score.c:6-48`)

```c
enum {
    SCORE_MOVE_TO_PLAYED = 200,
    SCORE_WAIT_MOVE,
    SCORE_MOVE_SCORING,
    SCORE_WAIT_SCORING,
    SCORE_BOSS_EFFECTS,
    SCORE_PRE_SCORE_NEXT_JOKER,
    SCORE_ENHANCEMENTS,
    SCORE_EDITIONS,
    SCORE_JOKER_EDITIONS,
    SCORE_CHECK_NEXT_GLASS,
    SCORE_WAIT_DISCARD,
    SCORE_MOVE_HAND_BACK,
    SCORE_WAIT_HAND_BACK,
    SCORE_END_NEXT_JOKER,
    SCORE_SCORED_ROW,
    SCORE_WAIT_SCORED_ROW,
    SCORE_PRE_SCORE_JOKER,
    SCORE_ADD_CHIPS,
    SCORE_CARD_JOKER,
    SCORE_CARD_NEXT_JOKER,
    SCORE_NEXT_CARD,
    SCORE_HAND,
    SCORE_HAND_CARD_JOKER,
    SCORE_HAND_CARD_NEXT_JOKER,
    SCORE_NEXT_CARD_HAND,
    SCORE_JOKERS,
    SCORE_NEXT_JOKER,
    SCORE_HAND_2,
    SCORE_WAIT_HAND2,
    SCORE_HAND_CARD_JOKER_2,
    SCORE_WAIT_HAND2_JOKER,
    SCORE_HAND_CARD_NEXT_JOKER_2,
    SCORE_NEXT_CARD_HAND_2,
    CHECK_GLASS_CARDS,
    DISCARD_DEALT_HAND,
    SCORE_END_PLAYED_HAND_JOKERS,
    SCORE_CHECK_IF_END_ROUND,
    SCORE_END_ROUND_JOKERS,
    SCORE_END_ROUND_NEXT_JOKER,
    SCORE_END_ROUND,
};
```

### Step-by-step flow

```
1. MOVE_TO_PLAYED
     Move selected cards from hand → played_hand
     Init Joker repeat counters (init_jokers)
     Arrange hand and played card display

2. MOVE_SCORING
     Identify scoring cards in played hand (poker hand evaluation)
     Set base chips and mult from poker hand level
     Increment hand-played stat

3. SCORED_ROW
     Animate played cards into scoring position (fanned row)

4. BOSS_EFFECTS
     The Flint: ceiling-halve base chips and base mult
     (Other bosses hook at different points — see Section 7)

5. PRE_SCORE_JOKER (per Joker, left to right)
     Jokers like: DNA, Green Joker, Vampire, Midas Mask, Ride the Bus,
     Runner, Square Joker, Spare Trousers, To Do List, Sixth Sense,
     Mail-In Rebate, Space Joker, Obelisk, Seance, Superposition, Vagabond
     (These fire once per hand, before any card scoring)

6. CARD SCORING LOOP (per scoring card, left to right)
   For each scoring card:
     a. ADD_CHIPS: base card chips (rank value + bonus chips)
     b. ENHANCEMENT: Lucky (1/5 +20 mult, 1/15 +$20), Bonus (+30 chips),
        Mult (+4 mult), Glass (×2), Gold (unlock Golden Ticket), Stone (0 chips)
     c. EDITION: Foil (+50 chips), Holographic (+10 mult), Polychrome (×1.5)
     d. CARD_JOKER: On-scored Joker effects per card (left to right)
        Smiley Face, Triboulet, Golden Ticket, 8-Ball, Wee Joker,
        Idol, Bloodstone, Ancient Joker, Photograph, Hiker, etc.
     e. Retrigger check:
        Red Seal → repeat a-d once
        Hack / Sock and Buskin / Dusk / Hanging Chad → repeat a-d
     f. Move to next scoring card, repeat from a

7. HELD-IN-HAND LOOP (per hand card, left to right)
   For each card still in hand:
     a. Steel card: ×1.5 mult
     b. HAND_JOKER: On-held Joker effects per card (left to right)
        Baron (Kings), Shoot the Moon (Queens)
     c. Retriggers: Mime, Red Seal repeat

8. INDEPENDENT JOKERS (left to right)
     Jokers that fire after all cards are scored:
     Fortune Teller, The Duo, The Trio, The Family, The Order,
     The Tribe, Blackboard, Flowerpot, Seeing Double, Matador,
     Bull, Raised Fist, Ceremonial Dagger, Joker Stencil,
     Stuntman, Ice Cream, Lava, Hit the Road, Yorick, etc.
     Hand-size check: Troubadour (from JOKER_TYPE_TROUBADOUR)

9. JOKER EDITIONS (per joker, left to right)
     Foil: +50 chips
     Holographic: +10 mult
     Polychrome: ×1.5 mult

10. CHECK IF BLIND DEFEATED
      If score >= blind: go to step 11 (held-in-hand scoring)
      If score < blind and hands remain: draw and continue
      If score < blind and no hands: discard dealt hand (lose)

11. GLASS CARD CHECK (per scoring card)
      1/4 chance per glass card to break
      On break: destroy card, trigger Glass Joker / Canio

12. DISCARD DEALT HAND
      Plasma Deck: balance chips and mult (step 13)
      Calculate final score: chips × mult
      Shrink played cards, clear scoring state

13. (WITHIN DISCARD_DEALT_HAND) PLASMA BALANCE
      Only if Plasma Deck:
        product = chips × mult
        balanced = sqrt(product)
        chips = balanced, mult = balanced
        Final score = balanced × balanced

14. MOVE_HAND_BACK
      Discard played cards
      Arrange hand positions
      Reposition hand display

15. END_PLAYED_HAND_JOKERS (per Joker, left to right)
      joker_run_end_hand_effect for each Joker
      (e.g. business card payout, baron held-in-hand xmult)

16. CHECK_IF_END_ROUND
      The Arm: level-down poker hand
      The Eye: mark hand type as used
      The Mouth: lock hand type
      The Ox: zero money if most-played hand
      Increment hands_played_in_round
      If blind not beaten and hands remain: draw and start new hand
      If blind beaten or no hands remain: continue

17. END_ROUND_JOKERS (per Joker, left to right)
      Gros Michel (1/6 break), Cavendish (1/1000 break), Popcorn (decay),
      Rocket (+$2 on boss), Delayed Grat ($2/discard, no discards used),
      Egg (+$3 sell), Madness (+×0.5, destroy random), Gift Card (+$1 sell),
      Turtle Bean (-1 hand size, destroy at 0), Campfire (reset on boss),
      To Do List (reroll), Ancient Joker (reroll suit)

18. END_ROUND
      Return from coroutine
```

---

## 3. Joker Trigger Types

### Enum (`src/events_joker_table.h:7-17`)

```c
enum JokerTrigger {
    JE_TRIGGER_NONE            = 0,
    JE_TRIGGER_PRE_SCORE       = 1,   // Before card scoring
    JE_TRIGGER_ON_SCORED_CARD  = 2,   // Per scored card
    JE_TRIGGER_ON_HAND_CARD    = 4,   // Per held-in-hand card
    JE_TRIGGER_INDEPENDENT     = 8,   // After all cards scored
    JE_TRIGGER_END_HAND        = 16,  // After hand ends (before draw)
    JE_TRIGGER_END_ROUND       = 32,  // End of round
    JE_TRIGGER_INIT            = 64   // Init repeat counters
};
```

### Trigger category table

| Type | Enum | When | Examples |
|------|------|------|----------|
| On Blind Select | — | When a blind is selected | Marble Joker, Burglar, Riff-Raff, Cartomancer, Luchador, Chicot |
| Pre-score | `JE_TRIGGER_PRE_SCORE` | Before card scoring starts, per hand | DNA, Vampire, Midas Mask, Green Joker, Ride the Bus, To Do List, Runner, Square Joker, Spare Trousers, Sixth Sense, Space Joker, Obelisk, Superposition, Seance, Vagabond |
| On Scored Card | `JE_TRIGGER_ON_SCORED_CARD` | Per scoring card, left to right | Smiley Face, Triboulet, Bloodstone, Ancient Joker, Hiker, Photograph, Golden Ticket, 8 Ball, Wee Joker, The Idol, Walkie Talkie, Rough Gem, Arrowhead, Onyx Agate, Seltzer |
| On Held Card | `JE_TRIGGER_ON_HAND_CARD` | Per held-in-hand card, left to right | Baron (Kings), Shoot the Moon (Queens) |
| Retrigger | `JE_TRIGGER_ON_SCORED_CARD` + `JE_TRIGGER_INIT` | Retriggers a card's full scoring | Hack (2-5), Sock and Buskin (face cards), Dusk (final hand), Hanging Chad (first card 2×) |
| Independent | `JE_TRIGGER_INDEPENDENT` | After all cards scored, per joker | Fortune Teller, The Duo, The Trio, The Family, The Order, The Tribe, Blackboard, Flowerpot, Seeing Double, Matador, Bull, Raised Fist, Joker Stencil, Stuntman, Ice Cream, Lava, Hit the Road, Yorick, Troubadour, Card Sharp |
| End of Hand | `JE_TRIGGER_END_HAND` | After hand ends, before next draw | Business Card, Reserved Parking, etc. |
| End of Round | `JE_TRIGGER_END_ROUND` | After round ends (hand limit or blind beaten) | Gros Michel, Cavendish, Popcorn, Rocket, Delayed Grat, Egg, Madness, Gift Card, Turtle Bean, To Do List (reroll), Ancient Joker (reroll), Campfire, etc. |
| Economy | — | End of round or on conditions | Rocket (boss), Golden ($4/round), To the Moon (interest), Satellite ($ per planet) |
| Passive | — | Always active or one-time | Splash, Pareidolia, Four Fingers, Shortcut, Luchador, Chicot, Swashbuckler, Abstract Joker |

### Dispatch functions

| Function | File | Purpose |
|----------|------|---------|
| `joker_run_pre_score_effect()` | `joker_run_table.c` | Table-driven pre-score dispatch |
| `joker_run_card_effect()` | `joker_run_table.c` | Table-driven on-scored card dispatch |
| `joker_run_hand_card_effect()` | `joker_run_table.c` | Table-driven on-held card dispatch |
| `joker_run_independent_effect()` | `joker_run_table.c` | Table-driven independent joker dispatch |
| `joker_run_end_hand_effect()` | `joker_run_table.c` | Table-driven end-of-hand dispatch |
| `joker_run_end_round_effect()` | — | Direct code, per-joker cases in events_score.c end-round stage |
| `joker_eval_predicate()` | `joker_predicates.c` | Predicate evaluation (hand-contains, suit, rank, etc.) |
| `joker_run_again()` | `joker_run_table.c` | Retrigger logic for scoring cards |

---

## 4. Card Modifier Processing Order

For each scoring card, modifiers fire in this exact order:

```
1. Base chips (rank value + bonus chips from level)
2. Enhancement effect
   → Bonus (+30 chips)
   → Mult (+4 mult)
   → Glass (×2 mult on scored)
   → Lucky (1/5 +20 mult, 1/15 +$20)
   → Stone (0 chips, no rank/suit)
   → Gold (unlock Golden Ticket)
   → Steel (×1.5 mult, held in hand only — fires in hand loop, not scoring loop)
   → Wild (wild suit for suit checks, fires via joker predicates)
3. Seal effect (Red Seal = retrigger, Blue Seal = planet, Gold Seal = $3, Purple Seal = spectral)
   → Red Seal: retriggers this card's full scoring (steps 1-4) once additional time
4. Edition effect
   → Foil (+50 chips)
   → Holographic (+10 mult)
   → Polychrome (×1.5 mult)
5. On-scored Joker effects (left to right per joker)
6. Retrigger loop:
   a. Red Seal (if present, triggers first)
   b. Hack / Sock and Buskin / Dusk / Hanging Chad
   c. Each retrigger repeats steps 1-5 fully
```

---

## 5. Joker Scoring Order Details

### Left-to-right matters
- Jokers fire **left to right** within every category
- For on-scored Jokers (step 6d), ALL jokers check the same card before moving to the next card
- Additive mult (+) fires before multiplicative mult (×) for optimal scoring:
  - Place +Mult jokers to the **left** of ×Mult jokers
- Same principle for held-in-hand Jokers

### Edition timing
- Card editions (Foil/Holo/Poly) fire during card scoring (step 6c)
- Joker editions fire during the independent joker phase (step 9) — Foil/Holo before the joker's ability, Poly after
- The actual code processes joker editions as **separate stage** after independent effects for the current joker

### Retrigger order
- Red Seal fires **before** Joker-based retriggers
- Multiple retriggers stack **additively**
- Retriggers are consumed via `repeat` counter (initialized by `JE_TRIGGER_INIT`, decremented during scoring)
- Hanging Chad retriggers the **first scoring card** 2 additional times

---

## 6. Retrigger Mechanics

### How retriggers work

A retrigger causes a card's full scoring sequence to repeat:

```
Card activation:
  chips → enhancement → edition → on-scored jokers
                ↓
        Red Seal retrigger (if present)
                ↓
        Hack / Sock and Buskin / Dusk / Hanging Chad
                ↓
        Each retrigger = full repeat of card scoring
```

### Repeat counter (`src/events_score.c:51-73`)

```c
void automated_event_score_init_jokers()
```

Called at the start of scoring and after each card completes. For jokers with `JE_TRIGGER_INIT`, sets `joker.repeat`:
- `pred_arg0` = base repeat count (0 or 1 typically)
- If `pred_arg1 == 1`: repeat = 1 if `param1 > 0` else 0 (conditional retrigger)

Repeat count is decremented each time a retrigger fires. When it reaches 0, the joker stops retriggering for that card.

### Retrigger jokers

| Joker | Effect | Condition |
|-------|--------|-----------|
| **Hack** | Retriggers 2s, 3s, 4s, 5s | Card rank in 2-5 range |
| **Sock and Buskin** | Retriggers face cards | Card is face (K/Q/J) |
| **Dusk** | Retriggers final hand of round | `hands_played_in_round == current_hands - 1` |
| **Hanging Chad** | Retriggers first scoring card 2× | Card is first scoring card (`JP_FIRST_SCORING`) |
| **Mime** | Retriggers held-in-hand effects | Card in hand with scored effect (Steel, Baron, etc.) |
| **Red Seal** | Retriggers entire card scoring | Card has `CARD_SEAL_RED` |

### Mime specifics
- Mime retriggers **held-in-hand card effects only** (Steel, Baron, Shoot the Moon)
- Mime does **NOT** retrigger editions or base chips of held cards
- Mime fires in the `SCORE_HAND_CARD_JOKER` stage (step 7)

### Dusk specifics
- Dusk retriggers the **last hand** of the round (when `hands_played_in_round == current_hands - 1`)
- Uses `JP_GLOBAL_HANDS_EQ_0` predicate with `hack_first_hand` setting: `pred_arg0 = 0`

---

## 7. Boss Blind Effects During Scoring

Boss abilities hook into the scoring pipeline at these points:

| Hook | Location | Bosses |
|------|----------|--------|
| Boss application | `game_apply_boss_effect()` — before round starts | The Manacle (-1 hand size), Amber Acorn (shuffle jokers) |
| Round start | `game_start_ingame()` | The Needle (1 hand), The Water (0 discards) |
| Press PLAY | `game_util_press_play_boss_effects()` — before scoring | The Pillar (debuff played), Verdant Leaf (debuff all), The Fish (face down), Crimson Heart (debuff joker), The Tooth (-$1/card), The Hook (discard 2) |
| Score stage | `SCORE_BOSS_EFFECTS` in `events_score.c:150` | **The Flint** (halve chips and mult) |
| End hand | `SCORE_CHECK_IF_END_ROUND` in `events_score.c:1244` | **The Arm** (level-down), **The Eye** (mark hand type), **The Mouth** (lock hand type), **The Ox** (zero money) |
| Pre-draw | `game_util_drawn_to_hand_boss_effects()` — after draw | Cerulean Bell (force selected), The Fish (face down), The Mark (face cards), The Wheel (1/7 face down), The House (first hand face down) |

### Chicot interaction
- Chicot disables all boss effects
- Checked at every hook point: `game_util_has_joker_type(JOKER_TYPE_CHICOT)`
- In scoring pipeline, checked at `SCORE_BOSS_EFFECTS` (step 4) — skips Flint halving
- Also checked at `SCORE_CHECK_IF_END_ROUND` — skips Arm/Eye/Mouth/Ox effects

See `boss-blinds.md` for full boss specifications.

---

## 8. Debuffed Cards

- Debuffed cards have **all modifier effects disabled** (enhancement, seal, edition)
- Debuffed cards still add their base chips (if playing rank cards) — but Stone cards add 0
- Exception: **Negative edition** still provides +1 Joker slot bonus
- Exception: **Stone cards** still have no rank/suit (they just don't score chips)
- Debuffed **Wild cards** are treated as their original suit
- Debuffed **Jokers** retain sell value but their ability does not trigger
- Debuff is checked per-card: `card->debuffed` flag is set by boss effects (`game_util_is_card_debuffed_by_boss`)

### Debuff checks in scoring

```c
// Enhancement/edition skipped if debuffed (events_score.c:528-531)
if (g_game_state.played_hand.cards[...]->debuffed) {
    AUTO_EVENT_GO_TO_STAGE(SCORE_NEXT_CARD)
}

// Joker debuff check (events_score.c:172)
if (!game_util_is_joker_debuffed(&g_game_state.boss, joker_index)) { ... }
```

---

## 9. Plasma Deck

The Plasma Deck modifies the final score calculation. Applied at `DISCARD_DEALT_HAND` stage (`events_score.c:1142-1152`):

```c
if (g_game_state.modifiers.plasma_balance_scoring) {
    double product = (double)chips * (double)mult;
    uint32_t balanced = (uint32_t)sqrtf((float)product);
    chips = balanced;
    mult = balanced;
}
// Final score = chips * mult = balanced * balanced
```

### Plasma Deck rules
- Fires **after** all joker effects, edition bonuses, and card scoring
- Chips and mult are averaged: `average = sqrt(chips * mult)`
- Both become the average value
- Final score = `average × average` (since chips == mult)
- Blind size is **doubled** (×2 base, applied at blind generation)
- Set by `g_game_state.modifiers.plasma_balance_scoring = true` at run start

---

## 10. Implementation Status

### ✅ Correct (matching wiki)

| Attribute | Status |
|-----------|--------|
| Boss effects fire before card scoring | ✓ `SCORE_BOSS_EFFECTS` before card loop |
| Pre-score jokers fire before card loop | ✓ `SCORE_PRE_SCORE_JOKER` loop before card loop |
| Card scoring: chips → enhancement → edition → on-scored jokers | ✓ Steps 6a-6d |
| Jokers fire left-to-right | ✓ Iteration over joker array in order |
| Red Seal retrigger fires before joker retriggers | ✓ Checked in `SCORE_CARD_NEXT_JOKER` before joker retrigger count |
| Held-in-hand scoring after played cards | ✓ `SCORE_HAND` after `SCORE_CARD` loop completed |
| Independent jokers fire after held-in-hand | ✓ `SCORE_JOKERS` stage after `SCORE_HAND_2` complete |
| Joker editions fire per-joker | ✓ `SCORE_JOKER_EDITIONS` after independent effect |
| Plasma Deck balance at final score | ✓ In `DISCARD_DEALT_HAND` stage |
| The Flint halves base chips/mult | ✓ `SCORE_BOSS_EFFECTS` |
| Glass card break check | ✓ `CHECK_GLASS_CARDS` after all scoring |
| Debuffed cards skip modifiers | ✓ Checked per-card in enhancement/edition stages |

### ❌ Gaps (not yet implemented)

#### Gap 1: Observatory voucher — Planet cards in consumables give ×1.5 Mult

**Per wiki:** The Observatory voucher causes each Planet card in the consumables area to give ×1.5 Mult for its corresponding poker hand.

**Current code:** No consumable-based scoring step exists. The `SCORE_JOKERS` → `DISCARD_DEALT_HAND` pipeline has no iteration over consumable items for scoring bonuses.

**Fix required:** After the independent joker phase (step 8), before Plasma Deck balance (step 13), add a consumable scan stage. For each Planet card in `g_game_state.consumables`, if the hand type matches `g_game_state.scoring.current_poker_hand`, apply ×1.5 Mult.

Affected area: `events_score.c` — new stage between `SCORE_JOKERS` and `DISCARD_DEALT_HAND`.

#### Gap 2: Red Seal retrigger missing for held-in-hand cards

**Per wiki:** Red Seal retriggers held-in-hand effects (Steel, Baron, etc.) the same way it retriggers scoring card effects.

**Current code:** `events_score.c:SCORE_HAND` (step 7) iterates over hand cards and checks for Steel enhancement. `SCORE_HAND_CARD_JOKER` checks Baron/Shoot the Moon per card. But the `SCORE_NEXT_CARD_HAND` stage (`events_score.c:822-836`) checks `SCORE_PARAM_HAND_CARD_REPEAT` (which is consumed by Mime) — there is no Red Seal check in the hand card loop, unlike the scoring card loop (`SCORE_CARD_NEXT_JOKER` at line 730).

**Fix:** In `SCORE_NEXT_CARD_HAND`, add a Red Seal check analogous to the one in `SCORE_CARD_NEXT_JOKER`:

```c
int hcidx = ...; // current hand card index
if (hcidx >= 0 &&
    g_automated_event->params[SCORE_PARAM_SCORING_CARD_REPEAT] == 0 &&
    g_game_state.hand.cards[hcidx]->seal == CARD_SEAL_RED)
{
    g_automated_event->params[SCORE_PARAM_SCORING_CARD_REPEAT] = 1;
    AUTO_EVENT_GO_TO_STAGE(SCORE_HAND)
}
```

#### Gap 3: Retrigger jokers on held-in-hand cards limited to Mime

**Per wiki:** Hack, Sock and Buskin, Dusk, and Hanging Chad should NOT retrigger held-in-hand cards (they only trigger on played/scored cards). However, other retrigger-like effects (like Dusk reducing to 0 hands) could theoretically affect hand card processing. Currently only Mime is implemented for hand card retriggers.

**Current status:** Only `joker_run_hand_card_again()` exists for Mime. Other jokers' held-in-hand retriggers are unhandled — this is correct per wiki (only Mime retriggers held-in-hand).

#### Gap 4: Challenge rule: chip-dollar cap not verified against wiki behavior

**Current code:** `events_score.c:1155-1170` implements `CHALLENGE_RULE_CHIPS_DOLLAR_CAP` — chips capped at `money × 10`, mult capped at `money`. This should be verified against wiki challenge specifications.

---

## 11. Implementation Notes

### Source files

| File | Purpose |
|------|---------|
| `src/events_score.c` | Main scoring coroutine (`automated_event_score()`) |
| `src/events_joker_table.h` | `JokerTrigger` enum, `JokerPredicate` enum, `JokerEffect` struct |
| `src/joker_effect_table.c` | `g_joker_effects[]` — table of all joker effect definitions |
| `src/events_joker_table.c` | `joker_run_card_effect()`, `joker_run_independent_effect()`, etc. |
| `src/joker_predicates.c` | `joker_eval_predicate()` — predicate evaluation |
| `src/automated_events.c` | Coroutine engine, `AUTO_EVENT_*` macros |
| `src/game_types.h` | Shared game state type definitions (`struct GameState`) |

### Key scoring state variables

| Variable | Type | Purpose |
|----------|------|---------|
| `g_game_state.scoring.current_base_chips` | `uint32_t` | Accumulated chips |
| `g_game_state.scoring.current_base_mult` | `uint32_t` | Accumulated mult |
| `g_game_state.scoring.current_xmult` | `double` | Multiplicative mult accumulator (double since #1067) |
| `g_game_state.scoring.score` | `double` | Running total score |
| `g_game_state.scoring.scoring_card_count` | `int` | Number of scoring cards in played hand |
| `g_game_state.scoring.current_poker_hand` | `int` | Poker hand type of current hand |
| `g_game_state.hand_score_display` | `struct HandScoreDisplay` | Visual score HUD state |
| `g_game_state.modifiers.plasma_balance_scoring` | `bool` | Plasma deck flag |

### Per-joker param storage

Joker scaling values are stored in `joker.param1` (×100 scale):
- **Additive mult**: `param1` = mult × 10 (e.g., +4 mult = param1=40)
- **Multiplicative mult**: `param1` = (xmult - 1) × 100 (e.g., ×1.5 = param1=50, ×3 = param1=200)
- **Chips**: `param1` = chips (e.g., +50 chips = param1=50)
- **Money**: `param1` = dollars (e.g., +$4 = param1=4)

### Cross-references

- `poker-hands.md` — hand detection and base chip/mult values
- `card-modifiers.md` — enhancement, edition, seal effects
- `boss-blinds.md` — boss blind effects during scoring
- `joker-grid.md` — joker layout on the game screen
- `joker-effect-table` — per-joker trigger type, predicate, and action mapping

### Common pitfalls

1. **Flint vs Chicot**: Chicot check at `SCORE_BOSS_EFFECTS` is a no-op branch — must ensure no Flint halving when Chicot is present
2. **Retrigger counter reset**: `automated_event_score_init_jokers()` is called at start of scoring and after each card. Jokers that maintain state across retriggers need their state in `param1`, not in `repeat`
3. **Mime vs Red Seal**: Mime fires during `SCORE_HAND_CARD_JOKER` and uses the `repeat` counter. Red Seal (not implemented for hand cards, see Gap 2) should fire at `SCORE_HAND` level
4. **Glass break timing**: Glass breaks after all scoring and Plasma Balance — the score is already finalized. Break only affects Joker state (Canio, Glass Joker) for future hands
5. **Debuffed card chip contribution**: Debuffed cards still contribute base rank chips — but if a suit/rank debuff means the card isn't in the scoring hand (e.g., debuffed Club when playing Flush of Spades), the card isn't in the scoring list at all

---

## 12. Testing Notes

### Verification checklist

#### Core sequence
- [ ] Boss effects fire before pre-score jokers
- [ ] Pre-score jokers fire before card scoring
- [ ] Card scoring: chips → enhancement → seal → edition → on-scored jokers
- [ ] Jokers fire left-to-right within each category
- [ ] Red Seal retriggers card scoring once
- [ ] Retrigger jokers (Hack, Sock and Buskin, Dusk, Hanging Chad) consume repeat count
- [ ] Held-in-hand cards score after played cards
- [ ] Independent jokers fire after held-in-hand
- [ ] Joker editions fire per joker after independent effects
- [ ] Glass break check fires after all scoring
- [ ] Plasma Deck balance fires before final score
- [ ] End-of-round jokers fire after hand limit or blind defeat

#### Retrigger mechanics
- [ ] Red Seal fires before joker retriggers
- [ ] Hack retriggers 2s/3s/4s/5s
- [ ] Sock and Buskin retriggers face cards
- [ ] Dusk retriggers final hand only
- [ ] Hanging Chad retriggers first scoring card 2×
- [ ] Mime retriggers held-in-hand effects
- [ ] Mime does NOT retrigger editions or base chips
- [ ] Repeat counters properly reset between cards

#### Debuff
- [ ] Debuffed cards skip enhancement/seal/edition
- [ ] Debuffed cards still contribute base chips (if scoring)
- [ ] Debuffed jokers do not trigger abilities
- [ ] Debuffed jokers retain sell value
- [ ] Negative edition works on debuffed jokers
- [ ] Wild cards show original suit when debuffed

#### Plasma Deck
- [ ] sqrt(chips × mult) applied before final score
- [ ] Both chips and mult become the average
- [ ] Final score = average × average
- [ ] Blind size doubled at generation

#### Boss interaction
- [ ] The Flint halves base chips and mult each hand
- [ ] Chicot disables all boss effects in scoring
- [ ] The Arm levels down poker hand after scoring
- [ ] The Eye marks hand type after scoring

#### Edge cases
- [ ] Gold Seal ($3) fires during card scoring
- [ ] Blue Seal (planet card) fires during card scoring
- [ ] Lucky card (+20 mult, 1/5) and Lucky Cat scaling
- [ ] Glass card + retrigger: both triggers can break
- [ ] Steel card in hand with Mime retrigger works
- [ ] Debuffed + Red Seal: seal does not retrigger (card is debuffed)

---

*Generated 2026-07-27. Wiki reference: https://balatrowiki.org/w/Scoring*

## See Also
- [[docs/feature-parity|Feature Parity]]
- [[docs/architecture/game-systems|Game Systems]]
- [[docs/architecture/c-api-reference|C API Reference]]
