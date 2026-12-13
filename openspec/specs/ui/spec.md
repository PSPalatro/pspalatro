# UI Tree Framework

## Node Pool Allocator

- Fixed-size pool: 256 `UINode` slots (`UI_POOL_SIZE`)
- Allocation: `ui_pool_alloc()` — returns first free slot from `g_ui_pool[]`, marks `in_use = true`
- Free: `ui_pool_free()` — marks `in_use = false`, does NOT clear fields
- Pool is global, shared across all screens. Nodes are NOT freed until screen transition.
- Static array, no malloc/free in hot paths

## Node Types

| Type | Constant | Layout | Draws Background | Draws Content |
|------|----------|--------|-----------------|---------------|
| Root | `UI_ROOT` | VBOX-like | No | Children only |
| Horizontal Box | `UI_HBOX` | Children left-to-right | Yes (fill) | Children only |
| Vertical Box | `UI_VBOX` | Children top-to-bottom | Yes (fill) | Children only |
| Z-Stack | `UI_ZSTACK` | Children share space | Yes (fill) | Children only |
| Button | `UI_BUTTON` | Leaf | Yes (rounded rect) | Text + focus glow |
| Label | `UI_LABEL` | Leaf | NO | Text only |
| Card | `UI_CARD` | Leaf | Yes (UV texture) | Card face |
| Image | `UI_IMAGE` | Leaf | Yes (textured quad) | Image |
| Slider | `UI_SLIDER` | Leaf | No | Track + thumb |
| Object | `UI_OBJECT` | Leaf | No | Custom callback |

## Layout System

- Box model: each node has `x, y, w, h` in screen coordinates after layout
- VBOX: stacks children vertically with `gap` between them
- HBOX: arranges children horizontally with `gap`
- ZSTACK: all children occupy same space, last child drawn on top
- `anchor`: `UI_ANCHOR_TOP_LEFT` (default), `UI_ANCHOR_CENTER`, `UI_ANCHOR_BOTTOM_RIGHT` — positions node relative to parent
- `fill`: stretch to fill available space in parent container
- `visible`: false = skip layout and draw entirely
- `disabled`: true = skip input, render dimmed

## Focus Traversal

- `can_focus: true` makes a node reachable via D-pad navigation
- Focus order is tree-order (first child to last), matching visual layout
- `ui_focus_next()` / `ui_focus_prev()` — sibling navigation
- Focused node renders `focus_glow` overlay (colored border)
- `ui_spring_update()` called each frame on every node's spring (drives pop/hover effects)

## Screen Lifecycle

- `on_enter()` — called when screen becomes active (stage switch)
- `on_exit()` — called when screen becomes inactive
- `on_update(delta)` — called each frame before draw
- `on_draw()` — called each frame; nodes are drawn via `ui_draw()` tree walk
- All lifecycle callbacks are optional; defaults are no-ops

## Screen Roots

Named global root nodes, each typed `UI_ROOT`:
- `g_menu_root`, `g_run_root`, `g_pause_root`, `g_blind_root`
- `g_runinfo_root`, `g_settings_root`, `g_shop_root`
- `g_endgame_root`, `g_booster_root`, `g_overlay_root`

Only one root is active at a time (determined by stage). The `ui_draw()` function walks `roots[]` array and draws visible ones.

---
Last generated: 2026-07-18
