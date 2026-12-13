---
type: doc
status: done
area: project
tags: [menu,revamp,spec]
---

# Menu Revamp — Implementation Status

**Historical** — Menu revamp implementation status; the revamp landed. Dated record (2026-07-24); it reads as what was found then, not as guidance now.
**Date:** 2026-07-24
**Platform:** PSP (480×272, 333MHz MIPS, 32MB RAM)
**Branch:** `issue/658-menu-fixes`

---

## 1. Main Menu Layout

```
┌──────────────────────────────────────────────────────────┐
│                                                  v0.11  │  ← version, top-right
│                                                          │
│                     ┌──────────────────┐                 │
│                     │                  │                 │
│                     │    BALATRO       │                 │
│                     │    ♠ logo       │                 │  ← 160×104, centered
│                     │  (sword/ribbon) │                 │
│                     │                  │                 │
│                     └──────────────────┘                 │
│                                                          │
│                                                          │
│         ┌──────────────────────────────────────┐         │
│         │  PLAY  │ OPTIONS │ EXIT  │ COLLECTION│         │  ← pill container
│         └──────────────────────────────────────┘         │
│  ┌─────────┐                                   ┌──┐ ┌──┐│
│  │Profile  │                                   │𝕏 │ │🌐││
│  │: P1     │                                   └──┘ └──┘│
│  └─────────┘                                   English  │
└──────────────────────────────────────────────────────────┘
```

### Coordinates

| Element | X | Y | W | H | Notes |
|---------|---|---|---|---|-------|
| Version | 460 | 0 | auto | 14 | Top-right, 0.5f text, FONT_ROLE_TINY |
| Logo | 160 | 30 | 160 | 104 | Centered, 333×216 source → 160×104 display |
| Button pill | 18 | 212 | 444 | 44 | Dark semi-transparent pill, rounded corners |
| PLAY | 18 | 216 | 106 | 36 | Blue button, FONT_ROLE_LARGE 1.0f |
| OPTIONS | 130 | 216 | 106 | 36 | Orange button |
| EXIT | 242 | 216 | 106 | 36 | Red button |
| COLLECTION | 354 | 216 | 106 | 36 | Green button |
| Profile | 4 | 248 | 90 | 20 | Bottom-left, FONT_ROLE_TINY 0.5f |
| 𝕏 icon | 370 | 254 | 16 | 16 | Social, bottom-right |
| 🌐 icon | 390 | 254 | 16 | 16 | Language, bottom-right |
| English | 410 | 252 | auto | 18 | Bottom-right, FONT_ROLE_TINY 0.5f |
| CONTINUE | 12 | 132 | 120 | 30 | Visible only with save data, FONT_ROLE_LARGE 1.0f |

### Button colors

| Button | Color constant | Hex |
|--------|---------------|-----|
| PLAY | COLOR_PLAY_BLUE | 0xFF4488CC |
| OPTIONS | COLOR_OPTIONS_ORANGE | 0xFF007DD9 |
| EXIT | COLOR_QUIT_RED | 0xFFCC4444 |
| COLLECTION | COLOR_COLL_GREEN | 0xFF44AA44 |
| Pill container | — | 0x66444444 (semi-transparent dark) |

### Navigation
- **LEFT/RIGHT:** Circular chain through PLAY ↔ OPTIONS ↔ EXIT ↔ COLLECTION
- **UP (if CONTINUE):** From PLAY to CONTINUE button
- **CROSS/A:** Activate focused button
- **CIRCLE/B:** No-op (main menu)

---

## 2. Sub-Page Overlays

All sub-pages (Options, Settings, Stats, Credits, Collection) share a compact overlay pattern:
- **Full-screen backdrop:** Semi-transparent dark overlay (OVERLAY_BACKDROP_COLOR)
- **Colored panel:** Solid COLOR_SETTINGS_BG (or similar) instead of baked texture — narrower, cleaner
- **Content tree:** Drawn inside the colored panel
- **Font normalization:** All buttons use `FONT_ROLE_LARGE` at `text_size=1.0f` unless noted
- **Labels:** Use `FONT_ROLE_BODY` at `text_size=1.0f`
- **Focus:** White outline border drawn via `ui_draw_focus_pass()`

---

## 2.1 Options Modal (opens on OPTIONS press)

```
┌──────────────────────────────────────────────────────────┐
│  (dimmed main menu visible behind)                       │
│                                                          │
│                    ┌────────────────────┐                │
│                    │  Settings          │                │
│                    │  Stats             │                │
│                    │  Credits           │                │
│                    │  ← Back      🅑    │                │
│                    └────────────────────┘                │
│                    Compact panel (160×130)               │
│                                                          │
└──────────────────────────────────────────────────────────┘
```

### Buttons (vertical list, orange panel)

| Label | Color | Action |
|-------|-------|--------|
| **Settings** | Dark red (0xFF663333) | Opens settings panel |
| **Stats** | Bright red (0xFFCC4444) | Opens stats screen |
| **Credits** | Bright red (0xFFCC4444) | Opens credits screen |
| **← Back** | Orange (0xFF007DD9) | Closes modal (CIRCLE/B) |

### Font
- All buttons: `FONT_ROLE_LARGE`, `text_size=1.0f`
- "← Back" includes B-button icon indicator

---

## 2.2 Settings Panel (opens from Options → Settings)

```
┌────────────────────────────────────────────┐
│ < Game >                          ← 14px   │  tab carousel (FONT_ROLE_BODY, 1.0f)
├────────────────────────────────────────────┤
│ Game Speed    ◀ 1 ▶  ○○○○                  │
│ Button Pos    ◀ 0 ▶  ●○                    │
│ Screenshake   ▓▓▓▓▓░░░░░ 50               │  5 rows, 21px each, 1px gap
│ High Contrast [OFF]                       │
│ Reduced Motion [OFF]                      │
├────────────────────────────────────────────┤
│                         ← Back      🅑    │  22px
└────────────────────────────────────────────┘
```

### Tab carousel
- **Display:** Text label showing current tab name: `< Game >`
- **Font:** `FONT_ROLE_BODY`, `text_size=1.0f`, height 14px
- **Navigation:** LB/RB shoulder buttons cycle through tabs
- **Tabs:** Game, Video, Graphics, Audio
- **Not focusable:** Tab switching is via shoulder buttons only

### Form controls

| Control | Type | Values | Notes |
|---------|------|--------|-------|
| Game Speed | Carousel | 1, 2, 3, 4 | Dots ○○○○ indicate position |
| Button Position | Carousel | 0, 1 | Dots ●○ indicate position |
| Screenshake | Slider | 0-100, step 10 | Red fill bar, value displayed |
| High Contrast Cards | Toggle | On/Off | Shows [ON] / [OFF] |
| Reduced Motion | Toggle | On/Off | Same |
| CRT Effect | Toggle | On/Off | (Video tab) |
| Overclock | Toggle | On/Off | (Video tab) |
| Debug Mode | Toggle | On/Off | (Video tab) |
| Particle Effects | Toggle | On/Off | (Graphics tab) |
| Audio | Toggle | On/Off | (Audio tab) |
| Master Volume | Int stepper | 0-10 | Shows `< 5 >` |
| Music Volume | Int stepper | 0-10 | |
| SFX Volume | Int stepper | 0-10 | |

### Input
- **LB/RB:** Tab switch
- **UP/DOWN:** Navigate controls (skips tab indicator)
- **LEFT/RIGHT:** Adjust carousel/slider/stepper value
- **CROSS/A:** Toggle checkbox
- **CIRCLE/B:** Back to options modal

### Layout
- **Panel:** 300×150px, centered vertically, `COLOR_SETTINGS_BG`
- **Tab indicator:** 14px (FONT_ROLE_BODY)
- **Content:** Expands to fill, 5 rows × 21px + 4 × 1px gaps
- **Back button:** 22px (FONT_ROLE_LARGE)

---

## 2.3 Run Configuration (opens from PLAY)

```
┌──────────────────────────────────────────────────┐
│ ┌── New Run ──┐  ┌── Continue ──┐  ┌── Challenges┐│
│ │  (active)   │  │ (disabled)   │  │ (inactive)  ││
│ └─────────────┘  └──────────────┘  └─────────────┘│
│                                                      │
│  ◀  ┌──────────────────────┐  ▶                     │
│     │   Red Deck           │                        │
│     │   (card back art)    │                        │
│     │                      │                        │
│     │   +1 discard every   │                        │
│     │   round              │                        │
│     └──────────────────────┘                        │
│              ○○○○○○○○○○○○○○                         │
│                                                      │
│  Stake          ◀ White Stake ▶                     │
│  Base Difficulty                                     │
│                                                      │
│  Seeded Run: [ ]                                     │
│                                                      │
│  ┌──────┐  ┌──────┐                                 │
│  │ PLAY │  │ Back │                                 │
│  └──────┘  └──────┘                                 │
└──────────────────────────────────────────────────┘
```

### Implementation notes
- Uses ScreenDef declarative format (`ui_def.h`)
- Deck carousel with ◀/▶ arrows, name, description, pagination dots
- Stake carousel with name and description
- Seeded run toggle + seed input
- PLAY + Back action buttons
- Tab bar: New Run, Continue, Challenges
- Font: all at `text_size=1.0f`, buttons `FONT_ROLE_LARGE`, labels `FONT_ROLE_BODY`

---

## 2.4 Stats Modal (opens from Options → Stats)

```
┌──────────────────────────────────────┐
│  STATISTICS                           │
│  ┌──────────┐  ┌────────────────┐    │
│  │ Best Hand│  │ Progress ▓▓░░ │    │
│  │   10,220 │  │ 10%           │    │
│  │ Highest  │  │ Collection ██ │    │
│  │  Round 17│  │ 40% 138/340  │    │
│  │ Highest  │  │               │    │
│  │  Ante 6  │  │ Challenges ░░ │    │
│  │ Most     │  │ 0% 0/20      │    │
│  │ Played   │  │               │    │
│  │ Two Pair │  │ Joker Sticks │    │
│  │ (117)    │  │ ░░ 0/1200    │    │
│  │ Most     │  │               │    │
│  │ Money $61│  │ Deck Stake ░░ │    │
│  │ Best Win │  │ 0% 0/120     │    │
│  │ Streak 0 │  │               │    │
│  │          │  │ [Card Stats]  │    │
│  └──────────┘  └────────────────┘    │
│          [ ← Back ]                  │
└──────────────────────────────────────┘
Compact panel (360×210)
```

### Left column — Gameplay stats

| Stat | Value | Colour |
|------|-------|--------|
| Best Hand | 10,220 | Red (COLOR_GAME_CHIPS) |
| Highest Round | 17 | Orange |
| Highest Ante | 6 | Orange |
| Most Played | Two Pair (117) | White |
| Most Money | $61 | Yellow |
| Best Win Streak | 0 (0) | White |

### Right column — Progress metrics

| Metric | Value | Progress | Fill colour |
|--------|-------|----------|-------------|
| Overall Progress | 10/100 | Bar | Blue |
| Collection | 138/340 | Bar | Blue |
| Challenges | 0/20 | Bar | Blue |
| Joker Stickers | 0/1200 | Bar | Blue |
| Deck Stake Wins | 0/120 | Bar | Blue |

### Action buttons
- **Card Stats:** Red button — stub (not yet implemented)
- **← Back:** Orange button — closes to options modal, CIRCLE/B

### Font
- Stat labels: `FONT_ROLE_BODY`, `text_size=1.0f`
- Stat values: `FONT_ROLE_LARGE`, `text_size=1.0f`
- Progress labels: `FONT_ROLE_BODY`, `text_size=1.0f`

---

## 2.5 Credits Screen (opens from Options → Credits)

Compact panel (320px wide), content as below.

### Content
- "PSP-latro" — title
- "A PSP fan recreation of Balatro" — subtitle
- "Original Balatro by LocalThunk"
- "PSP port (c) 2026 Shawes" — the port's owner
- "Original PSP port by InternalRegister" / "and Wheeler, 2025" — the first port
- "Powered by PSPSDK"
- "Assets from Balatro (c) LocalThunk"
- "This is a fan project. Not affiliated with LocalThunk or Playstack."

### Font
- Title: `FONT_ROLE_LARGE`, `text_size=1.0f`, COLOR_TITLE_TEXT
- Main lines: `FONT_ROLE_LARGE`, `text_size=1.0f`
- Fine print: `text_size=0.7f` (auto-wrapping)
- ← Back button via shared `ui_create_subpage_back_button()`

---

## 2.6 Collection Modal (opens from COLLECTION)

```
┌──────────────────────────────────────────────────┐
│  COLLECTION                                       │
│  ┌──────────────┐  ┌────────────────────┐       │
│  │ JOKERS       │  │ Enhanced Cards     │       │
│  │ 52/150    🔴│  │                    │       │
│  │              │  │ Seals              │       │
│  │ Decks        │  │                    │       │
│  │ 5/15         │  │ Editions    4/5 🔴│       │
│  │              │  │                    │       │
│  │ Vouchers     │  │ Booster Packs      │       │
│  │ 2/32     🔴│  │ 26/32            🔴│       │
│  ├──────────────┤  │                    │       │
│  │ CONSUMABLES  │  │ Tags        0/24   │       │
│  │ ┌──────────┐ │  │                    │       │
│  │ │ Tarot    │ │  │ Blinds      18/30 🔴│       │
│  │ │ 19/22 🔴│ │  │                    │       │
│  │ │ Planet   │ │  └────────────────────┘       │
│  │ │ 9/12  🔴│ │                                │
│  │ │ Spectral │ │             [ ← Back ]         │
│  │ │ 3/18  🔴│ │                                │
│  │ └──────────┘ │                                │
│  └──────────────┘                                │
└──────────────────────────────────────────────────┘
```

### Category buttons
- All buttons: `FONT_ROLE_LARGE`, `text_size=1.0f`
- Red notification dot on categories with incomplete discoveries
- Left column: Jokers, Decks, Vouchers, CONSUMABLES (header), Tarot, Planet, Spectral
- Right column: Enhanced Cards, Seals, Editions, Booster Packs, Tags, Blinds

### 3×5 Joker Grid (on category select)

```
┌──────────────────────────────────────────────────┐
│  COLLECTION › JOKERS               Page 3/10     │
│                                                   │
│  ┌────┐ ┌────┐ ┌────┐ ┌────┐ ┌────┐             │
│  │ ♠  │ │ ❓  │ │ ❓  │ │ ❓  │ │ ❓  │             │
│  │Gros │ │Lock│ │Lock│ │Lock│ │Lock│             │
│  │Michl│ │    │ │    │ │    │ │    │             │
│  └────┘ └────┘ └────┘ └────┘ └────┘             │
│  ┌────┐ ┌────┐ ┌────┐ ┌────┐ ┌────┐             │
│  │ ♠  │ │ ♠  │ │ ♠  │ │ ♠  │ │ ♠  │             │
│  │Abst│ │Miss│ │Gros│ │Red │ │Blue│             │
│  │Jokr│ │prnt│ │Mich│ │Jok │ │Jok │             │
│  └────┘ └────┘ └────┘ └────┘ └────┘             │
│  ┌────┐ ┌────┐ ┌────┐ ┌────┐ ┌────┐             │
│  │ ♠  │ │ ♠  │ │ ❓  │ │ ❓  │ │ ❓  │             │
│  │Grad│ │Busi│ │Lock│ │Lock│ │Lock│             │
│  │Jokr│ │Card│ │    │ │    │ │    │             │
│  └────┘ └────┘ └────┘ └────┘ └────┘             │
│                                                   │
│               ◀ Page 3/10 ▶                       │
│                                                   │
│                      [ ← Back ]                   │
└──────────────────────────────────────────────────┘
```

- 3 rows × 5 columns = 15 slots per page
- Pagination via LB/RB
- Card states: unlocked (full art), locked (dark back + ?)
- Item names at `FONT_ROLE_SMALL`, `text_size=1.0f`
- Page text at `FONT_ROLE_BODY`, `text_size=1.0f`

---

## 2.7 High Scores Modal

Compact panel (340×190). Shows: Most Money, Best Deck, close hint
- Font: `FONT_ROLE_BODY` for labels, `FONT_ROLE_LARGE` for values
- All at `text_size=1.0f`

---

## 2.8 Pause Screen

Compact panel (280px wide). Seed label, footer text
- Font: `FONT_ROLE_BODY`, `text_size=1.0f`

---

## 3. Font Policy

All menu and subpage screens use the following font convention:

| Role | Font | Default text_size | Usage |
|------|------|-------------------|-------|
| FONT_ROLE_TITLE | 33px | 1.0f | Screen titles |
| FONT_ROLE_LARGE | 22px | 1.0f | Buttons, values, interactive controls |
| FONT_ROLE_BODY | 6x11 | 1.0f | Labels, descriptions, body text |
| FONT_ROLE_SMALL | 5x7 | 1.0f | Grid item names |
| FONT_ROLE_MED | 5x7 | 1.0f | (reserved) |
| FONT_ROLE_TINY | 3x5 | 0.5f | Version, profile, status text |

- No custom `text_size` scaling (always 1.0f except for TINY decorative text)
- This ensures consistent, readable text across all screens
- The PSP's 480×272 screen at native resolution renders FONT_ROLE_LARGE (22px) clearly

---

## 4. Navigation

### Main menu
- **LEFT/RIGHT:** Circular through PLAY ↔ OPTIONS ↔ EXIT ↔ COLLECTION
- **UP (if CONTINUE):** From PLAY to CONTINUE button
- **CROSS/A:** Activate focused button
- **LB/RB (settings):** Cycle tab pages
- **CIRCLE/B:** Back from sub-pages

### Settings panel
- **UP/DOWN:** Navigate controls (tab indicator not focusable)
- **LEFT/RIGHT:** Adjust carousel/slider/stepper value
- **LB/RB:** Switch tabs
- **CROSS:** Toggle checkboxes
- **CIRCLE:** Back to Options

### Collection
- **UP/DOWN/LEFT/RIGHT:** Navigate grid cells
- **LB/RB:** Page through grid
- **CROSS:** Select category / view item details
- **CIRCLE:** Back

---

## 5. Assets

| Asset | Source | Status |
|-------|--------|--------|
| `balatro.png` (333×216) | Original game | ✅ Loaded from the archive; no copy is committed (#2609) |
| `crt_overlay.png` | Generated from SVG | ✅ |
| `social_x.svg` | Created | ✅ 16×16 texture |
| `language_globe.svg` | Created | ✅ 16×16 texture |
| `b_button.svg` | Created | ✅ 16×16 texture |
| `btn_*.svg` | Created | ✅ Baked button textures |
| `sidebar_ingame.svg` | Created | ✅ 126×272 texture |
| `modal_panel.svg` | Created | ✅ 440×250 texture |

---

## 6. Implementation Status

| Screen | Status | Notes |
|--------|--------|-------|
| Main menu | ✅ Complete | Pill container, social icons, profile |
| Options modal | ✅ Complete | Red/orange colors, ← Back + B-icon |
| Settings | ✅ Complete | Tab carousel, 150px compact panel |
| Run setup | ✅ Complete | ScreenDef format, fonts normalized |
| Stats | ✅ Complete | Split-column, progress bars, fonts normalized |
| Credits | ✅ Complete | Scroller, 1.0f text |
| Collection category | ✅ Complete | Split grid, notification dots, 1.0f fonts |
| Collection grid | ✅ Complete | 3×5 grid, pagination, card states |
| Collection detail | ✅ Complete | Description, info, hints |
| High Scores | ✅ Complete | Labels at 1.0f |
| Pause | ✅ Complete | Labels at 1.0f |
| Game Over | ⏳ In-game | Not part of menu revamp |
| Cash Out | ⏳ In-game | Not part of menu revamp |
| Shop | ⏳ In-game | Not part of menu revamp |
## See Also

- [[docs/README|Documentation Map]]
- [[HOME|Back to Home]]
