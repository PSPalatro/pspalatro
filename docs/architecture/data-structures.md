---
type: doc
status: done
area: architecture
tags: [architecture, types, reference]
priority: p1
related: [docs/ARCHITECTURE, docs/architecture/game-systems, docs/architecture/c-api-reference]
---

# Data Structures Reference

**Reference** — the structs, enums and typedefs the port is built on, by header.

## TL;DR
> Map of all C structs and enums across the codebase. 60+ structs, 10+ enums.

## Source Files

| File | Lines | Contents |
|------|-------|----------|
| `src/types.h` | 361 | Core types: Settings, Card, DrawObject, InputState |
| `src/game_types.h` | 1168 | Game model: all gameplay structs |
| `src/game_constants.h` | 14 | Named constants |

## Core Types (`types.h`)

| Struct | Purpose |
|--------|---------|
| `Settings` | User preferences (audio, video, input) |
| `DrawObject` | Render primitive (position, sprite, color, alpha) |
| `Card` | Single card state (rank, suit, enhancement, edition, seal) |
| `Cards` | Collection of cards with count |
| `CardIndex` | Lookup index for cards |
| `CardReferences` | Shared pointers to card data |
| `Image` | Loaded texture handle |
| `FontConfig` | Font face + size + color |
| `TexCoords` | Texture UV coordinates |
| `DebugInfo` | On-screen debug overlay data |

## Game Model (`game_types.h`)

### Items

| Struct | Purpose |
|--------|---------|
| `JokerType` | Joker definition (name, effect, rarity, cost) |
| `Joker` | Joker instance in a run (type, edition, sticker, eternal) |
| `Jokers` | Collection of jokers |
| `PlanetType` | Planet definition (hand type, chips, mult) |
| `Planet` | Planet instance |
| `TarotType` | Tarot definition (effect) |
| `Tarot` | Tarot instance |
| `SpectralType` | Spectral definition (effect) |
| `Spectral` | Spectral instance |
| `VoucherType` | Voucher definition (effect) |
| `Voucher` | Voucher instance |
| `Consumables` | Collection of tarot/spectral/planet |
| `Item` | Generic shop item (type + union) |
| `BoosterPack` | Booster pack instance |
| `BoosterPackType` | Booster pack definition |
| `TagConfig` | Tag definition |
| `Tag` | Tag instance |
| `TagState` | Active tags state |

### Game State

| Struct | Purpose |
|--------|---------|
| `GameState` | Top-level game state (everything) |
| `RunState` | Current run state (ante, round, hand, discards) |
| `StageState` | Stage/substage tracking |
| `BossState` | Current boss blind state |
| `EconomyState` | Money, interest, shop costs |
| `ScoringState` | Current hand scoring (chips, mult, mult) |
| `ShopState` | Shop inventory and slots |
| `InputState` | Button presses, analog stick |
| `Collection` | Discovery/completion tracking |
| `Profile` | Save profile (runs, wins, unlocks) |
| `SaveData` | Serialized save format |
| `HighScores` | Endless mode records |

### Challenges

| Struct | Purpose |
|--------|---------|
| `Challenge` | Challenge definition |
| `ChallengeCustomRuleEntry` | Custom rule override |
| `ChallengeModifierEntry` | Modifier override |
| `ChallengeJokerEntry` | Starting joker |
| `ChallengeConsumableEntry` | Starting consumable |
| `ChallengeVoucherEntry` | Starting voucher |
| `ChallengeBannedEntry` | Banned item |
| `ChallengeDeckConfig` | Deck override |

### Scoring

| Struct | Purpose |
|--------|---------|
| `PokerHandTable` | Poker hand rankings |
| `ScoringState` | Score calculation state |
| `ScoreNumberState` | Animated score display |
| `HandScoreDisplay` | Hand score UI |

## Key Enums

| Enum | Values | Purpose |
|------|--------|---------|
| `GameStage` | MENU, INGAME, SHOP, etc. | Top-level game phase |
| `GameSubstage` | 20+ values | Sub-phase within a stage |
| `ItemType` | JOKER, PLANET, TAROT, etc. | Item classification |
| `ItemLocation` | TOP, CONSUMABLE, HAND, SHOP | Where item is located |
| `ScreenLayer` | BACKGROUND, GAME, OVERLAY, etc. | Render layer order |
| `InputFocusedZone` | GAME, MENU, SHOP, etc. | Input routing |
| `HandSortCriteria` | RANK, SUIT | How to sort hand |
| `ChallengeCustomRule` | 13+ rules | Challenge rule overrides |

## Related

- [[docs/ARCHITECTURE|Architecture Overview]]
- [[docs/architecture/game-systems|Game Systems Index]]
- [[docs/architecture/c-api-reference|C API Reference]]
- [[docs/project/REFERENCES|References]]
- [[HOME|Back to Home]]
## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
