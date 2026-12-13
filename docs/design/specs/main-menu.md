---
type: doc
status: done
area: project
tags: [main,menu]
---

# Screen: Main Menu

**Current** — Screen: Main Menu.

**Purpose:** Entry point — player chooses an action (play, collection, options, quit).
**Source:** `screen_state.current_menu = "Main Menu"`
**Build approach:** Tree (ui/ui_menu.c) + direct draw (screen/menu.c)

---

## 1. Layout

```
┌──────────────────────────────────────────────────────────┐
│                                                  v0.13  │  ← version, top-right
│                                                          │
│                     ┌──────────────────┐                 │
│                     │                  │                 │
│                     │    BALATRO       │                 │
│                     │    ♠ logo       │                 │
│                     │  (sword/ribbon) │                 │
│                     │                  │                 │
│                     └──────────────────┘                 │
│                                                          │
│ ┌────┐   ┌──────────────────────────────┐   ┌──────────┐ │
│ │ P1 │   │ PLAY  OPTIONS EXIT COLLECTION│   │ ◉ English│ │
│ └────┘   └──────────────────────────────┘   └──────────┘ │
│  40×40          220×44 tray at 130,212        80×28      │
└──────────────────────────────────────────────────────────┘
```

### Coordinates

| Element | X | Y | W | H | Notes |
|---------|---|---|---|---|-------|
| Version label | 425 | 4 | auto | 12 | `VERSION_SHORT`, TINY `0.5f` |
| Build stamp | 350 | 13 | auto | 8 | TINY `0.4f`; fixed `00:00:00` under FRAMEBUFFER_DUMP |
| Logo (balatro.png) | 130 | 20 | 220 | 143 | `TEX_BALATRO` |
| Title card (Ace ♠) | 218 | 61 | 45 | 61 | Behind the wordmark; ~45×61 at the final 1.2 scale (reference 1.32× normal), centred on the logo |
| Action tray | 130 | 212 | 220 | 44 | `#4F6367`, 4 px corners, 2 px drop shadow |
| PLAY button | 134 | 216 | 62 | 36 | Blue `#10579E`, `0.65f` |
| OPTIONS button | 200 | 222 | 38 | 24 | Orange `#D97D00`, `0.5f`, vertically centred |
| EXIT button | 242 | 222 | 38 | 24 | Red `#CF4242`, `0.5f`, vertically centred |
| COLLECTION button | 284 | 216 | 62 | 36 | Green `#2D6E54`, `0.65f` |
| Profile card | 72 | 214 | 40 | 40 | `#4F6367`; 28×28 button at `(78,220)` |
| Profile text | — | — | 28 | 28 | name, Atari Small `FONT_ROLE_TINY` at `1.0f` |
| Language card | 368 | 222 | 80 | 28 | `#4F6367`; globe 16×16 at `(374,228)` |
| Language text | 394 | 226 | 50 | 20 | "English", Atari Small at `1.5f` |
| Social icons | — | — | — | — | **Removed** (X dropped; Discord is dead on PSP) |

### Button sizing (per spec)
The row is one **220×44 tray at `(130,212)`**, the logo's width, with 4 px gaps and 4 px
padding. PLAY and COLLECTION are `62×36` at `0.65f`; OPTIONS and EXIT are both `38×24` at
`0.5f`, vertically centred. Every button is a rounded rectangle (4 px corners) with a 2 px
drop shadow; the tray and the profile/language cards are `#4F6367` with the same corners and
shadow. This is a deliberate variant of the component library's standard action button
(`100×26`, `0.7f`); the deviation is recorded in
[[docs/design/component-library|Component Library]] §1 (#2455).

---

## 2. Build

### Root node
- **Type:** `ui_zstack` (layers: background → overlay → buttons/footer)
- **Properties:** `expand_w=true`, `expand_h=true`

### Elements (by z-order)

#### 1. Background
- **Current:** `graphics_clear(COLOR_BG_GAME)` — solid dark green felt (52,99,67)
- **File:** `screen/menu.c`
- **Note:** Animated background disabled (commit 83369d0). Background is drawn procedurally (`COLOR_BG_GAME`); the baked `menu_bg.png` SVG texture was removed as a dead load (#847).

#### 2. Logo
- **Type:** `IMAGE`
- **Texture:** `TEX_BALATRO` (333×216 source, 220×143 display)
- **Position:** `{x=130, y=20, w=220, h=143}` — the action tray matches its width
- **Title card:** `draw_menu_title_card()` (`src/screen/menu.c`) draws the Ace of Spades before the UI tree, centred behind the logo — `37×51` at scale 1.0, `~45×61` at the final 1.2 (the reference's `1.2*CARD_W*SC_scale` = 1.32× a normal card). This is reference parity (`game.lua:1557-1611`): the card is the base and the wordmark sits over it. `g_button_title_card` carries only animation state and is never focusable.

#### 3. Version label
- **Type:** `LABEL`
- **Text:** `VERSION_SHORT` (the committed build number, e.g. `v4142`)
- **Position:** `{x=425, y=4, w=50, h=12}`
- **Color:** `COLOR_TEXT_DIM`
- **Text size:** `0.5f`

#### 4. Button row — Procedural `ui_button`
Each button is a procedural `ui_button` node (rounded rect + label) inside the 220×44 tray
(`#4F6367`, 4 px corners, 2 px drop shadow). Every button also carries the 4 px corners and the
2 px drop shadow; none draws a bevel. The baked SVG button textures (`btn_play.svg`, etc.) were
removed as dead loads (#847).

| Button | userdata | Size | Text | Colour |
|--------|----------|------|------|--------|
| PLAY | 100 | `62×36` | `0.65f` | `0xFF10579E` (blue) |
| OPTIONS | 200 | `38×24` | `0.5f` | `0xFFD97D00` (orange) |
| EXIT | 300 | `38×24` | `0.5f` | `0xFFCF4242` (red) |
| COLLECTION | 400 | `62×36` | `0.65f` | `0xFF2D6E54` (green) |

**Important:** `node->color` must be set to `0xFFFFFFFFu` (opaque white) on IMAGE nodes — default is 0 (transparent!) from pool allocation.

#### 5. Profile card (left of the tray)
- **Type:** container `HBOX` 40×40 with an inner `BUTTON` 28×28
- **Position:** card `{x=72, y=214, w=40, h=40}`; button `{x=78, y=220, w=28, h=28}`
- **Colour:** card `#4F6367`, 4 px corners, 2 px drop shadow; the button has no fill
- **Text:** the profile name, Atari Small (`FONT_ROLE_TINY`) at `1.0f`
- **Interaction:** CROSS opens the profile overlay (userdata 500)

#### 6. Language card (right of the tray)
- **Type:** container `HBOX` 80×28 with a globe `IMAGE` and a `BUTTON`
- **Position:** card `{x=368, y=222, w=80, h=28}`; globe `{x=374, y=228, w=16, h=16}`;
  text `{x=394, y=226, w=50, h=20}`
- **Text:** `"English"` (from `g_language_names`), Atari Small at `1.5f`
- **Interaction:** opens the language picker (userdata 700)
- **Social icons:** removed. The X link is gone; Discord was already dead on PSP
  (`input_menu.c:641` — no browser API).

#### 7. CRT overlay & Vignette
- **Status:** Not implemented on menu (available as `TEX_GEN_CRT_OVERLAY` and `TEX_BG_VIGNETTE`, not drawn in `game_draw_menu()`)

### Focus/scale animation
```c
n->anim_scale = (n == focused || n->focused) ? 1.05f : 1.0f;  // main-menu value; see component-library §1 deviation (#2455)
```
Focus border drawn via `ui_draw_focus_pass()` — 3px white frame around focused IMAGE/BUTTON nodes.

---

## 3. Input

| Button | Action |
|--------|--------|
| LEFT/RIGHT | Navigate button row (circular: PLAY↔OPTIONS↔EXIT↔COLLECTION↔PLAY) |
| CROSS/A | Activate focused button |
| UP/DOWN | No-op (single row) |
| CIRCLE | No-op on main menu |

### Button actions

| Button | Action |
|--------|--------|
| PLAY | `GAME_SUBSTAGE_MENU_RUN_SETUP` |
| COLLECTION | `GAME_SUBSTAGE_MENU_COLLECTION` |
| OPTIONS | `GAME_SUBSTAGE_MENU_OPTIONS` (popup: Settings/Stats/Credits/Back) |
| EXIT | `hal_kernel_exit_game()` |

---

## 4. Visual styling

| Property | Value |
|----------|-------|
| **Background** | `COLOR_BG_GAME` — dark green felt (52,99,67) |
| **Panel/overlay** | None (no modal on main menu) |
| **CRT overlay** | Not implemented on menu |
| **Vignette** | Not implemented on menu |

### Button colors (per spec SVG)

| Button | Hex | SVG fill | SVG stroke |
|--------|-----|----------|------------|
| PLAY | `#10579E` | `#10579E` (blue) | `#2588EB` (3px) + dashed inner `#2588EB` |
| COLLECTION | `#2D6E54` | `#2D6E54` (green) | `#41A37C` (2.5px) |
| OPTIONS | `#D97D00` | `#D97D00` (orange) | `#FCA832` (2px) |
| EXIT/QUIT | `#CF4242` | `#CF4242` (red) | `#F26161` (2px) |

---

## 5. Transitions

- **See:** animation-timing.md section 1 — only a **stage change** slides a pane (#1676); a same-stage `sub_stage` switch does not

| From | To | Animation |
|------|----|-----------|
| Splash (auto) | Main menu | Cut out of black — the splash's own black overlay is drawn by `game_draw_splash()` while the splash is still current (`game_draw_splash()` in `src/draw_ui.c`, 0.25s linear — animation-timing.md section 3), and the menu appears when that completes on a direct `sub_stage` write (`game_input_update_menu()`, `src/input/input_menu.c:844`). A same-stage switch, so no pane slide and no fade-in of the menu (animation-timing.md section 1) |
| Main menu | Any sub-page | Instant (sub-stage switch) |
| Sub-page | Main menu | Instant (via `game_return_to_main_menu()`) |

---

## 6. State variables

| Variable | Type | Purpose |
|----------|------|---------|
| `g_game_state.ui_anim.menu_ticks` | int | Menu entry animation counter |
| `g_game_state.ui_anim.highlighted_item` | int | Currently focused button index |
| `g_menu_root` | UINode* | Menu tree root |
| `g_logo_node` | UINode* | Balatro logo IMAGE node |
| `g_button_title_card` | UINode* | Ace card animation state behind the wordmark; never drawn by `ui_draw()` and never focusable |

---

## 7. Agent notes

### Files to modify
- `src/ui/ui_menu.c` — button layout, texture assignments
- `src/screen/menu.c` — draw background, optional CRT/vignette
- `src/draw_core.c` — load menu textures
- `assets/svg/btn_*.svg` — SVG pill textures (baked via `tools/svg2psp.sh`)
- `src/input/input_menu.c` — navigation (LEFT/RIGHT on main, UP/DOWN in options modal)

### SVG asset pipeline
```bash
bash tools/svg2psp.sh assets/svg/btn_play.svg 165 60
# → assets/textures_generated/btn_play.png
# → deployed to PPSSPP game dir by Makefile
```

### Critical gotchas
- `ui_image` nodes default to `color=0` (transparent) — must set `node->color = 0xFFFFFFFFu`
- `TEX_GEN_BTN_*` enums were removed with the baked button textures (#847) — buttons are procedural `ui_button`
- Profile text is currently static "Profile: P1" — update from `g_settings.profile` if dynamic
- Social icons not implemented (no SVG/texture assets)

## See Also
- [[docs/design/component-library|Component Library]]
- [[docs/architecture/screen-lifecycle|Screen Lifecycle]]
- [[docs/design/specs/_template|Spec Template]]
