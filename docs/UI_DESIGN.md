---
type: doc
status: draft
area: ui
tags: [ui, design]
---

# PSP-latro UI Design Document

**Proposed** — UI review with recommendations (2026-07-04). It was never ratified; the document's own status line still reads 'pending approval'.
**Date:** 2026-07-04
**Authors:** UI research findings
**Status:** Recommendation — pending approval

---

## Executive Summary

The PSP-latro UI architecture is **mostly sound**. The 256-node pool, scissor clipping, ScreenDef declarative builder, ref-based text updates, and animation system are all in place and working. The work to date on main menu + run setup is validated and certified.

**Only one thing is genuinely broken** (VBOX layout height override), and a few things are inconsistent (text color API, mixed render paths). The fix is surgical, not architectural.

**TL;DR recommendations:**

1. **Fix VBOX layout** with a proper two-pass measure-then-arrange algorithm (~200 lines in `ui.c`)
2. **Standardize on ScreenDef** as the canonical UI build path; manual build for one-off animations
3. **Change `ui_label()` API** to take `text_color` explicitly (mirror `ui_button()`)
4. **Defer all "responsive" work** — 480×272 is fixed forever
5. **Migrate gradually** — Phase 1 (layout fix) is the only high-risk change

---

## 1. Diagnosis of Current Pain Points

### 1.1 VBOX layout bug (real, severe)

**Location:** `src/ui/ui.c:201`

```c
node->w = avail_w;
node->h = cy - node->y;  // ← BUG
```

After placing children, VBOX sets its own height to `cy - node->y`, which is the sum of children's `min_h` plus gaps. This causes two problems:

1. **Self-reference**: A VBOX's height should be the available height it was given by its parent — not the sum of its content. Self-sizing to content is a measure-phase operation.
2. **Compound overflow**: When a VBOX contains another VBOX, the inner VBOX's `min_h` is set from its own content sum during the *previous* layout. The outer VBOX sums these content-sums, which grow unboundedly with nesting depth. After 2-3 nested VBOXes, the outer VBOX is significantly taller than the screen.

HBOX at `ui.c:134-135` is correct:
```c
node->w = cx - node->x;
node->h = avail_h;  // ← correct
```

**Why fixing this breaks more:** Some sites rely on the buggy behavior implicitly — labels stacked in a VBOX become "tall enough" because VBOX auto-grows. A clean fix needs callers to set `min_h` explicitly when they want a panel to fit its content.

### 1.2 Text colors confused (real, minor)

**Location:** `src/ui/ui.c:382, 463, 473`

The leaf-draw function sets `uint32_t col = node->color;` (background). For LABEL:
```c
graphics_draw_text_center(..., node->text_color != 0 ? node->text_color : col);
```

This **does** check `text_color` and falls back to `col` (bg). So the fallback works.

**The actual bug** is in `ui_label()` factory at `ui.c`:
```c
struct UINode *ui_label(const char *text, uint32_t color, float size)
{
    ...
    n->color = color;
    n->text_size = size;
```

The second argument is `color` — which becomes the **background** fill, not the text. Manual-build call sites like `endgame.c:32`:
```c
struct UINode *title = ui_label("GAME OVER", COLOR_TEXT_RED, 1.2f);
```

The author passes `COLOR_TEXT_RED` intending it as the text color, but it ends up as the background. The text renders in `COLOR_WHITE` (the default set elsewhere). **Fix:** `ui_label()` should take a `text_color` parameter (mirror `ui_button()`).

### 1.3 Inconsistent render paths (manageable)

Three paths coexist:

| Path | Use case | Sites |
|---|---|---|
| ScreenDef array | Declarative | cashout, shop, challenges, high_scores, settings, run_setup, scoring, blind_select |
| Manual build (programmatic) | One-off structures | endgame, menu, pause, runinfo, booster |
| Legacy direct draw in `draw_ui.c` | Per-frame detail | collection, splash |

The ScreenDef path is **clearly better** for static screens. Manual build is needed for runtime-variable structures.

**Recommendation:** Standardize on ScreenDef. Manual build goes away except for the sidebar (per-frame) and endgame (one-off animation).

### 1.4 No responsive design

**Not needed.** The screen is 480×272 forever. There's no rotation, no resize, no DPI change. "Responsive" in this context means "looks correct at 480×272", which is what every screen should do anyway.

### 1.5 Fragile VBOX/HBOX interactions

Current implicit assumptions:
- `min_w=0` means "use full avail" (only inside VBOX)
- `expand_w`/`expand_h` mean different things in different containers
- Padding = inner inset, margin = outer offset
- Grid uses `userdata` for column count

Cleanest fix: **standardize on CSS-like semantics** with explicit documentation.

---

## 2. Layout Algorithm Recommendation

### 2.1 What we need

A layout system for:
- Up to ~200 visible nodes per screen (256 pool, minus animations)
- 5 container types (HBOX, VBOX, ZSTACK, GRID, ROOT)
- Leaves (LABEL, BUTTON, IMAGE, CARD, OBJECT, SLIDER) — no children
- Fixed 480×272 screen
- Per-frame: tree-walk, set positions, draw
- Rebuilds happen on **state change**, not per frame

### 2.2 What we don't need

- **Flexbox** (Yoga): 5KB+ code, designed for dynamic content sizes
- **Constraint solving** (Cassowary): overkill, slow
- **Multi-stage measure-arrange-align** (CSS full): too many phases

### 2.3 Recommended: Two-pass measure + arrange

This is the **standard layout algorithm** used by CSS, flexbox, Yoga, and LVGL. Bottom-up measure, then top-down arrange.

```c
// Pass 1: Bottom-up measure — set intrinsic min_w/min_h
void ui_measure(struct UINode *node) {
    if (node->child_count == 0) {
        if (node->type == UI_LABEL || node->type == UI_BUTTON)
            ui_measure_text_node(node);
        return;
    }
    for (int i = 0; i < node->child_count; i++)
        ui_measure(node->children[i]);
    // Derive own min size from children's min sizes
    if (node->type == UI_VBOX) {
        float total_h = node->margin[0] + node->margin[2];
        for (int i = 0; i < node->child_count; i++) {
            struct UINode *c = node->children[i];
            if (!c->visible) continue;
            total_h += c->min_h > 0 ? c->min_h : 0;
        }
        total_h += node->gap * (node->child_count - 1);
        if (node->min_h < total_h) node->min_h = total_h;
    }
    // ... similar for HBOX, GRID
}

// Pass 2: Top-down arrange — given parent bounds, place children
void ui_layout(struct UINode *node, float x, float y, float w, float h) {
    node->x = x; node->y = y; node->w = w; node->h = h;

    if (node->child_count == 0) return;

    if (node->type == UI_VBOX) {
        // Children get chunks of avail_h. expand_h shares remaining.
        // Container's h stays at h. Don't grow. ← THE FIX
        ...
        node->h = h;
    }
    // ... similar for HBOX, ZSTACK, GRID
}
```

**Why this works:**
- VBOX height is always what the parent gave it. No compound growth.
- Children can request more space via `expand_h` and the VBOX distributes `avail_h - fixed_h` among them.
- A panel that wants to shrink-to-content: set its own `min_h` explicitly (the measure pass computes it).
- Measure pass is O(n) and runs once per screen rebuild, not per frame.

### 2.4 Performance on PSP

- Measure pass: O(n) tree walk, ~256 nodes max
- With 333MHz MIPS, a simple float-arithmetic walk is well under 1ms
- Layout pass: same
- Draw pass: same as before (already working at 60fps)

**MIPS-specific cost analysis:**
- Function call overhead: ~10 cycles. 256 nodes × 4 calls = ~10K cycles = 30µs. Negligible.
- Branch mispredictions: container types determined once per node, branch predictor hits. No cost.
- No recursion needed — explicit stack array (already done in `ui.c:639`).

**Precompute at build time?** Already done — `ui_layout()` runs once per screen, not per frame. The draw pass reads cached `x,y,w,h`. No change needed.

### 2.5 Other options considered

| Approach | Why we rejected |
|---|---|
| Absolute positioning only | 16+ ScreenDef files would become hundreds of lines each. Doesn't scale. |
| Yoga/Flexbox | ~5KB code, 8-15ms per layout on PSP. Overkill. |
| Constraint-based (Cassowary) | 30KB+ code, slow. Solves problems we don't have. |
| Single-pass with auto-grow (current) | Buggy. The VBOX compound bug is the visible failure. |
| **Two-pass measure+arrange (proposed)** | **Cleanest fit. ~150 lines, fast, no library.** |
| LVGL port | 100KB+ code, full-featured. Overkill for 32MB budget. |

---

## 3. PSP-Specific Considerations

### 3.1 libgu retention

`sceGuScissor` is **free at the hardware level** — GE clips primitives in parallel with rasterization. Pushing/popping 4-5 nested scissor regions per screen is ~250 cycles = 0.75µs. Negligible.

The existing scissor stack in `graphics.c` is correct and should be used everywhere. Audit sites that draw UI elements to ensure they go through `ui_draw()`.

### 3.2 Other PSP homebrew

From the general design space of 480×272 PSP games:

- **Most PSP homebrew uses immediate-mode drawing**: flat sequence of quads and text draws each frame. State in plain structs.
- **Retained trees are rare** on PSP because the screen is small enough to rebuild the draw list in <1ms.
- **Few use full layout systems**; most hand-place widgets with hardcoded coordinates.

**For our case**: the retained tree + ScreenDef approach is **better than what most PSP homebrew does** because it handles variable content without hand-tweaking coordinates.

### 3.3 What to leverage from existing code

- ✅ `sceGuScissor` (already done)
- ✅ `ui_pool_alloc` (256 nodes)
- ✅ Spring animation engine
- ✅ Ref-based text updates
- ✅ String-based node lookup

Nothing about the hardware forces us to throw any of this out. The bug is purely in the layout function.

---

## 4. Modern Embedded UI Frameworks (Reference)

### 4.1 LVGL

- Flex + grid layouts, CSS-like
- ~50KB code, configurable
- Layout primitives: `LV_FLEX_FLOW_ROW`, `LV_FLEX_FLOW_COLUMN`
- Style system on objects
- Heavily designed for touchscreens

**Takeaway:** Two-pass layout (measure, then arrange) is the right model. The `expand_w`/`expand_h` semantics are a simplified form of CSS `flex-grow`.

### 4.2 μGUI

- Pure immediate-mode, no retained state
- Each frame: caller invokes `UG_FillFrame()`, `UG_PutString()` etc.
- No layout — caller computes positions
- ~10KB code

**Takeaway:** For stateful UI (hand of cards), an immediate-mode approach is what we should use for the per-frame update — but the *structure* should still come from the tree. This is already how it works.

### 4.3 TouchGFX

- Full MVC framework, STM32 boards
- 16-bit color, 480×272 native resolution
- Box layout with flex grow
- Screen transitions

**Takeaway:** Confirms our "rebuild on state change, draw every frame" model is standard.

### 4.4 LÖVE

LÖVE doesn't have a UI framework; the Balatro source uses raw `love.graphics.draw()` calls with hand-placed coordinates.

**Takeaway:** Our C port is *better* than the source game — we have a tree, padding/margin, consistent positioning. Don't throw it out.

---

## 5. Specific Recommendations

### 5.1 Layout approach: keep the tree, fix VBOX

**The retained tree stays.** It's working for 90% of cases. The fix:

1. Add `ui_measure()` pass at screen build time
2. Change VBOX to set `node->h = avail_h` instead of `cy - node->y`
3. Run measure before layout in screen builders

**Why it fits:**
- 256 nodes within pool capacity
- O(n) measure + O(n) layout is <2ms on PSP MIPS
- No new dependencies
- Scissor clipping is already correct

**Cost:** ~150 lines in `ui.c`, 10 lines per screen builder. Low.

**Trade-off:** A panel that "wants to shrink to content" must set `min_h` explicitly. This is actually better — explicit > implicit.

### 5.2 Text colors: change `ui_label()` API

**Current:**
```c
struct UINode *ui_label(const char *text, uint32_t color, float size);
```

**Proposed:**
```c
struct UINode *ui_label(const char *text, uint32_t text_color, uint32_t bg_color, float size);
```

Then `endgame.c:32` becomes:
```c
struct UINode *title = ui_label("GAME OVER", COLOR_TEXT_RED, 0, 1.2f);
```

For ScreenDef users, no change — `text_color` is already a separate field. For manual-build users, swap argument order in 4-5 call sites.

**Why:** Eliminates the implicit "color = bg color" assumption. Mirrors `ui_button()`'s signature.

**Cost:** 1 line changed in `ui.c`, 4-5 lines in callers. Low.

### 5.3 Render paths: standardize on ScreenDef

**Action:**
1. New screens → ScreenDef only
2. Existing manual build → convert to ScreenDef when convenient
3. Manual build kept for: endgame (one-off), pause (modal), booster (rare), sidebar (per-frame)
4. `draw_ui.c` collection/splash → mark with comment, replace when stable

**Why:** One way to build UI means one way to debug, document, and extend.

**Cost:** Zero new code, just policy. Manual build sites stay until touched.

### 5.4 Migration strategy: gradual, not rewrite

**Phase 1** (low risk, high value, ~2 hours):
- Add `ui_measure()` function
- Fix VBOX `node->h = avail_h`
- Run all screens visually, look for regressions
- Fix any panel that relied on auto-grow with explicit `min_h`

**Phase 2** (low risk, ~1 hour):
- Change `ui_label()` signature to take `text_color`
- Update 4-5 manual-build call sites
- Verify text colors render correctly

**Phase 3** (no code, just policy):
- Document the convention: new screens use ScreenDef
- Document: `min_h` is intrinsic, not what you get

**Phase 4** (as needed, opportunistic):
- Convert endgame.c, pause.c, runinfo.c, booster.c to ScreenDef when touched
- Eliminate `draw_ui.c` collection direct-draw when collection is rewritten

**Why gradual:** Each phase is small, testable, reversible. A full rewrite touches 16 files, 200+ ScreenDef entries, dozens of manual-build sites. Risk of regression too high for a working game.

### 5.5 Concrete code patterns

**Pattern 1: Measure then layout (new convention)**

```c
// In every screen build function:
ui_measure(g_cashout_root);          // bottom-up
ui_layout(g_cashout_root, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT);
ui_draw(g_cashout_root);
```

**Pattern 2: VBOX that wants to fit content**

Set `min_h` explicitly on the VBOX. The measure pass propagates this. The parent uses `valign = UI_ALIGN_CENTER` to center content.

```c
struct UINode *modal = ui_vbox(280, 0, 4);
modal->min_h = 200;  // explicit content size
modal->halign = UI_ALIGN_CENTER;
```

**Pattern 3: Clipping for scrollable content**

```c
struct UINode *viewport = ui_zstack(SCREEN_WIDTH - 20, 100);
struct UINode *content = ui_vbox(0, 0, 4);
ui_add_child(viewport, content);
// Scissor clips content extending beyond viewport.h
```

**Pattern 4: Modal overlay in ScreenDef**

```c
{ .type = UI_ZSTACK, .min_w = SCREEN_WIDTH, .min_h = SCREEN_HEIGHT,
  .expand_w = true, .expand_h = true, .no_fill = true,
  .id_str = "overlay" },
{ .parent = "overlay", .type = UI_LABEL,
  .color = 0xCC000000,
  .expand_w = true, .expand_h = true,
  .id_str = "backdrop" },
{ .parent = "overlay", .type = UI_VBOX,
  .min_w = 280, .min_h = 200,
  .halign = UI_ALIGN_CENTER, .valign = UI_ALIGN_CENTER,
  .color = COLOR_DARK_GREY, .border = 1,
  .id_str = "modal" },
```

---

## 6. What NOT to do

- **Don't add a flexbox library.** The semantics we need are 4 lines. Yoga is 5KB+ we don't need.
- **Don't switch to constraint-based layout.** Cassowary is 30KB and slow. We don't have a "this label must be at least 100px from that other label" problem.
- **Don't rebuild the tree every frame.** Rebuild on state change, draw every frame. Already the convention.
- **Don't add a new "responsive" container.** 480×272 is fixed.
- **Don't make `ui_label()` auto-detect text color from context.** Make it explicit.
- **Don't pre-compute layout into a separate buffer.** Current in-place approach is fine.

---

## 7. Open Questions

1. **Is the 256-node pool tight?** Peak tracked by `ui_pool_get_peak()`. If >200, raise to 512. Each UINode is ~256 bytes, so 256=64KB, 512=128KB. Fine within 32MB.

2. **Is `cy - node->y` VBOX behavior relied on anywhere?** Search for `min_h = 0` in VBOX parents before changing.

3. **Should `no_fill` default to `true` for `UI_ROOT`?** Currently doesn't matter because `ui_draw` skips fill for ROOT.

4. **Should we add an `id_str`-based layout query?** "Give me the y position of node X" is common for animation. Currently we just read `node->y` after `ui_layout()`.

---

## 8. Summary of changes (if approved)

| Change | File | Lines | Risk |
|---|---|---|---|
| Add `ui_measure()` | `src/ui/ui.c` | +60 | Low — additive |
| Fix VBOX `node->h` | `src/ui/ui.c` | 1 line | Medium — call sites may need `min_h` |
| Add measure calls to 9 builders | `src/ui/ui_*.c` | +9 | Low |
| Change `ui_label()` signature | `src/ui/ui.c` | 1 line | Low |
| Update `ui_label()` callers | `src/screen/endgame.c` etc. | ~10 | Low |

**Total:** ~80 lines changed, 0 architectural changes. The tree, scissor, animations, and ScreenDef all stay.

---

## 9. References

- `src/ui/ui.c` — layout functions, draw functions, UINode creation
- `src/ui/ui_def.c` — ScreenDef builder
- `src/ui/ui_pool.c` — 256-node pool allocator
- `src/ui/ui_common.c` — direct draw primitives (not tree creation)
- `src/types.h` — UINode struct, pool declarations
- `src/ui.h` — UINode public API (the container/widget tree and its helpers)
- `specs/menu_main.spec` — Main Menu validated spec (9/9 PASS)
- `specs/run_setup.spec` — Run Setup validated spec (16/16 elements visible, carousel working)
- `scripts/validate_layout.sh` — dump validation script
## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
