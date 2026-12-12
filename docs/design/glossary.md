---
type: doc
status: done
area: project
tags: [terminology, glossary, reference]
priority: p2
---

# Game Terminology — PSPalatro

**Current** — One-place definition of the terms used across the project's docs and code. Read this before writing or reviewing any spec, issue, or PR description that uses game language.

**Purpose:** Standardise the words we use to talk about the game — what they mean, what they don't mean, and which document owns them. This is a reference, not a spec: it defines language, not behaviour. Behaviour lives in the specs below.

**Source:** Extracted from existing specs (each term cites its owning document) and from `src/game_types.h` / `src/types.h` where the code and the docs must agree.

**Owning documents:**
- Game mechanics — `docs/design/specs/game-mechanics.md`
- Jokers — `docs/design/specs/jokers.md`
- Scoring — `docs/design/specs/scoring.md`
- Poker hands — `docs/design/specs/poker-hands.md`
- Stakes — `docs/design/specs/stakes.md`
- Blinds — `docs/design/specs/blind-select.md`, `docs/design/specs/boss-blinds.md`
- Tags — `docs/design/specs/tags.md`
- Vouchers — `docs/design/specs/vouchers.md`
- Consumables — `docs/design/specs/consumables.md`
- Decks — `docs/design/specs/decks.md`
- Component library — `docs/design/component-library.md`
- Visual style — `docs/design/visual-style-guide.md`

---

## 1. Game flow

| Term | Definition | Owner |
|------|------|----------|
| **Run** | One complete play session from deck selection through to game over or cashout. A run has one deck, one stake, one blind progression, and one ante ladder. | `docs/design/specs/run-config.md` |
| **Stake** | The difficulty tier for a run. 8 levels: White, Red, Green, Black, Blue, Purple, Orange, Gold. Each stake stacks all modifiers from the stakes below it. Beating a stake on a deck unlocks the next stake *for that deck*. | `docs/design/specs/stakes.md` |
| **Ante** | The round-number ladder within a run. Ante 1 is the first round; each blind defeated advances ante by 1. Ante level gates which tags and jokers are available and drives score-scaling and sticker rewards. | `docs/design/specs/game-mechanics.md`, `docs/design/specs/tags.md` |
| **Small blind** | The normal round target. Generated from stake + ante. Defeating it advances the ante. | `docs/design/specs/blind-select.md` |
| **Big blind** | A larger target that appears at ante milestones (every 5 ante levels). Defeating it advances the ante and gives a stake sticker at ante 8. | `docs/design/specs/blind-select.md` |
| **Boss blind** | A named boss that replaces the blind at certain ante levels. Each boss has a unique ability that modifies scoring, hand size, discards, or jokers. There are 28 boss blinds. | `docs/design/specs/boss-blinds.md` |
| **Round** | One attempt at the current blind. A round consists of the hands you play until you either beat the blind or run out of hands. | `docs/design/specs/game-mechanics.md` |
| **Hand** | One play of cards from your hand. You select cards, press PLAY, the hand is scored, then cards return to hand or are discarded. | `docs/design/specs/ingame.md` |
| **Poker hand** | The combination the selected cards form (Pair, Flush, Full House, etc.). 13 types: 10 regular + 3 secret (Five of a Kind, Flush House, Flush Five). Determines base chips and base mult. | `docs/design/specs/poker-hands.md` |
| **Discard** | A replace operation. Spending one discard lets you swap up to 5 cards from your hand. Default 3 per round (2 on Blue Stake+). | `docs/design/specs/game-mechanics.md` |

---

## 2. Resources and economy

| Term | Definition | Owner |
|------|------|----------|
| **Chips** | The base scoring quantity. Each card contributes chips (Ace=11, face=10, number=card value). Total chips is summed across all scoring cards before mult is applied. | `docs/design/specs/game-mechanics.md` |
| **+Mult** | *Additive mult.* Added to a running base mult total. +Mult jokers and sources should be placed leftmost so their bonus is included before XMult multiplies. | `docs/design/specs/game-mechanics.md` |
| **XMult** | *Multiplicative mult.* Multiplies the running score. XMult jokers and sources fire after +Mult. Order among XMult sources is left-to-right. | `docs/design/specs/game-mechanics.md` |
| **Score** | `chips × mult`, then optionally modified by XMult and Plasma Deck balance. Displayed as the floating score after each hand. | `docs/design/specs/scoring.md` |
| **Money ($)** | The economy currency. Earned from blind rewards, leftover hands, joker effects, and upgrades. Spent on jokers, consumables, booster packs, and rerolls. | `docs/design/specs/game-mechanics.md` |
| **Hands (remaining)** | How many plays you have left this round. Default 4. Reduced by some decks, jokers, boss blinds, and challenges. Unused hands at round end convert to $1 each (with exceptions). | `docs/design/specs/game-mechanics.md` |
| **Discards (remaining)** | How many discard operations you have left this round. Default 3 (2 on Blue Stake+). | `docs/design/specs/game-mechanics.md` |

---

## 3. Card types

| Term | Definition | Owner |
|------|------|----------|
| **Playing card** | A standard 52-card deck card (plus Joker cards which are separate). Rank (2–Ace) and suit (Hearts, Diamonds, Clubs, Spades). Can carry enhancements, seals, and editions. | `docs/design/specs/poker-hands.md` |
| **Joker** | A special card with an ability. 150 total (61 Common, 64 Uncommon, 20 Rare, 5 Legendary). Placed in the joker row and arranged left-to-right; order matters for scoring. | `docs/design/specs/jokers.md` |
| **Tarot** | A consumable card drawn from the blind-choice panel or created by effects. Three types: Major Arcana (Empress, Emperor, etc.), Minor Arcana, and the Fool. Used once and consumed. | `docs/design/specs/consumables.md` |
| **Planet** | A consumable card that upgrades a specific poker hand permanently for the run. One planet per hand type. Drawn from blind choices or booster packs. | `docs/design/specs/consumables.md`, `docs/design/specs/poker-hands.md` |
| **Spectral** | A rare consumable card (0.3% chance per pack in Arcana/Spectral packs) with powerful one-time or persistent effects. Includes The Soul (gives a legendary joker) and others. | `docs/design/specs/consumables.md` |
| **Enhancement** | A modification applied to a playing card that changes its scoring contribution. Types: Bonus (+30 chips), Mult (+4 mult), Glass (×2 mult, destroys on score), Steel (×1.5 mult, held-in-hand only), Lucky (1-in-5 +20 mult or 1-in-15 +$20), Stone (0 chips, no rank/suit), Wild (wild suit for predicates), Gold (unlocks Golden Ticket). | `docs/design/specs/card-modifiers.md` |
| **Seal** | A card back stamp with an effect. Types: Red (retrigger the card's full scoring once), Blue (add a Planet), Gold ($3), Purple (create a Spectral consumable). | `docs/design/specs/card-modifiers.md` |
| **Edition** | A card upgrade that adds a persistent stat bonus. Types: Foil (+50 chips), Holographic (+10 mult), Polychrome (×1.5 mult), Negative (+1 joker slot per held Negative joker). Editions can be applied to jokers and cards. | `docs/design/specs/card-modifiers.md` |
| **Sticker** | A visual badge on a joker indicating its status. Types: Eternal (cannot be sold or destroyed), Perishable (debuffed after 5 rounds), Rental (costs $3/round, buyable for $1). Stickers come from stakes, blinds, and shop generation. | `docs/design/specs/stakes.md`, `docs/design/specs/jokers.md` |
| **Debuffed** | A card or joker whose modifier effects are disabled by a boss blind. Debuffed cards still contribute base chips (if scoring) but skip enhancements, seals, and editions. Debuffed jokers retain sell value but don't trigger abilities. | `docs/design/specs/scoring.md` |

---

## 4. Jokers

| Term | Definition | Owner |
|------|------|----------|
| **Joker slot** | A position in the joker row. Default 5. Reduced by some decks, challenges, and vouchers; increased by Negative editions and some decks. A joker must occupy a slot unless it has Negative edition. | `docs/design/specs/game-mechanics.md`, `docs/design/specs/jokers.md` |
| **Joker arrangement** | The left-to-right order of jokers in the row. Matters because jokers fire left-to-right within each activation category. Optimal arrangement places +Mult jokers left of XMult jokers. | `docs/design/specs/scoring.md` |
| **On Blind Select** | Activation type: fires when entering a blind, before the round starts. | `docs/design/specs/jokers.md` |
| **On Played** (Pre-score) | Activation type: fires once per hand, before any card scoring begins. | `docs/design/specs/jokers.md`, `docs/design/specs/scoring.md` |
| **On Scored** | Activation type: fires once per scoring card, left-to-right through the jokers, as each card is scored. | `docs/design/specs/jokers.md`, `docs/design/specs/scoring.md` |
| **On Held** | Activation type: fires once per card held in hand (not played), left-to-right. | `docs/design/specs/jokers.md`, `docs/design/specs/scoring.md` |
| **Independent** | Activation type: fires after all cards are scored, per joker, left-to-right. | `docs/design/specs/jokers.md`, `docs/design/specs/scoring.md` |
| **On Discard** | Activation type: fires when cards are discarded. | `docs/design/specs/jokers.md` |
| **End of Hand** | Activation type: fires after the hand ends, before the next draw. | `docs/design/specs/jokers.md`, `docs/design/specs/scoring.md` |
| **End of Round** | Activation type: fires when the round ends (blind beaten or hands exhausted). | `docs/design/specs/jokers.md`, `docs/design/specs/scoring.md` |
| **Retrigger** | Activation type: repeats a card's full scoring sequence. Implemented by Hack (2–5 retriggers), Sock and Buskin (face cards), Dusk (final hand), Hanging Chad (first card 2×), Mime (held-in-hand effects), and Red Seal (any card). | `docs/design/specs/scoring.md` |
| **Passive (N/A)** | Activation type: always active or one-time. No trigger event. | `docs/design/specs/jokers.md` |
| **Rarity** | Joker cost and shop weight tier. Common (70% shop weight, $1–$6), Uncommon (25%, $4–$8), Rare (5%, $7–$10), Legendary (only from The Soul, 5 jokers). | `docs/design/specs/jokers.md` |
| **Joker effect table** | The dispatch table `g_joker_effects[]` in `src/joker_effect_table.c` that maps each joker type to its trigger, predicates, and scale functions. The single source of truth for what each joker does. | `docs/design/specs/jokers.md` |

---

## 5. Shop and acquisition

| Term | Definition | Owner |
|------|------|----------|
| **Shop** | The in-run store where you buy jokers, consumables, and booster packs. Refreshes each round; rerolling costs $5 (increasing $1 per reroll). | `docs/design/specs/shop.md` |
| **Shop item** | A single purchasable entry: one joker, one tarot, one planet, one spectral, one consumable, or one voucher. Two singles + one voucher per shop (may vary by challenge). | `docs/design/specs/shop.md` |
| **Booster pack** | A pack offering multiple cards of one type; you open it and choose 1 (Normal/Jumbo) or 2 (Mega). 5 types × 3 sizes = 15 variants: Standard (playing cards), Arcana (tarots), Celestial (planets), Buffoon (jokers), Spectral (spectral cards). | `docs/design/specs/booster-packs.md` |
| **Reroll** | Paying to refresh the shop's joker and booster offerings. Does not refresh booster packs or the voucher. | `docs/design/specs/shop.md` |

---

## 6. UI vocabulary

Talking about the UI tree uses the terms from `docs/design/component-library.md`. These are the canonical names:

| Term | Definition | Owner |
|------|------|----------|
| **Screen** | One full view the player sees: Main Menu, In-Game, Shop, Blind Select, Collection, Settings, etc. Each screen has a spec in `docs/design/specs/`. | `docs/design/specs/_template.md` |
| **Sub-stage** | A panel overlay on top of a base screen (e.g. Settings opens as a sub-stage over the Main Menu). | `docs/architecture/screen-lifecycle.md` |
| **Overlay** | A full-screen backdrop + modal + content layer used for sub-stages. Layers: backdrop (10), modal (11), content (12). | `docs/design/component-library.md` |
| **Panel** | A rectangular container with background, border, corner radius, and shadow. The standard modal panel is baked from `TEX_ROUNDED_RECT`. | `docs/design/component-library.md` |
| **Button** | A focusable UI element with text and optional background. Types: standard, primary (PLAY, SELECT), secondary (Reroll, Options), danger (QUIT), back (subpage chrome). | `docs/design/component-library.md` |
| **Label** | Text rendered at runtime. Roles: title, section header, body, sub-label. | `docs/design/component-library.md` |
| **Carousel** | A horizontal selector showing one value at a time with left/right arrows. Used for Game Speed, Button Position, etc. | `docs/design/component-library.md` |
| **Sidebar** | The 118px-wide left panel showing ante, blind, money, hands, discards, and poker hand. Present in all game phases with phase-specific content. | `docs/design/visual-style-guide.md`, `docs/design/specs/sidebar.md` |
| **Action bar** | The bottom bar in-game with Sort, Play, and Discard buttons. | `docs/design/visual-style-guide.md` |
| **Z-stack (ZSTACK)** | A UI node that layers children by z-order. Used for overlays and screens with backdrop + modal + content. | `docs/design/component-library.md` |
| **VBOX / HBOX** | Vertical / horizontal box layout nodes that stack children. | `docs/design/component-library.md` |
| **ScreenDef** | The declarative API for building screen UI trees. Used in most screen `draw()` functions. | `docs/design/component-library.md` |

---

## 7. Colours and visuals

| Term | Definition | Owner |
|------|------|----------|
| **Colour constant** | A named `COLOR_*` constant from `src/colors.h` or `src/types.h`. Never use raw hex in screen/UI code. | `docs/design/visual-style-guide.md` |
| **ABGR** | The byte order PSP textures use: Alpha, Blue, Green, Red. `0xAABBGGRR`. The project's colour constants are written in ABGR. | `docs/design/visual-style-guide.md` |
| **Rarity colour** | The badge/border colour for a joker's rarity: Common (no badge), Uncommon (blue), Rare (gold), Legendary (purple). | `docs/design/visual-style-guide.md` |
| **Felt** | The game's background. PSPalatro uses a dark grey-blue (`#37423A` / `COLOR_BG`), not a green felt. This is a deliberate design choice, not a parity bug. | `docs/design/visual-style-guide.md` |
| **CRT overlay** | A baked texture drawn at ~12% opacity over the entire frame for the CRT scanline effect. | `docs/design/component-library.md` |

---

## 8. Terms to avoid (or use carefully)

These are used inconsistently outside the project — prefer the project's term:

| Avoid | Use instead | Why |
|------|--------|-------------|
| "Multiply mult" / "X multiplier" | **XMult** | The project distinguishes +Mult (additive) from XMult (multiplicative); saying "multiply mult" is ambiguous. |
| "Score multiplier" | **Mult** or **+Mult** | "Score multiplier" could mean either the base mult or the XMult stage. |
| "Blind stake" / "stake blind" | **Stake** (difficulty tier) or **Blind** (round target) | These are two different things; don't conflate them. |
| "Poker hand" vs "hand" | **Poker hand** = the combination (Pair, Flush, etc.); **Hand** = one play of cards | "Hand" alone is ambiguous — it's both a play and a combination. |
| "Joker space" / "joker slot" interchangeably | **Joker slot** | "Slot" is the term used in `docs/design/specs/game-mechanics.md` and the code. |
| "Card upgrade" for edition | **Edition** | "Upgrade" is ambiguous — enhancements, seals, and editions are all card modifications with different mechanics. |
| "Shop refresh" for reroll | **Reroll** | The shop refreshes automatically each round; "reroll" is the paid refresh. |

---

## 9. How to add a term

1. Add the row to the relevant table above, with the owning document.
2. If the term is new and not covered by any existing spec, file a spec (copy `docs/design/specs/_template.md`) and link it.
3. If the term changes existing meaning, note the change in `docs/changes/` as a CHG record (see `docs/project/CHANGE_RECORDS.md`).

---

## See Also

- [[docs/design/specs/game-mechanics|Game Mechanics]]
- [[docs/design/specs/jokers|Jokers]]
- [[docs/design/specs/scoring|Scoring]]
- [[docs/design/component-library|Component Library]]
- [[docs/design/visual-style-guide|Visual Style Guide]]
- [[HOME|Back to Home]]
