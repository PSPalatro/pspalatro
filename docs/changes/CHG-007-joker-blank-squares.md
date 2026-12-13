---
type: change
status: archived
area: gameplay
tags: [chg, joker,blank,squares]
created: 
---

# CHG-007: Joker Blank Square Fix

## Context
Issue #179 reports bought jokers appear as blank black squares in the shop's joker zone.

## Root Cause
The shop UI tree has 5 IMAGE nodes (IDs 300-304) inside the joker zone (`ui_build_shop()` lines 433-447). These are supposed to show owned joker card art. During a refactor, the texture assignment code in `ui_update_shop()` was removed (line 694 comment: "REMOVED: IMAGE nodes — unified loop handles all card art + prices"). But the unified loop only draws items-for-sale, not the joker zone. The IMAGE nodes have `texture=-1` (default) and render nothing.

The ingame joker zone (`game_draw_item_cards()` in ingame.c) uses a direct draw loop with `game_item_tile()` — this still works because the joker's `type` field survives the `game_add_joker()` → `game_init_joker()` transfer.

## Approach
Add a direct draw loop in `game_draw_shop()` for the joker zone, matching the ingame pattern in `game_draw_item_cards()`. Uses slot positions from the UI tree + `game_item_tile()` for texture lookup.

## Files
- `src/screen/shop.c` — add joker zone direct draw

## Acceptance Criteria
- Owned jokers in shop joker zone show correct card art
- Matches ingame joker zone rendering
- Build compiles clean

## Status
In Progress

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
