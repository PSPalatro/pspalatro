---
type: doc
status: done
area: project
tags: [guidb, reference, traceability]
---

# GUIDB → Spec Cross-References

**Reference** — GUIDB reference screenshots cross-linked to specs.

**Purpose:** Links each GUIDB reference screenshot to the design spec it illustrates.

## How to use

When working on a spec, find the GUIDB references that show the original Balatro behaviour. When updating a spec, verify the GUIDB reference still matches.

## Reference mapping

| GUIDB ID | Section | Screen/Element | Spec |
|----------|---------|----------------|------|
| 80386 | Title and Settings | Title screen, mode select | main-menu.md |
| 80387 | Title and Settings | Settings panel | settings-modal.md |
| 80394 | Title and Settings | Profile select | profile.md |
| 80406 | Stats and Resources | Score/chips/mult | ingame.md, sidebar.md |
| 80410 | Game States | Shop screen | shop.md |
| 80411 | Game States | Blind selection | blind-select.md |
| 80415 | HUD and Overlays | In-game HUD | ingame.md |
| 80420 | Information & Extras | Collection grid | collection.md |
| 80433 | Title and Settings | Options menu | options-popup.md |
| 80436 | Stats and Resources | Run info | run-info.md |
| 80440 | Game States | Cash-out panel | cashout.md |
| 80445 | Information & Extras | Joker details | jokers.md |
| 80450 | Information & Extras | Booster packs | booster-packs.md |
| 80455 | Information & Extras | Tarot cards | consumables.md |
| 80460 | Information & Extras | Planet cards | consumables.md |
| 80465 | Information & Extras | Spectral cards | consumables.md |
| 80470 | Information & Extras | Voucher screen | vouchers.md |
| 80475 | Information & Extras | Stake selection | stakes.md |
| 80480 | Information & Extras | Challenge select | challenges.md |
| 80485 | Stats and Resources | Poker hands | poker-hands.md |
| 80490 | Stats and Resources | Scoring display | scoring.md |
| 80495 | Information & Extras | Tag display | tags.md |
| 80500 | Information & Extras | Deck viewer | decks.md |
| 80505 | Information & Extras | Boss blind info | boss-blinds.md |
| 80510 | Information & Extras | Card modifiers | card-modifiers.md |
| 80515 | Information & Extras | Game over screen | game-over.md |
| 80520 | Information & Extras | Credits screen | credits.md |
| 80525 | Information & Extras | High scores | high-scores.md |
| 80530 | Information & Extras | Negative effects | negative-effects.md |
| 80535 | Information & Extras | Joker grid | joker-grid.md |
| 80540 | Information & Extras | Run configuration | run-config.md |
| 80545 | Information & Extras | Stats modal | stats-modal.md |
| 80550 | Information & Extras | Pause overlay | pause-overlay.md |
| 80555 | Information & Extras | Game mechanics | game-mechanics.md |

## Usage

```bash
# Find GUIDB references for a spec
grep -l "shop" assets/originals/guidb/manifest.json | head -5

# Open a specific GUIDB reference
open assets/originals/guidb/80410_shop-screen.jpg
```
