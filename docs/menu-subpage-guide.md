---
type: doc
status: done
area: ui
tags: [ui, guide]
---

# Menu Subpage Design Guide

**Current** — How to build a menu subpage.
## Overview

This document captures the visual design and implementation pattern used for the Run Setup screen. Apply this pattern to all other menu subpages (Settings, Challenges, High Scores, Collection, etc.) for a consistent retro CRT arcade aesthetic.

## Visual Design

```
┌──────────────────────────────────────────┐  ← White 1px border
│ [New Run] [Continue] [Challenges]       │  ← Red button tab header
│  ────────────────────────────────────────│  ← Sep top
│  ┌─────────────────────────────────────┐│
│  │  ◀  [  CARD  ] ▶                   ││  ← Deck carousel container
│  │      ●●●●●●●●●●●●●●●               ││
│  │      Deck Name                      ││
│  │  ┌──[ Description badge ]─────────┐ ││  ← White badge
│  └─────────────────────────────────────┘│
│  ───────────────────────────────────────│  ← Sep bot
│  ┌─────────────────────────────────────┐│
│  │  ◀ Stake Name ▶                   ││  ← Stake carousel container
│  │      ● chip                        ││
│  │  ┌──[ Stake description ]────────┐ ││  ← White badge
│  └─────────────────────────────────────┘│
│  ☐ abc123    [PLAY]                    │
│  ───────────────────────────────────────│  ← Sep back
│         [Back]                         │
└──────────────────────────────────────────┘
│← 360px →│
```

### Color Palette (ABGR 0xAABBGGRR)

| Role | Hex (ABGR) | On-screen RGB | Usage |
|------|------------|---------------|-------|
| Backdrop | `0x88000000` | black, 53% | Full-screen dark overlay behind panel |
| Panel bg | `0xFF413B2B` | #2B3B41 | Dark charcoal panel fill |
| Panel border | `0xFFFFFFFF` | white | 1px rounded outline |
| Tab red | `0xFF3232DC` | #DC3232 | Tab button fill (`COLOR_NEW_RUN_RED`) |
| Tab underline | `0xFF162EFF` | #FF2E16 | Red line below active tab |
| Container bg | `0xFF333333` | #333333 | Carousel container fill (`COLOR_PANEL_BG`) |
| PLAY blue | `0xFF9E5710` | #10579E | Primary action PLAY (`COLOR_PLAY_BLUE`) |
| Back amber | `0xFF0677D9` | #D97706 | Back button (`COLOR_BACK_AMBER`, pattern-5 helper) |
| White text | `0xFFFFFFFF` | white | Primary labels, active tab |
| Cream text | `0xFFEEEEFF` | warm white | Body text (deck/stake names) |
| Dim text | `0xFF888888` | grey | Secondary labels, inactive tabs |
| White badge | `0xFFFFFFFF` fill + `0xFF222222` text | white bg, dark text | Description badges |

### Component Patterns

1. **Panel**: Dark charcoal rounded rect with 1px white border outline
2. **Tab bar**: Three `UI_BUTTON` nodes with `COLOR_NEW_RUN_RED` fill, white text, `border=1`. Active tab indicated by red underline beneath it and brighter text (`COLOR_WHITE` vs `COLOR_TEXT_DIM` for inactive).
3. **Carousel containers**: Deck and stake selection areas wrapped in visible `UI_LABEL` nodes with `COLOR_PANEL_BG` fill and `corner_r=4` — gives each carousel its own visual container within the panel.
4. **White badges**: ZSTACK with white fill + child LABEL with dark text — used for descriptions
5. **Content centering**: All major sections (deck card, stake, buttons) centered at panel midpoint (x=240)
6. **Separators**: 1px horizontal rule lines at `COLOR_SEPARATOR` (`0xFF444444`)
7. **Buttons**: Colored rounded rects with white text, `border=1`

---

## Implementation Pattern

### 1. ScreenDef Array

Create a static `ScreenDef run_setup_def[]` array. Each entry defines a node's type, parent, size, colors, and behavior.

Key types:
- `UI_ZSTACK` — container for layering content
- `UI_VBOX` / `UI_HBOX` — auto-layout containers
- `UI_LABEL` — static or dynamic text
- `UI_BUTTON` — clickable button with fill color + border
- `UI_OBJECT` — custom draw via `draw_func`
- `UI_IMAGE` — texture/image node

### 2. Panel with White Border

The panel uses a two-layer approach:

```
rs_panel (ZSTACK, no_fill=true)
  └── rs_panel_bg (UI_OBJECT, draw_func = draw_panel_border)
  └── rs_title (LABEL)
  └── ... (content children)
```

The `draw_panel_border` function:
```c
static void draw_panel_border(struct UINode *n) {
    // 1. White outline at full size (creates the border)
    graphics_draw_rounded_solid_quad(dx, dy, dw, dh, 6.0f, COLOR_WHITE);
    // 2. Dark charcoal fill 1px inset (covers interior, leaves 1px white border)
    graphics_draw_rounded_solid_quad(dx + 1, dy + 1, dw - 2, dh - 2, 5.0f, 0xFF413B2Bu);
}
```

### 3. Position Nodes

Use a `position_nodes()` function called AFTER `ui_layout()` to set fixed absolute positions:

```c
static void position_nodes(void) {
    // Panel dimensions
    n = ui_find_by_name(root, "rs_panel");
    if (n) { n->x = 60; n->y = 5; n->w = 360; n->h = 265; }
    n = ui_find_by_name(root, "rs_panel_bg");
    if (n) { n->x = 60; n->y = 5; n->w = 360; n->h = 265; }

    // ... position each child with absolute coordinates
}
```

**Important:** Children use **absolute** coordinates (not relative to parent). The ZSTACK's scissor clip prevents children from drawing outside the panel bounds.

### 4. Tab Header Buttons

Tab headers are `UI_BUTTON` nodes with a red fill, white text, and border=1:

```c
// Tab — New Run (active tab defaults to white text)
{.parent = "rs_root",
 .type = UI_BUTTON,
 .text = "New Run",
 .text_color = COLOR_WHITE,
 .color = COLOR_NEW_RUN_RED,
 .text_size = 1.0f,
 .min_w = 80, .min_h = 22,
 .font_id = FONT_ROLE_LARGE,
 .border = 1,
 .id_str = "rs_title"},
```

The update function dims inactive tabs by changing `text_color`:

```c
int active_tab = g_game_state.setup.active_tab;
struct UINode *tn = find_by_name(root, "rs_title");
if (tn) tn->text_color = (active_tab == 0) ? COLOR_WHITE : COLOR_TEXT_DIM;
```

A red underline (`draw_tab_underline`) renders below the active tab. Position it in `position_nodes()`:

```c
n = find_by_name(root, "rs_tab_underline");
if (n) { n->x = 80; n->y = 31; n->w = 80; n->h = 2; }
```

### 5. Carousel Containers

Each carousel (deck, stake, etc.) gets a visible background container — a `UI_LABEL` with `COLOR_PANEL_BG` fill and rounded corners:

```c
// Carousel container (visible background, focus highlight zone)
{ .parent = "rs_root", .type = UI_LABEL,
  .no_fill = false,
  .color = COLOR_PANEL_BG,
  .corner_r = 4.0f,
  .userdata = 821,       // focus zone id
  .id_str = "rs_deck_area" },
```

This replaces the old invisible `no_fill=true` focus-marker pattern. The container background renders first (ZSTACK order), then the carousel children (arrows, preview, pagination) render on top. Size the container in `position_nodes()` to encompass all carousel elements:

```c
n = find_by_name(root, "rs_deck_area");
if (n) { n->x = 70; n->y = 42; n->w = 330; n->h = 114; }
```

### 6. White Description Badges

Pattern for a label with a white background badge:

```c
// ZSTACK for the white background fill
{ .parent = "root", .type = UI_ZSTACK,
  .no_fill = false,
  .color = 0xFFFFFFFFu,  // White fill
  .min_h = 18, .halign = UI_ALIGN_CENTER,
  .id_str = "rs_item_desc_badge" },

// LABEL for the actual text
{ .parent = "rs_item_desc_badge", .type = UI_LABEL,
  .text_color = 0xFF222222u,  // Dark text on white
  .text_size = 0.9f,
  .min_h = 16, .halign = UI_ALIGN_CENTER,
  .font_id = FONT_ROLE_BODY,
  .post_build = post_build_fn,
  .id_str = "rs_item_desc" },
```

Position both in `position_nodes()`:
```c
n = ui_find_by_name(root, "rs_item_desc_badge");
if (n) { n->x = 120; n->y = Y; n->w = 240; n->h = 18;
    // Sync child position
    for (int gc = 0; gc < n->child_count; gc++) {
        if (n->children[gc]) {
            n->children[gc]->x = n->x;
            n->children[gc]->y = n->y;
            n->children[gc]->w = n->w;
        }
    }
}
```

### 7. Action Buttons

PLAY uses the standard primary-blue constant; the Back button is the shared
pattern-5 helper (see `docs/design/component-library.md` §1):

```c
{ .parent = "rs_root", .type = UI_BUTTON,
  .text = "PLAY",
  .text_color = COLOR_WHITE,
  .color = COLOR_PLAY_BLUE,
  .border = 1,
  .border_color = 0x80FFFFFFu,  // Semi-transparent white border
  .on_activate = handler_fn,
  .id_str = "rs_btn" },
```

Back button — created in the builder (not the def table). The helper returns
an HBOX row; wire activation on the focusable button child:

```c
struct UINode *back = ui_create_subpage_back_button(860);
if (back->child_count > 0)
    back->children[0]->on_activate = on_activate_rs_back;
back->name = "rs_back_btn";
ui_add_child(root, back);
```

Focus indication for both buttons is the standard 1px white focus border
(`ui_draw_focus_pass`) — no per-button background-colour brightening.

### 8. Keyboard / Focus Navigation

Define the navigation order and sync in the update function:

```c
static const int g_nav_order[] = { 0, 1, 2, 3, 4 };  // hl values
#define NAV_ORDER_LEN 5

// Focus sync: map hl → userdata
int focus_hl_to_ud[] = { 821, 831, 850, 860, 841 };
for (int i = 0; i < 5; i++) {
    struct UINode *fn = find_by_userdata(root, focus_hl_to_ud[i]);
    if (fn) fn->focused = (i == hl);
}
```

### 9. Update Function

Called every frame. Updates dynamic text, colors, and focus state:

```c
void ui_update_data(void) {
    int hl = g_game_state.ui_anim.highlighted_item;

    // Tab colors
    tab->text_color = (active_tab == 0) ? COLOR_WHITE : COLOR_TEXT_DIM;

    // Arrow colors based on focus
    uint32_t arrow_col = (hl == 0) ? COLOR_WHITE : COLOR_TEXT_DIM;

    // Dynamic text from post_build / ref_ptr
    name->text = config[current_selection].name;
    desc->text = config[current_selection].desc;

    // Focus highlighting
    focus_hl_to_ud sync...
    button focus colors...
}
```

### 10. Background Hierarchy

```
ui_create_subpage_draw(root):
  1. Draw backdrop (full-screen semi-transparent dark overlay)
  2. Draw content tree (g_run_setup_root)
       └── rs_panel (ZSTACK, scissor clips content)
             └── rs_panel_bg (UI_OBJECT — draws border + fill)
             └── ... content nodes
  3. Draw focus borders
```

The backdrop uses `OVERLAY_BACKDROP_COLOR = 0x88000000` (53% opaque black).

To suppress the baked modal panel texture behind the panel, add the sub-stage to the skip list in `ui_common.c:201`:
```c
if (ss != GAME_SUBSTAGE_MENU_OPTIONS && ss != GAME_SUBSTAGE_MENU_SETTINGS &&
    ss != GAME_SUBSTAGE_MENU_RUN_SETUP) {
    // Skip baked modal panel for screens with their own panel
```

---

## Repeating for Other Subpages

For each new subpage (Settings, Challenges, Collection, High Scores, etc.):

1. **Create** a `src/ui/ui_<name>.c` with ScreenDef + position_nodes + update + draw functions (the shared subpage builders — `ui_create_subpage_panel()`, `ui_create_subpage_title()`, `ui_create_subpage_back_button()` — live in `src/ui/ui_common.c`; there has never been a single `ui_subpage.c`)
2. **Panel**: Add `rs_panel` (ZSTACK, no_fill=true) + `rs_panel_bg` (UI_OBJECT with draw_panel_border pattern)
3. **Colors**: Use the palette in §Color Palette — use `COLOR_NEW_RUN_RED` for tab headers
4. **Tab buttons** (if needed): Use `UI_BUTTON` with `.color = COLOR_NEW_RUN_RED, .border = 1` for header tabs
5. **Carousel containers** (if needed): Use `UI_LABEL` with `.no_fill = false, .color = COLOR_PANEL_BG, .corner_r = 4` as visible focus zones
6. **Skip baked panel**: Add the sub-stage to the skip list in `ui_common.c`
7. **Register**: Add `game_draw_subpage()` dispatch in `screen/menu.c`
8. **Destroy**: Add `ui_destroy_subpage()` in the menu teardown
9. **Focus**: Define `g_nav_order[]` and sync in update function
10. **Buttons**: Use colored buttons with focus highlighting
11. **Badges**: Use ZSTACK + LABEL pattern for white-background text

### Template Structure

```
src/ui/ui_subpage.c:
  ─ ScreenDef subpage_def[]          — declarative node definitions
  ─ draw_panel_border()              — white border + charcoal fill
  ─ draw_tab_underline()             — red line under active tab
  ─ draw_separator_line()            — 1px dim horizontal rule
  ─ position_nodes()                 — fixed absolute positions
  ─ ui_build_subpage()               — build tree once
  ─ ui_update_subpage_data()         — dynamic updates every frame
  ─ ui_subpage_draw()                — main draw entry point
  ─ ui_destroy_subpage()             — tear down tree
```

## See Also

- [[docs/design/component-library|Component Library]]
- [[docs/design/specs/_template|Screen Spec Template]]
- [[docs/architecture/screen-lifecycle|Screen Lifecycle]]
