---
type: doc
status: done
area: project
tags: [stakes]
---

# Stakes — Specification

**Current** — Stakes — Specification.
**Purpose:** Defines all 8 stake levels, their cumulative difficulty modifiers, score scaling formulas, joker sticker mechanics, deck unlock progression, and implementation status.

**Source:** `src/game_state.c` (stake application on run start), `src/game_types.h` (stake enums, `struct Modifiers`), `src/game_data.c` (stake names/descriptions/configs), `src/game.c` (ante score scaling), `src/save.c` (max stake persistence), `src/input/input_menu.c` (deck unlock logic), `src/screen/stats.c` (stake progress display)
**Wiki reference:** https://balatrowiki.org/w/Stakes

---

## 1. Stake Basics

- **8 stake levels**, cumulative difficulty — each stake applies ALL modifiers from previous stakes
- **Stake progression is per-deck:** must beat stake N on a deck to unlock stake N+1 for that deck
- **Challenges** can only be played on White Stake
- **Stake stickers:** beating Ante 8 on a stake gives each held Joker that stake's sticker
- **5 starting decks** (Red, Blue, Yellow, Green, Black); more decks are unlocked by beating stakes on ANY deck
- **Decks unlock on ANY stake win,** not just White

---

## 2. Stake Enum (`src/game_types.h:1419-1427`)

```c
#define STAKE_COUNT 8
#define STAKE_WHITE  0
#define STAKE_RED    1
#define STAKE_GREEN  2
#define STAKE_BLACK  3
#define STAKE_BLUE   4
#define STAKE_PURPLE 5
#define STAKE_ORANGE 6
#define STAKE_GOLD   7
```

### Stake data tables (`src/game_data.c:3-45`)

Three parallel arrays indexed by `STAKE_*` value:

| Array | Type | Description |
|-------|------|-------------|
| `g_stake_names[STAKE_COUNT]` | `const char*` | Display name (e.g. "White Chip") |
| `g_stake_descriptions[STAKE_COUNT]` | `const char*` | Short effect description |
| `g_stake_colors[STAKE_COUNT]` | `uint32_t` | ABGR8888 color value |
| `g_stake_chip_tex_index[STAKE_COUNT]` | `int` | Chip texture atlas tile index |

### Display colors

| Stake | Color (ABGR) | Visual |
|-------|-------------|--------|
| White | `0xFFFFFFFF` | White |
| Red   | `0xFF0000FF` | Red |
| Green | `0xFF00FF00` | Green |
| Black | `0xFF000000` | Black |
| Blue  | `0xFFFF0000` | Blue |
| Purple| `0xFF800080` | Purple |
| Orange| `0xFF0080FF` | Orange |
| Gold  | `0xFF00D3FF` | Gold |

---

## 3. Full Stake Table

| Nr | Stake | Name | Effect | Unlocks Deck on win |
|----|-------|------|--------|---------------------|
| 1 | White | White Chip | Base difficulty | None |
| 2 | Red | Red Chip | Small Blind gives no reward money | Zodiac Deck |
| 3 | Green | Green Chip | Required score scales faster for each Ante | Painted Deck |
| 4 | Black | Black Chip | 30% chance for Jokers in shops or booster packs to have an Eternal sticker (Cannot be sold or destroyed) | Anaglyph Deck |
| 5 | Blue | Blue Chip | -1 Discard | Plasma Deck |
| 6 | Purple | Purple Chip | Required score scales even faster for each Ante | None |
| 7 | Orange | Orange Chip | 30% chance for Jokers in shops or booster packs to have a Perishable sticker (Debuffed after 5 Rounds) | Erratic Deck |
| 8 | Gold | Gold Chip | 30% chance for Jokers in shops or booster packs to have a Rental sticker (Costs $3 per round, can be bought for $1) | None |

---

## 4. Cumulative Modifiers Detail

Applied in order in `game_start_run()` (`src/game_state.c:383-412`). Each stake tier uses `>=` checks so all lower stakes' effects are inherited.

### White Stake
- No modifiers applied
- Score scaling: base (level 0)

### Red Stake
- `no_blind_reward_small = true` — Small Blind awards $0 reward
- Score scaling: base (level 0)

**Stacked on White:** base + no small blind reward.

### Green Stake
- `ante_score_scaling = 1` — score requirement uses Green+ multiplier column

**Stacked on Red+Green:** base + no small blind reward + faster scaling.

### Black Stake
- `enable_eternals = true` — 30% chance per generated Joker (shop + booster packs) to have Eternal sticker
- Eternal = cannot be sold or destroyed

**Stacked on all previous modifiers.**

### Blue Stake
- `total_discards--` — subtracts 1 discard from the starting total
- Applied cumulatively with deck discard modifiers

**Stacked on all previous modifiers.**

### Purple Stake
- `ante_score_scaling = 2` — score requirement uses Purple+ multiplier column (higher than Green/Black/Blue)

**Stacked on all previous modifiers.**

### Orange Stake
- `enable_perishables = true` — 30% chance per generated Joker to have Perishable sticker
- Perishable = debuffed after 5 rounds played

**Stacked on all previous modifiers.**

### Gold Stake
- `enable_rentals = true` — 30% chance per generated Joker to have Rental sticker
- Rental = costs $3 per round rent, can be bought for $1 (instead of normal price)

**Stacked on all previous modifiers.**

---

## 5. Score Scaling

File: `src/game.c:12-21` — `game_get_ante_base_score()`

Three scoring columns indexed by `g_game_state.run.ante_score_scaling`:

| Scaling Level | Stakes | Formula |
|---------------|--------|---------|
| 0 (Base) | White, Red | Base ante table |
| 1 (Green) | Green, Black, Blue | Medium multiplier |
| 2 (Purple) | Purple, Orange, Gold | High multiplier |

### Ante score table

Rows = scaling level, Columns = ante (1–8). The ante 9 column is reserved (unused in standard runs).

| Ante | Scaling 0 (Base) | Scaling 1 (Green+) | Scaling 2 (Purple+) |
|------|-----------------|--------------------|--------------------|
| 1 | 100 | 100 | 100 |
| 2 | 300 | 300 | 300 |
| 3 | 800 | 900 | 1,000 |
| 4 | 2,000 | 2,600 | 3,200 |
| 5 | 5,000 | 8,000 | 9,000 |
| 6 | 11,000 | 20,000 | 25,000 |
| 7 | 20,000 | 36,000 | 60,000 |
| 8 | 35,000 | 60,000 | 110,000 |
| 9 | 50,000 | 100,000 | 200,000 |

### Blind score multiplier

Final blind score = `ante_base_score × blind_multiplier`:

- Small Blind: ×1.0
- Big Blind: ×1.5
- Boss Blind: as defined by `g_boss_mult[]` (default ×2.0, varies per boss; see `boss-blinds.md`)

### Scaling level assignment

- **Scaling 0:** White Stake, Red Stake, and any deck without `ante_scaling_mod` (all decks except Plasma)
- **Scaling 1:** Green Stake+, and Plasma Deck (which sets `ante_scaling_mod = 2` internally, mapping to level 1 via `cfg->ante_scaling_mod - 1`)
- **Scaling 2:** Purple Stake+ (overrides all lower settings)

---

## 6. Joker Sticker Mechanics

### Sticker types

| Sticker | Source | Effect | Icon |
|---------|--------|--------|------|
| **Eternal** | Black+ (30% roll) | Cannot be sold, cannot be destroyed | 🔒 |
| **Perishable** | Orange+ (30% roll) | Debuffed after 5 rounds played | ⏳ + remaining count |
| **Rental** | Gold+ (30% roll) | Costs $3 per round end, buy cost $1 | 💲 |

### Sticker data struct (`src/game_types.h:1467-1470`)

```c
// Inside SaveJokerEntry:
bool eternal;
bool perishable;
uint8_t perishable_timer;  // rounds remaining before debuff
bool rental;
```

### Modifier flags (`src/game_types.h:970-977`)

```c
struct Modifiers {
    // ...
    bool enable_eternals;
    bool enable_perishables;
    bool enable_rentals;
    // ...
};
```

### Rules

- **Multiple stickers** can appear on the same Joker (e.g., Eternal + Rental, Perishable + Rental)
- **Spawn rates:** one 30% roll decides eternal vs perishable — they are mutually exclusive (Eternal + Perishable impossible, reference common_events.lua:2133-2147); a separate independent 30% roll gives Rental, which stacks with either
- **Compatibility gates** (game.lua:412-478): 8 jokers can never be Eternal (Gros Michel, Ice Cream, Cavendish, Luchador, Turtle Bean, Diet Cola, Popcorn, Ramen) and 15 can never be Perishable (Ceremonial Dagger, Ride the Bus, Runner, Constellation, Green Joker, Red Card, Madness, Square, Vampire, Hologram, Obelisk, Lucky Cat, Flash Card, Spare Trousers, Rocket); the poll skips an incompatible sticker
- **Non-shop sources do not roll stickers:** Soul, Wraith, Judgement, Riff-Raff, Top-up — only shop singles, booster-pack cards, and rerolls poll once at generation; buying/copying (Ankh, Hex, Invisible) preserves the source stickers
- Perishable countdown: decremented at end of round, including a LOST round before the run ends (`state_events.lua:99-122`); at 0, the Joker is debuffed (grayed out, no effect)
- Rental cost: $1 shop price; $3 fee deducted from wealth at end of round, including a LOST round (`state_events.lua:99-122`); if wealth < $3, player goes into debt
- **Sticker ownership:** sticker modifier flags are cleared at `game_start_run()` and only enabled by the selected stake (Black/Orange/Gold). Challenge runs always start at White stake (`start_challenge_run`, `button_callbacks.lua:1792`); challenge-defined eternal jokers and the Non-Perishable `all_eternal` rule still carry eternal stickers as in the reference.
- **Sticker display:** ability stickers (eternal/perishable/rental) draw unconditionally whenever a joker carries them (`card.lua:4480-4498`). Earned win-stake stickers (`sticker_run`) are shown in the collection always and in-run only when `run_stake_stickers` is enabled (default **false**, `globals.lua:105`; `card.lua:4152-4154, 4499-4502`).

### Sticker application flow

```
Joker generated (shop or booster pack)
  → if enable_eternals   && rand() < 0.3 && not in no-eternal table: sticker_eternal = true
  → else if enable_perishables && rand() < 0.3 && not in no-perishable table: sticker_perishable = true, timer = 5
  → if enable_rentals     && rand() < 0.3: sticker_rental = true (independent, stacks)
```

---

## 7. Deck Unlock Progression

### Deck configs (`src/game_data.c:47-63`)

```c
// BACK_DECK_COUNT = 15
const struct DeckConfig g_deck_configs[BACK_DECK_COUNT] = {
    [0]  = "Red Deck",       // +1 discard
    [1]  = "Blue Deck",      // +1 hand
    [2]  = "Yellow Deck",    // Start with $10
    [3]  = "Green Deck",     // Hand bonus +$2, discard bonus +$1, no interest
    [4]  = "Black Deck",     // +1 joker slot, -1 hand
    [5]  = "Magic Deck",     // Crystal Ball voucher, 2x The Fool
    [6]  = "Nebula Deck",    // Telescope voucher, -1 consumable slot
    [7]  = "Ghost Deck",     // Spectral cards appear 2x, Hex consumable
    [8]  = "Abandoned Deck", // No face cards in deck
    [9]  = "Checkered Deck", // Balanced suits (26 Hearts, 26 Spades)
    [10] = "Zodiac Deck",    // 3 voucher tags (unlocked: beat Red+)
    [11] = "Painted Deck",   // +2 hand size, -1 joker slot (unlocked: beat Green+)
    [12] = "Anaglyph Deck",  // Double negative tags (unlocked: beat Black+)
    [13] = "Plasma Deck",    // Balance chips and mult (unlocked: beat Blue+)
    [14] = "Erratic Deck",   // Randomized ranks and suits (unlocked: beat Orange+)
};
```

### Unlock conditions

The deck unlock checks the **highest stake beaten on ANY deck** across the active profile:

| Deck | Index | Unlock condition |
|------|-------|-----------------|
| Red Deck | 0 | Starting deck |
| Blue Deck | 1 | Starting deck |
| Yellow Deck | 2 | Starting deck |
| Green Deck | 3 | Starting deck |
| Black Deck | 4 | Starting deck |
| Magic Deck | 5 | Starting deck |
| Nebula Deck | 6 | Starting deck |
| Ghost Deck | 7 | Starting deck |
| Abandoned Deck | 8 | Starting deck |
| Checkered Deck | 9 | Starting deck |
| Zodiac Deck | 10 | Beat any stake on Red+ |
| Painted Deck | 11 | Beat any stake on Green+ |
| Anaglyph Deck | 12 | Beat any stake on Black+ |
| Plasma Deck | 13 | Beat any stake on Blue+ |
| Erratic Deck | 14 | Beat any stake on Orange+ |

A stake is considered "beaten" when `profile.max_stake[deck] >= stake_value` — set at run completion when Ante 8 is defeated.

### DeckConfig struct (`src/game_types.h:1429-1442`)

```c
struct DeckConfig {
    const char *name;
    const char *desc;
    int hands_mod;
    int discards_mod;
    int hand_size_mod;
    int joker_slot_mod;
    int consumable_slot_mod;
    int dollars_mod;
    int ante_scaling_mod;
    bool remove_faces;
    bool no_interest;
};
```

### Per-deck max stake persistence

Per-profile in `struct Profile.max_stake[15]` (`src/game_types.h:1234`):
- `-1` = no stake beaten on this deck
- `0..7` = highest STAKE_* beaten
- Saved/loaded as part of profile data (`src/save_profile.c`)
- Stake selection UI clamps: `max_selectable = max_stake[deck] + 1` (cannot play a stake higher than one above last beaten)

---

## 8. Profile Structure

File: `src/game_types.h:1234` (v7 profile format, #1058)

```c
struct Profile {
    // ...
    int max_stake[15];                 // [BACK_DECK_COUNT]; -1 = none, 0-7 = highest beaten
    uint16_t deck_stake_wins[15][8];   // [BACK_DECK_COUNT][STAKE_COUNT] per-stake win matrix (v7)
};
```

### Stake progress tracking

- Initialized to `-1` for all decks on fresh profile (`src/game_state.c:45-46`); win matrix zero-fills
- Updated on run completion (`src/save_profile.c` `profile_sync_from_run`):
  ```c
  if (stake > p->max_stake[deck])
      p->max_stake[deck] = stake;
  p->deck_stake_wins[deck][stake]++;          // #1058
  for (s = 0; s <= stake; s++)                // backfill lower stakes
      if (p->deck_stake_wins[deck][s] == 0) p->deck_stake_wins[deck][s] = 1;
  ```
- Displayed as the run-setup 8-chip stake column (`ui_run_setup.c` `draw_stake_column`) and counted in stats screen "Deck Stake Wins" (`src/screen/stats.c:573-584`) from the matrix (reference `get_deck_stake_wins`, `misc_functions.lua:1154`)
- Pre-v7 saves synthesize the matrix from `max_stake` on load (`profile_load`)
- Total possible stake wins: `BACK_DECK_COUNT × STAKE_COUNT = 15 × 8 = 120`

---

## 9. Implementation Status

### ✅ Implemented

| Feature | Status |
|---------|--------|
| 8 stake levels with enum | ✓ `STAKE_WHITE` through `STAKE_GOLD` |
| Cumulative modifier application | ✓ `>=` checks in `game_start_run()` |
| Red: no small blind reward | ✓ `no_blind_reward_small` flag |
| Green: faster score scaling | ✓ `ante_score_scaling = 1` |
| Blue: -1 discard | ✓ `total_discards--` |
| Purple: faster score scaling | ✓ `ante_score_scaling = 2` |
| Black: eternal stickers | ✓ `enable_eternals` flag, 30% roll |
| Orange: perishable stickers | ✓ `enable_perishables` flag, 30% roll, 5-round timer |
| Gold: rental stickers | ✓ `enable_rentals` flag, 30% roll, $3/round cost |
| 3-tier ante score table | ✓ `ante_score[3][9]` |
| Per-deck max stake tracking | ✓ `max_stake[]` in `struct Profile` |
| Stake persistence across sessions | ✓ save/load via `SaveData` |
| Stake selector in run setup | ✓ Stake name + description + lock display |
| Stake chip texture rendering | ✓ `g_stake_chip_tex_index[]` atlas mapping |

### ⚠️ Implementation Simplifications

#### Deck unlock conditions

The current code (`src/input/input_menu.c:39-43`) uses a simplified deck-unlock macro:

```c
#define DECK_UNLOCKED(d) ( \
    ((d) <= 11) || \
    ((d) == 12 && highest_stake_any >= 0) || \
    ((d) == 13 && highest_stake_any >= 3) || \
    ((d) == 14 && highest_stake_any >= 7) )
```

This differs from the spec in two ways:
1. Decks 0-11 (including Zodiac and Painted) are always visually accessible — the intended unlock condition by stake is only enforced indirectly through `max_stake` clamping
2. Deck 12 (Anaglyph) requires any stake beaten (≥ White) instead of Black+
3. Deck 13 (Plasma) requires Black+ (≥3) instead of Blue+
4. Deck 14 (Erratic) requires Gold+ (≥7) instead of Orange+

The intended spec unlock table (section 7) should be used as the reference for the correct unlock conditions per stake tier.

#### Stake sticker display

Ability stickers (Eternal/Perishable/Rental) are drawn as `stickers.png` cell overlays on joker cards whenever the joker carries the flag (`joker_draw_stickers`, `card_render.c`), independent of the `run_stake_stickers` setting. Earned win-stake stickers (`joker_sticker[]`) are drawn in the collection always and in-run by `joker_draw_win_sticker` only when `run_stake_stickers` is enabled (default off, matching reference `globals.lua:105`).

---

## 10. Related Documents

- `boss-blinds.md` — Boss blind score multipliers (stack on base ante score)
- `shop.md` — Shop item generation where sticker rolls happen
- `joker-grid.md` — Joker card rendering (sticker icon display)
- `cashout.md` — Round-end cashout (rental fee deduction)
- `run-config.md` — Run setup UI (stake selection screen)

---

*Generated 2026-07-27. Wiki reference: https://balatrowiki.org/w/Stakes*

## See Also
- [[docs/design/specs/_template|Spec Template]]
- [[docs/architecture/game-systems|Game Systems]]
- [[docs/feature-parity|Feature Parity]]
