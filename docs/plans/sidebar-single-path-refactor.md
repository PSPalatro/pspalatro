---
type: doc
status: done
area: project
tags: [sidebar,single,path,refactor]
---

# Plan: Sidebar Single-Path Refactor

**Historical** — The plan that preceded #1332 and #1494; the tracker owns the remaining work. Dated record (2026-07-21); it reads as what was found then, not as guidance now.
## Goal

Remove the duplicated baked/non-baked code paths in `src/ui/sidebar.c`.
Create ONE set of nodes with userdata. The update function positions them.

## Problem

The sidebar has 5 `if (baked && !is_shop)` blocks, each with a complete
baked path AND a complete non-baked VBOX path. Every edit must be made twice
(or 3x if shop is also affected). This is the root cause of the session's
debugging nightmare.

## Current state (known-good)

| System | Status | Notes |
|--------|--------|-------|
| Background texture `sidebar_ingame.png` | ✅ Works | Loaded from filesystem |
| Font_atarismall.fnt | ✅ Works | Now in XML format |
| BMFont loading | ✅ Works | With fallback paths |
| TINY font role + config | ✅ Exists | In types.h + graphics.c |
| TINY font assignments (baked path) | ✅ In code | Lines 595-659 of sidebar.c |
| Update function positions | ✅ Correct | Lines 136-161 of sidebar.c |
| draw_sidebar_overlays() | ✅ Works | Draws background texture |

## What we change

### File: `src/ui/sidebar.c`

#### 1. Root container (line 258)

Change from:
```c
if (baked && !is_shop) {
    sb = ui_zstack(sw, SCREEN_HEIGHT);
    ...
} else if (is_shop) {
    sb = ui_vbox(sw, SCREEN_HEIGHT, 2);
    ...
} else {
    sb = ui_vbox(sw, SCREEN_HEIGHT, 2);
    ...
}
```

To:
```c
sb = ui_zstack(sw, SCREEN_HEIGHT);
sb->min_w = sw;
sb->no_fill = true;
sb->color = COLOR_SIDEBAR_BG;
sb->layer = 2;
ui_set_id(sb, 509);
```

Always ZSTACK. No branching. Background drawn separately by `draw_sidebar_overlays()`.

#### 2. Header section (lines 310-387)

Currently has 3 branches (baked blind badge, non-baked blind badge, header text).
Collapse to a single path: always show the blind badge if `show_blind_badge`,
always show header text otherwise. No `baked` check.

#### 3. Score panel (lines 389-464)

Currently has `if (baked && !is_shop)` with baked flat nodes + else VBOX.
Remove the if/else. Keep ONLY the flat nodes (they use userdata, so the
update function positions them). Remove the VBOX score container.

#### 4. Chips & Mult panel (lines 466-562)

Same pattern: remove if/else. Keep the flat userdata nodes.
Remove the VBOX chips container.

#### 5. Lower panel (lines 568-676)

Same pattern: remove if/else. Keep the flat userdata nodes for buttons,
titles, and stat values. Remove the VBOX containers entirely.

#### 6. Remove dead code

- Remove `else` blocks for all 5 sections
- Remove VBOX-specific container code (panel, btn_col, tile_col, etc.)
- Remove `is_shop` VBOX container (shop uses ZSTACK too)

### What we DON'T change

- `draw_sidebar_overlays()` — stays as-is, draws background texture
- `ui_update_sidebar_data()` — stays as-is, handles positioning
- Font config, types, enums — already correct
- `font_atarismall.fnt` — already in XML format

## Verifying

1. Build: `make`
2. Launch in PPSSPP
3. Check blind select screen:
   - Background texture visible
   - Buttons render in Atari Small font
   - Titles render in Atari Small font
   - Stat values render in LARGE font
4. Check in-game sidebar (GAME_STAGE_INGAME)
5. Check shop sidebar (GAME_STAGE_SHOP) — still uses VBOX for sign layout

## Files changed

| File | Change |
|------|--------|
| `src/ui/sidebar.c` | Remove all `if (baked && !is_shop)` branches, single ZSTACK creation path |

## Estimated lines of code changed

- Removed: ~150 lines (VBOX containers, duplicated nodes)
- Added: ~0 lines (we keep the existing ZSTACK nodes)
- Net: -150 lines

## Risks

1. Shop screen uses sign layout that depends on VBOX flex spacers.
   The ZSTACK doesn't have flex spacers. Fix: if `is_shop`, use VBOX for
   the sign section but still ZSTACK for the rest. Or handle sign in
   `draw_sidebar_sign()` which already runs separately.

2. Non-baked screens (very rare) won't have the ZSTACK background drawn.
   But `draw_sidebar_overlays()` handles this already — it has a fallback
   that draws individual overlay textures when the main texture isn't loaded.
## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
