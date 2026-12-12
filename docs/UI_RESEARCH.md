---
type: doc
status: reference
area: ui
tags: [ui, research]
---

# PSPalatro UI Research — Indie Game Patterns & Library Assessment

**Reference** — Indie-UI patterns and library assessment behind the PSP UI choices.
**Date:** 2026-07-19
**Status:** Analysis complete — see also `UI_DESIGN.md` for internal architecture

---

## Table of Contents

1. [Indie Game UI Paradigms](#1-indie-game-ui-paradigms)
2. [Case Studies](#2-case-studies)
3. [Pattern Deep-Dives](#3-pattern-deep-dives)
4. [Library Feasibility for PSP](#4-library-feasibility-for-psp)
5. [Constraints & Optimization](#5-constraints--optimization)
6. [Recommendations for PSPalatro](#6-recommendations-for-psp-latro)
7. [Parallel Research Tracks](#7-parallel-research-tracks)

---

## 1. Indie Game UI Paradigms

### 1.1 Immediate Mode (IMGUI) vs Retained Mode (RMGUI)

| Aspect | IMGUI | Retained Mode |
|--------|-------|---------------|
| **Lifecycle** | Rebuild UI from scratch every frame | Create once, update when state changes |
| **State ownership** | Application owns all state | Shared between app & UI system |
| **Boilerplate** | Minimal — no sync code | Requires init/shutdown/dirty-flag management |
| **Best for** | Tools, debug overlays, dynamic/volatile data | Complex menus, persistent UI, animation |
| **Memory** | Transient per-frame allocations or arena | Persistent tree, pool-allocated |
| **Examples** | Dear ImGui, Nuklear, Balatro (LÖVE) | Hades, Stardew Valley, Slay the Spire |

**Key insight from Dear ImGui's wiki:**
> "An IMGUI API favors the application code owning its data and being the single source of truth for it... An IMGUI API tries to minimize the application having to retain/manage data related to the UI system."

**Key insight from Vurtun (Nuklear author):**
> "Immediate mode has nothing to do with how or if state is stored... Rather at its core immediate mode is about how this state is updated."

### 1.2 The Spectrum

In practice, most indie games land somewhere in between:

- **Balatro (LÖVE):** IMGUI mindset — Lua functions draw UI elements each frame based on current game state. No persistent widget tree. Every frame redraws everything.
- **Hades (custom C++):** Retained tree of widgets, created once, updated each frame. Heavy tween animations on widget properties.
- **Celeste (Monocle/FNA):** Minimal retained overlays. Each menu is a separate "overlay entity" with update/draw. Simple list navigation.
- **Stardew Valley (XNA/MonoGame):** Fully custom retained mode. Every menu is a `Menu` subclass with update/draw. ~25% of all game code is UI.

### 1.3 What This Means for PSP

The PSPalatro port already uses **retained mode with a tree of UINodes** — closer to Hades' approach than Balatro's original IMGUI. This is the correct call for a game with complex interactive screens (shop, collection, blind select) on limited hardware:

- Tree rebuilds happen on state change, not every frame
- Layout positions are computed once and cached
- Pool allocator avoids per-frame malloc churn
- Focus/navigation state persists across frames

---

## 2. Case Studies

### 2.1 Balatro (LocalThunk)

| Aspect | Detail |
|--------|--------|
| **Engine** | LÖVE (Lua) |
| **UI framework** | None — fully custom IMGUI via LÖVE graphics |
| **Approach** | Lua functions draw cards, text, buttons every frame from game state. No retained widget tree. |
| **Menu system** | State machine with distinct screens. Modal overlays for blind selection, booster packs. |
| **Input** | Keyboard/mouse, controller via LÖVE Gamepad API (added later) |
| **Complexity** | UI is simple (grid of cards, list of jokers, text labels). Complexity is in the data model. |

**Takeaway:** Balatro's original approach works because LÖVE handles batching and the desktop GPU is powerful. On PSP, the retained tree approach is strictly better — less per-frame work, no GC pressure.

### 2.2 Hades (Supergiant Games)

| Aspect | Detail |
|--------|--------|
| **Engine** | Custom C++ (not public) |
| **UI framework** | Custom retained-mode widget tree |
| **Approach** | Each screen has a tree of widgets (Panel, Button, Text). Widgets created once, updated each frame. Batched sprite rendering. |
| **Focus system** | Discrete grid navigation via controller. Each screen defines a focus ring/grid. D-pad moves between logical neighbors. No free cursor. |
| **Animation** | Heavy use of tween animations — pop, slide, fade. Every widget has animated properties. |
| **Rendering** | Texture-atlased sprites for all UI elements. Batched draw calls per atlas. |

**Takeaway:** Hades is the closest structural analog to PSPalatro's approach. The focus grid, retained tree, tween animations, and texture atlas all match.

### 2.3 Celeste (Maddy Makes Games)

| Aspect | Detail |
|--------|--------|
| **Engine** | Monocle Engine (custom C# atop FNA/XNA) |
| **UI framework** | Minimalist retained overlay system |
| **Approach** | Each menu is an "overlay entity" with update/draw/render. Simple text + selection highlight. No UI framework. |
| **Controller nav** | Simple up/down list navigation with wrap-around cursor. |

**Takeaway:** Celeste proves that a minimal UI approach works when the game has few screens and simple interactions. PSPalatro has more screens (shop, collection, blind select, booster) but the overlay pattern is the same.

### 2.4 Stardew Valley (Eric Barone)

| Aspect | Detail |
|--------|--------|
| **Engine** | XNA/MonoGame (C#) |
| **UI framework** | Fully custom retained mode |
| **Approach** | Every menu (inventory, shops, dialogue) is a `Menu` subclass with update/draw. Menus handle their own input. |
| **Scope** | ~25% of the game's code is UI. Each menu built from scratch with simple sprites. |

**Takeaway:** Stardew Valley validates the "build UI per screen" approach when each screen has unique interactions. PSPalatro's per-screen files in `src/screen/` follow the same pattern.

### 2.5 Slay the Spire (Mega Crit Games)

| Aspect | Detail |
|--------|--------|
| **Engine** | LibGDX (Java) |
| **UI framework** | Scene2D (LibGDX's built-in retained-mode UI library) |
| **Approach** | Cards are custom `Actor` subclasses with their own input handling. Scene2D provides table/grid layout and focus. |
| **Focus** | Scene2D table layout provides built-in focus management via grid navigation. |

**Takeaway:** Slay the Spire uses a retained UI framework that provides table-based layout and focus — the same concepts as PSPalatro's ScreenDef + tree-based focus.

---

## 3. Pattern Deep-Dives

### 3.1 Screen/State Management Pattern

The dominant pattern across all case studies is a **finite state machine with a pushdown stack**:

```c
// Common pattern across all studied games
enum Screen { MENU, PLAYING, PAUSED, GAME_OVER, SHOP, SETTINGS };
struct ScreenStack { Screen screens[16]; int depth; };
```

**Push/pop patterns:**
- **Push** — pause on top of gameplay, shop on top of navigation
- **Pop** — dismiss overlay, return to previous screen
- **Replace** — transition from blind select to ingame

PSPalatro uses exactly this pattern via `GAME_STAGE_*` + `GAME_SUBSTAGE_*` enums with `game_go_to_stage()`.

### 3.2 Focus/Navigation for D-Pad (Controller)

The standard indie approach for controller-driven navigation:

1. **Focus zone grid** — define a 2D navigable grid per screen
2. **Input-relative navigation** — "right from card #3 goes to card #4 OR to joker slot #1"
3. **Highlighted item index** — track which item is focused; input changes the index
4. **Wrap-around** — edges wrap to opposite side or stop

Hades specifically: d-pad/analog → discrete grid. Each UI panel is a grid of interactive elements. No free cursor — everything snaps.

PSPalatro has **two parallel focus systems** bridged together:
- `highlighted_item` (legacy integer index for in-game zones)
- `g_focused_node` (tree-based pointer for overlays/menus)
- Bridge via `ui_sync_overlay_focus()` eliminates 1-frame delay

### 3.3 Animation Patterns

Indie games favor **tween-based** animation over timeline editors:

```c
// Common tween pattern
typedef struct { float from, to, duration, elapsed; int (*ease)(float); } Tween;
```

- **Easing functions**: ease-out for menus, ease-in-out for transitions, bounce for juicy feedback
- **Properties animated**: position (slide), scale (pop), alpha (fade), color (flash)
- **Approach**: set target property, animate over N frames, callback on complete

PSPalatro uses a **spring animation engine** embedded in every `UINode`:
- `SpringState struct` drives `anim_scale` (pop effect) and `anim_alpha` (fade)
- `ui_anim_update()` walks all active trees and ticks springs each frame

### 3.4 Input Model: Polling vs Event-Driven

Indie games overwhelmingly use **polling** inside the game loop:

```c
// Polling — simple, predictable, no callback spaghetti
if (input_was_pressed(BUTTON_CROSS)) { do_action(); }

// Event-driven — more complex, harder to trace
register_handler(BUTTON_CROSS, handle_cross_press);
```

**Rule of thumb:** Event-driven is necessary for networked/async scenarios. For single-player local games, polling dominates.

PSPalatro uses polling: `input_is_button_down()`, `input_was_button_pressed()`, `input_was_button_repeated()`.

### 3.5 Overlay and Modal Patterns

| Pattern | Description | Example |
|---------|-------------|---------|
| **Modal overlay** | Transient panel capturing all input until dismissed | Settings, confirm dialog |
| **Side panel** | Persistent info panel toggled by button | Inventory, stats |
| **Tabbed panel** | Category navigation within a panel | Collection (Jokers/Tarots/...) |
| **Toast/notification** | Brief message, auto-dismiss | Score floaters, achievement |

PSPalatro uses a stack-based overlay system (`g_active_overlay`, overlay ID constants) with push/pop lifecycle.

---

## 4. Library Feasibility for PSP

### 4.1 Nuklear (single-header C IMGUI)

| Question | Answer |
|----------|--------|
| **Compiles on PSP?** | ✅ Yes. Pure C89, no stdlib deps. stb_truetype/stb_rect_pack embedded — confirmed working (project already uses stb). |
| **Shaders required?** | ❌ No. Outputs `nk_command` list (RECT_FILLED, LINE, TEXT, SCISSOR, etc.). Backend maps to GPU primitives. |
| **PSP backend effort** | ~500 lines. Maps `NK_COMMAND_RECT_FILLED` → `GU_SPRITES`, `NK_COMMAND_SCISSOR` → `sceGuScissor()`, `NK_COMMAND_TEXT` → glyph quads. |
| **Memory footprint** | ~4-8KB for `nk_context` + arena + command buffer. |
| **Font rendering** | Needs stb_truetype or bitmap atlas. Existing BMFont system works. |

**Verdict: Technically feasible, not worth it.**
The existing UINode/ScreenDef system already does everything Nuklear would provide, but tailored to Balatro's exact screens. Adopting Nuklear would mean rewriting every screen into `nk_begin()`/`nk_layout_row_dynamic()`/`nk_button_label()` calls — more work, not less.

### 4.2 Clay (single-header C layout)

| Question | Answer |
|----------|--------|
| **Compiles on PSP?** | ✅ Yes. C99, arena allocator, no stdlib deps. Pure CPU math, no platform code. |
| **What it provides** | Layout-only. Outputs `Clay_RenderCommandArray` with bounding boxes, colors, corner radii. **You supply the renderer.** |
| **Memory footprint** | ~3.5MB for 8192 elements (default). Existing UINode pool is ~20KB for 256 slots. |
| **Layout model** | Flexbox-style. Responsive across viewport sizes. |

**Verdict: Massive overkill for fixed 480×272 screen.**
Clay's main value (responsive flexbox across varying viewports) is meaningless on PSP. The existing ScreenDef system already provides VBOX/HBOX/ZSTACK layout with padding, margins, expand, alignment. Clay would consume ~170× more memory for the layout tier with zero functional gain.

### 4.3 OSLib / PSP Homebrew Libraries

| Library | Status | Assessment |
|---------|--------|------------|
| **OSLib** | Dead since ~2012 | No widget system. Just wrappers for sceGu, intraFont, file I/O. Incompatible with modern PSPSDK. |
| **PSP homebrew convention** | Everyone builds UI from scratch | Fixed arrays-of-structs for widget state. Screen-defined trees. Direct sceGu per frame. Input polling → state update → draw. |

**Verdict: PSPalatro already follows the established homebrew pattern.** The UINode/ScreenDef system is more sophisticated than most PSP homebrew, not less.

### 4.4 Comparison Summary

| Criteria | Nuklear | Clay | OSLib | Current System |
|----------|---------|------|-------|----------------|
| Compiles on PSP | ✅ | ✅ | Partial (dead) | ✅ Already works |
| Layout engine | Row-based | Flexbox | None | VBOX/HBOX/ZSTACK |
| Controls/widgets | Buttons, sliders, trees | None (layout only) | Basic buttons | Buttons, labels, cards, images, toggles |
| Memory use | ~8KB + command buffer | ~3.5MB (default) | ~50KB | ~20KB (256 nodes) |
| Effort to adopt | Rewrite all screens | Add render backend | Dead end | None (exists) |
| Learning curve | Medium | Low | Dead | Already written |

---

## 5. Constraints & Optimization

### 5.1 PSP Hardware Constraints

| Resource | Limit |
|----------|-------|
| RAM | 32MB total (8MB video + 24MB main) |
| CPU | 333MHz MIPS R4000 (single core, no cache coherency) |
| GPU | Fixed-function (no shaders, no programmable pipeline) |
| Display | 480×272, 16-bit or 32-bit color |
| Storage | UMD / Memory Stick (slow random access) |

### 5.2 What This Means for UI

| Constraint | Implication |
|------------|-------------|
| 32MB RAM | No dynamic allocation per frame. Pre-allocate pools. No OOP overhead per widget. |
| Fixed-function GPU | Texture atlases for all UI elements. Batch quads per atlas. No shader effects. |
| 480×272 fixed | No responsive design needed. Precompute layouts at build time. |
| MIPS 333MHz | Keep O(n) loops tight. No virtual dispatch. No recursion on hot paths. |

### 5.3 Texture Atlas & Batching

- All UI elements packed into one (or few) 512×512 or 1024×512 atlases
- Cards, buttons, icons, panel backgrounds share a texture
- One draw call per texture — all UI on same atlas = minimal draw calls
- PSP GPU requires swizzled textures (block layout, not linear)

### 5.4 Font Rendering

| Approach | PSP Feasibility | Notes |
|----------|----------------|-------|
| **Bitmap atlas** | ✅ Best option | Pre-rendered glyph atlas (.png + .fnt descriptor). Each glyph = one textured quad. ~100KB for full ASCII at 20px. |
| **intraFont (PGF)** | ✅ PSP native | Built-in PSP font format. Supports CJK, proportional, effects. Slightly more CPU per glyph. |
| **stb_truetype runtime** | ⚠️ Works but avoid | Confirmed compiling. But rasterization per-frame is CPU-heavy. Use only for dynamic text. |

---

## 6. Recommendations for PSPalatro

### 6.1 Keep, Don't Replace

The existing custom UINode/ScreenDef system is **the right architecture** for this project:

| Component | Status | Why |
|-----------|--------|-----|
| Retained UINode tree | ✅ Keep | Persistent focus, cached layout, pool-allocated |
| ScreenDef declarative API | ✅ Keep | Concise screen definitions, one debug path |
| VBOX/HBOX/ZSTACK layout | ✅ Keep (fix VBOX bug) | Standard pattern, works for all screens |
| Tree-based focus navigation | ✅ Keep | D-pad grid navigation, auto-wire, wrap |
| Pool allocator (256 nodes) | ✅ Keep | ~20KB, no malloc churn, peak-trackable |
| Scissor stack | ✅ Keep | Free at hardware level, correct implementation |
| Spring animation engine | ✅ Keep | Works, fits the tween pattern |
| Ref-based text updates | ✅ Keep | Efficient per-frame label sync |
| BMFont bitmap font system | ✅ Keep | Standard PSP pattern, 100KB atlas |

### 6.2 Don't Adopt

| Library | Reason |
|---------|--------|
| Nuklear | Existing system does the same work. Rewriting screens is negative leverage. |
| Clay | Flexbox is overkill on fixed 480×272 screen. Memory footprint 170× larger. |
| OSLib | Dead, no widget system, incompatible with modern SDK. |
| Any other external UI lib | None fit the PSP constraint profile better than the custom system. |

### 6.3 PSP-Specific Priorities

1. **Fix the VBOX layout bug** (see `UI_DESIGN.md` §1.1) — the only genuine layout issue
2. **Complete ScreenDef migration** for screens still on legacy draw paths
3. **Keep memory static** — no dynamic allocation during gameplay
4. **Batch aggressively** — minimize draw calls through texture atlases
5. **Profile focus bridge** — the `highlighted_item` ↔ `g_focused_node` sync is the most fragile code

### 6.3 Additional Patterns Worth Exploring

- **Dirty-region rendering** — skip redraw of static UI areas on PSP (already implied by retained tree)
- **Pre-baked display lists** — precompile static overlay display lists into VRAM
- **Animated transitions** — the spring engine handles pop/fade; slide transitions would need coordinate tweens too

---

## 7. Parallel Research Tracks

The following topics are being researched separately but intersect with the UI system. Brief notes on scope:

### 7.1 Spec Sheets for UI Design

Research into formal specification format for UI screens — defining layout, content, and interactions declaratively before implementation.

**Relevance:** The existing `ScreenDef` system already provides a structured spec format. Spec sheets could extend this with:
- Pre-defined component templates (card grid, joker list, shop row)
- Visual layout reference (positions, sizes from reference screenshots)
- Interaction flow diagrams (focus paths, button activations)

**Canonical home:** `specs/` directory (see existing `specs/menu_main.spec`, `specs/run_setup.spec`)

### 7.2 Baking Objects into the Game

Pre-computing and embedding UI elements as pre-arranged textures or display lists rather than constructing them at runtime.

**Relevance to UI:**
- Panel backgrounds, borders, and decorative elements could be pre-rendered into texture atlas entries
- Static layouts could be baked once and reused across frames
- Trade-off: runtime flexibility vs. draw-time performance

**Considerations:**
- PSP VRAM is only 2 MB (the framebuffers already take ~1.6 MB), so texture pixels are sampled from main RAM rather than uploaded to VRAM
- Baking a layout means it can't respond to dynamic content (variable card counts, etc.)
- Hybrid approach: bake static shells, overlay dynamic text/quads on top

### 7.3 Overlaying Text Fields on Baked Backgrounds

The specific technique of rendering UI backgrounds as pre-baked textures (panels, frames, decorative elements) and placing dynamic text on top as a separate pass.

**Relevance:**
- Reduces per-frame draw work for static decoration
- Text remains dynamic (scores, labels, values) on top
- Matches the existing approach in `sidebar.c` (baked PNG overlays + 9-slice fallback)

**Technical pattern:**
```c
// 1. Draw baked background (single quad, cached texture)
graphics_draw_9slice(panel_tex, x, y, w, h, border, color);
// 2. Draw dynamic text on top (per-frame)
graphics_draw_text_center(font, text, cx, cy, size, color);
```

**Already used by:** `ui_draw_panel_bordered()`, `sidebar.c` baked overlays, 9-slice button textures.

---

## References

### Source Code
- `src/ui/ui.c` — UINode lifecycle, layout, draw, spring animation
- `src/ui/ui_def.c` — ScreenDef declarative builder
- `src/ui/ui_common.c` — Drawing primitives (panel, button, text)
- `src/ui.h` — UINode struct and public API
- `src/input/input_*.c` — Per-zone input handlers (28 zones)
- `src/screen/*.c` — Screen dispatchers and build functions
- `docs/UI_DESIGN.md` — Internal architecture analysis and layout bug fix plan

### External References
- Casey Muratori — *Immediate-Mode Graphical User Interfaces (2005)*: https://caseymuratori.com/blog_0001
- Dear ImGui Wiki — *About the IMGUI paradigm*: https://github.com/ocornut/imgui/wiki/About-the-IMGUI-paradigm
- Nic Barker — Clay UI: https://nicbarker.com/clay
- Nuklear: https://immediate-mode-ui.github.io/Nuklear/
- Sean Barrett — *Immediate Mode GUIs*, Game Developer Magazine Sept 2005
- Vurtun — *Nuklear design philosophy*
## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
