---
type: doc
status: done
area: project
tags: [collection]
---

# Collection & Achievements

**Current** — Collection and achievements — the system, not the screen.
## 1. Collection Overview

- 340+ items across 12 categories: Jokers (150), Decks (15), Vouchers (32), Tarot Cards (22), Planet Cards (12), Spectral Cards (18), Enhanced Cards (8), Seals (4), Editions (5), Booster Packs (32), Tags (24), Blinds (30)
- Items are discovered by acquiring them (buy, create, beat, etc.)
- Challenge Deck runs do NOT count toward discovery
- Unlocking all collection items rewards Completionist achievement
- "Unlock All" button in Profile menu disables achievements for that profile

## 2. Discovery Methods

- **Jokers**: Found in shop/booster packs/joker-generating effects
  - 105 available from start, 45 require specific unlock conditions
- **Decks**: Unlocked by collection milestones or stake wins (see decks.md)
- **Vouchers**: Discovered by purchasing (base must be bought before upgraded)
- **Tarot/Planet/Spectral**: Found in shop/booster packs/created by effects
- **Enhanced Cards**: All 8 discovered by default (not counted toward total)
- **Seals**: All 4 discovered by default (not counted toward total)
- **Editions**: Discovered by having a card with that edition
- **Booster Packs**: Discovered by opening them
- **Tags**: Discovered by acquiring them (skip reward, Anaglyph Deck, Diet Cola)
- **Blinds**: Discovered by defeating them
- Starting discovery: Joker (joker), Red Deck (deck) — 2 items discovered in new profile

## 3. Collection Categories

- **Jokers**: 150 (6 pages of 15 + 4 pages of 15)
- **Decks**: 15 (1 page)
- **Vouchers**: 32 (4 pages of 8; reference order interleaves base/Plus pairs)
- **Tarot Cards**: 22 (2 pages of 11)
- **Planet Cards**: 12 (1 page; reference order Mercury..Eris)
- **Spectral Cards**: 18 (2 pages of 9)
- **Enhanced Cards**: 8 (default discovered; always shown in collection)
- **Seals**: 4 (default discovered; always shown in collection)
- **Editions**: 5 (1 page; Base, Foil, Holographic, Polychrome, Negative)
- **Booster Packs**: 32 (4 pages of 8; reference order Arcana, Celestial, Standard, Buffoon, Spectral)
- **Tags**: 24 (1 page; undiscovered uses `tag_undiscovered`)
- **Blinds**: 30 (1 page — 2 standard + 28 bosses in reference `order`)
- Total collection items counted: 340 (excludes enhanced cards and seals)

## 4. Achievements (31 total)

| # | Name | Description | Unlocks |
|---|------|-------------|---------|
| 1 | Ante Up! | Reach Ante 4 | Showman joker |
| 2 | Ante Upper! | Reach Ante 8 | Flower Pot joker |
| 3 | Heads Up | Win a Run | Blueprint joker |
| 4 | Low Stakes | Win on Red Stake+ | Zodiac Deck |
| 5 | Mid Stakes | Win on Black Stake+ | Anaglyph Deck |
| 6 | High Stakes | Win on Gold Stake | None |
| 7 | Card Player | Play 2500 cards | Nacho Tong voucher |
| 8 | Card Discarder | Discard 2500 cards | Recyclomancy voucher |
| 9 | Nest Egg | Have $400+ during a run | Satellite joker |
| 10 | Flushed | Play Flush with 5 Wild cards | None |
| 11 | Speedrunner | Win in 12 or fewer rounds | Merry Andy joker |
| 12 | ROI | Buy 5 vouchers by Ante 4 | None |
| 13 | Shattered | Break 2 Glass cards in one hand | None |
| 14 | Royale | Play a Royal Flush | None |
| 15 | Retrograde | Get any poker hand to level 10 | None |
| 16 | 10K | Score 10,000 chips in one hand | Oops! All 6s joker |
| 17 | 1,000K | Score 1,000,000 chips in one hand | The Idol joker |
| 18 | 100,000K | Score 100,000,000 chips in one hand | Stuntman joker |
| 19 | Tiny Hands | Thin deck to 20 or fewer cards | None |
| 20 | Big Hands | Have 80+ cards in deck | None |
| 21 | You Get What You Get | Win without rerolling shop | None |
| 22 | Rule Bender | Complete any challenge run | None |
| 23 | Rule Breaker | Complete every challenge run | None |
| 24 | Legendary | Discover a Legendary Joker | None |
| 25 | Astronomy | Discover every Planet card | Astronomer joker |
| 26 | Cartomancy | Discover every Tarot card | Cartomancer joker |
| 27 | Clairvoyance | Discover every Spectral card | None |
| 28 | Extreme Couponer | Discover every Voucher | None |
| 29 | Completionist | Discover 100% of collection | None |
| 30 | Completionist+ | Win with every deck on Gold Stake | None |
| 31 | Completionist++ | Earn Gold Sticker on every Joker | None |
| (PS only) | Platinum | Obtain all other trophies | None |

## 5. Achievement Notes

- Achievements can be unlocked after a run is won (post-Ante 8)
- Excludes Challenge Decks for most achievements (exceptions: Rule Bender, Rule Breaker)
- Achievements are tied to profile, not to individual runs
- Card Player and Card Discarder are cumulative across all runs
- Speedrunner requires skipping at least 12 blinds in standard 8-ante run
- ROI: Hieroglyph/Petroglyph and Voucher Tag help; starting vouchers don't count
- Completionist+ requires all 15 standard decks on Gold Stake
- Completionist++ requires Gold Stake sticker on all 150 Jokers
- PlayStation has an extra "Platinum" trophy

## 6. Implementation Notes

- Save file: `src/save.c` collection.dat (4 discovery bitfields)
- Achievement tracking: per-profile, stored in profile struct
- But collection.dat tracks what's been DISCOVERED (seen/acquired at least once)
- Achievements are checked on game events (ante reached, hand scored, run won, etc.)
- See also: `decks.md` for deck unlocks, `vouchers.md` for voucher unlocks
- See also: `stats-modal.md` for collection display UI

## See Also
- [[docs/design/component-library|Component Library]]
- [[docs/architecture/screen-lifecycle|Screen Lifecycle]]
- [[docs/design/specs/_template|Spec Template]]
