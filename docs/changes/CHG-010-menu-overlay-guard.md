---
type: change
status: archived
area: ui
tags: [chg, menu,overlay,guard]
created: |
---

# CHG-010: Menu Overlay Guard

| Field | Value |
|-------|-------|
| Created | 2026-07-26 |
| Last updated | 2026-07-26 |
| Owner | <agent> |
## Context

After debug warp from an overlay screen (e.g., pause overlay) back to the menu, the stale overlay backdrop remained covering the main menu. The overlay's `sub_stage` was still set to its overlay value while the menu's `sub_stage` was DEFAULT, meaning no valid overlay content was defined — just a full-screen dark backdrop with nothing on top.

## Approach

Two guards:

1. **On stage switch** (`game_switch_stage` → `GAME_STAGE_MENU`): reset `menu_ticks` and call `ui_hide_overlay()` to tear down any stale overlay before entering the menu.

2. **On menu draw** (`game_draw_menu`): defensive guard — if overlay is active but `sub_stage` is `GAME_SUBSTAGE_MENU_DEFAULT` (which has no overlay content defined), hide the stale overlay.

## Files

- `src/game_state.c` — `ui_hide_overlay()` + `menu_ticks = 0` on stage switch
- `src/screen/menu.c` — defensive overlay guard in draw

## Verification

- [x] Build passes (`make clean && make`)
- [ ] Visual verification in PPSSPP

## Context sync

- [x] No — change is internal, no context update needed

## Notes

This is a safety net. The proper fix is ensuring every exit path from an overlay screen goes through `game_return_to_main_menu()` or equivalent, but the guard prevents the invisible state from leaking to the player.

## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
