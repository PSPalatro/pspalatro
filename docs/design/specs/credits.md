---
type: doc
status: done
area: project
tags: [credits]
---

# Screen: Credits

**Current** — Screen: Credits.
**Purpose:** Attribution — fan recreation disclaimer, original author, port team, and tech credits.
**Source:** Original Balatro — CREDITS (Options → Credits)
**Build approach:** `ui_create_subpage_root()` + `ui_create_subpage_panel()` manual tree, single focusable Back button

---

## 1. Layout

```
┌──────────────────────────────────────────────────────────┐
│  (dimmed main menu behind)                               │
│                                                          │
│              ┌──────────────────────────────────────┐    │
│              │           CREDITS                     │    │
│              │                                      │    │
│              │         PSPalatro                     │    │
│              │   A PSP fan recreation of Balatro     │    │
│              │                                      │    │
│              │   Original Balatro by LocalThunk      │    │
│              │                                      │    │
│              │   PSP port (c) 2026 Shawes       │    │
│              │                                      │    │
│              │  Original PSP port by InternalRegister│    │
│              │           and Wheeler, 2025          │    │
│              │                                      │    │
│              │        Powered by PSPSDK              │    │
│              │  Assets from Balatro (c) LocalThunk   │    │
│              │                                      │    │
│              │  This is a fan project. Not affiliated│    │
│              │  with LocalThunk or Playstack.        │    │
│              │                                      │    │
│              │          [ ← Back ]                   │    │
│              └──────────────────────────────────────┘    │
└──────────────────────────────────────────────────────────┘
```

### Coordinates

| Element | X | Y | W | H | Notes |
|---------|---|---|---|---|-------|
| Modal panel | 80 | 18 | 320 | 236 | Centered |
| Title "CREDITS" | 80 | 18 | 320 | 18 | Centered, large font |
| Line: PSPalatro | 80 | 44 | 320 | 14 | Centered, large font, white |
| Line: tagline | 80 | 60 | 320 | 14 | Centered, body, grey |
| Line: gap | 80 | 74 | 320 | 12 | — |
| Line: Original Balatro by LocalThunk | 80 | 88 | 320 | 14 | Centered, large, white |
| Line: gap | 80 | 102 | 320 | 12 | — |
| Line: PSP port (c) 2026 Shawes | 80 | 116 | 320 | 14 | Centered, large, white |
| Line: gap | 80 | 130 | 320 | 12 | — |
| Line: Original PSP port by InternalRegister | 80 | 144 | 320 | 14 | Centered, body, grey |
| Line: and Wheeler, 2025 | 80 | 158 | 320 | 14 | Centered, body, grey |
| Line: gap | 80 | 172 | 320 | 12 | — |
| Line: Powered by PSPSDK | 80 | 186 | 320 | 14 | Centered, body, grey |
| Line: Assets from Balatro (c) LocalThunk | 80 | 200 | 320 | 14 | Centered, body, grey |
| Line: gap | 80 | 214 | 320 | 12 | — |
| Line: fan disclaimer 1 | 80 | 228 | 320 | 14 | Centered, subtle |
| Line: fan disclaimer 2 | 80 | 242 | 320 | 14 | Centered, subtle |
| Back button | 190 | 266 | 100 | 22 | Amber, centered |

The Y column is the original design intent. The shipped screen lays the lines out as a VBOX
flow, 12 px per line, in a 320x240 panel and carries no "CREDITS" title, so the flow is the
authority and two credits lines were added in #2860 without re-cutting this table.

---

## 2. Build

### Root node
- **Type:** `ui_zstack` — `ui_create_subpage_root()` (backdrop + content).
- **Properties:** `expand_w=true`, `expand_h=true`.

### Elements

#### 1. Backdrop
- Standard full-screen overlay (`OVERLAY_BACKDROP_COLOR`, layer `OVERLAY_LAYER_BACKDROP`).

#### 2. Modal panel
- `ui_create_subpage_panel(320, 0)` — centered VBOX, auto height.

#### 3. Title
- `ui_create_subpage_title("CREDITS")`.

#### 4. Credit lines
Static `ui_label` nodes, `halign=UI_ALIGN_CENTER`, `min_h=12` (legacy used 14). Heading lines (project name, original author, port owner) get `FONT_ROLE_LARGE`; body lines `FONT_ROLE_BODY`.

| Line | Text | Font | Color |
|------|------|------|-------|
| 1 | PSPalatro | LARGE | `COLOR_TITLE_TEXT` |
| 2 | A PSP fan recreation of Balatro | BODY | `COLOR_BODY_TEXT` |
| 4 | Original Balatro by LocalThunk | LARGE | `COLOR_TITLE_TEXT` |
| 6 | PSP port (c) 2026 Shawes | LARGE | `COLOR_TITLE_TEXT` |
| 8 | Original PSP port by InternalRegister | BODY | `COLOR_BODY_TEXT` |
| 9 | and Wheeler, 2025 | BODY | `COLOR_BODY_TEXT` |
| 11 | Powered by PSPSDK | BODY | `COLOR_BODY_TEXT` |
| 12 | Assets from Balatro (c) LocalThunk | BODY | `COLOR_BODY_TEXT` |
| 14-15 | This is a fan project. Not affiliated / with LocalThunk or Playstack. | BODY | `COLOR_SUBTLE_TEXT` |

Blank spacer labels fill the gap rows.

#### 5. Back button
- `ui_create_subpage_back_button(900)` — HBOX (button + B-icon). Button `userdata=900`, `on_activate = credits_on_back` → `game_return_to_main_menu()`.
- Only focusable node on screen.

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

None — fully static content. `g_credits_root` holds the tree (built once, reused across visits).

---

## 7. Agent notes

### Files to modify
- `src/screen/credits.c` — remove the unused `ui_build_credits()` (overlay-root variant) and unused `game_input_update_credits()`; keep the `g_credits_root` legacy builder as the single path, or collapse to one builder. Wire `game_input_update_menu_credits()` (input_menu.c) as the sole input path.

### Helpers to use
- `ui_create_subpage_root()` / `ui_create_subpage_panel()` / `ui_create_subpage_title()` / `ui_create_subpage_back_button()`

### Edge cases
See `../../edge-states.md` section 14 (Credits).

Additional screen-specific edge cases:
- **Single builder** — two builders exist today (`ui_build_credits` + `ui_build_credits_legacy`); `game_draw_credits()` only uses the legacy one. Consolidate to avoid divergent trees.
- **Text overflow** — longest line ("Assets from Balatro (c) LocalThunk") must fit the 320px panel at `text_size=0.6-0.7f`; no wrapping on PSP text.
- **Fan disclaimer** — keep both lines; they are the legal basis for the fan project.

---

## 8. Interaction rules (modal behavior)

- Modal blocks the main menu behind it (backdrop). Any CROSS/CIRCLE dismisses to the main menu.
- START does nothing on Credits (no pause/options in menu stage).

## See Also
- [[docs/design/specs/_template|Spec Template]]
- [[docs/architecture/game-systems|Game Systems]]
- [[docs/feature-parity|Feature Parity]]
