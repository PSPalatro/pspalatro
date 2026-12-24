---
type: doc
status: done
area: project
tags: [credits]
---

# Screen: Credits

**Current** — Screen: Credits.
**Purpose:** Attribution — fan recreation disclaimer, original author, port authors, source link, and the homebrew tooling and libraries the port is built with.
**Source:** Original Balatro — CREDITS (Options → Credits)
**Build approach:** `ui_create_subpage_root()` + `ui_create_subpage_panel()` manual tree, two columns, single focusable Back button

---

## 1. Layout

Two columns: the left says what the project is and whose work it builds on,
the right says what it was built with. The single column could not hold the
source link, the homebrew tooling and the library list without dropping the body
below the 6x11 font's legibility floor (#2810).

```
┌──────────────────────────────────────────────────────────┐
│  (dimmed main menu behind)                               │
│      ┌────────────────────────────────────────────┐      │
│      │                                            │      │
│      │   PSP-latro            Built with          │      │
│      │   A PSP fan            PSPSDK and the      │      │
│      │   recreation of        pspdev toolchain    │      │
│      │   Balatro              PSP homebrew        │      │
│      │                        community           │      │
│      │   Original Balatro     PPSSPP emulator     │      │
│      │   by LocalThunk        (hrydgard) and      │      │
│      │   Published by         contributors        │      │
│      │   Playstack                                │      │
│      │                        Libraries           │      │
│      │   PSP port (c) 2026    libvorbis, libogg   │      │
│      │   Shawes               (Xiph.Org)          │      │
│      │   Original PSP port    libzip, zlib,       │      │
│      │   by InternalRegister  bzip2, liblzma      │      │
│      │   and Wheeler, 2025    mbedTLS, newlib     │      │
│      │   Source on GitHub     stb_image,          │      │
│      │                        stb_truetype        │      │
│      │   Assets from          LOVE (love2d.org)   │      │
│      │   Balatro (c)          for the original    │      │
│      │   LocalThunk           game                │      │
│      │   Fan project, not                         │      │
│      │   affiliated with                          │      │
│      │   LocalThunk or                            │      │
│      │   Playstack.                               │      │
│      │                                            │      │
│      │              [ < Back ]                    │      │
│      └────────────────────────────────────────────┘      │
└──────────────────────────────────────────────────────────┘
```

### Coordinates

| Element | Notes |
|---------|-------|
| Modal panel | `ui_create_subpage_panel(440, 234)` — centered on the 480x272 screen |
| Columns row | `ui_hbox(0, 174, 12)`, `expand_w=true`; the 174px height stops a zero-height hbox inflating the panel to 409px |
| Left / right columns | `ui_vbox`, `expand_w=true`, `no_fill=true`; split the panel width evenly |
| Back button | Amber, centered; the only focusable node |

Rows use `min_h=16` for LARGE 0.7 headings and `min_h=10` for BODY 0.7/0.65
lines. Row Y positions are derived by the vbox layout, not declared per line.
The CREDITS title is not drawn: the subpages dropped their titles in #2850.

---

## 2. Build

### Root node
- **Type:** `ui_zstack` — `ui_create_subpage_root()` (backdrop + content).
- **Properties:** `expand_w=true`, `expand_h=true`.

### Elements

#### 1. Backdrop
- Standard full-screen overlay (`OVERLAY_BACKDROP_COLOR`, layer `OVERLAY_LAYER_BACKDROP`).

#### 2. Modal panel
- `ui_create_subpage_panel(440, 234)` — centered VBOX.

#### 3. Columns
- `ui_hbox(0, 174, 12)` with `expand_w=true`; two `ui_vbox(0, 0, 0)` children with
  `expand_w=true` and `no_fill=true`, so the two split the panel width evenly.
  The 174px row height is declared because a zero-height hbox takes the panel's
  remaining height, and the panel's vertical centring then inflated it to 409px
  (off-screen) instead of 234.
- `credits_line()` builds one row: `ui_label`, `halign=UI_ALIGN_CENTER`,
  `min_h=16` + `FONT_ROLE_LARGE` for headings, `min_h=10` otherwise.

| Column | Text | Font | Color |
|--------|------|------|-------|
| Left | PSP-latro | LARGE 0.9 | `COLOR_TITLE_TEXT` |
| Left | A PSP fan recreation of Balatro | BODY 0.7 | `COLOR_BODY_TEXT` |
| Left | Original Balatro by LocalThunk | LARGE 0.7 | `COLOR_TITLE_TEXT` |
| Left | Published by Playstack | BODY 0.7 | `COLOR_BODY_TEXT` |
| Left | PSP port (c) 2026 Shawes | LARGE 0.7 | `COLOR_TITLE_TEXT` |
| Left | Original PSP port by InternalRegister | BODY 0.7 | `COLOR_BODY_TEXT` |
| Left | and Wheeler, 2025 | BODY 0.7 | `COLOR_BODY_TEXT` |
| Left | `pspalatro_source_label()` — "Source on GitHub" or the URL | BODY 0.7 | `COLOR_BODY_TEXT` |
| Left | Assets from Balatro (c) LocalThunk | BODY 0.65 | `COLOR_BODY_TEXT` |
| Left | Fan project, not affiliated with / LocalThunk or Playstack. | BODY 0.65 | `COLOR_SUBTLE_TEXT` |
| Right | Built with | BODY 0.65 | `COLOR_TEXT_DIM` |
| Right | PSPSDK and the pspdev toolchain | BODY 0.7 | `COLOR_BODY_TEXT` |
| Right | PSP homebrew community | BODY 0.7 | `COLOR_BODY_TEXT` |
| Right | PPSSPP emulator (hrydgard) / and contributors | BODY 0.7 | `COLOR_BODY_TEXT` |
| Right | Libraries | BODY 0.65 | `COLOR_TEXT_DIM` |
| Right | libvorbis, libogg (Xiph.Org) | BODY 0.7 | `COLOR_BODY_TEXT` |
| Right | libzip, zlib, bzip2, liblzma | BODY 0.7 | `COLOR_BODY_TEXT` |
| Right | mbedTLS, newlib | BODY 0.7 | `COLOR_BODY_TEXT` |
| Right | stb_image, stb_truetype | BODY 0.7 | `COLOR_BODY_TEXT` |
| Right | LOVE (love2d.org) / for the original game | BODY 0.7 | `COLOR_BODY_TEXT` |

Blank spacer labels fill the gap rows.

#### 4. Back button
- `ui_create_subpage_back_button(900)` — HBOX (button + B-icon). Button `userdata=900`, `on_activate = credits_on_back` → `game_return_to_main_menu()`.
- Only focusable node on screen.

### Source link

`pspalatro_source_label()` lives in `src/project_info.h` and is shared with the
boot splash. `PSP_LATRO_GITHUB_URL` is deliberately empty until the project has
a public handle that is not a person's name; while empty the label reads
"Source on GitHub". Setting the macro to the bare URL updates both screens.

### Focus navigation
- Single focusable node (Back). UP/DOWN call `ui_navigate()` (no-op in effect — Back is the only focusable). CROSS on Back → close; CIRCLE → close.

---

## 3. Input

| Button | Action |
|--------|--------|
| CROSS | If Back focused → `game_return_to_main_menu()` |
| CIRCLE | `game_return_to_main_menu()` (plays `SFX_CANCEL`) |
| UP/DOWN | No-op (single focusable node) |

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
| Title / headings | `COLOR_TITLE_TEXT` | `0xFFDDDDDD` |
| Body lines | `COLOR_BODY_TEXT` | `0xFFAAAAAA` |
| Disclaimer | `COLOR_SUBTLE_TEXT` | `0xFF888888` |
| Back button | `COLOR_BACK_AMBER` | `0xFF0677D9` |

---

## 5. Transitions

| From | To | Animation |
|------|----|-----------|
| Options popup / Main menu (Credits) | Credits | Instant (sub-stage switch) |
| Credits (Back / CIRCLE) | Main menu | Instant via `game_return_to_main_menu()` |

---

## 6. State variables

None — fully static content. The tree lives in the screen-router slot
(`UI_SCREEN_CREDITS`) and is rebuilt on each entry.

---

## 7. Agent notes

### Files to modify
- `src/screen/credits.c` — the shipping builder.
- `src/project_info.h` — the one place the source URL is set.

### Helpers to use
- `ui_create_subpage_root()` / `ui_create_subpage_panel()` / `ui_create_subpage_title()` / `ui_create_subpage_back_button()`

### Edge cases
See `../../edge-states.md` section 14 (Credits).

Additional screen-specific edge cases:
- **No personal handles** — do not put an individual's GitHub account in
  `PSP_LATRO_GITHUB_URL`; the empty macro is the correct state until a project
  handle exists.
- **Text overflow** — each column is 204 px wide; no wrapping on PSP text. The
  longest body line is ~33 characters at 0.65, about 100 px. A URL longer than
  the column must be shortened rather than wrapped.
- **Pool exhaustion** — if the two-column hbox cannot be built, the builder
  falls back to a single-column page that still carries the attribution and the
  source line; it must never omit "Not affiliated".
- **Fan disclaimer** — keep both lines; they are the legal basis for the fan project.

---

## 8. Interaction rules (modal behavior)

- Modal blocks the main menu behind it (backdrop). Any CROSS/CIRCLE dismisses to the main menu.
- START does nothing on Credits (no pause/options in menu stage).

## See Also
- [[docs/design/specs/_template|Spec Template]]
- [[docs/architecture/game-systems|Game Systems]]
- [[docs/feature-parity|Feature Parity]]
