---
type: doc
status: done
area: project
tags: [decks]
---

# Decks — Specification

**Current** — Decks — Specification.
**Purpose:** Defines all 15 decks (BackDeckType), their descriptions, unlock conditions, starting modifiers, stake progression, implementation tables, and gaps against the Balatro wiki.

**Source:** `src/game_data.c` (g_deck_configs[15]), `src/game_state.c` (game_start_run()), `src/game_types.h` (BackDeckType + DeckConfig struct), `src/input/input_menu.c` (unlock rules)
**Wiki reference:** https://balatrowiki.org/w/Decks

---

## 1. Deck Basics

- **15 standard decks** total (BACK_DECK_* 0–14)
- Each deck has unique **starting conditions** and an **unlock requirement**
- Deck modifiers affect: joker slots, hand size, hand count, discard count, starting money, deck composition, starting vouchers/consumables
- **Stake progression** is per-deck: must beat stake N on a deck to unlock stake N+1 for that deck
- **Challenge decks** are separate (20 challenges, see `challenges.md`)
- **Unlock groups:**
  - Decks 0–4: unlock via **collection milestones** (discovery count)
  - Decks 5–9: unlock via **deck-specific stake win** (win with a specific deck)
  - Decks 10–14: unlock via **stake threshold** (win on any deck at N stake+)

---

## 2. Enum & Types

### BackDeckType (`src/game_types.h:1403-1417`)

```c
#define BACK_DECK_RED       0
#define BACK_DECK_BLUE      1
#define BACK_DECK_YELLOW    2
#define BACK_DECK_GREEN     3
#define BACK_DECK_BLACK     4
#define BACK_DECK_MAGIC     5
#define BACK_DECK_NEBULA    6
#define BACK_DECK_GHOST     7
#define BACK_DECK_ABANDONED 8
#define BACK_DECK_CHECKERED 9
#define BACK_DECK_ZODIAC   10
#define BACK_DECK_PAINTED  11
#define BACK_DECK_ANAGLYPH 12
#define BACK_DECK_PLASMA   13
#define BACK_DECK_ERRATIC  14

#define BACK_DECK_COUNT    15
```

### DeckConfig Struct (`src/game_types.h:1429-1442`)

```c
struct DeckConfig
{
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

---

## 3. Full Deck Table

| Nr | BackDeckType | Deck | Description | Unlock Condition |
|----|--------------|------|-------------|-----------------|
| 0 | `BACK_DECK_RED` | Red Deck | +1 discard every round | Unlocked from start |
| 1 | `BACK_DECK_BLUE` | Blue Deck | +1 hand every round | Discover 20 collection items |
| 2 | `BACK_DECK_YELLOW` | Yellow Deck | Start with extra $10 | Discover 50 collection items |
| 3 | `BACK_DECK_GREEN` | Green Deck | $2/remaining hand + $1/remaining discard at end of round, no interest | Discover 75 collection items |
| 4 | `BACK_DECK_BLACK` | Black Deck | +1 Joker slot, -1 hand every round | Discover 100 collection items |
| 5 | `BACK_DECK_MAGIC` | Magic Deck | Start with Crystal Ball voucher + 2× The Fool | Win with Red Deck on any stake |
| 6 | `BACK_DECK_NEBULA` | Nebula Deck | Start with Telescope voucher, -1 consumable slot | Win with Blue Deck on any stake |
| 7 | `BACK_DECK_GHOST` | Ghost Deck | Spectral cards appear in shop, start with Hex consumable | Win with Yellow Deck on any stake |
| 8 | `BACK_DECK_ABANDONED` | Abandoned Deck | No face cards in deck | Win with Green Deck on any stake |
| 9 | `BACK_DECK_CHECKERED` | Checkered Deck | 26 Spades, 26 Hearts (only two suits) | Win with Black Deck on any stake |
| 10 | `BACK_DECK_ZODIAC` | Zodiac Deck | Start with Tarot Merchant + Planet Merchant + Overstock (3 Voucher Tags) | Win on Red Stake+ with any deck |
| 11 | `BACK_DECK_PAINTED` | Painted Deck | +2 hand size, -1 Joker slot | Win on Green Stake+ with any deck |
| 12 | `BACK_DECK_ANAGLYPH` | Anaglyph Deck | Gain Double Tag after each Boss Blind | Win on Black Stake+ with any deck |
| 13 | `BACK_DECK_PLASMA` | Plasma Deck | Balance chips and mult, ×2 blind size | Win on Blue Stake+ with any deck |
| 14 | `BACK_DECK_ERRATIC` | Erratic Deck | Randomized ranks and suits | Win on Orange Stake+ with any deck |

---

## 4. Configuration Table (`src/game_data.c:47-63`)

Indexed by `BACK_DECK_*` enum value:

```c
const struct DeckConfig g_deck_configs[BACK_DECK_COUNT] = {
    { "Red Deck",      "+1 discard",              0,  1,  0, 0, 0,  0, 0, false, false, 0, 0, DECK_UNLOCK_ALWAYS, 0 },
    { "Blue Deck",     "+1 hand",                 1,  0,  0, 0, 0,  0, 0, false, false, 0, 0, DECK_UNLOCK_DISCOVER_AMOUNT, 20 },
    { "Yellow Deck",   "Start with $10",          0,  0,  0, 0, 0, 10, 0, false, false, 0, 0, DECK_UNLOCK_DISCOVER_AMOUNT, 50 },
    { "Green Deck",    "Hand bonus +$2, discard bonus +$1, no interest", 0, 0, 0, 0, 0, 0, 0, false, true, 2, 1, DECK_UNLOCK_DISCOVER_AMOUNT, 75 },
    { "Black Deck",    "+1 joker slot, -1 hand", -1,  0,  0, 1, 0,  0, 0, false, false, 0, 0, DECK_UNLOCK_DISCOVER_AMOUNT, 100 },
    { "Magic Deck",    "Crystal Ball voucher, 2x The Fool", 0, 0, 0, 0, 0, 0, 0, false, false, 0, 0, DECK_UNLOCK_WIN_DECK, BACK_DECK_RED },
    { "Nebula Deck",   "Telescope voucher, -1 consumable slot", 0, 0, 0, 0, -1, 0, 0, false, false, 0, 0, DECK_UNLOCK_WIN_DECK, BACK_DECK_BLUE },
    { "Ghost Deck",    "Spectral cards may appear in the shop, Hex consumable", 0, 0, 0, 0, 0, 0, 0, false, false, 0, 0, DECK_UNLOCK_WIN_DECK, BACK_DECK_YELLOW },
    { "Abandoned Deck", "No face cards in deck",  0,  0,  0, 0, 0,  0, 0, true,  false, 0, 0, DECK_UNLOCK_WIN_DECK, BACK_DECK_GREEN },
    { "Checkered Deck", "26 Hearts, 26 Spades",   0,  0,  0, 0, 0,  0, 0, false, false, 0, 0, DECK_UNLOCK_WIN_DECK, BACK_DECK_BLACK },
    { "Zodiac Deck",   "Tarot Merchant, Planet Merchant, Overstock vouchers", 0, 0, 0, 0, 0,  0, 0, false, false, 0, 0, DECK_UNLOCK_WIN_STAKE, STAKE_RED },
    { "Painted Deck",  "+2 hand size, -1 joker slot", 0, 0, 2, -1, 0, 0, 0, false, false, 0, 0, DECK_UNLOCK_WIN_STAKE, STAKE_GREEN },
    { "Anaglyph Deck", "Double Tag after each Boss Blind", 0, 0, 0, 0, 0, 0, 0, false, false, 0, 0, DECK_UNLOCK_WIN_STAKE, STAKE_BLACK },
    { "Plasma Deck",   "Balance chips and mult, 2x blind size", 0, 0, 0, 0, 0, 0, 2, false, false, 0, 0, DECK_UNLOCK_WIN_STAKE, STAKE_BLUE },
    { "Erratic Deck",  "Randomized ranks and suits", 0, 0, 0, 0, 0, 0, 0, false, false, 0, 0, DECK_UNLOCK_WIN_STAKE, STAKE_ORANGE },
};
```

### Struct field mapping

```
{ name, desc, hands_mod, discards_mod, hand_size_mod, joker_slot_mod,
  consumable_slot_mod, dollars_mod, ante_scaling_mod, remove_faces,
  no_interest, extra_hand_bonus, extra_discard_bonus, unlock_type, unlock_param }
```

PSP-4: win_stake `unlock_param` uses the 0-based STAKE_* enum; reference stake
LEVELS 4/5/7 (black/blue/orange, game.lua:253-260) map to
STAKE_BLACK/STAKE_BLUE/STAKE_ORANGE.

---

## 5. Deck Modifiers Detail

### 5a. Config-driven modifiers (applied from `g_deck_configs[]`)

| Deck | Field | Value | Effect |
|------|-------|-------|--------|
| **Red** | `discards_mod` | `+1` | +1 discard per round |
| **Blue** | `hands_mod` | `+1` | +1 hand per round |
| **Yellow** | `dollars_mod` | `+10` | Start with +$10 |
| **Green** | `no_interest` | `true` | Disables interest (`game_state.modifiers.no_interest = true`) |
| **Black** | `hands_mod` | `-1` | -1 hand per round |
| **Black** | `joker_slot_mod` | `+1` | +1 joker slot |
| **Nebula** | `consumable_slot_mod` | `-1` | -1 consumable slot |
| **Painted** | `hand_size_mod` | `+2` | +2 hand size |
| **Painted** | `joker_slot_mod` | `-1` | -1 joker slot |
| **Abandoned** | `remove_faces` | `true` | Face cards removed from deck |
| **Plasma** | `ante_scaling_mod` | `2` | Blind size ×2 (`plasma_active`, applied in `game_get_ante_base_score` — see 5c) |

### 5b. Hardcoded deck-specific effects (`game_state.c:301-381`)

Applied in `game_start_run()` after config-driven modifiers:

#### Magic Deck (back 5)

```c
g_game_state.modifiers.voucher_flags |= VOUCHER_FLAG(VOUCHER_TYPE_CRYSTAL_BALL);
// + 2x The Fool in consumable slots
```

**Effect:** Crystal Ball voucher enabled (+1 consumable slot), 2× The Fool tarot cards added to starting consumables.

#### Nebula Deck (back 6)

```c
g_game_state.modifiers.voucher_flags |= VOUCHER_FLAG(VOUCHER_TYPE_TELESCOPE);
```

**Effect:** Telescope voucher enabled (Planet cards appear in shop), consumable slot already reduced by config.

#### Ghost Deck (back 7)

```c
g_game_state.modifiers.ghost_deck_spectral_x2 = true;
// + Hex consumable
```

**Effect:** Spectral cards may appear in the shop (spectral_rate=2 — `game_shop_set_singles`
uses weight 6 for the shop's spectral slot only when this flag is set; vanilla default
rate is 0). Starts with one Hex consumable. PSP-4: booster-pack weights are untouched
(vanilla doesn't change them either).

#### Abandoned Deck (back 8) — face removal in config

Config-driven: `remove_faces = true`. At `game_state.c:278-289`:

```c
for (int i = 0; i < g_game_state.full_deck.card_count; i++)
{
    struct Card *c = g_game_state.full_deck.cards[i];
    if (c->rank >= CARD_RANK_JACK && c->rank <= CARD_RANK_KING)
        continue;
    g_game_state.full_deck.cards[new_count++] = c;
}
```

**Effect:** All Jacks, Queens, Kings removed from starting deck (52 cards → 40 cards, ranks A, 2–10 only).

#### Checkered Deck (back 9)

```c
for (int i = 0; i < g_game_state.full_deck.card_count; i++)
{
    struct Card *c = g_game_state.full_deck.cards[i];
    if (c->suit == CARD_SUIT_CLUBS)
        c->suit = CARD_SUIT_SPADES;
    else if (c->suit == CARD_SUIT_DIAMONDS)
        c->suit = CARD_SUIT_HEARTS;
}
```

**Effect:** All 52 cards remain: Clubs become Spades, Diamonds become Hearts
→ 26 Spades + 26 Hearts (back.lua apply_to_run change_suit). PSP-4: was
"remove Clubs/Diamonds", which left only 26 cards.

#### Zodiac Deck (back 10)

```c
g_game_state.modifiers.voucher_flags |= VOUCHER_FLAG(VOUCHER_TYPE_TAROT_MERCHANT);
g_game_state.modifiers.voucher_flags |= VOUCHER_FLAG(VOUCHER_TYPE_PLANET_MERCHANT);
g_game_state.modifiers.voucher_flags |= VOUCHER_FLAG(VOUCHER_TYPE_OVERSTOCK);
```

**Effect:** Tarot Merchant + Planet Merchant + Overstock active immediately
(back.lua used_vouchers semantics — the shop offers their Plus upgrades, not
the base vouchers). Overstock grants +1 shop slot.

#### Anaglyph Deck (back 12)

```c
// in game_apply_anaglyph_boss_tag (called at round end / won-end)
if (selected_back == BACK_DECK_ANAGLYPH && run.blind == GAME_BLIND_BOSS)
    tag_add_tag(TAG_TYPE_DOUBLE);
```

**Effect:** A Double Tag is added after each Boss Blind defeat
(back.lua trigger_effect at round eval when last_blind.boss). PSP-4: was a
single Double Tag granted at run start.

#### Plasma Deck (back 13)

```c
g_game_state.modifiers.plasma_active = true;
```

**Effect:** During scoring, chips and mult are balanced:
`chips = mult = floor((chips + mult) / 2)` (back.lua trigger_effect
'final_scoring_step'). Blind size is doubled for every blind via
`plasma_active` in `game_get_ante_base_score` (starting_params.ante_scaling=2,
blind.lua:107 — on top of the stake scaling profile). PSP-4: balance was
sqrt(chips×mult) and the blind ×2 was folded into the scaling-profile row.

#### Erratic Deck (back 14)

```c
for (int i = 0; i < g_game_state.full_deck.card_count; i++)
{
    struct Card *c = g_game_state.full_deck.cards[i];
    c->rank = game_util_rand(CARD_RANK_2, CARD_RANK_ACE);
    c->suit = game_util_rand(CARD_SUIT_HEARTS, CARD_SUIT_SPADES);
}
```

**Effect:** All 52 cards get random rank (2–Ace) and random suit (Hearts–Spades). Composition varies per run.

### 5c. Plasma Deck scoring + blind scaling

`ante_scaling_mod = 2` (Plasma) sets `modifiers.plasma_active`; the blind target
score is multiplied by exactly ×2 in `game_get_ante_base_score()`:

```c
if (g_game_state.modifiers.plasma_active)
    base *= 2.0;
```

This matches `blind.lua:107` — `get_blind_amount(ante) * mult * ante_scaling` —
and stacks with the stake scaling profile (ante_score_scaling), which Plasma no
longer touches. PSP-4: Plasma previously rewrote `ante_score_scaling` to select
the green-stake+ amounts row, which is NOT the same as ×2 (e.g. ante 5: 8000 vs
10000).

The scoring balance happens in `events_score.c` when `plasma_active` is set:

```
new_chips = new_mult = floor((chips + mult) / 2)
```

This means total score = `floor((chips + mult) / 2)²` instead of `chips × mult`.

---

## 6. Unlock Conditions

### 6a. Collection milestone decks (0–4)

| Deck | Collection Items Required |
|------|-------------------------|
| Red Deck (0) | None (always unlocked) |
| Blue Deck (1) | 20 discovered |
| Yellow Deck (2) | 50 discovered |
| Green Deck (3) | 75 discovered |
| Black Deck (4) | 100 discovered |

### 6b. Deck-specific win decks (5–9)

| Deck | Unlock Requirement |
|------|-------------------|
| Magic Deck (5) | Win a run with **Red Deck** on any stake |
| Nebula Deck (6) | Win a run with **Blue Deck** on any stake |
| Ghost Deck (7) | Win a run with **Yellow Deck** on any stake |
| Abandoned Deck (8) | Win a run with **Green Deck** on any stake |
| Checkered Deck (9) | Win a run with **Black Deck** on any stake |

### 6c. Stake threshold decks (10–14)

| Deck | Unlock Requirement |
|------|-------------------|
| Zodiac Deck (10) | Win on **Red Stake+** with any deck |
| Painted Deck (11) | Win on **Green Stake+** with any deck |
| Anaglyph Deck (12) | Win on **Black Stake+** with any deck |
| Plasma Deck (13) | Win on **Blue Stake+** with any deck |
| Erratic Deck (14) | Win on **Orange Stake+** with any deck |

### 6d. Current code unlock logic (`src/game_util.c:544-565`)

`game_deck_unlocked()` / `deck_unlocked_with_total()`:

- `DECK_UNLOCK_ALWAYS` → true
- `DECK_UNLOCK_DISCOVER_AMOUNT` → `discovery_total >= unlock_param` (20/50/75/100)
- `DECK_UNLOCK_WIN_DECK` → `max_stake[source_deck] >= 0` (any-stake win)
- `DECK_UNLOCK_WIN_STAKE` → `game_deck_win_stake_any() >= unlock_param`
  (highest 0-based stake cleared on any deck)

**Current code unlock table (PSP-4: matches reference stake LEVELS 4/5/7):**

| Deck | Code Condition | STAKE_* | Meaning |
|------|---------------|---------|---------|
| 0 (Red) | `DECK_UNLOCK_ALWAYS` | — | Always unlocked |
| 1–4 | `discovery_total >= 20/50/75/100` | — | Collection milestones |
| 5–9 | win_deck (Red/Blue/Yellow/Green/Black) | — | Any-stake win with source deck |
| 10 (Zodiac) | `win_stake_any >= STAKE_RED` | 1 | Red Stake+ win (level 2) |
| 11 (Painted) | `win_stake_any >= STAKE_GREEN` | 2 | Green Stake+ win (level 3) |
| 12 (Anaglyph) | `win_stake_any >= STAKE_BLACK` | 3 | Black Stake+ win (level 4) |
| 13 (Plasma) | `win_stake_any >= STAKE_BLUE` | 4 | Blue Stake+ win (level 5) |
| 14 (Erratic) | `win_stake_any >= STAKE_ORANGE` | 6 | Orange Stake+ win (level 7) |

---

## 7. Stake Progression

- Per-deck: beating stake N unlocks stake N+1 **for that deck only**
- Stake values: `src/game_types.h:1419-1427`

```c
#define STAKE_WHITE  0
#define STAKE_RED    1
#define STAKE_GREEN  2
#define STAKE_BLACK  3
#define STAKE_BLUE   4
#define STAKE_PURPLE 5
#define STAKE_ORANGE 6
#define STAKE_GOLD   7
#define STAKE_COUNT  8
```

- Max unlocked stake for a deck: `profile.max_stake[deck] + 1` (capped at STAKE_GOLD)
- No stake → White stake is default (index 0)

See `stakes.md` for full stake effect table.

---

## 8. Green Deck Scoring

Green Deck replaces interest with per-hand/per-discard bonuses.

### Interest disabled

```c
g_game_state.modifiers.no_interest = true;
```

Interest is completely disabled for the run. No end-of-round interest payout.

### Hand/discard bonus

At end of round cashout (cashout coroutine):
- **+$2 per remaining hand** (unused hands this round) — REPLACES the base
  $1/hand payout (state_events.lua evaluate_round: `hands_left * (money_per_hand
  or 1)`; PSP-4: was $1 base + $2 bonus = $3/hand)
- **+$1 per remaining discard** (unused discards this round)

These bonuses are added to the cashout value before the shop phase.

---

## 9. Anaglyph Deck: Double Tag After Boss Blind

After each Boss Blind defeat, a Double Tag is added to the tag queue. This is done in the boss-defeat handler (separate from `game_start_run()`).

**See:** `tags.md` section 9c (cashout trigger) for Double Tag behavior.

The Double Tag duplicates the next non-Double tag acquired. This means skipping blinds after a boss defeat yields two copies of whatever tag that blind would give.

---

## 10. Stake Application Order (`game_state.c:383-412`)

Deck modifiers are applied first, then stake modifiers:

```
1. Config-driven deck modifiers (g_deck_configs[back])
2. Hardcoded deck-specific effects (Magic, Nebula, Ghost, Checkered, Zodiac, Anaglyph, Plasma, Erratic)
3. Red Stake+:  no_blind_reward_small = true
4. Green Stake+: ante_score_scaling = 1
5. Blue Stake+:  total_discards--
6. Purple Stake+: ante_score_scaling = 2
7. Black Stake+: enable_eternals = true
8. Orange Stake+: enable_perishables = true
9. Gold Stake+:  enable_rentals = true
```

---

## 11. Hook Points

### Deck selection (run setup screen)

File: `src/input/input_menu.c` (deck cycling), `src/ui/ui_run_setup.c` (render)

- **Left/Right** on the deck focus zone cycles through unlocked decks (`FIND_UNLOCKED`)
- **Locked decks** are skipped during cycling (cannot be selected)
- Stake selection clamps to `max_stake[deck] + 1`

### Run start (`game_start_run()` in `src/game_state.c:256-430`)

Called when the player confirms Run Setup → starts the run.

1. Reads `selected_back` from `g_game_state.setup`
2. Applies `g_deck_configs[back]` modifier fields to run state
3. Applies hardcoded per-deck effects
4. Applies stake modifiers in order

### Deck display (collection menu, run setup)

- Collection screen (`ui_coll_build_detail()` in `src/ui/ui_builders.c`): shows deck name + description from `g_deck_configs[]`
- Run setup screen (`ui_update_run_setup_data()` in `src/ui/ui_run_setup.c`): same
- All decks are listed as "discovered" once reached (no actual per-deck discovery tracking)

### Per-deck stake win tracking (`save_profile.c`)

Winning a run at stake N stores `max_stake[deck]` in the profile and bumps the
per-deck per-stake win matrix (v7 profile format, #1058):

```c
g_profiles[slot].max_stake[deck] = max(current, g_profiles[slot].max_stake[deck]);
g_profiles[slot].deck_stake_wins[deck][stake]++;   // backfill wins[0..stake]=1
```

`deck_stake_wins[deck][stake]` is the per-stake win matrix shown by the run
setup stake column (`ui_run_setup.c` `draw_stake_column`) and counted by the
stats screen "Deck Stake Wins" row (reference `set_deck_win`,
`misc_functions.lua:1088`). `max_stake` remains the gate value checked in
`input_menu.c` to determine the max selectable stake for each deck; pre-v7
saves synthesize the matrix from `max_stake` on load.

---

## 12. Implementation Status

### ✅ Correct (matching wiki)

| Attribute | Status |
|-----------|--------|
| All 15 deck names | ✓ Match wiki |
| Config-driven modifiers (hands/discards/hand size/joker slot/consumable slot/money) | ✓ Applied via `g_deck_configs[]` |
| Magic Deck: Crystal Ball + 2× The Fool | ✓ Hardcoded in `game_start_run()` |
| Nebula Deck: Telescope + -1 consumable slot | ✓ Config + hardcoded |
| Ghost Deck: spectral ×2 + Hex | ✓ `ghost_deck_spectral_x2` + starting Hex |
| Abandoned Deck: face cards removed | ✓ `remove_faces` in config + loop |
| Checkered Deck: 26 Spades + 26 Hearts | ✓ Hardcoded suit filter |
| Zodiac Deck: 3 Voucher Tags | ✓ `tag_add_tag()` ×3 |
| Anaglyph Deck: Double Tag at start | ✓ `tag_add_tag()` |
| Plasma Deck: balance chips/mult | ✓ `plasma_balance_scoring` flag |
| Plasma Deck: double blind size | ✓ `ante_scaling_mod` |
| Erratic Deck: random ranks/suits | ✓ `game_util_rand()` loop |
| Per-deck stake tracking | ✓ `profile.max_stake[15]` saved/loaded |
| Stake clamping on deck selection | ✓ `min(max_stake+1, STAKE_GOLD)` |
| Deck cycling skips locked | ✓ `FIND_UNLOCKED` macro |

### ❌ Gaps (not yet implemented)

#### Gap 1: Collection milestone unlocks missing

**Evidence:** The `DECK_UNLOCKED()` macro unconditionally unlocks decks 0–11. There is no check for collection discovery count (20/50/75/100 items for Blue/Yellow/Green/Black decks).

**Fix required:** Before marking a deck as unlocked, check `discoveries_count` against the required threshold:

| Deck | Threshold |
|------|-----------|
| Blue Deck (1) | 20 discovered items |
| Yellow Deck (2) | 50 discovered items |
| Green Deck (3) | 75 discovered items |
| Black Deck (4) | 100 discovered items |

Add these checks to the `DECK_UNLOCKED()` macro or replace it with a function.

#### Gap 2: Unlock thresholds mismatch for decks 12–14

**Current code vs expected (wiki):**

| Deck | Code Requires | Expected (wiki) |
|------|---------------|-----------------|
| Anaglyph (12) | Any stake win | **Black Stake+** win |
| Plasma (13) | **Black Stake+** win | **Blue Stake+** win |
| Erratic (14) | **Gold Stake+** win | **Orange Stake+** win |

**Fix required:**

```c
#define DECK_UNLOCKED(d) ( \
    ((d) == 0) || /* Red: always */ \
    ((d) <= 4 && g_game_state.discoveries.total >= deck_unlock_thresholds[d]) || /* collection */ \
    ((d) == 5 && g_profiles[...].max_stake[BACK_DECK_RED] >= 0) || \
    ((d) == 6 && g_profiles[...].max_stake[BACK_DECK_BLUE] >= 0) || \
    ((d) == 7 && g_profiles[...].max_stake[BACK_DECK_YELLOW] >= 0) || \
    ((d) == 8 && g_profiles[...].max_stake[BACK_DECK_GREEN] >= 0) || \
    ((d) == 9 && g_profiles[...].max_stake[BACK_DECK_BLACK] >= 0) || \
    ((d) == 10 && highest_stake_any >= STAKE_RED) || \
    ((d) == 11 && highest_stake_any >= STAKE_GREEN) || \
    ((d) == 12 && highest_stake_any >= STAKE_BLACK) || \
    ((d) == 13 && highest_stake_any >= STAKE_BLUE) || \
    ((d) == 14 && highest_stake_any >= STAKE_ORANGE) )
```

#### Gap 3: Green Deck bonus not implemented

**Evidence:** `g_deck_configs[BACK_DECK_GREEN].no_interest = true` disables interest, but the +$2/hand + $1/discard end-of-round bonus is not present in the cashout coroutine (`events_actions.c:620-636`).

**Fix required:** In the END_ROUND cashout stage, check `back == BACK_DECK_GREEN` and add:

```c
if (g_game_state.setup.selected_back == BACK_DECK_GREEN)
{
    cash_out_value += g_game_state.run.total_hands * 2
        + g_game_state.run.total_discards * 1;
}
```

#### Gap 4: Anaglyph Deck Double Tag after boss not implemented

**Evidence:** There is no hook in the boss defeat path (cashout coroutine) to call `tag_add_tag(TAG_TYPE_DOUBLE)` after defeating a boss blind on Anaglyph Deck.

**Fix required:** In the boss defeat handler at `events_actions.c` (the END_ROUND or cashout payout stage), add:

```c
if (g_game_state.setup.selected_back == BACK_DECK_ANAGLYPH
    && g_game_state.run.blind == GAME_BLIND_BOSS)
{
    tag_add_tag(TAG_TYPE_DOUBLE);
}
```

---

## 13. Testing Notes

### Verification checklist

#### Deck-specific
- [ ] Red Deck: +1 discard per round
- [ ] Blue Deck: +1 hand per round
- [ ] Yellow Deck: starts with +$10
- [ ] Green Deck: no interest, +$2/hand + $1/discard at end of round
- [ ] Black Deck: +1 joker slot, -1 hand per round
- [ ] Magic Deck: Crystal Ball voucher active, 2× The Fool in consumables
- [ ] Nebula Deck: Telescope voucher active, -1 consumable slot
- [ ] Ghost Deck: Spectral cards appear in shop at 2× rate, Hex in consumables
- [ ] Abandoned Deck: no Jacks, Queens, or Kings in starting deck
- [ ] Checkered Deck: only Spades (26) and Hearts (26)
- [ ] Zodiac Deck: 3 Voucher Tags added to queue
- [ ] Painted Deck: +2 hand size, -1 joker slot
- [ ] Anaglyph Deck: Double Tag after each Boss Blind defeat
- [ ] Plasma Deck: chips and mult balanced, blind size ×2
- [ ] Erratic Deck: random ranks and suits

#### Unlock conditions
- [ ] Red Deck available from start
- [ ] Blue Deck requires 20 collection items discovered
- [ ] Yellow Deck requires 50 collection items discovered
- [ ] Green Deck requires 75 collection items discovered
- [ ] Black Deck requires 100 collection items discovered
- [ ] Magic Deck requires Red Deck win
- [ ] Nebula Deck requires Blue Deck win
- [ ] Ghost Deck requires Yellow Deck win
- [ ] Abandoned Deck requires Green Deck win
- [ ] Checkered Deck requires Black Deck win
- [ ] Zodiac Deck requires Red Stake+ win
- [ ] Painted Deck requires Green Stake+ win
- [ ] Anaglyph Deck requires Black Stake+ win
- [ ] Plasma Deck requires Blue Stake+ win
- [ ] Erratic Deck requires Orange Stake+ win

#### Stake progression
- [ ] Each deck has independent stake progression
- [ ] Beating stake N unlocks stake N+1 for that deck only
- [ ] Max stake selection clamped to `profile.max_stake[deck] + 1`
- [ ] Stake modifiers apply after deck modifiers

#### Edge cases
- [ ] Erratic Deck generates valid card ranks and suits
- [ ] Abandoned Deck has no face cards (40 cards remaining)
- [ ] Checkered Deck has exactly 26 Spades + 26 Hearts
- [ ] Plasma Deck balance formula works correctly with various chip/mult values
- [ ] Plasma Deck combined with stake ante scaling (×2 + green/blue scaling)
- [ ] Magic Deck: no room for The Fool if consumable slots full
- [ ] Ghost Deck: Hex destroys all other jokers properly
- [ ] Zodiac Deck: Voucher Tags interact with Double Tag correctly

#### Deck cycling (run setup)
- [ ] Locked decks are skipped when cycling left/right
- [ ] Stake selection resets when switching to a deck with lower max stake
- [ ] Unlocked decks are selectable

---

## 14. Files to Modify

| Change | File |
|--------|------|
| Add new deck type | `game_types.h` (BACK_DECK_*), `game_data.c` (g_deck_configs entry), `game_state.c` (hardcoded effects) |
| Fix unlock conditions | `input/input_menu.c` (DECK_UNLOCKED macro) |
| Green Deck bonus | `events_actions.c` (cashout END_ROUND stage) |
| Anaglyph boss tag | `events_actions.c` (boss defeat handler) |
| Collection milestone check | `game_types.h` or `save.c` (discovery count access) |
| Deck UI rendering | `ui/ui_run_setup.c` (name/desc), `draw_ui.c` (collection), `ui/ui.c` (discovery) |

---

*Generated 2026-07-27. Wiki reference: https://balatrowiki.org/w/Decks*

## See Also
- [[docs/design/specs/jokers|Jokers]]
- [[docs/architecture/game-systems|Game Systems]]
- [[docs/feature-parity|Feature Parity]]
