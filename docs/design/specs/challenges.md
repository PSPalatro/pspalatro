---
type: doc
status: done
area: project
tags: [challenges]
---

# Challenges — Specification

**Current** — Challenges — Specification.
**Purpose:** Defines all 20 Challenge Mode decks, their custom rules, starting loadouts, ban lists, unlock progression, restriction system, and implementation status against the Balatro wiki.

**Source:** `src/challenge.c`, `src/game_types.h` (struct definitions, enums, modifier fields), `src/game_state.c` (`game_start_challenge_run` dispatch), `src/util_boss.c` (boss ban checking), `src/game_shop.c` (voucher ban), `src/util_shop.c` (joker ban)
**Wiki reference:** https://balatrowiki.org/w/Challenge_Mode

---

## 1. Challenge Basics

- **20 challenge decks** — fixed-configuration runs with custom rules, restrictions, and setups
- **White Stake only** — challenges ignore stake selection; always play on White Stake difficulty
- **No deck selection** — challenges use their own modified decks (or standard deck with rules)
- **No seed entry** — seed is fixed per challenge (or random depending on `CHALLENGE_RULE_SET_SEED`)
- **Goal:** Reach Ante 8 and defeat the boss blind (same as standard run)
- **Profile progress tracking:** `Profile.challenges_completed` / `challenges_total`

### Unlock Progression

- **First 5 challenges** unlocked by winning on 5 different standard decks
- **Challenges 6–20** unlocked sequentially: each challenge unlocked by completing the previous one
- Implemented via `game_is_challenge_unlocked()` in `src/challenge.c:499-508`

### Unlock formula

```c
bool game_is_challenge_unlocked(int idx)
{
    if (idx < 5) return true; // first 5 always unlocked
    int completed_count = 0;
    for (int i = 0; i < CHALLENGE_COUNT; i++)
        if (g_challenges_save.completed[i]) completed_count++;
    // unlock 5 at a time based on completions
    return idx < (completed_count / 5 + 1) * 5;
}
```

---

## 2. Enum & Types

### ChallengeCustomRule (`src/game_types.h:435-450`)

```c
enum ChallengeCustomRule {
    CHALLENGE_RULE_NO_REWARD,           // blind rewards removed
    CHALLENGE_RULE_NO_REWARD_SPECIFIC,  // reward removed for specific blind size
    CHALLENGE_RULE_NO_EXTRA_HAND_MONEY, // no $ per remaining hand
    CHALLENGE_RULE_NO_INTEREST,         // no interest
    CHALLENGE_RULE_CHIPS_DOLLAR_CAP,    // score capped by money
    CHALLENGE_RULE_FLIPPED_CARDS,       // starting cards flipped up (value = count)
    CHALLENGE_RULE_MINUS_HAND_SIZE_PER_X, // lose hand size per X dollars
    CHALLENGE_RULE_ALL_ETERNAL,         // all jokers eternal
    CHALLENGE_RULE_DEBUFF_PLAYED_CARDS, // played cards debuffed
    CHALLENGE_RULE_SET_ETERNAL_ANTE,    // jokers become eternal after ante N
    CHALLENGE_RULE_SET_JOKER_SLOTS_ANTE,// joker slots expand at ante N
    CHALLENGE_RULE_INFLATION,           // shop prices increase each round
    CHALLENGE_RULE_NO_SHOP_JOKERS,      // jokers never in shop
    CHALLENGE_RULE_DISCARD_COST,        // costs $ per discard
    CHALLENGE_RULE_SET_SEED,            // fixed RNG seed
};
```

### Struct: ChallengeCustomRuleEntry

```c
struct ChallengeCustomRuleEntry {
    enum ChallengeCustomRule id;
    int value;           // 0 for bool rules, >0 for parameterized
    int blind_type;      // for NO_REWARD_SPECIFIC: 0=Small, 1=Big, 2=Boss
};
```

### Struct: ChallengeModifierEntry

```c
struct ChallengeModifierEntry {
    int dollars;
    int hands;
    int discards;
    int hand_size;
    int joker_slots;
    int consumable_slots;
    int reroll_cost;
};
```

### Struct: ChallengeJokerEntry

```c
struct ChallengeJokerEntry {
    int type;            // JOKER_TYPE_*
    int edition;         // 0=base, 1=foil, 2=holo, 3=poly, 4=negative
    bool eternal;
};
```

### Struct: ChallengeConsumableEntry

```c
struct ChallengeConsumableEntry {
    int type;            // 0=tarot, 1=planet, 2=spectral
    int subtype;         // TAROT_TYPE_*, PLANET_TYPE_*, SPECTRAL_TYPE_*
};
```

### Struct: ChallengeVoucherEntry

```c
struct ChallengeVoucherEntry {
    int type;            // VOUCHER_TYPE_*
};
```

### Struct: ChallengeBannedEntry

```c
struct ChallengeBannedEntry {
    int type;            // 0=joker, 1=voucher, 2=blind
    int id;              // JOKER_TYPE_*, VOUCHER_TYPE_*, BOSS_TYPE_*
};
```

### Struct: ChallengeDeckConfig

```c
struct ChallengeDeckConfig {
    int card_count;
    struct { uint8_t rank; uint8_t suit; uint8_t enhancement; uint8_t edition; } cards[52];
};
```

### Struct: Challenge (`src/game_types.h:493-505`)

```c
#define CHALLENGE_COUNT 20
#define CHALLENGE_NAME_LEN 48
#define CHALLENGE_ID_LEN 32

struct Challenge {
    const char name[CHALLENGE_NAME_LEN];
    const char id[CHALLENGE_ID_LEN];
    struct ChallengeModifierEntry modifiers;
    struct ChallengeJokerEntry jokers[8];
    struct ChallengeConsumableEntry consumables[8];
    struct ChallengeVoucherEntry vouchers[8];
    struct ChallengeCustomRuleEntry rules[8];
    struct ChallengeBannedEntry bans[16];
    struct ChallengeDeckConfig deck;
    bool has_custom_deck;
};
```

### Modifier fields on run state (`src/game_types.h:983-993`)

```c
bool challenge_active;
int challenge_index;                    // -1 if not in challenge
struct ChallengeCustomRuleEntry challenge_rules[8];
struct ChallengeBannedEntry challenge_bans[16];
int challenge_eternal_ante;             // SET_ETERNAL_ANTE value
int challenge_joker_slots_ante;         // SET_JOKER_SLOTS_ANTE value
int challenge_inflation_counter;        // INFLATION counter
int challenge_discard_cost;             // DISCARD_COST value
int challenge_flipped_count;            // FLIPPED_CARDS count
int challenge_hand_size_reduction;      // MINUS_HAND_SIZE_PER_X tracking
```

---

## 3. Full Challenge Table

### Deck Macros (`src/challenge.c`)

| Macro | Cards | Content |
|-------|-------|---------|
| `STD_DECK_52` | 52 | Standard 52-card deck (ranks 2–14, 4 suits) |
| `MEDUSA_DECK_52` | 52 | Standard with all face cards (J/Q/K) set to Stone enhancement |
| `GLASS_DECK_52` | 52 | All cards set to Glass enhancement |
| `CITY_DECK_52` | 52 | Ranks 4–14 only (11 ranks × 4 suits + 8 duplicates to pad to 52) |
| `MAD_DECK_32` | 32 | Ranks 2–9 only (8 ranks × 4 suits, 32 cards) |

### Challenge Data

| Nr | Name | Rules | Starting Items | Deck | Bans |
|----|------|-------|----------------|------|------|
| 1 | The Omelette | No blind reward money. No extra hand money. No interest. | 5× Egg (no edition, non-eternal) | Standard | Rocket, Satellite, To The Moon, Golden Joker, Seed Money |
| 2 | 15 Minute City | None | Eternal Ride The Bus + Eternal Shortcut | 2 copies of every face card (ranks 11–14, 44 cards + 8 duplicate 4s/5s), no Aces/2s/3s | None |
| 3 | Rich get Richer | Chips cannot exceed current `$`. | Start with $100. Seed Money + Money Tree vouchers. | Standard | None |
| 4 | On a Knife's Edge | None | Eternal Ceremonial Dagger (pinned leftmost) | Standard | None |
| 5 | X-ray Vision | 1 in 4 cards drawn face down (1:4 flip chance). | None | Standard | None |
| 6 | Mad World | No extra hand money. No interest. | Eternal Negative Pareidolia + Eternal Business Card | Ranks 2–9 only (32 cards) | The Plant |
| 7 | Luxury Tax | Lose 1 hand size per `$5` (MINUS_HAND_SIZE_PER_X = 5). Start hand size 10. | None | Standard | None |
| 8 | Non-Perishable | All Jokers Eternal. | None | Standard | Gros Michel, Cavendish, Ice Cream, Turtle Bean, Ramen, Diet Cola, Seltzer, Popcorn, Luchador (perishable/consumable jokers that break eternal model) |
| 9 | Medusa | None | Eternal Marble Joker | All face cards (J/Q/K) replaced by Stone cards | None |
| 10 | Double or Nothing | All played cards debuffed after scoring. | None | Standard (with Red Seal on all cards) | None |
| 11 | Typecast | At Ante 4: all Jokers become eternal (`SET_ETERNAL_ANTE = 4`). At Ante 4: joker slots expand (`SET_JOKER_SLOTS_ANTE = 4`). | None | Standard | Verdant Leaf |
| 12 | Inflation | +`$1` price on every purchase, stacked per round (INFLATION). | Credit Card | Standard | Clearance Sale |
| 13 | Bram Poker | Jokers don't appear in shop. | Eternal Vampire. Tarots: The Emperor + The Empress. Voucher: Magic Trick + Illusion. | Standard | None |
| 14 | Fragile | None | 2× Eternal Negative Oops! All 6s | All Glass deck (52 cards) | Hanging Chad, Glass Joker, Certificate, Golden Ticket. Plus tarots (7), spectrals (3), vouchers (2), Standard Pack tag that add enhancements (wiki ban set). |
| 15 | Monolith | None | Eternal Obelisk + Eternal Negative Marble Joker | Standard | None |
| 16 | Blast Off | 2 hands, 2 discards, 4 joker slots. | Eternal Constellation + Eternal Rocket, Planet Merchant + Planet Tycoon vouchers | Standard | Burglar, Grabber, Nacho Tong |
| 17 | Five-Card Draw | 6 discards, 5 hand size, 7 joker slots. | Card Sharp + Joker | Standard | Juggler, Merry Andy, Drunkard |
| 18 | Golden Needle | `$`1 per discard. 1 hand, 6 discards, start `$`10. | Credit Card | Standard | Burglar, Grabber, Nacho Tong |
| 19 | Cruelty | No small blind reward. No big blind reward. 3 joker slots. | None | Standard | None |
| 20 | Jokerless | Jokers don't appear in shop. 0 joker slots. | None | Standard | Joker Stencil, DNA, Sixth Sense, Certificate, Verdant Leaf, Crimson Heart, Amber Acorn |

---

## 4. Challenge Restrictions System

### 4a. Custom Rules (`enum ChallengeCustomRule`)

Rules are stored in `challenge_rules[8]` as `{id, value, blind_type}` tuples and checked via `challenge_has_rule()` / `challenge_get_rule_value()`.

| Rule ID | Type | Effect |
|---------|------|--------|
| `NO_REWARD` | Bool | All blind rewards ($3/$4/$5/$8) are set to 0 |
| `NO_REWARD_SPECIFIC` | Parameterized | `blind_type` field: 0=Small, 1=Big, 2=Boss; removes reward for that blind |
| `NO_EXTRA_HAND_MONEY` | Bool | No `$` per remaining hand at end of round |
| `NO_INTEREST` | Bool | Interest rate set to 0 (`g_game_state.modifiers.no_interest = true`) |
| `CHIPS_DOLLAR_CAP` | Bool | Scoring chips cannot exceed current money (`$`) |
| `FLIPPED_CARDS` | Value=N | 1-in-N chance each card is drawn face-down |
| `MINUS_HAND_SIZE_PER_X` | Value=N | Lose 1 hand size per N `$` held |
| `ALL_ETERNAL` | Bool | Every joker acquired in the run starts Eternal |
| `DEBUFF_PLAYED_CARDS` | Bool | All cards played in a hand are debuffed after scoring |
| `SET_ETERNAL_ANTE` | Value=N | At Ante N, all existing jokers become Eternal |
| `SET_JOKER_SLOTS_ANTE` | Value=N | At Ante N, joker slot count is set to N (e.g., Ante 4 → 4 joker slots) |
| `INFLATION` | Bool | Shop prices increase by `$`1 per round (`challenge_inflation_counter` increments) |
| `NO_SHOP_JOKERS` | Bool | Joker items never appear in shop slots |
| `DISCARD_COST` | Value=N | Each discard costs `$`N (`challenge_discard_cost` field) |
| `SET_SEED` | Bool | Run uses a fixed seed from the challenge definition |

### 4b. Ban System (`challenge_is_banned()`)

Bans are stored in `challenge_bans[16]` as `{type, id}` tuples and checked at item generation time.

| Ban Type | Enum Value | Target | Checked In |
|----------|-----------|--------|------------|
| 0 | — | Joker type (`JOKER_TYPE_*`) | `util_shop.c:238` — joker shop generation skips banned types |
| 1 | — | Voucher type (`VOUCHER_TYPE_*`) | `game_shop.c:533-538` — voucher assignment skips banned types |
| 2 | — | Boss blind type (`BOSS_TYPE_*`) | `util_boss.c:219` — boss selection filters out banned bosses |

**Flow:**

```
game_shop.c (voucher):
    for each voucher to offer:
        if challenge_active && challenge_is_banned(1, voucher_type) → skip

util_shop.c (joker):
    for each joker type during shop fill:
        if challenge_is_banned(0, joker_type) → skip

util_boss.c (boss pick):
    for each available boss in g_boss_availability[]:
        if challenge_active && challenge_is_banned(2, boss_type) → skip
```

---

## 5. Implementation Notes

### Source file: `src/challenge.c`

Contains:
- `g_challenges[CHALLENGE_COUNT]` — the challenge definitions table (691 lines total)
- `game_save_challenges()` — writes `challenges.dat`
- `game_load_challenges()` — reads `challenges.dat`
- `game_init_challenges()` — initializes challenge save state
- `game_is_challenge_completed(idx)` — check completion flag
- `game_is_challenge_unlocked(idx)` — unlock progression check
- `game_complete_challenge(idx)` — mark challenge completed, save
- `challenge_is_banned(ban_type, ban_id)` — runtime ban lookup
- `challenge_has_rule(rule_id)` / `challenge_get_rule_value(rule_id)` — runtime rule lookup
- `game_start_challenge_run(challenge_idx)` — applies all challenge overrides

### Challenge Save File: `challenges.dat`

| Field | Size | Description |
|-------|------|-------------|
| Magic | `uint32_t` | `0x43484C47` (`"CHLG"`) |
| Version | `uint32_t` | 1 |
| Completed | `uint8_t[20]` | 1=completed, 0=not completed, one per challenge |

Path: `SAVE_PATH "challenges.dat"` (typically `ms0:/data/psp-latro/challenges.dat`)

### Run Init Flow

```
game_start_run()
    ↓
if modifiers.challenge_active:
    game_start_challenge_run(modifiers.challenge_index)
        ↓
    memcpy challenge_rules[] from challenge definition
    memcpy challenge_bans[] from challenge definition
    override modifiers (dollars, hands, discards, hand_size, joker_slots, etc.)
    copy custom deck → full_deck → current_deck (if has_custom_deck)
    add starting jokers (up to 8)
    add starting consumables (up to 8)
    apply starting vouchers
    parse rules for immediate-effect tracking (no_interest, flipped_count, etc.)
```

### Run Win Flow

When player wins on a challenge run:
```
game_complete_challenge(challenge_index)
    → sets completed[challenge_index] = 1
    → saves challenges.dat
```

### Hook Points (Where Challenge Restrictions Apply)

| Hook | File | What fires |
|------|------|------------|
| Shop joker generation | `util_shop.c:238` | `challenge_is_banned(0, joker_type)` |
| Shop voucher generation | `game_shop.c:533-538` | `challenge_is_banned(1, voucher_type)` |
| Boss selection | `util_boss.c:219` | `challenge_is_banned(2, boss_type)` |
| Interest calculation | `events_actions.c` | `modifiers.no_interest` (set by rule) |
| Blind reward payout | `screen/blinds.c` | `CHALLENGE_RULE_NO_REWARD`, `NO_REWARD_SPECIFIC` |
| Extra hand money | `events_actions.c` cashout | `CHALLENGE_RULE_NO_EXTRA_HAND_MONEY` |
| Hand size | `game_util.c` | `CHALLENGE_RULE_MINUS_HAND_SIZE_PER_X` recalculation |
| Joker acquisition | `game_shop.c`, booster open | All joker additions check `CHALLENGE_RULE_ALL_ETERNAL` |
| Shop pricing | `game_shop.c` | `CHALLENGE_RULE_INFLATION` adds per-round surcharge |
| Discard action | `game.c` input handler | `CHALLENGE_RULE_DISCARD_COST` deducts money |
| Card draw | `game.c` dealing | `CHALLENGE_RULE_FLIPPED_CARDS` face-down chance |
| Played card scoring | `events_score.c` | `CHALLENGE_RULE_DEBUFF_PLAYED_CARDS` post-scoring debuff |
| Score calculation | `events_score.c` | `CHALLENGE_RULE_CHIPS_DOLLAR_CAP` clamps chips to money |
| Shop joker availability | `util_shop.c` | `CHALLENGE_RULE_NO_SHOP_JOKERS` removes joker category |
| Ante N event | `game.c` | `CHALLENGE_RULE_SET_ETERNAL_ANTE`, `SET_JOKER_SLOTS_ANTE` fire |

### Per-Challenge Status

| # | Name | Status | Notes |
|---|------|--------|-------|
| 1 | The Omelette | ✅ Implemented | Rules and bans match wiki |
| 2 | 15 Minute City | ✅ Implemented | Custom deck, eternal ride the bus + shortcut |
| 3 | Rich get Richer | ✅ Implemented | Seed Money + Money Tree via voucher_flags |
| 4 | On a Knife's Edge | ✅ Implemented | Eternal Ceremonial Dagger |
| 5 | X-ray Vision | ✅ Implemented | FLIPPED_CARDS rule with value=4 (1:4 chance) |
| 6 | Mad World | ✅ Implemented | 32-card deck, Eternal Negative Pareidolia + Business Card |
| 7 | Luxury Tax | ✅ Implemented | Starting hand_size=10, MINUS_HAND_SIZE_PER_X=5 |
| 8 | Non-Perishable | ⚠️ Missing bans | Luchador banned in code; Mr. Bones, Invisible Joker, Verdant Leaf (blind) missing from ban list |
| 9 | Medusa | ✅ Implemented | MEDUSA_DECK_52 macro, Eternal Marble Joker |
| 10 | Double or Nothing | ✅ Implemented | DEBUFF_PLAYED_CARDS rule. Red seal on all cards deferred (seal field not yet in deck macro — init-only for now) |
| 11 | Typecast | ✅ Implemented | SET_ETERNAL_ANTE=4, SET_JOKER_SLOTS_ANTE=4. Verdant Leaf banned. |
| 12 | Inflation | ✅ Implemented | INFLATION rule, Credit Card. Clearance Sale banned. |
| 13 | Bram Poker | ✅ Implemented | NO_SHOP_JOKERS, Eternal Vampire, starting tarots+vouchers |
| 14 | Fragile | ⚠️ Minimal bans | GLASS_DECK_52 implemented. Only 3 joker bans in code; wiki bans include 7 tarots, 3 spectrals, 2 vouchers, Standard Pack tag |
| 15 | Monolith | ✅ Implemented | Eternal Obelisk + Eternal Negative Marble Joker |
| 16 | Blast Off | ✅ Implemented | 2 hands, 2 discards, 4 joker slots. Eternal Constellation + Rocket |
| 17 | Five-Card Draw | ✅ Implemented | 6 discards, 5 hand size, 7 joker slots. Juggler/Merry Andy/Drunkard banned. |
| 18 | Golden Needle | ✅ Implemented | 1 hand, 6 discards, DISCARD_COST=1, start $10. Credit Card. |
| 19 | Cruelty | ✅ Implemented | 3 joker slots, NO_REWARD_SPECIFIC for small+big blinds |
| 20 | Jokerless | ✅ Implemented | 0 joker slots, NO_SHOP_JOKERS. Joker Stencil + DNA + Sixth Sense + Certificate banned. Verdant Leaf + Crimson Heart + Amber Acorn banned. |

### UI Entry Point

- `ui_build_challenges()` declared in `src/ui.h:337`
- `ui_challenges_draw()` in `src/ui/ui_challenges.c`
- Stage dispatch: `GAME_SUBSTAGE_MENU_CHALLENGES` (14) — accessible from run setup tab 2

### Cross-References

- **Stakes:** Challenges only playable on White Stake — see `stakes.md`
- **Standard decks:** 15 standard decks vs 20 challenge decks — see `decks.md`
- **Boss bans:** Challenge 8 bans Verdant Leaf (stretch), Challenges 14/20 ban specific boss blinds — see `boss-blinds.md`

---

## 6. Testing Notes

### Verification checklist

#### Core mechanics
- [ ] All 20 challenges display in the Challenges menu
- [ ] First 5 challenges unlocked initially (no completions needed)
- [ ] Challenges 6+ unlock progressively by completing earlier challenges
- [ ] Each challenge starts with correct modifiers, jokers, consumables, vouchers
- [ ] Each challenge starts with correct deck (standard or custom)
- [ ] All challenge runs use White Stake
- [ ] `challenges.dat` persists completion state across sessions

#### Restriction enforcement
- [ ] Banned jokers never appear in shop
- [ ] Banned vouchers never appear in shop
- [ ] Banned boss blinds never appear
- [ ] `NO_REWARD` removes all blind money
- [ ] `NO_REWARD_SPECIFIC` removes money for specified blind size only
- [ ] `NO_EXTRA_HAND_MONEY` removes end-of-round hand payout
- [ ] `NO_INTEREST` removes interest
- [ ] `CHIPS_DOLLAR_CAP` clamps scoring chips to current money
- [ ] `FLIPPED_CARDS` applies 1-in-N face-down chance on draw
- [ ] `MINUS_HAND_SIZE_PER_X` reduces hand size as money increases
- [ ] `ALL_ETERNAL` makes all acquired jokers Eternal
- [ ] `DEBUFF_PLAYED_CARDS` debuffs played cards after scoring
- [ ] `SET_ETERNAL_ANTE` makes jokers Eternal at the specified ante
- [ ] `SET_JOKER_SLOTS_ANTE` expands joker slots at the specified ante
- [ ] `INFLATION` increases shop prices each round
- [ ] `NO_SHOP_JOKERS` removes jokers from shop entirely
- [ ] `DISCARD_COST` deducts money per discard

#### Challenge-specific behavior
- [ ] The Omelette: Eggs gain value over time, no reward/interest income
- [ ] 15 Minute City: Ride the Bus gains xMult, Shortcut enables straights with gaps
- [ ] Rich get Richer: chips cannot exceed money (start $100)
- [ ] On a Knife's Edge: Ceremonial Dagger must be leftmost (pinned)
- [ ] X-ray Vision: ~1 in 4 cards face-down
- [ ] Mad World: Pareidolia makes all cards face cards, Business Card gives money on face card play
- [ ] Luxury Tax: hand size drops as money grows
- [ ] Non-Perishable: all jokers eternal, no perishable consumables
- [ ] Medusa: Marble Joker adds stone cards, face cards are stone
- [ ] Double or Nothing: debuffed after scoring, red seals for extra triggers
- [ ] Typecast: jokers become eternal and slots open at ante 4
- [ ] Inflation: prices climb each round
- [ ] Bram Poker: no jokers in shop, Vampire with tarot generation
- [ ] Fragile: double Oops All 6s with all glass deck = perpetual glass breaks
- [ ] Monolith: Obelisk + Marble Joker, deck fills with stone cards
- [ ] Blast Off: limited hands/discards/slots, Constellations+Rocket scaling
- [ ] Five-Card Draw: large hand size, many discards, low hand size to draw
- [ ] Golden Needle: discard costs $, only 1 hand
- [ ] Cruelty: no blind money, limited joker slots
- [ ] Jokerless: 0 joker slots, no jokers in shop

---

*Generated 2026-07-27. Wiki reference: https://balatrowiki.org/w/Challenge_Mode*

## See Also
- [[docs/design/specs/jokers|Jokers]]
- [[docs/architecture/game-systems|Game Systems]]
- [[docs/feature-parity|Feature Parity]]
