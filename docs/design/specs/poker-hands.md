---
type: doc
status: done
area: project
tags: [poker,hands]
---

# Poker Hands — Specification

**Current** — Poker Hands — Specification.
**Purpose:** Defines all 13 poker hands (10 regular + 3 secret), their base chips/mult values, detection rules, leveling system via Planet cards, scoring rules, and implementation status.

**Source:** `src/game_types.h:660-680` (enum), `src/game_state.c:104-142` (base values), `src/game_data.c:72-87` (names), `src/game_data.c:242-255` (planet types), `src/events_score.c` (scoring/detection), `src/input/input_game.c:294` (hand eval), `src/screen/runinfo.c` (display)

**Wiki reference:** https://balatrowiki.org/w/Poker_hands

---

## 1. Enum & Types

### Poker hand enum (`src/game_types.h:660-680`)

```c
#define GAME_POKER_HAND_NONE            0
#define GAME_POKER_HAND_HIGH_CARD       1
#define GAME_POKER_HAND_PAIR            2
#define GAME_POKER_HAND_TWO_PAIR        3
#define GAME_POKER_HAND_THREE_OF_A_KIND 4
#define GAME_POKER_HAND_STRAIGHT        5
#define GAME_POKER_HAND_FLUSH           6
#define GAME_POKER_HAND_FULL_HOUSE      7
#define GAME_POKER_HAND_FOUR_OF_A_KIND  8
#define GAME_POKER_HAND_STRAIGHT_FLUSH  9
#define GAME_POKER_HAND_FIVE_OF_A_KIND  10
#define GAME_POKER_HAND_FLUSH_HOUSE     11
#define GAME_POKER_HAND_FLUSH_FIVE      12

#define GAME_POKER_HAND_COUNT           13
```

Enum values double as priority order — lower-numbered hands are weaker. Hand detection selects the highest-numbered (strongest) matching hand type.

### Data structures (`src/game_types.h:797-802`)

```c
struct PokerHandTable {
    int poker_hand_base_chips[GAME_POKER_HAND_COUNT];
    int poker_hand_base_mult[GAME_POKER_HAND_COUNT];
    int poker_hand_level[GAME_POKER_HAND_COUNT];
};
```

Embedded in `struct GameState` at `game_types.h:1252` as `g_game_state.poker_hands`.

### Planet type struct (`src/game_types.h:251-258`)

```c
struct PlanetType {
    uint16_t type;
    const char *name;
    uint16_t poker_hand;   // GAME_POKER_HAND_* this planet upgrades
    int mult, chips;       // per-level bonus (mult bonus, chips bonus)
    int u, v;              // atlas coordinates
};
```

---

## 2. Full Poker Hands Table

| # | Hand | Base Chips | Base Mult | Planet Card | Planet Bonus per Level | Cards Needed | Example |
|---|------|-----------|----------|-------------|----------------------|-------------|---------|
| 0 | None | 0 | 0 | — | — | No valid hand | — |
| 1 | High Card | 5 | 1 | Pluto | +10 Chips, +1 Mult | Highest rank when no other hand | Ace high |
| 2 | Pair | 10 | 2 | Mercury | +15 Chips, +1 Mult | 2 matching ranks | 9♠ 9♥ |
| 3 | Two Pair | 20 | 2 | Uranus | +20 Chips, +1 Mult | 2 + 2 matching ranks | 9♠ 9♥ 5♦ 5♣ |
| 4 | Three of a Kind | 30 | 3 | Venus | +20 Chips, +2 Mult | 3 matching ranks | 9♠ 9♥ 9♦ |
| 5 | Straight | 30 | 4 | Saturn | +30 Chips, +3 Mult | 5 consecutive ranks | 9♠ 8♥ 7♦ 6♣ 5♠ |
| 6 | Flush | 35 | 4 | Jupiter | +15 Chips, +2 Mult | 5 same suit | A♥ K♥ Q♥ J♥ 10♥ |
| 7 | Full House | 40 | 4 | Earth | +25 Chips, +2 Mult | 3 + 2 matching ranks | 9♠ 9♥ 9♦ 5♣ 5♠ |
| 8 | Four of a Kind | 60 | 7 | Mars | +30 Chips, +3 Mult | 4 matching ranks | 9♠ 9♥ 9♦ 9♣ |
| 9 | Straight Flush | 100 | 8 | Neptune | +40 Chips, +4 Mult | 5 consecutive, same suit | 9♥ 8♥ 7♥ 6♥ 5♥ |
| 10 | Five of a Kind | 120 | 12 | Planet X | +35 Chips, +3 Mult | 5 same rank (secret) | 9♠ 9♥ 9♦ 9♣ 9♠* |
| 11 | Flush House | 140 | 14 | Ceres | +40 Chips, +4 Mult | 3 + 2 same rank, same suit (secret) | 9♥ 9♥ 9♥ 5♥ 5♥ |
| 12 | Flush Five | 160 | 16 | Eris | +50 Chips, +3 Mult | 5 same rank, same suit (secret) | 9♥ 9♥ 9♥ 9♥ 9♥ |

*Note:* Hand order listed in priority order (higher # beats lower #). Royal Flush is equivalent to Straight Flush for hand detection and leveling (see section 3 for detection rules).

### Planet type registry (`src/game_data.c:242-255`)

Indexed by `PLANET_TYPE_*` enum value:

```c
struct PlanetType g_planet_types[PLANET_TYPE_COUNT] = {
    { PLANET_TYPE_PLUTO   , "Pluto",    GAME_POKER_HAND_HIGH_CARD,       1, 10, 8, 3},
    { PLANET_TYPE_MERCURY , "Mercury",  GAME_POKER_HAND_PAIR,            1, 15, 0, 3},
    { PLANET_TYPE_URANUS  , "Uranus",   GAME_POKER_HAND_TWO_PAIR,        1, 20, 6, 3},
    { PLANET_TYPE_VENUS   , "Venus",    GAME_POKER_HAND_THREE_OF_A_KIND, 2, 20, 1, 3},
    { PLANET_TYPE_SATURN  , "Saturn",   GAME_POKER_HAND_STRAIGHT,        3, 30, 5, 3},
    { PLANET_TYPE_JUPITER , "Jupiter",  GAME_POKER_HAND_FLUSH,           2, 15, 4, 3},
    { PLANET_TYPE_EARTH   , "Earth",    GAME_POKER_HAND_FULL_HOUSE,      2, 25, 2, 3},
    { PLANET_TYPE_MARS    , "Mars",     GAME_POKER_HAND_FOUR_OF_A_KIND,  3, 30, 3, 3},
    { PLANET_TYPE_NEPTUNE , "Neptune",  GAME_POKER_HAND_STRAIGHT_FLUSH,  4, 40, 7, 3},
    { PLANET_TYPE_PLANET_X, "Planet X", GAME_POKER_HAND_FIVE_OF_A_KIND,  3, 35, 9, 2},
    { PLANET_TYPE_CERES   , "Ceres",    GAME_POKER_HAND_FLUSH_HOUSE,     4, 40, 8, 2},
    { PLANET_TYPE_ERIS    , "Eris",     GAME_POKER_HAND_FLUSH_FIVE,      3, 50, 3, 2},
};
```

---

## 3. Hand Detection Rules

### Base detection (`src/events_score.c` — `hand_calculate()`)

- Hand detection uses **best-hand logic**: higher-priority hands take precedence regardless of level
- The hand type is determined by evaluating played cards against each hand type in priority order (highest to lowest)
- Only played cards (moved from hand to `played_hand`) are considered for hand shape detection
- Card order in the played hand does **not** affect hand type

### Exclusion rules

| Rule | Applies |
|------|---------|
| Four of a Kind is NOT considered as containing Two Pair | 4oak is pure 4oak |
| Five of a Kind does NOT contain Two Pair or Full House | 5oak is pure 5oak |
| Straight can wrap around (A-2-3-4-5, Broadway) | Ace is low or high |
| A-2-3-4-5 is the lowest Straight (not a Straight at all if detection requires A high) | Ace low valid |
| 10-J-Q-K-A is the highest Straight (Royal Flush candidate) | Ace high |

### Royal Flush detection

- Royal Flush is NOT a separate hand type
- Detected as a Straight Flush where all 5 cards are rank **10 or higher** (10, J, Q, K, A)
- Royal Flush shares its hand level with Straight Flush (Neptune upgrades both)
- If Four Fingers joker is active, Royal Flush still requires 5 specific ranks (4-card Royal impossible)

### Secret hand detection

- Flush Five: detected when 5 cards have the same rank AND same suit
- Flush House: detected when hand is both a Full House AND a Flush (3+2 same rank, all same suit)
- Five of a Kind: detected when 5 cards have identical rank (requires deck modification to have 5+ copies of a rank)
- Secret hands require **deck modification** (Stone cards, steel, tarot rank changes, DNA copies, etc.) — impossible with standard 52-card deck

### Four Fingers joker interaction

With Four Fingers joker active:
- Flushes can be made with 4 cards (same suit)
- Straights can be made with 4 cards (4 consecutive ranks)
- Royal Flush still requires all 5 specific ranks (4-card incomplete Royal does not detect)
- Secret hands (Flush Five, Flush House, Five of a Kind) are unaffected by Four Fingers

---

## 4. Leveling System

### Initial values (`src/game_state.c:104-142`)

All hands start at level 1:

| Hand | Base Chips | Base Mult |
|------|-----------|----------|
| None | 0 | 0 |
| High Card | 5 | 1 |
| Pair | 10 | 2 |
| Two Pair | 20 | 2 |
| Three of a Kind | 30 | 3 |
| Straight | 30 | 4 |
| Flush | 35 | 4 |
| Full House | 40 | 4 |
| Four of a Kind | 60 | 7 |
| Straight Flush | 100 | 8 |
| Five of a Kind | 120 | 12 |
| Flush House | 140 | 14 |
| Flush Five | 160 | 16 |

### Level formula

```
current_chips = base_chips + (level - 1) * planet_chips_bonus
current_mult  = base_mult  + (level - 1) * planet_mult_bonus
```

Where `planet_chips_bonus` and `planet_mult_bonus` are taken from the `PlanetType` entry for the hand's associated Planet card.

### Level bounds

- **Minimum level:** 1 (The Arm cannot reduce below 1; level-down caps at 1)
- **Maximum level:** None (unbounded)
- Level resets each new run (fresh `PokerHandTable` initialization in `game_state.c`)

### Royal Flush and Straight Flush sharing

- Royal Flush is equivalent to Straight Flush for leveling purposes
- Upgrading Straight Flush (Neptune) upgrades the hand that Royal Flush uses
- Neptune's `poker_hand` field points to `GAME_POKER_HAND_STRAIGHT_FLUSH`

---

## 5. Secret Hands

### Visibility

- Flush Five, Flush House, and Five of a Kind are initially **hidden** (not displayed in Run Info)
- Secret hands appear in Run Info after being played **once** in the current run
- Their Planet cards (Eris, Ceres, Planet X) only become available in the shop after the corresponding hand has been played at least once
- Despite being "secret", **Black Hole** (Spectral card) upgrades them even before they are unlocked — the upgrade applies to all `poker_hand_level[]` entries regardless of visibility

### Requirements

Secret hands are impossible with a standard 52-card deck (no duplicate suits per rank, no 5-of-a-kind possible). Feasible only with:
- **Stone cards** (no rank/suit — count toward hand size but not toward detection directly)
- **Steel/Gold/Glass cards** created via tarot enhancements
- **Rank changes** via Strength, Death, The Magician, etc.
- **Card copying** via DNA joker, Death tarot, etc.
- **Deck modification** via Hanged Man (remove cards to concentrate ranks)
- **Erratic Deck** (randomized ranks and suits may produce duplicates)

---

## 6. Scoring Rules

### Card scoring

- Only cards relevant to the hand are scored (exception: Splash joker scores **all** played cards)
- Extra cards beyond the hand are not scored but can trigger non-scoring effects (debuffs, held-in-hand triggers like Steel/Mime, Gold, etc.)
- **Five-card hands** (Straight, Flush, Full House, Straight Flush, Flush Five, Flush House) require all 5 cards to be scored — all 5 count toward chips
- **Non-five-card hands** (Pair, Three of a Kind, Four of a Kind, Five of a Kind) only score the cards that constitute the hand (e.g., a Pair scores 2 cards, the other 3 played cards are not scored)
- **High Card** scores only the highest card (single card scored)
- **Two Pair** scores all 4 cards in the two pairs

### Suit and rank interactions

- **Wild cards** count as every suit simultaneously (useful for Flushes)
- **Stone cards** always score even when not part of the hand (they have no rank/suit and cannot form hand shapes, but contribute chips when scored)
- **Debuffed cards** cannot be scored even if they would otherwise be part of the hand
- **Glass cards** break after scoring (if unlucky)

### Scoring chain

1. Current hand type determined (`hand_calculate()` in `events_score.c`)
2. `current_base_chips` = `poker_hand_base_chips[hand_type]` (derived from level: `max(s_chips + l_chips*(level-1), 0)`)
3. `current_base_mult` = `poker_hand_base_mult[hand_type]` (derived from level: `max(s_mult + l_mult*(level-1), 1)`)
4. Individual scored cards contribute their rank chips + enhancement chips
5. Joker effects apply during relevant trigger phases (see `scoring.md`)
6. Final score = `current_base_chips * current_base_mult` (approximately; see `scoring.md` for full chain)

---

## 7. Implementation Notes

### Hand detection entry point

`input/input_game.c:294` — `game_util_detect_poker_hand()` is called from `input_game.c` when the player presses play. The detected hand is stored in `g_game_state.scoring.current_poker_hand`.

The detection flow:
1. Player selects cards in hand
2. Player presses Cross (play)
3. `input_game.c` calls `game_util_detect_poker_hand()` which evaluates `played_hand` against all hand types
4. Results stored in `g_game_state.scoring.current_poker_hand`
5. `current_base_chips` and `current_base_mult` are set from `PokerHandTable` + level bonus
6. Scoring coroutine begins in `automated_event_score()`

### Hand type display

- **Run Info screen** (`screen/runinfo.c:195-197`): lists all visible hands with level, chips, mult
- **Sidebar** (`ui/sidebar.c:190-192`): compact hand level display during gameplay
- **Scoring popup** (`ui/ui_scoring.c:115`): hand type name shown during score calculation
- **In-game HUD** (`screen/ingame.c:318,651`): current hand name shown when playing cards
- **UI tooltip** (`ui/ui.c:2045`): hand name + level in info tooltips

### Level modification

- **Planet cards** (`events_actions.c:804-824`): add chips/mult based on `PlanetType` bonuses
- **The Arm** (`events_score.c:1256`): subtracts chips/mult (level-down, min 1)
- **Black Hole** (`events_actions.c:181-188`): upgrades all hands, including secret hands
- **Vagabond** tarot-bypass: no direct level effect

### Files to modify

| Change | File |
|--------|------|
| Add new hand type | `game_types.h` (enum + count), `game_data.c` (names), `game_state.c` (base values), `game_data.c` (planet type) |
| Modify detection logic | `events_score.c` (`hand_calculate`) |
| Modify level math | `events_score.c`, `events_actions.c`, `game_util.c` |
| Modify display | `screen/runinfo.c`, `ui/sidebar.c`, `screen/ingame.c`, `ui/ui.c` |
| Add planet card | `game_types.h` (PLANET_TYPE_*), `game_data.c` (g_planet_types entry) |

---

## 8. Implementation Status

### ✅ Correct (matching wiki/source)

| Attribute | Status |
|-----------|--------|
| All 10 regular hand names | ✓ Match wiki |
| All 3 secret hand names | ✓ Match wiki (hidden until played) |
| Base chips/mult values | ✓ Match Lua values in `src/game_state.c` |
| Planet card associations | ✓ All 12 planets mapped to correct hands |
| Planet per-level bonuses | ✓ Match source in `game_data.c` |
| Hand priority order | ✓ Enum ordering matches Balatro priority |
| Level formula | ✓ `base + (level - 1) * bonus` |
| Level floor at 1 | ✓ The Arm caps at level 1 |
| Royal Flush = Straight Flush | ✓ Shares hand type and Neptune level |

### ❌ Gaps (not yet verified)

| Issue | Status |
|-------|--------|
| Hand detection function | `game_util_detect_poker_hand()` — confirm priority ordering |
| Four Fingers edge cases | 4-card Straight/Flush detection needs testing |
| Secret hand unlock persistence | Confirm secret hands appear in Run Info after first play |
| Planet shop unlock gating | Confirm Eris/Ceres/Planet X only appear after hand played |
| Black Hole upgrades all hands including secret | Code path confirmed in `events_actions.c:181` |
| Splash joker interaction | Confirm all played cards are scored regardless of hand shape |
| Stone card scoring | Verify Stone cards score even when not part of hand |

### Known detection edge cases

- A hand containing 4 of a kind + a pair scores as **Four of a Kind**, not Full House (priority)
- A hand containing 5 of a kind scores as **Five of a Kind**, not any subset
- A hand with 5 cards all hearts that forms a Straight scores as **Straight Flush**
- A hand with A♠ K♠ Q♠ J♠ 10♠ scores as **Straight Flush** (Royal Flush is not distinct)
- A hand that is both a Full House and a Flush scores as **Flush House** (priority over Full House)
- A hand that is both Five of a Kind and a Flush scores as **Flush Five** (priority over Five of a Kind)

---

## 9. Testing Notes

### Verification checklist

#### Hand detection
- [ ] All 10 regular hands detected correctly from played cards
- [ ] All 3 secret hands detected correctly with modified decks
- [ ] Priority order: higher enum beats lower (e.g., 4oak over Full House)
- [ ] Royal Flush detected as Straight Flush (not separate hand)
- [ ] Four of a Kind does not match Two Pair
- [ ] Five of a Kind does not match Full House or Two Pair
- [ ] Flush House detected when Full House + Flush conditions met
- [ ] Flush Five detected when Five of a Kind + Flush conditions met

#### Leveling
- [ ] All hands start at level 1
- [ ] Planet card adds correct chips/mult bonus
- [ ] Level formula matches `base + (level - 1) * bonus`
- [ ] The Arm reduces level but never below 1
- [ ] Black Hole upgrades all 12 hand types (including secret)
- [ ] Hand levels reset each new run

#### Secret hands
- [ ] Flush Five, Flush House, Five of a Kind hidden initially
- [ ] Secret hands appear in Run Info after first play
- [ ] Eris/Ceres/Planet X only in shop after hand played
- [ ] Black Hole upgrades secret hands before unlock

#### Scoring
- [ ] Only hand-relevant cards scored (Splash excepted)
- [ ] Five-card hands score all 5 cards
- [ ] Non-five-card hands score only relevant cards
- [ ] High Card scores 1 card only
- [ ] Two Pair scores 4 cards
- [ ] Stone cards score independently of hand shape
- [ ] Wild cards count as all suits for detection
- [ ] Card order does not affect hand type

---

*Generated 2026-07-27. Wiki reference: https://balatrowiki.org/w/Poker_hands*

## See Also
- [[docs/feature-parity|Feature Parity]]
- [[docs/architecture/game-systems|Game Systems]]
- [[docs/architecture/c-api-reference|C API Reference]]
