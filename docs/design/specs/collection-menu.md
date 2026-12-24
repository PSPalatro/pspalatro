---
type: doc
status: done
area: project
tags: [collection,menu]
---

# Screen: Collection Menu

**Current** — Screen: Collection Menu.
**Purpose:** Overview of all discoverable items — jokers, decks, vouchers, consumables, card modifiers.
**Source:** Original Balatro — COLLECTION from main menu
**Build approach:** `ui_create_subpage_panel()` + manual tree

---

## 1. Layout

```
┌──────────────────────────────────────────────────────────┐
│  (dimmed main menu behind)                               │
│                                                          │
│              ┌──────────────────────────────────────┐    │
│              │  COLLECTION                           │    │
│              │  ┌──────────┐  ┌──────────────────┐  │    │
│              │  │ JOKERS   │  │ Enhanced Cards   │  │    │
│              │  │ ►52/150🔴│  │                  │  │    │
│              │  │          │  │ Seals            │  │    │
│              │  │ Decks    │  │                  │  │    │
│              │  │ 5/15     │  │ Editions   4/5🔴│  │    │
│              │  │          │  │                  │  │    │
│              │  │ Vouchers │  │ Booster Packs🔴  │  │    │
│              │  │ 2/32  🔴│  │ 26/32            │  │    │
│              │  │          │  │                  │  │    │
│              │  ├──────────┤  │ Tags       0/24  │  │    │
│              │  │CONSUMABLE│  │                  │  │    │
│              │  │┌────────┐│  │ Blinds    18/30🔴│  │    │
│              │  ││Tarot   ││  │                  │  │    │
│              │  ││19/22🔴 ││  └──────────────────┘  │    │
│              │  ││        ││                         │    │
│              │  ││Planet  ││      [ ← Back ]        │    │
│              │  ││9/12  🔴││                         │    │
│              │  ││        ││                         │    │
│              │  ││Spectral││                         │    │
│              │  ││3/18  🔴││                         │    │
│              │  │└────────┘│                         │    │
│              │  └──────────┘                         │    │
│              └──────────────────────────────────────┘    │
└──────────────────────────────────────────────────────────┘
```

### Coordinates

| Element | X | Y | W | H | Notes |
|---------|---|---|---|---|-------|
| Modal panel | 15 | 10 | 450 | 252 | Nearly full screen |
| Title "COLLECTION" | 15 | 12 | 450 | 18 | Centered |
| Left column panel | 30 | 34 | 195 | 210 | VBOX, white border |
| Right column panel | 235 | 34 | 215 | 210 | VBOX, white border |
| Jokers button | 36 | 38 | 183 | 30 | Focused by default, thick white border |
| Decks button | 36 | 72 | 183 | 26 | — |
| Vouchers button | 36 | 102 | 183 | 26 | — |
| CONSUMABLES box | 36 | 136 | 183 | 100 | Embedded border box |
| Tarot button | 42 | 140 | 170 | 24 | Purple accent |
| Planet button | 42 | 168 | 170 | 24 | Cyan accent |
| Spectral button | 42 | 196 | 170 | 24 | Blue accent |
| Enhanced Cards btn | 241 | 38 | 203 | 26 | — |
| Seals btn | 241 | 68 | 203 | 26 | — |
| Editions btn | 241 | 98 | 203 | 26 | — |
| Booster Packs btn | 241 | 128 | 203 | 26 | — |
| Tags btn | 241 | 158 | 203 | 26 | — |
| Blinds btn | 241 | 188 | 203 | 26 | — |
| Back button | 200 | 248 | 170 | 22 | Orange, centered |

---

## 2. Build

### Root node
- **Type:** `ui_zstack` (backdrop + modal)
- **Properties:** `expand_w=true`, `expand_h=true`

### Backdrop
- `ui_hbox(SCREEN_WIDTH, SCREEN_HEIGHT, 0)`, `layer=OVERLAY_LAYER_BACKDROP`
- See ../../component-library.md section 4 (Standard backdrop)

### Modal
- `ui_create_subpage_panel(450, 252)` → VBOX
- See ../../component-library.md section 2 (Standard modal panel). Size: 450×252.

### Elements

#### 1. Title
- `ui_create_subpage_title("COLLECTION")` — centered
- See ../../component-library.md section 3 (Title label)

#### 2. Split container (HBOX)
- **Type:** `HBOX`, `expand_w=true`, `expand_h=true`, `gap=8`
- Two child VBOX panels: left column, right column

#### 3. Left column panel
- **Type:** `VBOX`, `min_w=195`, `expand_h=true`, `gap=4`
- See ../../component-library.md section 2 (Panels) for base panel styling
- **Overrides:** `COLOR_DARK_GREY_2`, `border=1`, `corner_r=4`, padding `{4, 6, 4, 6}`

**Category buttons** (Jokers, Decks, Vouchers): see ../../component-library.md section 1 (Danger button). Overrides per button below.

| Button | Text | min_h | Notification dot | Action |
|--------|------|-------|-----------------|--------|
| Jokers | "Jokers  52/150" | 28 | 6px red circle right of count if `has_new` | open joker grid |
| Decks | "Decks  5/15" | 22 | No | open deck grid |
| Vouchers | "Vouchers  2/32" | 22 | Yes if new | open voucher grid |

- Jokers button focused by default: thick white border (3px) vs 1px dim when unfocused

#### 4. Consumables sub-container
- **Type:** `VBOX`, `expand_w=true`, `gap=2`
- **Color:** Transparent fill, `border=1` (embedded box), padding `{2, 4, 2, 4}`
- **Header:** "CONSUMABLES", see ../../font-hierarchy.md section 3 (Sub-labels). `text_size=0.55f`, `halign=CENTER`, `COLOR_TEXT_DIM`

**Consumable buttons** (Tarot, Planet, Spectral): see ../../component-library.md section 1 (Standard action button). Overrides: `expand_w=true`, `min_h=20`, accent colors per type.

| Button | Text | Color | Notification dot | Action |
|--------|------|-------|-----------------|--------|
| Tarot | "Tarot  19/22" | `COLOR_CHALLENGE_PURPLE` (#AA44CC) | Yes if new | open tarot grid |
| Planet | "Planet  9/12" | `COLOR_ACCENT_BLUE` (#E0A82B) | Yes if new | open planet grid |
| Spectral | "Spectral  3/18" | `COLOR_STAKE_BLUE` (#4488CC) | Yes if new | open spectral grid |

#### 5. Right column panel
- **Type:** `VBOX`, `min_w=215`, `expand_h=true`, `gap=4`
- See ../../component-library.md section 2 (Panels) for base panel styling
- **Overrides:** `COLOR_DARK_GREY_2`, `border=1`, `corner_r=4`, padding `{4, 6, 4, 6}`

**Category buttons**: see ../../component-library.md section 1 (Danger button). Overrides: `expand_w=true`, `min_h=22`.

| Button | Text | Notification dot | Notes |
|--------|------|-----------------|-------|
| Enhanced Cards | "Enhanced Cards" | No | No fraction (sub-items tracked individually) |
| Seals | "Seals" | No | — |
| Editions | "Editions  4/5" | Yes if new | — |
| Booster Packs | "Booster Packs  26/32" | Yes if new | — |
| Tags | "Tags  0/24" | No | — |
| Blinds | "Blinds  18/30" | Yes if new | — |

#### 6. Back button
- See ../../component-library.md section 1 (Standard action button)
- **Overrides:** `COLOR_BACK_ORANGE`, `min_w=140`, `min_h=22`, `halign=UI_ALIGN_CENTER`
- **Action:** `game_return_to_main_menu()`

### Button structure

Each category button is an HBOX with:
1. `LABEL`: category name, left-aligned, `expand_w=true`. See ../../font-hierarchy.md section 3 (Body text), `font_size=9`.
2. `LABEL`: count fraction `"52/150"`, right-aligned. See ../../font-hierarchy.md section 3 (Sub-labels), `font_size=7`, `COLOR_CREAM_TEXT`.
3. Optional notification dot: 6px red circle (`COLOR_BLIND_RED`, `graphics_draw_solid_quad`) if `has_new` flag.

### Notification dots
- Computed from `g_game_state.discoveries` — check which items have been discovered
- "New" = item discovered since last visit to collection (tracked via `g_game_state.collection_last_viewed` or separate `new_*` flags)
- Displayed as small red filled circle (4-6px) right of the count label

### Focus navigation

| Zone | LEFT | RIGHT | UP | DOWN |
|------|------|-------|----|------|
| Left column | wrap to right col | Right column | Previous btn / wrap | Next btn / wrap |
| Right column | Left column | wrap to left col | Previous btn / wrap | Next btn / wrap |

Focus wraps within each column, then between columns via LEFT/RIGHT.
Back button is below the split, nav_down from last right-column button.

---

## 3. Input

See ../../input-matrix.md section 2 (Collection Menu) for standard button mapping. Screen-specific notes below.

### Cross activation dispatch

| Button | substage target |
|--------|----------------|
| Jokers | `GAME_SUBSTAGE_MENU_COLLECTION_LIST` (category=JOKER_TYPE) |
| Decks | `GAME_SUBSTAGE_MENU_COLLECTION_LIST` (category=DECK_TYPE) |
| Vouchers | `GAME_SUBSTAGE_MENU_COLLECTION_LIST` (category=VOUCHER_TYPE) |
| Tarot | `GAME_SUBSTAGE_MENU_COLLECTION_LIST` (category=TAROT_TYPE) |
| Planet | `GAME_SUBSTAGE_MENU_COLLECTION_LIST` (category=PLANET_TYPE) |
| Spectral | `GAME_SUBSTAGE_MENU_COLLECTION_LIST` (category=SPECTRAL_TYPE) |
| Enhanced Cards | `GAME_SUBSTAGE_MENU_COLLECTION_LIST` (category=ENHANCEMENT_TYPE) |
| Seals | `GAME_SUBSTAGE_MENU_COLLECTION_LIST` (category=SEAL_TYPE) |
| Editions | `GAME_SUBSTAGE_MENU_COLLECTION_LIST` (category=EDITION_TYPE) |
| Booster Packs | `GAME_SUBSTAGE_MENU_COLLECTION_LIST` (category=BOOSTER_TYPE) |
| Tags | `GAME_SUBSTAGE_MENU_COLLECTION_LIST` (category=TAG_TYPE) |
| Blinds | `GAME_SUBSTAGE_MENU_COLLECTION_LIST` (category=BLIND_TYPE) |

---

## 4. Visual styling

| Property | Value |
|----------|-------|
| **Background** | Dimmed main menu (OVERLAY_BACKDROP_COLOR) |
| **Modal** | Dark charcoal, corner_r=6, shadow_offset=4, 1px white border |
| **CRT overlay** | Yes (behind modal) |
| **Vignette** | Yes |

### Colors

| Role | Constant | Hex |
|------|----------|-----|
| Modal bg | `COLOR_DARK_GREY` | `0xFF666666` |
| Left column bg | `COLOR_DARK_GREY_2` | `0xFF444444` |
| Right column bg | `COLOR_DARK_GREY_2` | `0xFF444444` |
| Category button | `COLOR_BUTTON_DANGER` | `0xFFCC5555` |
| Tarot accent | `COLOR_CHALLENGE_PURPLE` | `0xFFAA44CC` |
| Planet accent | `COLOR_ACCENT_BLUE` | `0xFFE0A82B` |
| Spectral accent | `COLOR_STAKE_BLUE` | `0xFF4488CC` |
| Count text | `COLOR_CREAM_TEXT` | `0xFFEEDDCC` |
| Notification dot | `COLOR_BLIND_RED` | `0xFFCC4444` |
| Active focus border | `COLOR_WHITE` | `0xFFFFFFFF` |
| Back button | `COLOR_BACK_ORANGE` | `0xFF4488FF` |

---

## 5. Transitions

- **See:** animation-timing.md section 1 — only a **stage change** slides a pane (#1676); a same-stage `sub_stage` switch does not
- **See:** animation-timing.md section 2 — the overlay itself has no entrance animation: show/hide is instant by design

| From | To | Animation |
|------|----|-----------|
| Main menu (COLLECTION) | Collection menu | Cut — `menu_on_collection()` shows the overlay with `ui_show_overlay(OVERLAY_COLLECTION)` (`src/ui/ui_menu.c:157`) and writes the `sub_stage` directly (`src/ui/ui_menu.c:155`), so `game_go_to_stage()` is not involved (animation-timing.md section 2) |
| Collection (Back) | Main menu | Cut — `game_return_to_main_menu()` writes the `sub_stage` (`src/game_state.c:522`) and hides the overlay with `ui_hide_overlay()`, which is immediate (`src/game_state.c:528`) (animation-timing.md section 2) |
| Collection (any item) | Grid view | Cut — a same-stage `sub_stage` write (`GAME_SUBSTAGE_MENU_COLLECTION_LIST`): the category view's CROSS at `src/input/input_menu.c:371`, the detail view's CIRCLE/CROSS at `src/input/input_menu.c:336`; `game_go_to_stage()` is never called, so neither the pane slide nor the #844 mask applies (animation-timing.md section 1) |

---

## 6. State variables

| Variable | Type | Purpose |
|----------|------|---------|
| `g_game_state.discoveries` | `struct DiscoveriesState` | Discovered item flags |
| `g_game_state.ui_anim.highlighted_item` | int | Focused button index within collection |
| `g_game_state.collection_category` | int | Active category for grid view |
| `g_profiles[].discoveries_joker` | uint8_t[] | Per-joker discovery state |
| `g_profiles[].discoveries_tarot` | uint8_t[] | Per-tarot discovery state |
| `g_profiles[].discoveries_planet` | uint8_t[] | Per-planet discovery state |
| `g_profiles[].discoveries_spectral` | uint8_t[] | Per-spectral discovery state |

### Count derivation

| Category | Collected | Total |
|----------|-----------|-------|
| Jokers | sum of `discoveries.discovered_jokers[]` | `JOKER_TYPE_COUNT` (150) |
| Decks | (known deck count from profile) | `BACK_DECK_COUNT` (15) |
| Vouchers | sum of voucher discoveries | `VOUCHER_TYPE_COUNT` (32) |
| Tarot | sum of `discoveries.discovered_tarots[]` | `TAROT_TYPE_COUNT` (22) |
| Planet | sum of `discoveries.discovered_planets[]` | `PLANET_TYPE_COUNT` (12) |
| Spectral | sum of `discoveries.discovered_spectrals[]` | `SPECTRAL_TYPE_COUNT` (18) |
| Enhanced Cards | — | — |
| Seals | — | — |
| Editions | (known edition count) | 5 |
| Booster Packs | sum of `discovered_boosters` reference art variants | 32 |
| Tags | sum of `discovered_tags` | 24 |
| Blinds | sum of `discovered_blinds` | 30 |

### Cell order and unknown/locked art (#2976)

Collection cells are indexed by the reference `P_CENTER_POOLS` order fields
(`game.lua:831-844`), not by C enum order. `game_collection_item_id()` in
`src/game_util.c` is the single mapping used by art, popup text, discovery
checks and the input detail guard:

| Category | Reference order |
|----------|-----------------|
| Jokers / Tarots / Spectrals / Enhancements / Seals / Tags | enum order matches reference |
| Planets | Mercury, Venus, Earth, Mars, Jupiter, Saturn, Uranus, Neptune, Pluto, Planet X, Ceres, Eris |
| Vouchers | interleaved base/Plus pairs: Overstock, Overstock Plus, Clearance Sale, Liquidation, … |
| Decks | unlocked first (`order - (unlocked and 100 or 0)`), then locked |
| Editions | Base, Foil, Holographic, Polychrome, Negative (5 cells) |
| Booster Packs | Arcana, Celestial, Standard, Buffoon, Spectral; 32 distinct reference art variants |
| Blinds | Small, Big, then 28 bosses by `order` (Hook, Ox, House, Wall, …) |

Undiscovered and locked cells use the reference placeholder art (`card.lua:168-182,4432-4439`):

| Set | Placeholder |
|-----|-------------|
| Locked Joker | `j_locked` `{8,9}` (no shared `?`) |
| Undiscovered unlocked Joker / Edition | `j_undiscovered` `{9,9}` + shared joker `?` |
| Locked Voucher | `v_locked` `{8,3}` (no shared `?`) |
| Undiscovered unlocked Voucher | `v_undiscovered` `{8,2}` + shared tarot `?` |
| Tarot / Planet / Spectral | `t_undiscovered` `{6,2}` / `p_undiscovered` `{7,2}` / `s_undiscovered` `{5,2}` + shared tarot `?` |
| Booster | `booster_undiscovered` `{0,5}` (no shared `?`) |
| Tag | `tag_undiscovered` `{3,4}` (no shared `?`) |
| Blind | `b_undiscovered` `{0,30}` (no shared `?`) |
| Deck (locked) | locked card back centers `(4,0)` |

Enhancements and seals are not discovery-gated in the reference collection and
always show their own art. Booster discovery packs one bit per reference art
variant into the existing `discovered_boosters[15]` profile bytes; opening a
pack marks its exact `image` variant and the category counts 32 possible bits.

---

## 7. Agent notes

### Files to create/modify
- `src/ui/ui_builders.c` — collection menu tree build and update (`ui_build_collection()` / `ui_update_collection()`; there is no separate collection screen file)
- `src/screen/menu.c` — route COLLECTION from main menu to `GAME_SUBSTAGE_MENU_COLLECTION`

### Helpers to use
- `ui_create_subpage_panel(450, 252)` for modal
- `ui_create_subpage_title("COLLECTION")` for header
- `ui_create_subpage_label()` for category names and count text
- `ui_create_subpage_back_button()` for Back
- `ui_button_standard()` for each category button
- `graphics_draw_solid_quad()` for notification dots

### Edge cases
See ../../edge-states.md section 7 (Collection) for page boundary, empty/full states.

Additional screen-specific edge cases:
- Consumables sub-container: LEFT/RIGHT nav from "Vouchers" goes into Tarot, not to right column
- Notification dot logic: compare `g_game_state.discoveries` with profile's `last_viewed` timestamp per category
  - ponytail: simple flag per category — `new_in_collection` bitset
- Jokers button has extra height (28 vs 22) because it's focused by default and has a thicker border + highlight
- Each CROSS action sets `g_game_state.collection_category` before transitioning substage so the grid view knows which items to display
- Count labels update every frame via `ui_update_collection_data()` to reflect real-time discovery state

## See Also
- [[docs/design/component-library|Component Library]]
- [[docs/architecture/screen-lifecycle|Screen Lifecycle]]
- [[docs/design/specs/_template|Spec Template]]
