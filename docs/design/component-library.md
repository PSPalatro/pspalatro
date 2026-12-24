---
type: doc
status: done
area: project
tags: [component,library]
---

# Component Library — PSPalatro

**Current** — Every reusable UI element, the vocabulary the screen specs are written in.

**Purpose:** Single source of truth for every reusable UI element.
**Applies to:** All screens — each screen spec references these components.

**Generation approaches:**
- **`baked`** — Pre-generated from SVG at build time (`tools/svg2psp.sh` → `make generate-assets`), loaded via `g_tex_handles[TEX_GEN_*]`. Single blit at runtime.
- **`runtime`** — Built as UI tree nodes and drawn each frame. Required for dynamic content.
- **`hybrid`** — Static background baked, dynamic text/value labels overlaid at runtime.

### Generator palette (`tools/generate_ui_assets.py`)

All generated UI assets use this palette, matching the reference Balatro colours:

| Constant | Hex | Usage |
|----------|-----|-------|
| `DARK_PANEL` | `#232629` | Shop containers, modal chrome — the sidebar has its own §6.3 palette |
| `MID_PANEL` | `#2A2E33` | Sub-boxes, score panels |
| `LIGHT_PANEL` | `#3A3E43` | Borders, highlights |
| `SCORE_BADGE` | `#1A1A1A` | Score badge |
| `MONEY_BOX` | `#1F2326` | Money box, shop container |
| `CHIPS_PILL` | `#0066ee` | Chips pill (blue) |
| `MULT_PILL` | `#ef233c` | Mult pill (red) |
| `MULT_PILL_BORDER` | `#643c3c` | Mult pill border |
| `SHOP_CONTAINER_BG` | `#1F2326` | Shop inner panel |
| `SHOP_CONTAINER_BORDER` | `#3E4346` | Shop inner border |
| `SHOP_GREEN` | `#00A859` | Reroll button |
| `SHOP_RED` | `#D2232A` | Next Round button |
| `SHOP_VOUCHER_PURPLE` | `#A62B6E` | Voucher slot |

Spritesheet assets (block_chips, block_mult, score_value_box, separator) are 4× supersampled at 16×16–62×17 tiles, packed into atlas PNGs. The sidebar overlay draw uses single-tile UVs to render only the first tile.

---

## 1. Buttons
- **Generation:** `runtime` (dynamic text + focus state)
- **Baked alternative:** Static background texture + runtime text overlay for button labels

### Standard action button
| Property | Value |
|----------|-------|
| **Type** | `UI_BUTTON` |
| **Min width** | `100px` |
| **Min height** | `26px` |
| **Text size** | `0.7f` |
| **Text color** | `COLOR_TEXT_PRIMARY` (`#FFEEEE`) |
| **Bg texture** | `TEX_ROUNDED_RECT_WHITE` (9-slice) |
| **Border (unfocused)** | 1px `#555555` |
| **Border (focused)** | 1px white round rect + a 3px white halo (`ui_draw_focus_pass`) |
| **Focus scale** | ±3% pulse — `1.0 + 0.03·sin(menu tick·0.1)` |
| **Corner radius** | `4` (`UI_RADIUS_CONTROL`); the node's `corner_r` is the value the 9-slice paints (#2519) |
| **Nav** | `nav_up` / `nav_down` / `nav_left` / `nav_right` |

### Main-menu action tray (documented deviation — #2455)
The four main-menu buttons sit in a single **220×44 tray under the logo** (`ui_menu.c`), not
a stacked modal column: PLAY and COLLECTION are `62×36`, OPTIONS and EXIT are `38×24`. The
tray and the profile/language cards are `#4F6367` (Balatro's `L_BLACK`) with 4 px corners and a
2 px drop shadow; the buttons carry the same corners/shadow and no bevel. Audit
`COMPONENTS-643` finding **C4** flagged the drift, and §8 permits a per-screen override only
when it is written down — so it is recorded here.

| Property | Standard | Main menu | Why it differs |
|----------|----------|-----------|----------------|
| **Width × height** | min `100×26` | `62×36` primary; `38×24` secondary | The row spans the logo's 220 px, so the secondary pair is deliberately below the standard minimum |
| **Text size** | `0.7f` | `0.65f` primary; `0.5f` secondary | The compact pair fits the 38 px buttons; COLLECTION still fits at 0.65f |
| **Focus scale** | ±3% pulse | `1.05f` | Main-menu focus feedback (`src/screen/menu.c`), stated as intentional in `docs/design/specs/main-menu.md` |
| **Corners / shadow** | optional | 4 px corners + 2 px shadow | Matches Balatro's `UIBox_button` (`r=0.1`, `shadow=true`); the tray and cards use `L_BLACK` #4F6367 |

The tray width, the secondary pair's size and the text sizes are the deliberate deltas; the
primary pair and the secondary pair share the tray's corners and shadow.

### In-game action rail (reference construction — #2744)
The in-game rail is a reconstruction of Balatro's `create_UIBox_buttons()`
(`functions/UI_definitions.lua:976-1014`), not a tray: a `7.90 × 1.7988`-reference-unit root
(`166.574 × 37.928 px` at 480 × 272) holding **Play Hand** (blue `#009DFF`), a **Sort Hand**
container (dark `#22222222` fill, 1.581 px `#ECEEF2` outline, no container shadow) with an
orange **Rank** / **Suit** pair, and **Discard** (red `#FE5F55`). Every button carries the
reference's `0.1u` = 2.109 px corners and a 30% black shadow 1.581 px down. `Play Hand` and
`Discard` are 52.713 × 31.603 px; `Rank` and `Suit` are 18.977 × 14.760 px inside the
48.496 × 31.603 px sort container. This replaces the #2744 four-pill deviation (`39×18` verbs,
`29×18` gold sorts, no container), which in turn replaced the old dock bar.

| Property | Standard | The rail | Why it differs |
|----------|----------|----------|----------------|
| **Width × height** | min `100×26` | `52.713×31.603` verbs; `48.496×31.603` sort container with `18.977×14.760` buttons | Reference units (`1u = 272/12.9 = 21.0853 px`) from `create_UIBox_buttons()` and the reference's 22 × 12.9 window fit |
| **Container** | optional tray | Sort Hand container only (`#22222222`, 1.581 px outline, no shadow); root transparent | Reference construction; the root has 0.15u padding and gaps |
| **Corners / shadow** | optional | 2.109 px corners; 30% black shadow 1.581 px down on the four buttons; none on the sort container | `r=0.1`, `shadow=true` on the buttons, `line_emboss=1` on the sort container |
| **Text size** | `0.7f` | `0.47f` verbs, `0.325f` sorts, `0.70f` sort caption | Sizes chosen so the port's BMFont advances match the reference's measured text boxes; verbs are top-aligned at `0.3u` as in the source |
| **Disabled** | grey fill, dim text | `#666666` fill, white ink, unfocusable | Reference `UI.BACKGROUND_INACTIVE` keeps `TEXT_LIGHT` |

The rail is hidden for the whole scoring pass, and the choosing hand band rises to 171..217 so
the reference-fit root (top 223.504) sits the source's 0.3u below the hand. The reference's
optional `play_button_pos` swap is not ported; the default Play / Sort / Discard order is fixed.

### Primary button (PLAY, SELECT)
| Property | Value |
|----------|-------|
| **Same as standard** | + bright colour (`COLOR_PLAY_BLUE` `#10579E` for PLAY) |

### Secondary button (Reroll, Options)
| Property | Value |
|----------|-------|
| **Same as standard** | + muted colour (green `#00A859`, orange `#F08A00`) |

### Danger button (QUIT, Skip Blind, Exit)
| Property | Value |
|----------|-------|
| **Same as standard** | + red colour (`#CC4444`, `#D2232A`) |

### Back button (subpage chrome — audit "pattern 5")
| Property | Value |
|----------|-------|
| **Type** | `ui_create_subpage_back_button(userdata)` — HBOX: `UI_BUTTON` "< Back" + B-button icon |
| **Bg colour** | `COLOR_BACK_AMBER` (`#D97706`) |
| **Button size** | `60×22px` (`min_w=60`, `min_h=22`) |
| **Text** | `"< Back"` (ASCII `<`; the 1-bit font has no `←` glyph, #1753), `COLOR_WHITE`, `text_size=0.65f` |
| **Icon** | `TEX_GEN_B_BUTTON` `14×14` right of the label (skipped when texture unavailable) |
| **Focus** | 1px white border + 3px halo, as the standard button |
| **Activation** | Screen wires `children[0]->on_activate` (the focusable button child) |

### Nav button (Run Info, Options in sidebar)
| Property | Value |
|----------|-------|
| **Width** | `36px` |
| **Height** | `24px` |
| **Text size** | `0.55f` (two lines) |
| **Border radius** | `3` |
| **Icon** | Hardware glyph (Select / Start) |

---

## 2. Panels

### Standard modal panel (all overlays)
- **Generation:** `baked` — `TEX_ROUNDED_RECT_WHITE` (9-slice, generated at boot via `graphics_procedural.c`)
- **Fallback:** `graphics_draw_rounded_solid_quad()` if texture unavailable

| Property | Value |
|----------|-------|
| **Colour** | `COLOR_MODAL_BG` (`0xFF413B2B`; charcoal, `#2B3B41` in RGB) |
| **Border** | `1px` white |
| **Corner radius** | `6` |
| **Shadow offset** | `4` |
| **Shadow colour** | `0x90000000` (subpage panels; other containers default to `0x60000000`) |
| **Min width** | not enforced — `280px` is the reference minimum callers use |
| **Min height** | not enforced — `220px` reference |

### Score badge (sidebar)
| Property | Value |
|----------|-------|
| **Colour** | `#1A1A1A` |
| **Border radius** | `3` |
| **Height** | `18px` |

### Sub-box (Hands, Discards, Ante, Round)
| Property | Value |
|----------|-------|
| **Colour** | `#2A2E33` |
| **Border radius** | `2` |
| **Number container bg** | `#11161B` |

### Money box
| Property | Value |
|----------|-------|
| **Colour** | `#1F2326` |
| **Border radius** | `3` |
| **Text** | `font 14, #F3C828` |

### Blind panel (selection)
| Property | Value |
|----------|-------|
| **Width** | `105px` |
| **Height** | `225px` |
| **Corner radius** | `4` |
| **Emboss** | `2` |
| **Padding** | `{8,8,8,8}` |

---

### Sidebar panel (shared across game phases)
- **Generation:** `runtime` — containers and elements drawn by the component path: a rounded panel fill with a 1 px frame, the four §6.1 bands, and each element as a **9-slice rounded surface tinted with its node colour**. The old 100×272 baked texture is retained behind `SIDEBAR_BAKED=1` as the A/B and rollback, not as the shipped path. Its colours are `sidebar.md` §6.3's sampled palette, **not** the component-library greys above.

| Property | Value |
|----------|-------|
| **Width** | `100px` (`SIDEBAR_W`) |
| **Height** | `272px` |
| **Bg colour** | `#2C3536` (§6.3 `COLOR_SIDEBAR_FILL`) |
| **Bands / tiles** | `#1A2123` (`COLOR_SIDEBAR_BAND_BG`), values `#2B3635` (`COLOR_SIDEBAR_FIELD`) |
| **Frame** | `#3A4E51`, 1 px around the panel and each element (`COLOR_SIDEBAR_FRAME`) |

The four sidebar components above are `hybrid` — a baked box with runtime values overlaid.

## 3. Labels
- **Generation:** `runtime` (dynamic text — always varies)

### Title label
| Property | Value |
|----------|-------|
| **Font role** | `TITLE` (33px) |
| **Text size** | `1.0f` |
| **Colour** | `COLOR_WHITE` |
| **Alignment** | Centred |

### Section header
| Property | Value |
|----------|-------|
| **Font role** | `BODY` |
| **Text size** | `0.85f` |
| **Colour** | `COLOR_WHITE` |
| **Min height** | `18px` |

### Body text
| Property | Value |
|----------|-------|
| **Font role** | `BODY` |
| **Text size** | `0.75f` |
| **Colour** | `COLOR_WHITE` |
| **Min height** | `14px` |

### Sub-label
| Property | Value |
|----------|-------|
| **Font role** | `BODY` |
| **Text size** | `0.5-0.6f` |
| **Colour** | `COLOR_TEXT_DIM` (`#A0A0A0`) |
| **Min height** | `12px` |

---

## 4. Overlays

### Standard backdrop
- **Generation:** `runtime` (single solid quad — negligible cost)

| Property | Value |
|----------|-------|
| **Type** | Full-screen dark overlay |
| **Colour** | `OVERLAY_BACKDROP_COLOR` (`0x88000000`) |
| **Layer** | `OVERLAY_LAYER_BACKDROP` (10) |

### Standard modal
- **Generation:** `baked` — use `TEX_ROUNDED_RECT` 9-slice (generated at boot)

| Property | Value |
|----------|-------|
| **Type** | `VBOX` centred in ZSTACK |
| **Layer** | `OVERLAY_LAYER_MODAL` (11) |
| **Colour** | `COLOR_MODAL_BG` |
| **Border** | `1px` white |
| **Corner radius** | `6` |
| **Shadow offset** | `4` |

### Content layer
| Property | Value |
|----------|-------|
| **Layer** | `OVERLAY_LAYER_CONTENT` (12) |
| **Generation** | `runtime` — dynamic content |

### CRT overlay
- **Generation:** `baked` — SVG → PNG via `tools/svg2psp.sh`, deployed as `crt_overlay.png`, drawn at ~12% opacity over entire frame

---

## 5. Text inputs

### Carousel selector (settings, run config)
- **Generation:** `runtime` (dynamic values + focus state)

| Property | Value |
|----------|-------|
| **Layout** | `← value →` in HBOX |
| **Arrow colour** | Red (`COLOR_BLIND_RED`) |
| **Value text** | `text_size=0.75f` |
| **Dots** | Pagination indicators below |

### Slider (settings)
- **Generation:** `runtime` (dynamic value)

| Property | Value |
|----------|-------|
| **Layout** | Filled bar + empty bar in HBOX |
| **Fill colour** | Red (`COLOR_BLIND_RED`) |
| **Numeric value** | Right of bar, `text_size=0.7f` |

### Checkbox toggle
- **Generation:** `runtime` (state toggle)

| Property | Value |
|----------|-------|
| **Layout** | `label [ ]` in HBOX — the label is the row's, the box sits at its trailing edge |
| **Box size** | `12×12px` |
| **Check mark** | White filled when checked |
| **Colour — on** | `COLOR_ACCENT_BLUE` |
| **Colour — off** | `COLOR_DARK_GREY_2` |
| **Draw** | `UI_OBJECT` with a custom draw func: `draw_checkbox()` (`src/ui/ui_settings.c`), `draw_seeded_checkbox()` (`src/ui/ui_run_setup.c`) |
| **Activation** | `ui_toggle_default_handler` on a `UI_REF_BOOL` ref |

The check mark is two white bars of unequal length meeting at an elbow (short arm down-right, long
arm up-right), drawn as rotated quads inside the box — an X is two *equal* bars and is not this
component. The on/off pair above is the one `docs/design/specs/settings-modal.md` section 4 lists;
`docs/design/specs/run-config.md` records the same pair for the seeded-run checkbox, so the two
implementations agree by construction rather than by coincidence.

---

## 6. Progress bars

### Full-size bar (Stats screen)
- **Generation:** `runtime` (dynamic percentage)

| Property | Value |
|----------|-------|
| **Width** | `80px` |
| **Height** | `10px` |
| **Fill colour** | Blue (`COLOR_STATS_BLUE`) |
| **Bg colour** | `COLOR_DARK_GREY_2` |

### Compact capsule (Collection progress)
- **Generation:** `runtime` (dynamic percentage)

| Property | Value |
|----------|-------|
| **Width** | `60px` |
| **Height** | `8px` |
| **Border radius** | `4` |
| **Fill colour** | Blue (`COLOR_COLL_GREEN` variants) |

---

## 7. Tab bar
- **Generation:** `runtime` (dynamic active state, tabs change per screen)

| Property | Value |
|----------|-------|
| **Type** | `HBOX` at top of modal |
| **Tab width** | Variable, min `60px` |
| **Tab height** | `24px` |
| **Active tab** | White text, red underline triangle |
| **Inactive tab** | Dim text (`COLOR_TEXT_DIM`) |
| **Navigation** | LB/RB (shoulder buttons) |

---

## 8. Agent notes

- Every screen spec references these components by name
- When implementing, create standard components via `ui_create_subpage_*` helpers
- Override specific colours/sizes via node properties if a screen needs variation
- All colours must use named `COLOR_*` constants (never raw hex)
- Button focus border is drawn by `ui_draw_focus_pass()` — ensure it's called

## See Also
- [[docs/design/visual-style-guide|Visual Style Guide]]
- [[docs/architecture/screen-lifecycle|Screen Lifecycle]]
- [[docs/design/specs/_template|Spec Template]]
