---
type: doc
status: done
area: project
tags: [sidebar,architecture,review]
---

# Sidebar Architecture Review

**Historical** — Sidebar architecture review, before the single-path refactor. Dated record (2026-07-20); it reads as what was found then, not as guidance now.
## Problem

The sidebar has 5+ duplicated code paths for every element (baked ZSTACK + non-baked VBOX + shop VBOX), layout that overrides explicit positions, and an update function that re-overrides them. This is fragile and hard to maintain.

## Requirements

| Element | Dynamic? | Needs focus? | Updates during |
|---------|:--------:|:------------:|----------------|
| Background texture | No | No | Static |
| Blind name/score | ✅ Yes | No | Every blind phase |
| Header text | ✅ Yes | No | Every game phase |
| Score value | ✅ Yes | No | Every scoring event |
| Chips/Mult values | ✅ Yes | No | Every scoring event |
| Buttons (Run/Info) | No | ✅ Yes | Controller navigation |
| Stat values | ✅ Yes | No | Every game state |
| Titles | No | No | Static |

## Architecture Options

### A. UI Tree + ZSTACK (recommended)

**How it works:**
- One unconditional ZSTACK root
- All nodes created once, userdata on every node
- Update function (`ui_update_sidebar_data()`) sets ALL positions each frame
- Background texture drawn separately by `draw_sidebar_overlays()`
- No `if (baked && !is_shop)` branching — single creation path

**Flow per frame:**
```
1. draw_sidebar_overlays() → draws background texture (if loaded)
2. ui_update_sidebar_data() → sets x/y/w/h on every node by userdata
3. ui_draw(sidebar_root) → renders nodes at their updated positions
```

**Userdata → position mapping (singe source):**

The update function at line 136 already has all positions. Any texture-dependent logic stays in the update function.

**Node creation (single block):**
```c
// All nodes created unconditionally inside a ZSTACK
struct UINode *r1 = ui_label("Run", COLOR_WHITE, 1.0f);
r1->userdata = 18;  // update function sets x=8,y=175,w=28,h=10
ui_set_font(r1, g_font_slots[FONT_ROLE_TINY]);
ui_add_child(sb, r1);
```

**Pros:** Single creation path, no code duplication, dynamic updates work, focus navigation works, predictable positions, easy to maintain.
**Cons:** Update function is the only positioning mechanism — must keep it in sync with SVG.

### B. Direct draw (font test approach)

**How it works:**
- No UI tree at all
- All text drawn directly in `draw_sidebar_overlays()` via `graphics_draw_text()`
- Hardcoded position array like font test's `CX[]`/`CY[]`

**Pros:** Simple, predictable, matches baked texture exactly, no layout interference.
**Cons:** No focus navigation (buttons unclickable), no animation, no dynamic updates (every draw is manual), duplicated logic (must handle blind phase vs normal separately).

### C. UI Tree + VBOX (current non-baked path)

**How it works:**
- VBOX/HBOX containers auto-position children
- Layout calculates positions from container sizes and gaps

**Pros:** Auto-positioning (no manual coordinates needed), dynamic updates work, focus works.
**Cons:** Container sizes don't match baked texture (auto layout vs fixed design), still has duplicated code paths, layout calculations are opaque.

## Recommendation

**Option A: UI Tree + ZSTACK + userdata-only positions.**

After this session's work, the critical enablers are in place:
1. Background texture loads from filesystem ✅
2. Font files load (XML format fix) ✅
3. TINY font role exists ✅
4. Update function has all position data ✅

What remaining work is needed:
1. Remove all `if (baked && !is_shop)` blocks — single creation path
2. Add userdata to every node in the single path
3. Update function handles texture-dependent positioning
4. Draw background overlay separately (already done)

This is a ~100 line change — remove the VBOX path code, keep ZSTACK path with userdata.
## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
