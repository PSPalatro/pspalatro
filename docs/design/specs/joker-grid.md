---
type: doc
status: done
area: project
tags: [joker,grid]
---

# Screen: Collection — Joker Grid View

**Current** — Screen: Collection — Joker Grid View.
**Purpose:** Browse discovered/undiscovered jokers in a paginated grid. View details on CROSS.
**Source:** `screen_state.current_menu = "Collection › Jokers"`
**Build approach:** `ScreenDef` + grid (ui_grid or nested VBOX/HBOX)

---

## 1. Layout

```
┌──────────────────────────────────────────────────┐
│  COLLECTION › JOKERS               Page 3/10     │
│                                                   │
│  ┌────┐ ┌────┐ ┌────┐ ┌────┐ ┌────┐             │
│  │    │ │    │ │    │ │    │ │    │             │
│  │ ♠  │ │ ❓  │ │ ❓  │ │ ❓  │ │ ❓  │             │
│  │Gros│ │Lock│ │Lock│ │Lock│ │Lock│             │
│  │Mich│ │    │ │    │ │    │ │    │             │
│  └────┘ └────┘ └────┘ └────┘ └────┘             │
│  ┌────┐ ┌────┐ ┌────┐ ┌────┐ ┌────┐             │
│  │    │ │    │ │    │ │    │ │    │             │
│  │ ♠  │ │ ♠  │ │ ♠  │ │ ♠  │ │ ♠  │             │
│  │Abst│ │Miss│ │Gros│ │Red │ │Blue│             │
│  │Jokr│ │prnt│ │Mich│ │Jok │ │Jok │             │
│  └────┘ └────┘ └────┘ └────┘ └────┘             │
│  ┌────┐ ┌────┐ ┌────┐ ┌────┐ ┌────┐             │
│  │    │ │    │ │    │ │    │ │    │             │
│  │ ♠  │ │ ♠  │ │ ❓  │ │ ❓  │ │ ❓  │             │
│  │Grad│ │Busi│ │Lock│ │Lock│ │Lock│             │
│  │Jokr│ │Card│ │    │ │    │ │    │             │
│  └────┘ └────┘ └────┘ └────┘ └────┘             │
│                                                   │
│               ◀  Page 3/10  ▶                     │
│                                                   │
│                      [ ← Back ]                   │
└──────────────────────────────────────────────────┘
```

### Coordinates

| Element | X | Y | W | H | Notes |
|---------|---|---|---|---|-------|
| Title "COLLECTION › JOKERS" | 10 | 6 | auto | 14 | Left-aligned, white |
| Page indicator | right | 6 | auto | 14 | "Page 3/10", right-aligned |
| Grid area | 10 | 24 | 460 | 210 | 3 rows × 5 cols |
| Grid cells (×15) | — | — | 80 | 100 | Per cell, gap ~8px |
| Pagination bar | center | 238 | auto | 14 | "◀ Page 3/10 ▶", gold |
| Back button | 10 | 252 | 80 | 18 | Orange, bottom-left |

#### Grid cell layout (each cell)

| Element | Rel X | Rel Y | W | H | Notes |
|---------|-------|-------|---|---|-------|
| Card art / locked back | 8 | 4 | 64 | 72 | Card-sized area |
| Joker sprite (unlocked) | center | center | 34 | 46 | `game_item_tile(JOKER)` |
| Card back (locked) | center | center | 34 | 46 | `TEX_8BIT_DECK_LOW` + grey tint |
| Question marks (locked) | center | 16 | auto | 10 | "??", grey text |
| Name label | center | 78 | auto | 10 | e.g. "Gros Michel", font_size=7 |
| Notification dot | 64 | 4 | 6 | 6 | Red circle, top-right of cell |

### Grid layout math

```
cell_w = 80, cell_h = 100
gap_x = 8,   gap_y = 8
start_x = (SCREEN_WIDTH - (5*cell_w + 4*gap_x)) / 2  # ~10
start_y = 24

for row in 0..2:
    for col in 0..4:
        x = start_x + col * (cell_w + gap_x)
        y = start_y + row * (cell_h + gap_y)
```

---

## 2. Build

### Root node
- **Type:** `ui_zstack` (background → grid overlay)
- **Properties:** `expand_w=true, expand_h=true`

### Elements (ordered by z-index)

#### 1. Background
- **Type:** Direct draw
- **Style:** Dark semi-transparent overlay (`COLOR_COLL_BACKDROP`, `0x88080410`)
- **CRT:** Active
- **Vignette:** Active

#### 2. Title bar
- **Type:** `HBOX` (left title + right page indicator)
- **Position:** `{x=10, y=6, w=460, h=14}`

##### "COLLECTION › JOKERS" label
- See ../../component-library.md section 3 (Section header). `text_size=0.7f`, `COLOR_WHITE`.

##### Page indicator
- See ../../font-hierarchy.md section 3 (Sub-labels). `font_size=7`, `COLOR_TEXT_DIM`, `text_size=0.6f`, `halign=UI_ALIGN_END`.

#### 3. Grid (3 rows × 5 columns)
- **Type:** `VBOX` (rows) → `HBOX` (columns)
- **Position:** Centered, start at `{x=10, y=24}`
- **Gap:** row gap=8, col gap=8

##### Cell (repeated 15 times)
- **Type:** `VBOX`
- **Size:** `80 × 100`
- **Position:** Computed from row/col

###### Card art area
- **Type:** `IMAGE` (or composite)
- **Unlocked:** `game_item_tile(ITEM_TYPE_JOKER, joker_type, ...)` for sprite
  - Texture: `TEX_JOKERS` atlas
  - UV: from `g_joker_types[type].u/v`
  - Display: `34 × 46`, centered in 64×72 area
- **Locked:** `TEX_8BIT_DECK_LOW` card back + grey tint (`0xAA444444`)
  - Question marks: `LABEL`, `"??"`, `COLOR_TEXT_DIM`, centered

###### Name label
- See ../../font-hierarchy.md section 3 (Sub-labels). `font_size=7`, `text_size=0.55f`.
- **Color:** `COLOR_CREAM_TEXT` (unlocked) / `COLOR_TEXT_DIM` (locked)
- **Text:** Joker name (or empty for locked)

###### Notification dot
- **Type:** Solid quad
- **Position:** Top-right of cell (cell_x+64, cell_y+4)
- **Size:** `6 × 6`, `COLOR_BLIND_RED` (`0xFFFF4444`)

###### Focus state
- **Type:** Border drawn on cell when focused
- **Width:** `2px` (idle) / `3px` (focused)
- **Color:** `COLOR_WHITE` (focused) / `0x44000000` (unfocused)

#### 4. Pagination bar
- **Type:** `HBOX`, `halign=center`, `y=238`, `gap=8`

| Element | Type | Text | Color | Notes |
|---------|------|------|-------|-------|
| Previous arrow | BUTTON/LABEL | "◀" | `COLOR_GOLD` | LB trigger |
| Page label | LABEL | "Page 3/10" | `COLOR_TEXT_DIM` | Dynamic |
| Next arrow | BUTTON/LABEL | "▶" | `COLOR_GOLD` | RB trigger |

Pagination arrows: see ../../component-library.md section 1 (Standard action button). Overrides: no border/minimal style, `COLOR_GOLD` when enabled, `COLOR_TEXT_DIM` when disabled.

#### 5. Back button
- See ../../component-library.md section 1 (Standard action button)
- **Overrides:** `COLOR_OPTIONS_ORANGE` (`0xFF007DD9`), size `80 × 18`, position `{x=10, y=252}`
- **Text:** `"← Back"`, see ../../font-hierarchy.md section 3 (Body text), `font_size=9`.
- **Focus:** CIRCLE/B to navigate back

---

## 3. Input

Standard navigation: see ../../input-matrix.md section 2 (Joker Grid) for per-screen mapping. Override notes in section 4.

### Navigation grid

```
Row 0: col 0 → 1 → 2 → 3 → 4
Row 1: col 0 → 1 → 2 → 3 → 4
Row 2: col 0 → 1 → 2 → 3 → 4

LEFT:  col-1 (wrap to prev row at col 0)
RIGHT: col+1 (wrap to next row at col 4)
UP:    row-1 (same col)
DOWN:  row+1 (same col)
```

### Cell states

| State | Border | Content | Name |
|-------|--------|---------|------|
| Unlocked | Thin white | Full joker card art | Card name shown |
| Unlocked + notif | Thin white + red dot | Full joker card art | Card name shown |
| Locked | Thin grey | Dark blue card back + "??" | Hidden (empty) |
| Focused | Thick white (3px) | Raised slightly (scale=1.05) | Brighter text |

---

## 4. Visual styling

| Property | Value |
|----------|-------|
| **Background** | `COLOR_COLL_BACKDROP` (`0x88080410`) |
| **Panel/overlay** | Modal-style overlay over game background |
| **CRT overlay** | Yes |
| **Vignette** | Yes |

### Colors

| Role | Constant | Hex |
|------|----------|-----|
| Background | `COLOR_COLL_BACKDROP` | `0x88080410` |
| Cell bg (unlocked) | `COLOR_DISCOVERED_BG` | `0xFF334455` |
| Cell bg (locked) | `COLOR_UNDISCOVERED_BG` | `0xFF222222` |
| Cell border (focused) | `COLOR_WHITE` | `0xFFFFFFFF` |
| Cell border (idle) | — | `0x44000000` |
| Notification dot | — | `0xFFFF4444` |
| Page arrows | `COLOR_GOLD` | `0xFF20A5DA` |
| Back button | `COLOR_OPTIONS_ORANGE` | `0xFF007DD9` |
| Title text | `COLOR_WHITE` | `0xFFFFFFFF` |

---

## 5. Transitions

- **See:** animation-timing.md section 1 — only a **stage change** slides a pane (#1676); a same-stage `sub_stage` switch does not
- **See:** animation-timing.md section 2 — overlay show/hide is instant by design (the spring fade was removed)

| From | To | Animation |
|------|----|-----------|
| Collection menu | Joker grid | Cut — a same-stage `sub_stage` write (`GAME_SUBSTAGE_MENU_COLLECTION_LIST`, `src/input/input_menu.c:371`); the overlay content is rebuilt in place, with no fade (animation-timing.md sections 1-2) |
| Joker grid | Detail view (CROSS) | Cut — a same-stage `sub_stage` write (`GAME_SUBSTAGE_MENU_COLLECTION_DETAIL`, `src/input/input_menu.c:318`); `ui_coll_build_detail()` builds a centred modal in place (`src/ui/ui_builders.c:1062`), so there is no slide-up panel (animation-timing.md section 1) |
| Joker grid | Collection menu (CIRCLE) | Cut — a same-stage `sub_stage` write (`GAME_SUBSTAGE_MENU_COLLECTION`, `src/input/input_menu.c:321`); the overlay is neither hidden nor re-shown, so there is no fade either way (animation-timing.md section 2) |
| Page N → N±1 (LB/RB) | — | Instant swap (no animation) |

---

## 6. State variables

| Variable | Type | Purpose |
|----------|------|---------|
| `g_game_state.collection.joker_page` | int | Current page (0-indexed, 0-9) |
| `g_game_state.ui_anim.highlighted_item` | int | Currently focused cell (0-14) |
| `g_game_state.input_state.input_focused_zone` | enum | `INPUT_FOCUSED_ZONE_COLLECTION` |
| `g_game_state.collection.jokers_unlocked[150]` | bool | Per-joker unlock state |
| `g_game_state.collection.jokers_new[150]` | bool | Per-joker new notification flag |

### Page calculation

```
page_count = ceil(150 / 15) = 10
page = min(max(g_game_state.collection.joker_page, 0), 9)
first_joker = page * 15
```

---

## 7. Agent notes

### Files to modify
- `src/ui/ui_builders.c` — collection grid tree build, update, draw (`ui_build_collection()` / `ui_update_collection()`)
- `src/ui.h` — the `UI_GRID` node type (fixed-column layout), laid out in `src/ui/ui.c`
- `src/input/input_menu.c` — grid navigation, pagination
- `src/draw_ui.c` — collection backdrop background

### Existing helpers
- `game_item_tile(ITEM_TYPE_JOKER, joker_type, &tex, &u, &v, &tw)` — joker card art lookup
- `g_joker_types[i].name` — joker display name
- `g_tex_handles[TEX_8BIT_DECK_LOW]` — card back for locked slots
- `g_tex_handles[TEX_JOKERS]` — joker sprite atlas

### Edge cases
See ../../edge-states.md section 7 (Collection) for page boundary states.

Additional screen-specific edge cases:
- Page 1/10: LB disabled (no previous page). Page 10/10: RB disabled (no next page). Pagination arrows use `COLOR_GOLD` when enabled, `COLOR_TEXT_DIM` when disabled.
- Empty page (all locked): show locked card backs for all 15 slots
- Joker 0-indexed: `g_joker_types` is 0-indexed, `first_joker = page * 15`
- Notification dot: only show on unlocked jokers where `jokers_new[i] == true`
- Focus at cell (0,0) on page load/reset
- Back button always returns to Collection menu regardless of page
- Locked jokers: use `TEX_8BIT_DECK_LOW` with grey tint (`0xAA444444`) and "??" overlay
## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
