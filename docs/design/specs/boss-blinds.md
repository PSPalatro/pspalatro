---
type: doc
status: done
area: project
tags: [boss,blinds]
---

# Boss Blinds — Specification

**Current** — Boss Blinds — Specification.
**Purpose:** Defines all 28 Boss Blinds (23 regular + 5 Showdown), their effects, data tables, selection algorithm, reward logic, and implementation status against the Balatro wiki.

**Source:** `src/util_boss.c`, `src/game_types.h`, `src/events_score.c`, `src/events_actions.c`, `src/game.c`, `src/screen/blinds.c`
**Wiki reference:** https://balatrowiki.org/w/Blinds_and_Antes

---

## 1. Boss Types

### Enum (`src/game_types.h:690-727`)

```c
#define BOSS_TYPE_NONE              -1
// Regular bosses
#define BOSS_TYPE_THE_WALL          0
#define BOSS_TYPE_THE_FLINT         1
#define BOSS_TYPE_THE_NEEDLE        2
#define BOSS_TYPE_THE_WATER         3
#define BOSS_TYPE_THE_MANACLE       4
#define BOSS_TYPE_THE_PSYCHIC       5
#define BOSS_TYPE_VIOLET_VESSEL     6   // Showdown boss
#define BOSS_TYPE_THE_CLUB          7
#define BOSS_TYPE_THE_GOAD          8
#define BOSS_TYPE_THE_HEAD          9
#define BOSS_TYPE_THE_WINDOW        10
#define BOSS_TYPE_THE_PLANT         11
#define BOSS_TYPE_THE_PILLAR        12
#define BOSS_TYPE_THE_HOOK          13
#define BOSS_TYPE_THE_TOOTH         14
#define BOSS_TYPE_THE_ARM           15
#define BOSS_TYPE_THE_OX            16
#define BOSS_TYPE_THE_SERPENT       17
#define BOSS_TYPE_THE_EYE           18
#define BOSS_TYPE_THE_MOUTH         19
#define BOSS_TYPE_CERULEAN_BELL     20  // Showdown boss
#define BOSS_TYPE_CRIMSON_HEART     21  // Showdown boss
#define BOSS_TYPE_AMBER_ACORN       22  // Showdown boss
#define BOSS_TYPE_VERDANT_LEAF      23  // Showdown boss
#define BOSS_TYPE_THE_HOUSE         24
#define BOSS_TYPE_THE_MARK          25
#define BOSS_TYPE_THE_WHEEL         26
#define BOSS_TYPE_THE_FISH          27
// Unused (kept for save compat, never selected)
#define BOSS_TYPE_ULTRA_WALL     28
#define BOSS_TYPE_BLACK_HOLE     29
#define BOSS_TYPE_ECLIPSE        30
#define BOSS_TYPE_ABYSS          31
#define BOSS_TYPE_GAUNTLET       32

#define BOSS_TYPE_COUNT          33
```

---

## 2. Boss Registry

### Data tables (`src/util_boss.c`)

Three parallel arrays indexed by `BOSS_TYPE_*` enum value:

| Array | Type | Index |
|-------|------|-------|
| `g_boss_names[BOSS_TYPE_COUNT]` | `const char*` | Display name |
| `g_boss_desc[BOSS_TYPE_COUNT][3]` | `const char*` | Two-line description (`[2]` reserved, always NULL) |
| `g_boss_mult[BOSS_TYPE_COUNT]` | `int` | Score multiplier as ×10 int (divided by 10 at runtime) |

---

## 3. Full Boss Table

| # | Name | Type | Min Ante | Score Mult | Reward | Effect (wiki) | Matador? | Hook point |
|---|------|------|----------|------------|--------|---------------|----------|------------|
| 0 | The Wall | Regular | 2 | 4.0× | $5 | Extra large blind | No | `g_boss_mult` |
| 1 | The Flint | Regular | 2 | 2.0× | $5 | Base Chips and Mult halved for entire round | ✓ Yes | `events_score.c` SCORE_BOSS_EFFECTS |
| 2 | The Needle | Regular | 2 | 1.0× | $5 | Play only 1 hand | No | `game.c` `game_start_ingame()` |
| 3 | The Water | Regular | 2 | 2.0× | $5 | Start with 0 discards | No | `game.c` `game_start_ingame()` |
| 4 | The Manacle | Regular | 1 | 2.0× | $5 | -1 Hand Size | No | `game.c` `game_apply_boss_effect()` |
| 5 | The Psychic | Regular | 1 | 2.0× | $5 | Must play 5 cards | ✓ Yes | `util_boss.c` `game_util_can_play_hand()` |
| 6 | Violet Vessel | **Showdown** | 8 | **6.0×** | **$8** | Very large blind | No | `g_boss_mult` |
| 7 | The Club | Regular | 1 | 2.0× | $5 | All Club cards debuffed | ✓ Yes | `util_boss.c` `game_util_is_card_debuffed_by_boss()` |
| 8 | The Goad | Regular | 1 | 2.0× | $5 | All Spade cards debuffed | ✓ Yes | Same |
| 9 | The Head | Regular | 1 | 2.0× | $5 | All Heart cards debuffed | ✓ Yes | Same |
| 10 | The Window | Regular | 1 | 2.0× | $5 | All Diamond cards debuffed | ✓ Yes | Same |
| 11 | The Plant | Regular | 4 | 2.0× | $5 | All face cards debuffed | ✓ Yes | Same (rank check) |
| 12 | The Pillar | Regular | 1 | 2.0× | $5 | Cards played this Ante are debuffed | ✓ Yes | Same (`played_this_ante`) |
| 13 | The Hook | Regular | 1 | 2.0× | $5 | Discards 2 random cards held in hand after every played hand | No | `util_boss.c` `game_util_press_play_boss_effects()` |
| 14 | The Tooth | Regular | 3 | 2.0× | $5 | Lose $1 per card played | No | Same |
| 15 | The Arm | Regular | 2 | 2.0× | $5 | Permanently decrease level of played poker hand by 1 | ✓ Yes | `events_score.c` SCORE_CHECK_IF_END_ROUND |
| 16 | The Ox | Regular | 6 | 2.0× | $5 | Playing most played hand sets money to $0 | ✓ Yes | Same |
| 17 | The Serpent | Regular | 5 | 2.0× | $5 | After Play or Discard, always draw 3 cards (ignores hand size) | No | `game_util.c` `game_util_get_draw_count()` |
| 18 | The Eye | Regular | 3 | 2.0× | $5 | No repeat hand types this round | ✓ Yes | `util_boss.c` `game_util_can_play_hand()` |
| 19 | The Mouth | Regular | 2 | 2.0× | $5 | Only one hand type can be played this round | ✓ Yes | Same + `events_score.c` SCORE_CHECK_IF_END_ROUND |
| 20 | Cerulean Bell | **Showdown** | 8 | 2.0× | **$8** | Forces 1 card to always be selected | No | `util_boss.c` `game_util_drawn_to_hand_boss_effects()` |
| 21 | Crimson Heart | **Showdown** | 8 | 2.0× | **$8** | One random Joker disabled every hand (changes every hand) | No | Same + `game_util_press_play_boss_effects()` |
| 22 | Amber Acorn | **Showdown** | 8 | 2.0× | **$8** | Flips and shuffles all Joker cards | No | `game.c` `game_apply_boss_effect()` |
| 23 | Verdant Leaf | **Showdown** | 8 | 2.0× | **$8** | All cards debuffed until 1 Joker sold | ✓ Yes | `util_boss.c` `game_util_is_card_debuffed_by_boss()` |
| 24 | The House | Regular | 2 | 2.0× | $5 | First hand is drawn face down | No | `game_util_drawn_to_hand_boss_effects()` |
| 25 | The Mark | Regular | 2 | 2.0× | $5 | All face cards are drawn face down | No | Same |
| 26 | The Wheel | Regular | 2 | 2.0× | $5 | 1 in 7 cards get drawn face down during the round | No | Same |
| 27 | The Fish | Regular | 2 | 2.0× | $5 | Cards drawn face down after each hand played | No | Same + `game_util_press_play_boss_effects()` |

### Showdown pool (5 bosses at ante 8, 16, 24, 32...)
- Amber Acorn, Verdant Leaf, Violet Vessel, Crimson Heart, Cerulean Bell
- All reward **$8** instead of $5
- Violet Vessel requires **6× base chips** (all others 2×)
- Follow same boss rules (rerollable, disabled by Chicot/Luchador)

### Unused boss types (28-32)
Types 28-32 (Ultra Wall, Black Hole, Eclipse, Abyss, Gauntlet) are **deprecated prototypes** kept for save-file compatibility. They are never selected — removed from both the availability table and the showdown pool.

---

## 4. Selection Algorithm

File: `src/util_boss.c` — `game_util_pick_boss_blind(int ante)`

**Flow:**

```
ante % 8 == 0?  →  YES → Pick randomly from Showdown pool (5 bosses)
                     → Return immediately

ante % 8 != 0?  →  Build available[] from g_boss_availability[]
                     Filter by ante range
                     Filter out challenge-banned bosses
                     Pick randomly from available[]
```

### Availability table

Each entry: `{boss_type, min_ante, max_ante}`.

| Boss | Min | Max |
|------|-----|-----|
| The Hook | 1 | 10 |
| The Club, Goad, Head, Window, Psychic, Manacle, Pillar | 1 | 10 |
| The Wall, Water, Arm, House, Flint, Wheel, Mark, Fish, Mouth, Needle | 2 | 10 |
| The Tooth, The Eye | 3 | 10 |
| The Plant | 4 | 10 |
| The Serpent | 5 | 10 |
| The Ox | 6 | 10 |
| Amber Acorn, Verdant Leaf, Violet Vessel, Crimson Heart, Cerulean Bell | 8 | 8 (Showdown only) |

### Showdown pool (hardcoded, see section 5 for code reference)

```c
const int showdown_pool[] = {
    BOSS_TYPE_AMBER_ACORN, BOSS_TYPE_VERDANT_LEAF,
    BOSS_TYPE_VIOLET_VESSEL, BOSS_TYPE_CRIMSON_HEART,
    BOSS_TYPE_CERULEAN_BELL
};
return showdown_pool[game_util_rand(0, 4)];
```

---

## 5. Reward System

| Blind | Display (`blind_reward()`) | Cashout (`CASHOUT_BLIND_MONEY`) |
|-------|---------------------------|----------------------------------|
| Small Blind | $3 | 3 (0 on Red Stake+) |
| Big Blind | $4 | 4 |
| Regular Boss | $5 | 5 |
| **Showdown Boss** | **$8** | **8** |

Showdown check: `g_game_state.run.ante % 8 == 0`

Files: `src/screen/blinds.c:49` (display), `src/events_actions.c:400` (cashout payout)

---

## 6. Hook Points (Where Boss Effects Fire)

Each boss ability hooks into one or more of these 5 points in the game loop:

### 6a. Boss application (`game_apply_boss_effect()` in `game.c:572`)
Called from `game_go_to_next_blind()` when advancing to boss blind.
- Sets `current_boss`
- **The Manacle**: decrements `base_hand_size`
- **Amber Acorn**: shuffles jokers 3×, flips face-down

### 6b. Round start (`game_start_ingame()` in `game.c:358`)
Called when entering a selected blind.
- **The Needle**: forces `current_hands = 1`
- **The Water**: forces `current_discards = 0`
- Resets per-round boss state (Eye/Mouth tracking)

### 6c. On press-PLAY (`game_util_press_play_boss_effects()` in `util_boss.c:339`)
Called before scoring coroutine starts, once per hand.
- Sets `boss_triggered = true` (Matador check)
- **The Pillar / Verdant Leaf**: re-debuffs all cards
- **The Fish**: sets `boss_fish_prepped = true`
- **Crimson Heart**: sets `boss_crimson_prepped = true`
- **The Tooth**: subtracts $1 per card played
- **The Hook**: discards 2 random cards from hand
- **Eclipse**: sets `boss_eclipse_prepped = true` (unused — kept for save compat)
- **Abyss**: zeros wealth (unused)

### 6d. Scoring pipeline (`events_score.c`)
- `SCORE_BOSS_EFFECTS` stage: **The Flint** halves base chips and mult
- `SCORE_CHECK_IF_END_ROUND` stage: **The Arm** level-down, **The Eye** marks hand type, **The Mouth** locks hand type, **The Ox** zeros money

### 6e. On draw to hand (`game_util_drawn_to_hand_boss_effects()` in `util_boss.c:408`)
Called after each draw event (new hand dealt).
- **Cerulean Bell**: forces one card always selected
- **Crimson Heart**: picks new random joker to debuff
- **The Fish**: flips drawn cards face-down after prior hand
- **The Mark**: flips face cards face-down
- **The Wheel**: 1-in-7 chance per card to flip face-down
- **The House**: first hand dealt fully face-down

---

## 7. Implementation Status

### ✅ Correct (matching wiki)

| Attribute | Status |
|-----------|--------|
| All 28 boss names | ✓ Match wiki |
| All min antes in availability | ✓ Match wiki |
| All score multipliers (Wall 4×, Needle 1×, Violet Vessel 6×, rest 2×) | ✓ Correct |
| All descriptions | ✓ Match wiki |
| Showdown pool | ✓ 5 real bosses, fires on `ante % 8 == 0` |
| Showdown reward $8 | ✓ |
| The Flint halving per hand | ✓ `current_base_*` recalculated each hand |
| Luchador debuffs boss on sell | ✓ |
| Chicot disables boss effects | ✓ Checked at every hook point (debuff, press-play, draw, round-start) |

### ❌ Behavioral Bugs (fixed in PR #715)

#### Bug 1: Matador fires for ALL bosses (should be conditional) — **FIXED**

**Evidence:** `util_boss.c:343` sets `boss_triggered = true` unconditionally. The Matador handler at `events_score.c:941` checks only `boss_triggered && current_boss >= 0`.

**Correct behavior per wiki:** Matador ($8 per trigger) should only fire for bosses with a per-hand ability that "activates":

| Should trigger | Should NOT trigger |
|---|---|
| The Arm, The Club, The Goad, The Head, The Window, The Psychic, The Eye, The Mouth, The Plant, The Pillar, The Flint, The Ox, Verdant Leaf | The Hook, The House, The Wheel, The Fish, The Water, The Manacle, The Serpent, The Needle, The Tooth, The Mark, Amber Acorn, Crimson Heart, Cerulean Bell, Violet Vessel |

**Fix:** `game_util_press_play_boss_effects()` should only set `boss_triggered = true` for bosses in the "Should trigger" list. Either a whitelist check, or move `boss_triggered` setting to individual boss case blocks.

#### Bug 2: The Serpent doesn't ignore hand size

**File:** `src/game_util.c:413`

```c
int game_util_get_draw_count() {
    int space = game_util_get_hand_size() - g_game_state.hand.card_count;
    if (g_game_state.boss.current_boss == BOSS_TYPE_THE_SERPENT) {
        if (g_game_state.run.hands_played_in_round > 0 || g_game_state.run.discards_used_in_round > 0)
            space = MIN(space, 3);
    }
    return space;
}
```

**Wiki says:** "After Play or Discard, always draw 3 cards (ignores hand size)"

**Bug:** If hand has 7 cards and hand size is 8, `space = 1`, `MIN(1, 3) = 1` — draws only 1 instead of 3. The Serpent should bypass hand size limits entirely.

**Fix:** Return `3` directly (not `MIN(space, 3)`) for The Serpent after first play/discard.

#### Bug 3: The Hook discards at wrong time

**Evidence:** `game_util_press_play_boss_effects()` fires at `input_game.c:335` before `game_move_selected_cards_to_played_cards()` at `events_score.c:103`. The Hook discards from `g_game_state.hand` while the player's selected cards are still in hand.

**Wiki says:** "Discards 2 random cards held in hand after every played hand" — cards **held in hand** (unplayed), not the cards the player just selected to score.

**Bug:** The Hook can discard cards the player selected to play, since the selected cards haven't been moved to `played_hand` yet.

**Fix options:**
a) Move The Hook discard logic to `game_util_drawn_to_hand_boss_effects()` (fires after played cards leave hand and new cards are drawn).
b) Add a new post-play hook between scoring and draw.
c) Move `game_move_selected_cards_to_played_cards()` before `game_util_press_play_boss_effects()` — but this would break other effects that expect cards in hand state (e.g., The Tooth counting cards, Pillar marking).

**Prefer option (a):** The Hook should discard from the new hand after scoring, before the boss draw effects fire.

---

### ❌ Remaining Gaps (not yet fixed)

#### Gap 4: Boss avoidance system missing

**Wiki says:** "Only the Boss Blinds with the fewest appearances will be selected—this means a Boss Blind will not appear again before all Boss Blinds have appeared once, including being defeated or rerolled."

**Our code:** `game_util_pick_boss_blind()` at `util_boss.c:209` picks randomly from available bosses with no tracking of previous appearances. Same boss can appear multiple times in a run.

**Impact:** Medium — players can face the same boss twice in one run, which the original game prevents. Reduces variety.

**Fix required:** Add a `seen_bosses[]` bitmask or counter to the save/run state. In `game_util_pick_boss_blind()`, filter out bosses that have already appeared this run (or weight toward unseen ones). Reset at new run.

#### Gap 5: Chicot + The Needle interaction

**Wiki says:** "For blinds with an extremely high score (The Wall and Violet Vessel), the score will return to normal (2x base chips), while The Needle won't have its score increased."

**Our code:** `game.c:29-34` — When Chicot is active, the boss mult is not applied, so the blind score defaults to `1.0 + blind * 0.5` = **2.0x** for boss blind. This correctly drops The Wall from 4x→2x and Violet Vessel from 6x→2x. But The Needle goes from **1x→2x** — it should stay at 1x.

```c
// game.c:29 — current code
if (g_game_state.run.blind == GAME_BLIND_BOSS && g_game_state.boss.current_boss >= 0
    && !game_util_has_joker_type(JOKER_TYPE_CHICOT))
{
    mult = game_util_get_boss_mult(g_game_state.boss.current_boss);
}
```

**Fix:** Add a special case for The Needle: when Chicot is active and the boss is The Needle, keep the 1x mult:

```c
if (g_game_state.run.blind == GAME_BLIND_BOSS && g_game_state.boss.current_boss >= 0) {
    if (game_util_has_joker_type(JOKER_TYPE_CHICOT)) {
        // Chicot: only The Needle keeps its reduced mult
        if (g_game_state.boss.current_boss == BOSS_TYPE_THE_NEEDLE)
            mult = 1.0;
    } else {
        mult = game_util_get_boss_mult(g_game_state.boss.current_boss);
    }
}
```

**Impact:** Low — Chicot is Legendary (rare). Only affects the specific combo of Chicot + The Needle.

---

## 8. BossState Struct (`src/game_types.h:834-853`)

```c
struct BossState {
    int current_boss;                              // BOSS_TYPE_* or BOSS_TYPE_NONE (-1)
    int boss_triggered;                            // Set by press_play_boss_effects, consumed by Matador
    int boss_last_hand_played;                     // Last hand type played this round
    int round_discards_used;                       // Discards used in current round
    int boss_mouth_hand;                           // The Mouth: -1 = unset, else locked hand type
    bool boss_eyes_used[GAME_POKER_HAND_COUNT];   // The Eye: which hands played
    int boss_hand_total_plays[GAME_POKER_HAND_COUNT]; // Total plays per hand type
    int boss_most_played_hand;                     // The Ox: most frequently played hand
    int round_hand_play_count[GAME_POKER_HAND_COUNT];  // Per-hand-type play count (Card Sharp/Obelisk)
    int boss_crimson_debuffed_joker;               // Crimson Heart: index or -1
    bool boss_crimson_prepped;                     // Crimson Heart: pending for next draw
    int boss_rerolls_remaining;                    // Director's Cut rerolls
    bool boss_fish_prepped;                        // The Fish: pending face-down
    bool boss_verdant_disabled;                    // Verdant Leaf: debuff active until joker sold
    int boss_eclipse_debuffed_1, boss_eclipse_debuffed_2; // Unused (deprecated)
    bool boss_eclipse_prepped;                     // Unused (deprecated)
};
```

---

## 9. Reroll System (Director's Cut / Retcon)

- `BOSS_REROLL_COST = $10` per reroll
- Without voucher: `boss_rerolls_remaining = 0`
- With Director's Cut: `boss_rerolls_remaining = 1`
- With Retcon: `boss_rerolls_remaining = 99` (practically unlimited)
- Reroll calls `game_util_pick_boss_blind(ante)` again (uses same Showdown/regular pool logic)
- Rerolling on Ante 8+ always rolls Showdown pool
- Rerolling on other antes always rolls regular pool

---

## 10. Testing Notes

### Verification checklist

#### Core mechanics
- [ ] All 28 bosses appear within correct ante ranges
- [ ] Showdown pool fires at ante 8, 16, 24, 32
- [ ] Regular bosses do not appear at ante 8+
- [ ] All 5 Showdown bosses have $8 reward
- [ ] All regular bosses have $5 reward
- [ ] Matador only fires for Matador-compatible bosses
- [ ] The Serpent draws 3 regardless of hand size
- [ ] The Hook discards from unplayed cards only

#### Chicot interaction
- [ ] Chicot disables all boss effects (debuffs, per-hand abilities, draw effects)
- [ ] Chicot + The Wall = score drops from 4x to 2x
- [ ] Chicot + Violet Vessel = score drops from 6x to 2x
- [ ] Chicot + The Needle = score stays at 1x (not bumped to 2x)

#### Boss avoidance
- [ ] Bosses do not repeat until all available bosses have appeared once

#### Voucher & Joker interaction
- [ ] Luchador clears current boss on sell
- [ ] Director's Cut rerolls work on boss screen (1 reroll)
- [ ] Retcon allows unlimited rerolls
- [ ] Rerolling on ante 8+ always gives Showdown pool
- [ ] Rerolling on other antes always gives regular pool

### Known issues (pre-existing, unrelated)
- `input_menu.c:60` — `RunSetupState` missing `active_tab` member (breaks build)

---

*Generated 2026-07-27. Wiki reference: https://balatrowiki.org/w/Blinds_and_Antes*

## See Also
- [[docs/design/specs/ingame|In-Game]]
- [[docs/architecture/game-systems|Game Systems]]
- [[docs/feature-parity|Feature Parity]]
