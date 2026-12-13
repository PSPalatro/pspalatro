---
type: doc
status: done
area: graphics
tags: [style, graphics]
---

# PSP-latro — Visual Style Guide

**Current** — Colours, typography, spacing — how the game is meant to look.
> **Purpose:** Single source of truth for game visuals. Agents should orient() to this file before modifying any UI code.
> **Canonical sources:** `src/types.h`, `src/draw_api.h`, `src/ui.h`, `src/ui/sidebar.h`, `src/colors.h`

---

## 1. Screen & Canvas

### Display
- **Resolution:** `480 × 272` (PSP native) — defined as `SCREEN_WIDTH` / `SCREEN_HEIGHT` in `src/types.h:71-72`
- **Aspect ratio:** ~16:9 (actually 30:17)
- **Orientation:** Landscape (always)

### Layout regions

```
┌──────────┬────────────────────────────────────┐
│          │                                    │
│ SIDEBAR  │         CANVAS (play area)         │
│ 100px    │          376 × 272                 │
│          │                                    │
│ x=4      │         x=104                      │
├──────────┴────────────────────────────────────┤
│                ACTION BAR                     │
│              (in-game only)                   │
└───────────────────────────────────────────────┘
```

- **Sidebar:** `SIDEBAR_W=100`, `SIDEBAR_X=4`, `SIDEBAR_Y=0`, `SIDEBAR_H=272` — `src/draw_api.h`
- **Canvas:** `CANVAS_W=376`, `CANVAS_X=104` (both derived from the panel: `SIDEBAR_X + SIDEBAR_W`) — `src/draw_api.h`
- **Action bar:** Bottom portion of canvas, variable height (~40px)

---

## 2. Color System

### Source of truth
Colors live in:
- **`src/colors.h`** — Canonical palette (`COLOR_TEXT_PRIMARY`, `COLOR_BG`, `COLOR_BUTTON_PRIMARY`, etc.) and UI-specific colors
- **`src/types.h`** — Base colors (`COLOR_WHITE`, `COLOR_BLACK`, `COLOR_RED`, etc.) and Balatro G.C. palette (`COLOR_GAME_MULT`, `COLOR_GAME_CHIPS`, etc.)
- **`src/ui.h`** — Overlay layers (`OVERLAY_LAYER_BACKDROP`, `OVERLAY_BACKDROP_COLOR`)
- **`tools/generate_ui_assets.py`** — the *second* colour source: the procedurally generated panel
  chrome (`assets/generated/ui/**`, shipped as `carray`s — sidebar bg, pills, tiles, buttons, shop
  panels). Its palette is the port's own dark-teal theme and is deliberately **not** the reference's
  saturated colours, so a screen drawing one of those panels takes its colour from the PNG rather
  than from a `COLOR_*` constant. Recorded and decided in `docs/design/specs/sidebar.md` §4 (#1717).

**No raw hex values should appear in screen or UI code** — always use named constants.

### Canonical Palette (from `src/colors.h`)

| Constant | Hex (ABGR) | Usage |
|----------|------------|-------|
| `COLOR_TEXT_PRIMARY` | `0xFFEEEEFF` | Warm white — main body text |
| `COLOR_TEXT_DIM` | `0xFF888888` | Grey — disabled/secondary text |
| `COLOR_TEXT_MONEY` | `0xFF58B9F3` | Gold — money values (alias for `COLOR_GAME_MONEY`) |
| `COLOR_BUTTON_PRIMARY` | `0xFF55AADDu` | Gold — confirm/primary action (Balatro gold) |
| `COLOR_BUTTON_DANGER` | `0xFFCC5555u` | Red — destructive/quit/discard |
| `COLOR_BUTTON_DISABLED` | `0xFF555566u` | Greyed-out button |
| `COLOR_BUTTON_HIGHLIGHT` | `0xFFEE6644` | Blue (#4466EE) — focused/highlighted button |
| `COLOR_BG` | `0xFF1A2426u` | Dark bg (felt substitute, pause modal) |
| `COLOR_BACKDROP` | `0x88000000` | Semi-transparent black overlay |
| `COLOR_MODAL_BG` | `0xFF666666` | Modal panel background (alias for `COLOR_DARK_GREY`) |
| `COLOR_BORDER` | `0x44FFFFFFu` | Subtle white border (27% alpha) |
| `COLOR_CHIPS` | `0xFFFF9D00` | Blue — chips value (alias for `COLOR_GAME_CHIPS`) |
| `COLOR_MULT` | `0xFF555FFE` | Red — mult value (alias for `COLOR_GAME_MULT`) |
| `COLOR_XMULT` | `0xFF555FFE` | Red — xMult indicator (alias for `COLOR_GAME_XMULT`) |

### Common UI Colors (from `src/colors.h`)

| Constant | Hex (ABGR) | Usage |
|----------|------------|-------|
| `COLOR_PANEL_BG` | `0xFF333333` | Generic panel/row background |
| `COLOR_ROW_BG` | `0xFF333333` | List row background (alias) |
| `COLOR_SEPARATOR` | `0xFF444444` | Separator line color |
| `COLOR_BUTTON_BG` | `0xFF555555` | Default button background |
| `COLOR_BUTTON_SORT` | `0xFF4A6A8Au` | Sort button background |
| `COLOR_TITLE_TEXT` | `0xFFDDDDDD` | Screen title text |
| `COLOR_BODY_TEXT` | `0xFFAAAAAA` | Body/secondary text |
| `COLOR_SUBTLE_TEXT` | `0xFF888888` | Subtle/fine-print text |
| `COLOR_OVERLAY_PANEL` | `0xCC111111` | Semi-transparent overlay bg |
| `COLOR_OVERLAY_PANEL2` | `0xCC222233` | Semi-transparent overlay panel |
| `COLOR_TEXT_SHADOW` | `0x80000000` | Text shadow (50% black) |
| `COLOR_TEXT_SHADOW2` | `0xAA000000` | Text shadow (67% black) |
| `COLOR_WHITE_HINT` | `0x44FFFFFF` | Placeholder/border hint (27% white) |
| `COLOR_CREAM_TEXT` | `0xFFEEDDCC` | Cream/warm text (deck labels) |
| `COLOR_CREAM_BRIGHT` | `0xFFEEEEFF` | Bright cream text |
| `COLOR_CREAM_DIM` | `0xFFCCCCEE` | Dim cream text |
| `COLOR_MUTED_WHITE` | `0xAAFFFFFF` | Muted white text (67% alpha) |
| `COLOR_MUTED_GREY` | `0x80808080` | Muted grey (50% alpha) |
| `COLOR_DIM_EMPTY` | `0x15000000` | Dim empty slot |
| `COLOR_SOLD_OVERLAY` | `0x40222222` | Sold item overlay |
| `COLOR_DIM_HINT` | `0x44000000` | Dim stub (27% black) |

### Base Colors (from `src/types.h`)

| Constant | Hex (ABGR) | Usage |
|----------|------------|-------|
| `COLOR_WHITE` | `0xFFFFFFFF` | White text, borders, focus indicators |
| `COLOR_BLACK` | `0xFF000000` | Black, shadows |
| `COLOR_RED` | `0xFF0000FF` | Pure red |
| `COLOR_GREEN` | `0xFF00FF00` | Pure green |
| `COLOR_BLUE` | `0xFFFF0000` | Pure blue |
| `COLOR_LIGHT_GREY` | `0xFF888888` | Disabled text, secondary elements |
| `COLOR_LIGHT_GREY_2` | `0xFFC0C0C0` | Light panel backgrounds |
| `COLOR_DARK_GREY` | `0xFF666666` | **Primary panel background** |
| `COLOR_DARK_GREY_2` | `0xFF444444` | Darker panels, headers |

### Balatro G.C. Palette (from `src/types.h`)

| Constant | ABGR | G.C. Key | Usage |
|----------|------|----------|-------|
| `COLOR_GAME_MULT` | `0xFF555FFE` | `G.C.MULT` | Mult value, Hearts/Spades suits |
| `COLOR_GAME_CHIPS` | `0xFFFF9D00` | `G.C.CHIPS` | Chips value, brand blue |
| `COLOR_GAME_MONEY` | `0xFF58B9F3` | `G.C.MONEY` | Dollar amounts |
| `COLOR_GAME_GOLD` | `0xFF58C0EA` | `G.C.GOLD` | Gold/rare indicators |
| `COLOR_GAME_GREEN` | `0xFF92C24B` | `G.C.GREEN` | Success/confirm |
| `COLOR_GAME_PURPLE` | `0xFFA56788` | `G.C.PURPLE` | Spectral cards |

### Text colors (game-specific, from `src/types.h`)

| Constant | Alias | Usage |
|----------|-------|-------|
| `COLOR_TEXT_RED` | `COLOR_GAME_MULT` | Red text (chips, suit symbols) |
| `COLOR_TEXT_BLUE` | `COLOR_GAME_CHIPS` | Blue text (mult, blue seals) |
| `COLOR_TEXT_GREEN` | `COLOR_GAME_GREEN` | Green text (dollars, planet cards) |
| `COLOR_TEXT_ORANGE` | `COLOR_GAME_ORANGE` | Orange text (tarot cards) |
| `COLOR_TEXT_PURPLE` | `COLOR_GAME_PURPLE` | Purple text (spectral cards) |
| `COLOR_TEXT_YELLOW` | `COLOR_GAME_GOLD` | Yellow text (legendary, gold stickers) |

### Button colors

| Constant | Hex (ABGR) | Usage |
|----------|------------|-------|
| `COLOR_BUTTON_PRIMARY` | `0xFF55AADDu` | Confirm/primary action |
| `COLOR_BUTTON_DANGER` | `0xFFCC5555u` | Danger/discard actions |
| `COLOR_BUTTON_BG` | `0xFF555555` | Default button background |
| `COLOR_BUTTON_DISABLED` | `0xFF555566u` | Disabled button |

### Overlay layers

| Constant | Value | Usage |
|----------|-------|-------|
| `OVERLAY_LAYER_BACKDROP` | 10 | Full-screen dark backdrop |
| `OVERLAY_LAYER_MODAL` | 11 | Modal panel body |
| `OVERLAY_LAYER_CONTENT` | 12 | Interactive elements inside modal |

| Constant | Hex | Usage |
|----------|-----|-------|
| `OVERLAY_BACKDROP_COLOR` | `0x88000000` | Semi-transparent dark (~53% opacity) |

### Color assignment guide

| Element | Color |
|---------|-------|
| Background (default) | `COLOR_BG` or `COLOR_BACKGROUND` |
| Background (boss blind) | `COLOR_FELT_BOSS` — darker/redder variant |
| Panels | `COLOR_DARK_GREY` with `border=1`, `shadow_offset=4`, `corner_r=6` |
| Buttons (normal) | `COLOR_BUTTON_BG` with white text |
| Buttons (focused) | `COLOR_WHITE` border |
| Buttons (danger) | `COLOR_BUTTON_DANGER` |
| Buttons (confirm) | `COLOR_BUTTON_PRIMARY` |
| Text (body) | `COLOR_TEXT_PRIMARY` or `COLOR_WHITE` |
| Text (disabled) | `COLOR_TEXT_DIM` |
| Text (chips) | `COLOR_CHIPS` (blue) |
| Text (mult) | `COLOR_MULT` (red) |
| Text (dollars) | `COLOR_TEXT_MONEY` (gold) |
| Focus border | `COLOR_WHITE`, `corner_r=6`, line width 2 |
| Overlay backdrop | `COLOR_BACKDROP` (`0x88000000`) |

---

## 3. Card Visual Standards

### Card dimensions

| Context | Width | Height | Source |
|---------|-------|--------|--------|
| Physical card (game) | `CARD_WIDTH` = 34 | `CARD_HEIGHT` = 46 | `draw_api.h:11-12` |
| Texture (sprite sheet) | `TEXTURE_CARD_WIDTH` = 69 | `TEXTURE_CARD_HEIGHT` = 93 | `draw_api.h:18-19` |
| Booster pack | `BOOSTER_WIDTH` = 34 | `BOOSTER_HEIGHT` = 48 | `draw_api.h:14-15` |

### Card face layout

```
┌──────────────────────┐
│  rank       suit     │  ← rank (top-left), suit (top-right)
│                      │
│       suit symbol    │  ← center suit symbol (large)
│                      │
│  suit       rank     │  ← suit (bottom-left), rank (bottom-right, inverted)
└──────────────────────┘
```

- **Rank display:** `g_short_rank_name[]` — 2-3 character string (e.g., "A", "10", "K")
- **Suit symbol:** Rendered from card texture atlas, color-coded by suit
  - Hearts/Spades → Red (`COLOR_TEXT_RED`)
  - Diamonds/Clubs → Blue (`COLOR_TEXT_BLUE`)

### Enhancement visual overlays

| Enhancement | Visual treatment |
|-------------|------------------|
| Bonus (+30 chips) | Green glint/shine on card face |
| Mult (+4 mult) | Red glint/shine on card face |
| Wild | Rainbow shimmer (cycling colors) |
| Glass | Semi-transparent overlay, blue tint |
| Steel | Silver/metallic overlay |
| Stone | Grey stone texture overlay |
| Gold | Gold shimmer overlay |
| Lucky | Green four-leaf clover icon |
| Stone Card | No rank/suit — only stone texture |

### Edition visual overlays

| Edition | Visual treatment |
|---------|------------------|
| Foil | Metallic horizontal streak overlay |
| Holographic | Rainbow diagonal streak overlay |
| Polychrome | Rainbow shimmer overlay |

### Suit color mapping

| Suit | Text color | Visual color |
|------|-----------|--------------|
| Hearts | `COLOR_TEXT_RED` | Red |
| Diamonds | `COLOR_TEXT_BLUE` | Blue |
| Clubs | `COLOR_TEXT_BLUE` | Blue |
| Spades | `COLOR_TEXT_RED` | Red |

### Hand positions

| State | Layout | Source |
|-------|--------|--------|
| Hand (held) | Curved arc via `HAND_SPLINE_*` constants | `draw_api.h:40-43` |
| Played (scored row) | Straight row, center canvas | `game.c:194` |
| Discarded | Off-screen animation path | |
| Shop items | Straight grid, item positions | `game_shop.c` |

---

## 4. Joker Visual Standards

### Joker card layout

```
┌──────────────────────┐
│                      │
│    [joker art]       │  ← placeholder or texture
│                      │
│    [rarity badge]    │  ← optional — common/uncommon/rare/legendary
│                      │
│  [debuff overlay]    │  ← optional — red tint / X overlay
│                      │
│   $ (price tag)      │  ← in shop only
└──────────────────────┘
```

### Rarity visual indicators

| Rarity | Badge color | Text color | Visual treatment |
|--------|-------------|------------|------------------|
| Common | No badge | `COLOR_WHITE` | Standard border |
| Uncommon | `COLOR_LIGHT_BLUE` | `COLOR_WHITE` | Blue-tinted border |
| Rare | `COLOR_YELLOW` | `COLOR_TEXT_YELLOW` | Gold border/glow |
| Legendary | `COLOR_TEXT_PURPLE` | `COLOR_TEXT_PURPLE` | Purple border/glow |

### Debuff state

- **Visual:** Red tint overlay (`0x330000FF`) + X icon overlay
- **When:** Boss blind debuffs active jokers (e.g., The Flint, The Water)
- **Implementation:** Layered quad drawn over joker card after main render

### Empty slot indicators

- **Ghost placeholder:** `COLOR_DARK_GREY_2` outline with 50% alpha
- **Text:** "Empty" or slot number in `COLOR_LIGHT_GREY`
- **Context:** Shown in joker row and consumable slots when fewer than max slots filled

### Joker dimensions

- Same as card: `CARD_WIDTH × CARD_HEIGHT` (34×46)
- Spacing: `JOKER_ROW_W` = 240 for the full row container
- Gap between jokers: 2px

---

## 5. UI Component Standards

### Panels

| Property | Value |
|----------|-------|
| Background color | `COLOR_DARK_GREY` (`0xFF666666`) |
| Border | 1px solid |
| Border color (unfocused) | `0xFF555555` |
| Border color (focused) | `COLOR_WHITE` |
| Corner radius | `corner_r = 6.0f` |
| Shadow | `shadow_offset = 4.0f` |
| Default padding | `pad = {8, 16, 8, 16}` |

### Buttons

| Property | Value (standard) | Value (action bar) |
|----------|-----------------|-------------------|
| Min width | `min_w = 100` | 60-80 |
| Min height | `min_h = 20` | 36 |
| Padding | `pad = {8, 6, 8, 6}` | `pad = {4, 4, 4, 4}` |
| Background | `0xFF555555` | `0xFF555555` |
| Text color | `COLOR_WHITE` | `COLOR_WHITE` |
| Text size | `0.75f` | `0.65f` |
| Border | 1 | 1 |
| Focus indicator | White border | White border |

### Button states

| State | Visual |
|-------|--------|
| Normal | Standard background (`0xFF555555`) |
| Focused | White border (`COLOR_WHITE`) |
| Hovered | N/A (no pointer on PSP — focus only) |
| Pressed | Momentary — handled by `on_activate` callback |
| Disabled | `COLOR_LIGHT_GREY` text, no border |

### Overlay/modal panels

| Property | Value |
|----------|-------|
| Backdrop | `OVERLAY_BACKDROP_COLOR` (`0x88000000`), full-screen |
| Modal panel | `COLOR_DARK_GREY`, `border=1`, `shadow_offset=4`, `corner_r=6` |
| Modal size | `min_w=280`, `min_h=220` (centered) |
| Layer order | Backdrop (`OVERLAY_LAYER_BACKDROP`=10) → Modal (`OVERLAY_LAYER_MODAL`=11) → Content (`OVERLAY_LAYER_CONTENT`=12) |

### Title/label style

| Property | Value |
|----------|-------|
| Text color | `COLOR_WHITE` |
| Text size | `1.0f` (section titles), `0.75f` (labels), `0.65f` (fine print) |
| Alignment | `UI_ALIGN_CENTER` for titles, `UI_ALIGN_LEFT` for content |
| Font role | `FONT_ROLE_TITLE` for headers, `FONT_ROLE_BODY` for content |

---

## 6. Sidebar Layout

### Structure (game phases)

```
┌──────────┐
│  ANTE    │  ← ante indicator (all phases)
├──────────┤
│  BLIND   │  ← blind name + progress (ingame)
├──────────┤
│  MONEY   │  ← current dollars (all phases)
├──────────┤
│ HANDS    │  ← hands remaining (ingame)
├──────────┤
│DISCARDS  │  ← discards remaining (ingame)
├──────────┤
│ POKER    │  ← current/selected poker hand (ingame)
│  HAND    │
└──────────┘
```

### Phase-specific content

| Phase | Shows | Hides |
|-------|-------|-------|
| Blind select | Ante, blind name, blind reward | Hands, discards, poker hand |
| In-game | Ante, blind name, money, hands, discards, poker hand | — |
| Shop | Ante, money | Blind name, hands, discards, poker hand |

### Sidebar texture slots

See `src/ui/sidebar.h:11-26` for the `SidebarTex` enum defining all sidebar textures.

---

## 7. Action Bar (In-Game)

### Layout

```
┌──────────────────────────────────────────────┐
│  [Sort]    [Play]    [Discard]               │
│  ▲ sorted  ▲ selected ✓  ✗                  │
│            highlighted  highlighted          │
└──────────────────────────────────────────────┘
```

- **Sort button:** Left-aligned, selects sort mode (rank, suit, etc.)
- **Play button:** Center, green highlight when 1+ cards selected
- **Discard button:** Right, red tint, only active when discards remain
- **Focus flow:** Sort → Play → Discard (left to right via d-pad)

---

## 8. Shop Layout

### Structure

```
┌──────────────────────────────────────┐
│  ┌────────┐ ┌────────┐  ┌────────┐  │
│  │ Item 1 │ │ Item 2 │  │ Vouch  │  │  ← single items row
│  └────────┘ └────────┘  └────────┘  │
│  ┌────────┐ ┌────────┐              │
│  │ Pack 1 │ │ Pack 2 │              │  ← booster pack row
│  └────────┘ └────────┘              │
│                                      │
│         [Reroll $5]                  │  ← reroll button (clipped fix: #231)
│                                      │
│  Sidebar (left): ante + money        │
└──────────────────────────────────────┘
```

### Shop item generation

- **Singles row:** 2 items + 1 voucher (original Balatro)
- **Booster row:** 2 booster packs
- **Pricing:** Base price × rarity multiplier × ante modifier
- **Reroll cost:** Starts at $5, increases by $1 per reroll (capped)

---

## 9. Font System

### Font slots

Defined in `src/types.h` — `FONT_ROLE_*` enum. Currently using:
- `FONT_ROLE_BODY` — Standard text rendering
- `FONT_ROLE_TITLE` — Header/title text

### Text rendering

Primary: `graphics_draw_text()` / `graphics_draw_text_center()` from `src/graphics_api.h`
Formatted: `graphics_draw_text_formatted_with_shadow()` for price tags, hints

### Size conventions

| Context | Size (float) | Example |
|---------|-------------|---------|
| Screen title | `1.0f` | "Settings", "Collection" |
| Button label | `0.75f` | "Play", "Discard", "Back" |
| Body text | `0.7f` | Descriptions, hints |
| Fine print | `0.6f` | Price tags, small labels |
| Score values | `0.9f` | Chips, Mult numbers |

---

## 10. Animation & Motion

### Timing principles

- **60 FPS target** — all animation timing assumes 60fps frame rate
- **Speedup:** `g_current_speedup` multiplier scales animation durations (user setting)
- **Easing:** Linear interpolation (lerp) for most transitions — see `automated_event_lerp()`

### Animation types

| Type | Duration (base) | Easing | Notes |
|------|----------------|--------|-------|
| Card deal | 6 ticks | Linear | Cards dealt one at a time into hand |
| Card move | 6-12 ticks | Lerp4 | Played, discarded, scored row |
| Score number | 4 ticks | Linear | Chips/mult count-up |
| Shake | 6-8 ticks | Damped | Joker trigger, score milestone |
| Pop (scale) | 8 ticks | Lerp4 | Item appear, card enhancement reveal |
| Fade | 15 ticks | Linear | Splash screen, transition overlays |

### Animated background (vortex swirl)

The real-time background (splash / menu / blind select) is a vertex-deformed
domain-warp mesh with tunable vortex strength, rotation speed, flow speed,
palette, contrast, and vignette — **see `docs/background_animation.md` for the
full knob reference. Read it before tuning.**

### Speedup curve

- 1x = normal speed
- 2x = 2× faster animation (halved durations)
- 3x = 3× faster
- 4x = instant (zero-duration skip to end state)

---

## 11. Particle System

### Particle types

| Type | Count | Usage |
|------|-------|-------|
| Chip burst | 8-16 particles | Scoring chips indicator |
| Text burst | 1-3 labels | "+Mult", "+Chips" floaters |

### Particle rendering

- Particles render as small quads (tinted white/color)
- Chip burst: green-tinted (`COLOR_TEXT_GREEN` range)
- Text burst: semi-transparent, floats upward and fades
- Max pool: defined in `src/particles.c`

---

## 12. Spacing & Alignment Constants

### Global spacing

| Constant | Value | Usage |
|----------|-------|-------|
| `UI_SPACER` | 8 | Default inter-element spacing |
| Gaps (vbox) | 2-4 | Between child elements |
| Padding (default) | `{8, 16, 8, 16}` | Panel inner margins |

### Alignment

| Field | Values |
|-------|--------|
| `halign` | `UI_ALIGN_LEFT`, `UI_ALIGN_CENTER`, `UI_ALIGN_RIGHT` |
| `valign` | `UI_ALIGN_TOP`, `UI_ALIGN_CENTER`, `UI_ALIGN_BOTTOM` |

---

## 13. Visual Anti-Patterns (Do NOT do these)

| Anti-pattern | Why | Fix |
|-------------|-----|-----|
| Raw hex colors in screen/UI code | Bypasses color system, inconsistency | Use named `COLOR_*` constant |
| Hardcoded position/size floats | Layout breaks when constants change | Use `draw_api.h` constants |
| Per-screen custom panel styles | Inconsistent look | Use `ui_create_subpage_*` helpers |
| Duplicate overlay color defines | Compile error on host GCC | Single source in `ui.h` |
| Dead UI files in tree | Confusion, maintenance burden | Delete unused files |

---

## 14. File Reference Index

| File | What it defines |
|------|----------------|
| `src/types.h` | Base color constants (`COLOR_*`) |
| `src/draw_api.h` | Layout constants (CARD_WIDTH, SIDEBAR_W, etc.) |
| `src/ui.h` | UI constants, overlay layers, subpage helpers |
| `src/ui/sidebar.h` | Sidebar texture slots |
| `src/types.h` | Font role enum |
| `src/graphics_api.h` | Texture/texture drawing API |
| `src/ui/ui_common.c` | Shared subpage/panel/button builders |
| `src/ui/ui_def.c` | ScreenDef declarative UI helpers |
| `src/automated_events.c` | Animation coroutine system |

---

---

## 15. Original Balatro Color Reference (G.C.)

The original Balatro game defines colors via the `G.C` table in `globals.lua`. Values below are in **RGB** as defined in the Lua source. Convert to ABGR (`0xAABBGGRR`) for PSP use.

| G.C key | RGB | ABGR (PSP) | Usage |
|---------|-----|------------|-------|
| `MULT` | `254,95,85` | `0xFF555FFE` | Mult value text |
| `CHIPS` / `BLUE` | `0,157,255` | `0xFFFF9D00` | Chips value text, brand blue |
| `MONEY` | `243,185,88` | `0xFF58B9F3` | Dollar amounts, wallet |
| `XMULT` | `254,95,85` | `0xFF555FFE` | xMult indicator (same as MULT) |
| `GOLD` | `234,192,88` | `0xFF58C0EA` | Gold/rare indicators |
| `ORANGE` | `253,162,0` | `0xFF00A2FD` | Orange accents |
| `GREEN` | `75,194,146` | `0xFF92C24B` | Success/confirm |
| `PALE_GREEN` | `86,168,135` | `0xFF87A856` | Pale green accents |
| `PURPLE` | `136,103,165` | `0xFFA56788` | Spectral cards |
| `RED` | `254,95,85` | `0xFF555FFE` | Hearts/Spades suits (same as MULT) |
| `WHITE` | `255,255,255` | `0xFFFFFFFF` | Text, borders |
| `BLACK` | `55,66,68` | `0xFF444237` | Dark UI backgrounds |
| `L_BLACK` | `79,99,103` | `0xFF67634F` | Light black / dark grey panels |
| `GREY` | `95,115,119` | `0xFF77735F` | Mid-grey UI elements |
| `JOKER_GREY` | `191,199,213` | `0xFFD5C7BF` | Joker card face bg |
| `VOUCHER` | `203,114,76` | `0xFF4C72CB` | Voucher card accent |
| `BOOSTER` | `100,110,183` | `0xFFB76E64` | Booster pack accent |
| `ETERNAL` | `199,89,133` | `0xFF8559C7` | Eternal sticker |
| `PERISHABLE` | `79,93,161` | `0xFFA15D4F` | Perishable sticker |
| `RENTAL` | `177,143,67` | `0xFF438FB1` | Rental sticker |

### G.C.SUITS (suit colors)

| Suit | RGB | ABGR |
|------|-----|------|
| Hearts | `254,95,85` | `0xFF555FFE` |
| Diamonds | `254,95,85` | `0xFF555FFE` |
| Spades | `55,70,73` | `0xFF494637` |
| Clubs | `66,78,84` | `0xFF544E42` |

### G.C.UI (UI element colors)

| Key | RGB | ABGR |
|-----|-----|------|
| `TEXT_LIGHT` | `255,255,255` | `0xFFFFFFFF` |
| `TEXT_DARK` | `79,99,103` | `0xFF67634F` |
| `TEXT_INACTIVE` | `136,136,136` (alpha `0x99`) | `0x99888888` |
| `BACKGROUND_LIGHT` | `184,216,216` | `0xFFD8D8B8` |
| `BACKGROUND_DARK` | `122,158,159` | `0xFF9F9E7A` |
| `OUTLINE_LIGHT` | `216,216,216` | `0xFFD8D8D8` |
| `OUTLINE_DARK` | `122,158,159` | `0xFF9F9E7A` |

### G.C.RARITY (joker rarity indicator colors)

| Index | RGB | ABGR | Rarity |
|-------|-----|------|--------|
| 1 | `0,157,255` | `0xFFFF9D00` | Common |
| 2 | `75,194,146` | `0xFF92C24B` | Uncommon |
| 3 | `254,95,85` | `0xFF555FFE` | Rare |
| 4 | `178,108,187` | `0xFFBB6CB2` | Legendary |

### G.C.BLIND (blind indicator colors)

| Key | RGB | ABGR |
|-----|-----|------|
| Small | `80,132,110` | `0xFF6E8450` |
| Big | `80,132,110` | `0xFF6E8450` |
| Boss | `180,68,48` | `0xFF3044B4` |
| won | `79,99,103` | `0xFF67634F` |

### G.C.BACKGROUND

| Key | RGB | ABGR | Usage |
|-----|-----|------|-------|
| L | `255,255,0` | `0xFF00FFFF` | Light background tint |
| D | `55,66,68` | `0xFF444237` | **Dark background (felt substitute)** |

**Note:** Balatro does NOT use a green felt background. `G.C.BACKGROUND.D` is a dark grey-blue (`RGB(55,66,68)`). The "felt green" aesthetic is a PSP-latro design choice (#236).

---

## Appendix: OpenLore Integration

When oriented via OpenLore's `orient()` command, agents loading this file should also be directed to:

1. `src/types.h` — color constants reference
2. `src/draw_api.h` — layout dimension constants
3. `src/ui.h` — UI system constants
4. `src/ui/ui_common.c` — shared UI builder implementations
5. `docs/design/visual-style-guide.md` — this document (for design intent)

**End of visual style guide.**

## See Also

- [[docs/card_rendering|Card Rendering]]
- [[docs/background_animation|Background Animation]]
- [[docs/design/component-library|Component Library]]
