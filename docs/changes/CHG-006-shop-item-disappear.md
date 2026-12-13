---
type: change
status: archived
area: project
tags: [chg, shop,item,disappear]
created: 
---

# CHG-006: Shop Item Disappear Fix

## Context
Issue #178 reports that when navigating the shop screen with d-pad, the currently highlighted shop item visually disappears — the item texture/icon vanishes while focus is on it.

## Root Cause
In `src/screen/shop.c` lines 144-145, the unified shop card draw loop **skips the focused item**:
```c
if (_i == g_game_state.ui_anim.highlighted_item &&
    g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_SHOP_SINGLES) continue;
```
The intent was to let the UI tree draw the focused item instead, but the tree's IMAGE nodes (IDs 300-304, 310-311) were removed from `ui_update_shop()` — commented as "REMOVED: IMAGE nodes — unified loop handles all card art + prices." So the focused item is skipped by BOTH draw paths and never renders.

## Approach
Remove the `continue` skip in the unified shop draw loop so the focused item is drawn alongside all others. The highlight/focus visual is handled separately by `game_draw_shop_selected_single()` which draws the green/red buy buttons and hint text above the item.

## Files
- `src/screen/shop.c` — remove the skip-continue for focused item

## Acceptance Criteria
- All shop items remain visible when highlight/focus moves to them
- Highlight visual (buttons, hint text) still renders correctly
- Build compiles clean

## Status
In Progress

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
