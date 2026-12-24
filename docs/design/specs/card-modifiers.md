---
type: doc
status: done
area: project
tags: [card,modifiers]
---

# Card Modifiers — Specification

**Current** — Card Modifiers — Specification.
**Purpose:** Defines all 4 modifier types (Enhancements, Editions, Seals, Stickers), their effects, pricing, appearance rates, data structures, debuff interactions, and implementation status against the Balatro wiki.

**Source:** `src/types.h`, `src/game_types.h`, `src/events_score.c`, `src/game_shop.c`, `src/util_cards.c`
**Wiki reference:** https://balatrowiki.org/w/Enhancements_and_Editions

---

## 1. Modifier Types Overview

Playing cards may have one of each type simultaneously (one enhancement + one edition + one seal). Jokers may have one edition + multiple stickers (eternal, perishable, rental). Consumables normally have none (exception: Negative edition from Perkeo).

| Type | Applies To | Max per Item | Persistence |
|------|-----------|-------------|-------------|
| Enhancement | Playing cards | 1 | Permanent on card |
| Edition | Playing cards, Jokers, Consumables | 1 | Permanent on card/joker |
| Seal | Playing cards | 1 | Permanent on card |
| Sticker | Jokers | 3 | Permanent on joker |

---

## 2. Enums & Types

### Enhancement Types (`src/types.h:142-151`)

```c
#define CARD_ENHANCEMENT_NONE   0
#define CARD_ENHANCEMENT_BONUS  1
#define CARD_ENHANCEMENT_MULT   2
#define CARD_ENHANCEMENT_WILD   3
#define CARD_ENHANCEMENT_GLASS  4
#define CARD_ENHANCEMENT_STEEL  5
#define CARD_ENHANCEMENT_STONE  6
#define CARD_ENHANCEMENT_GOLD   7
#define CARD_ENHANCEMENT_LUCKY  8
#define CARD_ENHANCEMENT_COUNT  9
```

Display names: `g_enhancement_names[CARD_ENHANCEMENT_COUNT]` (`src/types.h:153`)
Hint text: `g_enhancement_hint[CARD_ENHANCEMENT_COUNT]` (`src/types.h:154`)

### Edition Types (`src/types.h:156-161`)

```c
#define CARD_EDITION_BASE          0
#define CARD_EDITION_FOIL          1
#define CARD_EDITION_HOLOGRAPHIC   2
#define CARD_EDITION_POLYCHROME    3
#define CARD_EDITION_NEGATIVE      4
#define CARD_EDITION_COUNT         5
```

Display names: `g_edition_names[CARD_EDITION_COUNT]` (`src/types.h:163`)
Hint text: `g_edition_hint[CARD_EDITION_COUNT]` (`src/types.h:164`)

### Seal Types (`src/types.h:166-171`)

```c
#define CARD_SEAL_NONE      0
#define CARD_SEAL_GOLD      1
#define CARD_SEAL_RED       2
#define CARD_SEAL_BLUE      3
#define CARD_SEAL_PURPLE    4
#define CARD_SEAL_COUNT     5
```

### Sticker Flags

Stickers are not an enum — they are individual boolean fields on the `struct Joker`:

```c
// src/game_types.h:209-212
bool eternal;
bool perishable;
uint8_t perishable_timer;  // rounds remaining before debuff
bool rental;
```

---

## 3. Data Structures

### Card struct (`src/types.h:221-237`)

```c
struct Card
{
    struct DrawObject draw;
    uint8_t rank;
    uint8_t suit;
    uint16_t extra_chips;
    uint8_t enhancement, edition, seal;
    bool selected;
    bool debuffed;
    bool played_this_ante;
    bool forced_selection;
    bool facing;
};
```

Enhancement/edition/seal are packed as `uint8_t` fields — each stores the `CARD_*` enum value.

### Joker struct (`src/game_types.h:203-219`)

```c
struct Joker
{
    struct DrawObject draw;
    uint8_t type;
    uint8_t edition;
    bool eternal;
    bool perishable;
    uint8_t perishable_timer;
    bool rental;
    bool debuffed;
    int param1;
    int repeat;
    int pulse_timer;
    int value;
};
```

### Save entries

`SaveCardEntry` (`src/game_types.h:1482-1490`): mirrors Card struct — `enhancement`, `edition`, `seal` fields.
`SaveJokerEntry` (`src/game_types.h:1463-1474`): mirrors Joker struct — `edition`, `eternal`, `perishable`, `perishable_timer`, `rental` fields.

---

## 4. Enhancement Effects

| Enhancement | Effect | C implementation | Card Predicate |
|-------------|--------|------------------|----------------|
| Bonus | +30 Chips when scored | `SCORE_ENHANCEMENTS` (`events_score.c`) | `CARD_ENHANCEMENT_BONUS` |
| Mult | +4 Mult when scored | `SCORE_ENHANCEMENTS` | `CARD_ENHANCEMENT_MULT` |
| Wild | Counts as every suit for suit/flush checks; debuffed Wild loses the wildcard effect in flush calculation and falls back to its base suit | `util_cards.c` (`game_util_is_card_suit`, `game_util_are_2_cards_same_suit`), `game_poker_eval.c` | `card_is_wild()` at `types.h` |
| Glass | X2 Mult when scored; after scoring rolls 1 in 4 once per scoring Glass card to shatter; Glass Joker +0.75x, Canio +1x if face | `SCORE_ENHANCEMENTS`, `CHECK_GLASS_CARDS` / `GLASS_SHATTER_REMOVE` | `card_is_glass()` at `types.h` |
| Steel | X1.5 Mult while held in hand during hand scoring (not when played) | `SCORE_HAND` | `card_is_steel()` at `types.h` |
| Stone | +50 Chips (+ perma bonus), no rank/suit; every played Stone is appended to the scoring hand as a pure card | `game_util_get_card_chips`, `game_set_scoring_cards_in_played_hand` | `card_is_stone()` at `types.h` |
| Gold | $3 if held in hand at the end of a won round; no play-time scoring effect | `apply_end_of_round_held_card_effects` (`SCORE_END_ROUND`) | `CARD_ENHANCEMENT_GOLD` |
| Lucky | 1 in 5 chance +20 Mult AND independent 1 in 15 chance $20 (`pseudorandom('lucky_mult')` / `'lucky_money'`); either triggers Lucky Cat +0.25x | `SCORE_ENHANCEMENTS` | `CARD_ENHANCEMENT_LUCKY` |

### Enhancement scoring flow

Enhancement effects fire during `events_score.c` in the real scoring coroutine; reference
order is `eval_card` card fields then individual Joker effects (`card.lua:976-1091`,
`functions/common_events.lua:580-656`, `functions/state_events.lua:648-780`):

1. **`SCORE_ADD_CHIPS`**: base nominal + Hiker perma bonus; Stone uses 50 + perma bonus.
2. **`SCORE_ENHANCEMENTS`**: Bonus (+30 Chips), Mult (+4 Mult), Glass (X2 Mult), Lucky
   (two independent rolls), Gold Seal $3 `p_dollars`; debuffed card skips the whole pass
   (chips 0 and no enhancement/edition/joker effects). Gold card unlock only.
3. **`SCORE_EDITIONS`**: Foil (+50 Chips), Holographic (+10 Mult), Polychrome (X1.5).
4. **`SCORE_CARD_JOKER`**: individual Joker effects for the scored card (Hiker +5
   perma bonus, Golden Ticket $4 on Gold, Bloodstone, etc.).
5. **`SCORE_HAND`**: held-in-hand effects: Steel X1.5, Baron X1.5, Shoot the Moon +13,
   Reserved Parking $1 roll, Raised Fist +2*nominal.
6. **`CHECK_GLASS_CARDS`**: after all scoring, each scoring non-debuffed Glass card rolls
   1 in 4 once to shatter; Sixth Sense destroys a lone first-hand 6 and fires Glass Joker
   if that 6 was Glass.
7. **`SCORE_END_ROUND`**: after a won round, held Gold cards pay $3 and Blue Seals create
   their Planet (with Red Seal/Mime repetition for held card effects).

### Enhancement edge cases

- **Glass + Red Seal**: Red Seal repeats Glass's X2 Mult, but the shatter roll happens
  once per scoring card after scoring (`state_events.lua:961`), not per retrigger.
- **Steel + Red Seal / Mime**: held-card effects repeat once per Red Seal and once per
  Mime copy when the held card produced an effect; Steel's X1.5 applies again.
- **Stone cards**: only Stone cards in the played hand are appended as pure bonus cards;
  they still have no rank/suit for hand detection and suit checks (`state_events.lua:580-599`).
- **Gold + debuffed / loss**: Gold pays $3 only at the end of a WON round; debuffed cards
  and lost rounds pay nothing.
- **Lucky**: both rolls always happen independently; either (or both) can trigger and
  Lucky Cat gains +0.25x once per scoring pass where either triggered.
- **Wild + debuffed**: flush calculation (`is_suit(..., flush_calc=true)`) ignores a
  debuffed Wild's wildcard status and uses its base suit (Smeared grouping still applies);
  non-flush `is_suit` returns nil on debuffed cards. Boss suit debuffs use
  `is_suit(..., true)`, so any suit boss debuffs a Wild card.
- **Midas Mask / Vampire**: Midas turns scored face cards Gold before scoring; Vampire
  strips enhancements from scored non-debuffed cards and gains +0.1x per card removed.
  Both recompute the card's boss debuff state via `set_ability`.

---

## 5. Edition Effects

### On Playing Cards

| Edition | Effect | Hook Point |
|---------|--------|------------|
| Foil | +50 Chips when scored | `SCORE_EDITIONS` (after enhancement, before individual Joker effects) |
| Holographic | +10 Mult when scored | `SCORE_EDITIONS` |
| Polychrome | X1.5 Mult when scored | `SCORE_EDITIONS` |
| Negative | N/A (no effect on playing cards) | — |

### On Jokers

| Edition | Effect | Timing |
|---------|--------|--------|
| Foil | +50 Chips before joker ability | `SCORE_JOKER_EDITION_PRE` |
| Holographic | +10 Mult before joker ability | `SCORE_JOKER_EDITION_PRE` — so a Joker's own XMult multiplies it |
| Polychrome | X1.5 Mult after joker ability | `SCORE_JOKER_EDITIONS` |
| Negative | +1 Joker slot | Apply on acquire (`negative_count`), free on sell/destroy |

### On Consumables

| Edition | Effect |
|---------|--------|
| Negative | +1 Consumable slot (via Perkeo; `consumable_slots` bumped on acquire, released on sell/use) |

Only Negative is reachable on consumables; it has no scoring effect. Reference joker/consumable
loop (`state_events.lua:877-943`) evaluates jokers first, then consumables, and applies
Foil/Holographic before the main effect and Polychrome after it; the C scoring loop matches
for Jokers and consumables' Observatory main effect.

### Edition scoring flow

Edition effects on playing cards fire in `SCORE_EDITIONS` after the card's enhancement and
before individual Joker effects. On Jokers, Foil/Holographic fire in
`SCORE_JOKER_EDITION_PRE` before the Joker's own ability, and Polychrome fires in
`SCORE_JOKER_EDITIONS` after it (`state_events.lua:880-943`).

### Edition edge cases

- **Foil + Holographic + Polychrome**: A card or joker can only have one edition.
- **Negative Joker**: Adds +1 Joker slot while held via `jokers.negative_count`
  (`game_util_has_room_in_jokers`), and releases it when sold/destroyed; a debuffed
  Negative Joker still provides the slot.
- **Negative Consumable**: Created by Perkeo (Legendary Joker). Increases
  `economy.consumable_slots` by 1 while held and decrements on sell/use; persisted in
  SaveData v17.
- **Debuffed card/joker + Edition**: Edition bonuses (Foil/Holographic/Polychrome) are
  disabled when the card/joker is debuffed; the Negative slot bonus is not disabled by debuff.
- **Playing-card edition order**: Base chips → card enhancement (chips/mult/xMult/p_dollars)
  → card edition → individual Joker effects.
- **Joker edition order**: Foil/Holographic → Joker main ability → Polychrome. Holographic
  Cavendish therefore scores `(mult + 10) * 3`, not `mult * 3 + 10`.

---

## 6. Seal Effects

| Seal | Effect | Trigger Context |
|------|--------|-----------------|
| Gold | Earn $3 when card is played and scores | `SCORE_ENHANCEMENTS` — `p_dollars` per scoring pass |
| Red | Retrigger this card 1 time (scoring; held-card effects during scoring and end of round) | `SCORE_CARD_NEXT_JOKER` / `SCORE_NEXT_CARD_HAND` / `apply_end_of_round_held_card_effects` |
| Blue | Creates the Planet for the last played hand if held in hand at end of a won round | `apply_end_of_round_held_card_effects` (`SCORE_END_ROUND`) |
| Purple | Creates a Tarot card when discarded | discard flow in `events_actions.c` (`automated_event_discard`) |

### Seal scoring flow

- **Gold Seal**: Reference `Card:get_p_dollars` (`card.lua:1069-1074`) adds $3 for a
  Gold-sealed card when the card scores (`eval_card` in `G.play`), so it pays in
  `SCORE_ENHANCEMENTS` on every scoring pass (including Red Seal retriggers). It is not
  paid at end of round for a held card and not paid when debuffed (debuffed cards skip
  the scoring pass).
- **Red Seal**: Reference `Card:calculate_seal` (`card.lua:2244-2254`) returns one
  repetition when `context.repetition`; scoring cards retrigger their full scoring pass
  once (`SCORE_CARD_NEXT_JOKER`, reset per card). Held cards repeat their held-card effects
  (Steel, Baron, Shoot the Moon, Reserved Parking, Raised Fist) once per hand only when
  the card produced an effect (`SCORE_NEXT_CARD_HAND`); end-of-round held effects repeat
  once when the card produced an effect (Gold payout). Debuffed cards do not retrigger.
- **Blue Seal**: Reference `Card:get_end_of_round_effect` (`card.lua:1041-1064`) runs for
  each non-debuffed card held in hand at the end of a won round, with room in consumables,
  and creates the Planet whose `config.hand_type` equals `G.GAME.last_hand_played`
  (forced planet, no pool/RNG roll). Mime repeats it and each repetition rechecks room.
- **Purple Seal**: Reference `Card:calculate_seal({discard = true})`
  (`card.lua:2255-2270`, `state_events.lua:399-400`) fires when the sealed card is
  discarded (not at end of round): non-debuffed, room in consumables, one random available
  Tarot from the reference pool cull (fallback Strength). Room is consumed per discarded
  card.

### Seal edge cases

- **Red Seal + Glass**: Red Seal repeats Glass's X2 Mult and the card's other scoring
  fields, but the 1/4 shatter check happens once after scoring ends.
- **Red Seal + Steel / Baron / Raised Fist / Reserved Parking**: The held-card effect
  repeats once for the same card (Stacks with Mime for another repetition).
- **Red Seal + Lucky**: Both Lucky rolls are rolled again on the repeated pass.
- **Red Seal + Gold**: Gold enhancement end-of-round $3 is paid once per effective pass.
- **Mime + Blue Seal**: Blue Seal's planet creation repeats once per Mime copy while
  consumable room remains.
- **Blue Seal**: Only triggers at end of a WON round (end_round skips the held loop on
  game_over); not on every hand.
- **Purple Seal + Debuffed card**: `calculate_seal` starts with `if self.debuff then return
  nil end`, so a debuffed card does not generate a Tarot on discard. Likewise debuffed Red
  does not retrigger, debuffed Blue creates nothing, and debuffed Gold Seal pays nothing.
- **Gold Seal + held card**: no end-of-round/cashout payment.

---

## 7. Sticker Effects

| Sticker | Effect | Hook Point |
|---------|--------|------------|
| Eternal | Can't be sold or destroyed | `game_shop.c` sell validation, `events_actions.c` destruction logic |
| Perishable | Debuffed after 5 rounds | `game.c` round-start decrement, `perishable_timer` check |
| Rental | Lose $3 at end of round | `game.c` end-of-round wealth deduction |

### Sticker mechanics

- **Eternal**: Blocks `game_util_sell_joker()` and `game_util_destroy_joker()`. Checked in the sell-price and destroy-ability paths. Visual: lock icon overlay on the joker card.
- **Perishable**: On round start, `perishable_timer` decrements. When `perishable_timer == 0`, the joker's `debuffed` flag is set. Once debuffed, the joker provides no effect. Perishable jokers start with `perishable_timer = 5`. Visual: timer badge (e.g., "5", "4", ... "0") on the joker card.
- **Rental**: At end of round (cashout complete, before shop), $3 is subtracted from wealth. Cannot reduce wealth below $0. Visual: rent tag icon on the joker card.

### Sticker combinations

Jokers can have multiple stickers simultaneously (e.g., Eternal + Rental). All apply independently:
- **Eternal + Perishable**: Cannot be sold/destroyed, but will be debuffed after 5 rounds — effectively a dead slot.
- **Eternal + Rental**: Cannot be sold/destroyed, loses $3/round forever — a permanent money drain. The only way to free the slot is playing a joker that destroys jokers (e.g., Ceremonial Dagger — but Eternal blocks even that, making this combo a run-ending trap).

### Sticker stake unlocks

Stickers are tied to stake progression:

| Sticker | Unlock | Enabled by |
|---------|--------|------------|
| Eternal | Available at base stake+ | `RunState.enable_eternals` — always true (base game) |
| Perishable | Orange Stake+ | `RunState.enable_perishables` — `modifiers_perishable` |
| Rental | Gold Stake+ | `RunState.enable_rentals` — `modifiers_rental` |

Cosmetic stake stickers (Completionist++, Gold Stake win) have no gameplay effect — see `stakes.md`.

Display: ability stickers (eternal/perishable/rental) draw unconditionally on a joker that carries them (`joker_draw_stickers`, `card_render.c`). Earned win stickers (`joker_sticker[]`) show in the collection always and in-run via `joker_draw_win_sticker` only when `run_stake_stickers` is enabled (default false, reference `globals.lua:105`). Sticker modifiers are cleared at `game_start_run()`; challenge runs force White stake so no stake sticker flags leak in.

---

## 8. Pricing Modifiers

### Edition pricing on Jokers

| Edition | Added Cost |
|---------|-----------|
| Foil | +$2 |
| Holographic | +$3 |
| Polychrome | +$5 |
| Negative | +$5 |

Base joker price from `g_joker_types[].value`. Applied in `game_util_get_joker_buy_price()` (`game_util_api.h:35`).

### Edition pricing on Playing Cards

| Edition | Added Cost |
|---------|-----------|
| Foil | +$2 |
| Holographic | +$3 |
| Polychrome | +$5 |
| Negative | N/A (joker/consumable only) |

Base playing card price is $1 (standard card pack). Applied during `game_shop_create_item()`.

---

## 9. Appearance Rates

### On Shop Jokers

| Modifier | Base Rate | With Hone | With Glow Up |
|----------|----------|-----------|--------------|
| Foil | 2% | 4% | 8% |
| Holographic | 1.4% | 2.8% | 5.6% |
| Polychrome | 0.3% | 0.9% | 2.1% |
| Negative | 0.3% | 0.3% | 0.3% |
| Eternal | 30% | 30% | 30% |
| Perishable | 30% | 30% | 30% |
| Rental | 30% | 30% | 30% |

Note: Hone doubles foil/holo/poly rates. Glow Up doubles Hone rates (4× base for those three). Negative rate is unaffected by vouchers.

### On Playing Cards (Standard/Arcana Packs, Planet card generation, etc.)

| Modifier | Rate |
|----------|------|
| Any Enhancement | 40% (evenly distributed across 8 types, 5% each) |
| Any Edition | Foil 4%, Holographic 2.8%, Polychrome 1.2% (Negative N/A) |
| Any Seal | 20% (evenly distributed across 4 types, 5% each) |

Enhancement, edition, and seal rolls are independent — a card can roll enhancement + edition + seal simultaneously. The probability of any specific triple (e.g., Bonus + Foil + Gold Seal) is `0.40/8 × 0.04 × 0.20/4 = 0.05 × 0.04 × 0.05 = 0.0001` (0.01%).

### Voucher effects on playing cards

| Voucher | Effect on Edition Rates |
|---------|------------------------|
| Hone | Doubles edition rates (Foil 8%, Holographic 5.6%, Polychrome 2.4%) |
| Glow Up | Quadruples edition rates (Foil 16%, Holographic 11.2%, Polychrome 4.8%) |

### Effect on booster pack items

Standard Pack: Each card slot independently rolls enhancement (40%), edition (~8% total), seal (20%).
Mega Standard Pack: Same rates, 5 card slots.
Arcana/Mega Arcana: Tarot cards have no enhancement/edition/seal (exception: Negative from Perkeo).
Celestial/Mega Celestial: Planet cards have no modifiers.
Spectral/Mega Spectral: Spectral cards have no modifiers.
Buffoon/Mega Buffoon: Jokers follow shop generation rules (edition + sticker rates above).

---

## 10. Debuff Interaction

### What debuff disables

When a card or joker is debuffed (`Card.debuffed || Joker.debuffed == true`), ALL of the following are disabled:

- All enhancement effects (Bonus chips, Mult mult, Glass ×2, Steel ×1.5, Gold $3, Lucky rolls, Stone chips — though Stone maintains its "no rank/suit" identity for hand detection purposes)
- All edition bonuses (Foil chips, Holographic mult, Polychrome ×1.5)
- All seal effects (Gold $3, Red retrigger, Blue Planet creation, Purple Tarot on discard)

### What debuff does NOT disable

- **Negative edition slot bonus**: A debuffed Negative joker still provides +1 joker slot. A debuffed Negative consumable still provides +1 consumable slot.
- **Stone card identity**: A debuffed Stone card still has no rank/suit and is still treated as always-scoring for hand size purposes.
- **Sticker effects**: Eternal, Perishable, and Rental stickers still apply their effects regardless of debuff state. A debuffed Eternal joker still cannot be sold. A debuffed Rental joker still costs $3/round.

### Debuff sources

| Source | Scope | Duration |
|--------|-------|----------|
| Boss Blind suit debuff (Club/Goad/Head/Window) | Cards of that suit | Entire round |
| Boss Blind face debuff (The Plant) | Face cards | Entire round |
| Boss Blind pillar (The Pillar) | Cards played this ante | Entire round |
| Boss Blind Verdant Leaf | All cards until joker sold | Until 1 joker sold |
| Boss Blind Crimson Heart | 1 random joker | 1 hand |
| Perishable sticker expiry | That joker | Permanent (run end) |
| Flint halving | All cards (chips/mult halved) | 1 hand (resets per hand) |

See `boss-blinds.md` for per-boss debuff mechanics.

---

## 11. Implementation Status

### ✅ Correct (matching reference)

| Attribute | Status |
|-----------|--------|
| All 8 enhancement types | ✓ Audited against reference (#2934); each has a matrix verdict/evidence in `docs/card-effect-audit-matrix.md` |
| All 5 edition types (Base + 4) | ✓ Audited (#2934); scoring/card order and Negative slots match |
| All 4 seal types | ✓ Audited (#2934); Gold scoring, Red retriggers, Blue exact Planet, Purple discard-time creation match |
| All 3 sticker types | ✓ Boolean fields on Joker struct |
| Card/Joker struct fields | ✓ `types.h` / `game_types.h`; save entries round-trip enhancement/edition/seal in v17+ |
| Enhancement scoring | ✓ Bonus/Mult/Glass/Lucky/Gold Seal in `SCORE_ENHANCEMENTS`; Steel in `SCORE_HAND`; Stone pure-card append; Gold held end-of-round; Midas/Vampire debuff recompute |
| Edition scoring | ✓ Playing-card editions in `SCORE_EDITIONS`; Joker Foil/Holo before ability (`SCORE_JOKER_EDITION_PRE`), Polychrome after (`SCORE_JOKER_EDITIONS`); debuff gates all scoring editions |
| Seal mechanics | ✓ Gold Seal `p_dollars` per scoring pass; Red Seal per-card scoring + held/end-of-round retrigger with Mime; Blue Seal exact last-hand Planet at end of won round; Purple Seal Tarot on discard |
| Debuff disables modifiers | ✓ All enhancement/edition/seal scoring effects gated by `debuffed` (Red/Blue/Purple returns nil/{} / Gold 0) |
| Debuff does not disable Negative slot | ✓ Negative Joker/consumable slot count unaffected by debuff |
| Perishable timer decrement | ✓ Per-round decrement at `game.c` round start |
| Edition pricing | ✓ +$2/$3/$5/$5 applied in buy/sell-price calculation (`util_shop.c`) |
| Appearance rates | ✓ Hone/Glow Up rate scaling and Negative-fixed bands |
| Seals from Spectral cards | ✓ Talisman/Deja Vu/Trance/Medium set Gold/Red/Blue/Purple seals (#2931) |
| Reserved Parking | ✓ Corrected to held-in-hand individual scoring effect (was end-of-round cashout) in #2934 |
| Glass + Sixth Sense | ✓ Destroyed Glass 6 still fires Glass Joker (#2934) |

### Resolved gaps (#2934)

- **Red Seal retrigger for held/end-of-round effects** — fixed: held scoring and end-of-round
  repeat only when the card produced an effect; per-card repeat flag resets between scored cards.
- **Purple Seal on discard** — fixed: discard flow in `events_actions.c` creates the Tarot;
  end-of-round Purple loop removed.
- **Blue Seal planet** — fixed: exact Planet for `last_poker_hand` (not random), debuffed/room
  rules and Mime repetition handled in `apply_end_of_round_held_card_effects`.
- **Stone pure-card scoring** — fixed: every played Stone is appended to the scoring hand
  (`game_set_scoring_cards_in_played_hand`); not hand cards outside play.
- **Lucky double roll / Lucky Cat** — verified: two independent `game_util_chance_occurs` rolls;
  either trigger gains Lucky Cat +25 once; Oops doubles numerators.
- **Wild debuffed flush calculation** — fixed: debuffed Wild reverts to base suit in flush
  calculation (helper `game_util_are_2_cards_same_suit`).
- **Gold enhancement timing** — fixed: pays $3 at end of a won round only, not after every hand
  or on a losing hand; Red Seal/Mime repeat it.
- **Gold Seal timing** — fixed: pays $3 per scoring pass, removed erroneous cashout payout.

### ❌ Remaining gaps (outside #2934 scope)

#### Gap 4: Sticker stake gating not enforced

**Evidence:** `modifiers_perishable` and `modifiers_rental` in `SaveData` track which sticker
types are active, but Perishable and Rental generation gating is a sticker concern outside the
enhancement/edition/seal sweep.

### Cosmetic gaps

- [ ] Enhancement visual on card face (border tint, foil overlay, seal stamp)
- [ ] Edition visual on card (foil shimmer, holo rainbow, polychrome sheen, negative darkness)
- [ ] Seal stamp visual in card corner
- [ ] Sticker badge overlay on joker cards
- [ ] Perishable timer countdown badge on joker

---

## 12. Agent Notes

### Files to modify

| Change | File |
|--------|------|
| Add new enhancement type | `types.h` (CARD_ENHANCEMENT_*), enhancement scoring stage in `events_score.c` |
| Add new edition type | `types.h` (CARD_EDITION_*), edition effect in `events_score.c`, shop gen in `game_shop.c` |
| Add new seal type | `types.h` (CARD_SEAL_*), seal trigger in scoring/discard pipeline |
| Add new sticker type | `game_types.h` (field on `struct Joker` + `SaveJokerEntry`), `game_shop.c` (generation), `game.c` (round-start/end hooks) |
| Modify enhancement/edition/seal effects | `events_score.c` (scoring stages), `util_cards.c` (card predicates) |
| Modify debuff logic | `util_boss.c` (`game_util_is_card_debuffed_by_boss()`), `game.c` (joker debuff) |
| Modify pricing | `game_util.c` / `game_util_get_joker_buy_price()`, `game_shop.c` (card pricing) |
| Modify appearance rates | `game_shop.c` (item generation roll), `util_shop.c` (edition/sticker roll helpers) |
| Add visual modifier indicators | `draw_gameplay.c` (card face rendering), texture atlas updates |

### Scoring stage ordering

The real scoring coroutine runs in this order (reference `state_events.lua:648-971, 171-233`;
`events_score.c` / `events_actions.c`):

```
SCORE_ADD_CHIPS           → base nominal + Hiker perma bonus (Stone 50 + perma)
SCORE_ENHANCEMENTS        → Bonus +30 chips / Mult +4 / Glass X2 / Lucky rolls / Gold Seal $3
SCORE_EDITIONS            → Foil +50 chips / Holographic +10 mult / Polychrome X1.5
SCORE_CARD_JOKER          → individual Joker effects for the scored card
  SCORE_CARD_NEXT_JOKER   → Red Seal retriggers the card once (per card)
SCORE_HAND                → held-in-hand effects: Steel X1.5, Baron, Shoot the Moon,
                            Reserved Parking, Raised Fist; Red Seal/Mime repeat
SCORE_JOKER_EDITION_PRE   → Joker Foil/Holo before ability
SCORE_JOKERS              → Joker main ability (Stencil, Bull, Blackboard, ...)
SCORE_JOKER_EDITIONS      → Joker Polychrome X1.5 after ability
SCORE_CONSUMABLE          → Observatory Planet X1.5
CHECK_GLASS_CARDS         → Glass 1-in-4 shatter once per scoring card + Glass Joker/Canio
DISCARD_DEALT_HAND ...    → commit score, sweep, end-of-hand joker effects
SCORE_CHECK_IF_END_ROUND  → win / draw / loss branch
SCORE_END_ROUND_JOKERS    → end-of-round joker effects (win)
SCORE_END_ROUND           → perishable tick; held Gold $3 + Blue Seal exact Planet
                            (Red Seal/Mime repeat); cashout handoff
automated_event_discard   → Purple Seal creates Tarot when the card is discarded
```

### Perishable timer decrement

Called from `game.c` round-start logic:

```
for each joker in jokers[]:
    if joker.perishable && joker.perishable_timer > 0:
        joker.perishable_timer--
        if joker.perishable_timer == 0:
            joker.debuffed = true
```

---

## 13. Testing Notes

### Verification checklist

#### Enhancement mechanics
- [x] Bonus adds +30 chips when scored
- [x] Mult adds +4 mult when scored
- [x] Wild card counts as all 4 suits for hand detection; debuffed Wild loses wildcard flush match
- [x] Glass applies ×2 Mult when scored
- [x] Glass has 1/4 chance to break after scoring (one roll per scoring card)
- [x] Glass + Red Seal: ×2 twice, one shatter roll after scoring
- [x] Steel applies ×1.5 Mult while held in hand
- [x] Steel + Red Seal: ×1.5 twice
- [x] Stone adds +50 chips with no rank/suit
- [x] Stone scores as a pure card when played (appended to scoring hand)
- [x] Gold pays $3 at end of a won round if held in hand; Red Seal/Mime repeat
- [x] Gold does NOT pay if card is debuffed or the round is lost
- [x] Lucky rolls +20 Mult (1/5) and $20 (1/15) independently
- [x] Both lucky rolls can proc simultaneously; either gains Lucky Cat +0.25x

#### Edition mechanics
- [x] Foil adds +50 chips on scored cards
- [x] Holographic adds +10 mult on scored cards
- [x] Polychrome applies ×1.5 Mult on scored cards
- [x] Foil adds +50 chips before joker scores
- [x] Holographic adds +10 mult before joker scores
- [x] Polychrome applies ×1.5 after joker ability
- [x] Negative adds +1 joker slot
- [x] Negative consumable adds +1 consumable slot
- [x] Edition bonuses disabled by debuff

#### Seal mechanics
- [x] Gold Seal earns $3 when card is played and scores (per scoring pass)
- [x] Gold Seal does NOT pay at cashout/end of round for held cards
- [x] Red Seal retriggers the card once (every red-sealed card)
- [x] Red Seal also retriggers in-hand effects (Steel/Baron/Raised Fist/Reserved Parking)
- [x] Blue Seal creates last-hand Planet at end of won round (if held and room available)
- [x] Blue Seal does NOT trigger on non-final hands or for debuffed cards
- [x] Purple Seal creates Tarot on discard (if room available, non-debuffed)
- [x] Purple Seal does NOT trigger at end of round or on debuffed cards

#### Sticker mechanics
- [ ] Eternal cannot be sold or destroyed
- [ ] Perishable debuffs after 5 rounds
- [ ] Perishable timer decrements on round start
- [ ] Rental costs $3 at end of round
- [ ] Rental cannot reduce wealth below $0
- [ ] Eternal + Perishable: dies after 5 rounds, unsellable
- [ ] Eternal + Rental: permanent money drain

#### Pricing
- [ ] Foil adds +$2 to joker/card price
- [ ] Holographic adds +$3
- [ ] Polychrome adds +$5
- [ ] Negative adds +$5 on jokers

#### Appearance rates
- [ ] 40% chance of enhancement on standard pack cards (evenly distributed)
- [ ] 20% chance of seal on standard pack cards (evenly distributed)
- [ ] Edition rates match table (2%/1.4%/0.3%/0.3%)
- [ ] Hone doubles Foil/Holographic/Polychrome rates
- [ ] Glow Up quadruples Foil/Holographic/Polychrome rates
- [ ] Hone/Glow Up do NOT affect Negative rate
- [ ] Sticker rates 30% each when enabled

#### Debuff interaction
- [x] Debuffed enhancement provides no effect
- [x] Debuffed edition provides no effect
- [x] Debuffed seal provides no effect (Gold/Red/Blue/Purple all silent)
- [x] Debuffed Negative still provides slot bonus
- [x] Debuffed Stone still has no rank/suit (and scores 0 Chips)
- [x] Debuffed joker's edition is disabled
- [ ] Eternal/Perishable/Rental still apply on debuffed joker

---

*Generated 2026-07-27. Wiki reference: https://balatrowiki.org/w/Enhancements_and_Editions*

## See Also
- [[docs/card_rendering|Card Rendering]]
- [[docs/architecture/game-systems|Game Systems]]
- [[docs/design/specs/poker-hands|Poker Hands]]
