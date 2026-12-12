---
type: doc
status: done
area: project
tags: [settings,modal]
---

# Screen: Settings Modal

**Current** — Screen: Settings Modal.
**Purpose:** Inline settings overlay — adjust game, video, graphics, and audio preferences.
**Source:** Original Balatro JSON — `screen_state.current_menu = "Options → Settings"`
**Build approach:** `ui_create_subpage_panel()` + manual tree

---

## 1. Layout

```
┌──────────────────────────────────────────────────────────┐
│  (dimmed main menu behind)                               │
│                                                          │
│              ┌────────────────────────┐                  │
│              │  [Game][Video][Gfx][Audio] │  ← tab bar   │
│              │                        │                  │
│              │  Game Speed  ◀ 1  ▶    │                  │
│              │  Button Pos  ◀ Play ▶  │                  │
│              │              ●●        │                  │
│              │  Screenshake ▓▓▓▓░░ 50 │                  │
│              │  High Contrast   [ ]   │                  │
│              │  Reduced Motion  [ ]   │                  │
│              │                        │                  │
│              │      [ ← Back ]       │  ← orange        │
│              └────────────────────────┘                  │
└──────────────────────────────────────────────────────────┘
```

### Coordinates

| Element | X | Y | W | H | Notes |
|---------|---|---|---|---|-------|
| Modal panel | 80 | 16 | 320 | 240 | Centered, dark charcoal, corner_r=6 |
| Tab bar | 90 | 26 | 300 | 20 | HBOX of LABEL nodes |
| Game tab | 90 | 26 | 70 | 20 | Active — red underline |
| Video tab | 164 | 26 | 70 | 20 | Inactive — grey |
| Graphics tab | 238 | 26 | 70 | 20 | Inactive — grey |
| Audio tab | 312 | 26 | 70 | 20 | Inactive — grey |
| Game Speed row | 90 | 52 | 300 | 18 | Label + carousel |
| Button Position row | 90 | 74 | 300 | 18 | Label + carousel |
| Screenshake row | 90 | 96 | 300 | 18 | Label + slider bar |
| High Contrast row | 90 | 118 | 300 | 18 | Label + checkbox |
| Reduced Motion row | 90 | 140 | 300 | 18 | Label + checkbox |
| Back button | 160 | 200 | 160 | 28 | Orange, centered, userdata=0 |

### Tab content pages (same panel, swapping visible children)

Each tab shows 4-5 rows of controls. All tabs share the Back button.

---

## 2. Build

### Root node
- **Type:** `ui_zstack` (backdrop + modal)
- **Properties:** `expand_w=true`, `expand_h=true`
- See `../../component-library.md` section 4 "Standard modal" for backdrop + modal panel

### Elements (layered inside modal VBOX)

#### 1. Tab bar
- See `../../component-library.md` section 7 "Tab bar"
- Tabs: Game (active, userdata=0), Video (userdata=1), Graphics (userdata=2), Audio (userdata=3)
- Active tab underline: `graphics_draw_solid_quad(x, y+h-2, w, 2, COLOR_BLIND_RED)` in post_build

#### 2. Game tab controls (shown when `g_settings.settings_tab == 0`)

All controls follow `../../component-library.md` section 5 patterns. Row labels use the "Section header" pattern (section 3, `text_size=0.65f`, `COLOR_WHITE`).

| Row label | Component | Details |
|-----------|-----------|---------|
| "Game Speed" | Carousel selector | 4 positions (1-4), ref: `&g_settings.speed`, 4 pagination dots |
| "Button Position" | Carousel selector | 2 values: "Play/Discard" ↔ "Discard/Play" |
| "Screenshake" | Slider | 10 segments (0-10), ref: `&g_settings.screen_shake` |
| "High Contrast Cards" | Checkbox toggle | ref: `&g_settings.high_contrast` |
| "Reduced Motion" | Checkbox toggle | ref: `&g_settings.reduced_motion` |

#### 3. Video tab controls (shown when `g_settings.settings_tab == 1`)

| Row label | Component | Details |
|-----------|-----------|---------|
| CRT Effect | Checkbox toggle | ref: `&g_settings.crt_effect` |
| ~~V-Sync~~ | — | PSP N/A: vsync is always on via display callback |
| ~~Brightness~~ | — | PSP N/A: no user-mode brightness API in PSPSDK |

#### 4. Graphics tab controls (shown when `g_settings.settings_tab == 2`)

| Row label | Component | Details |
|-----------|-----------|---------|
| ~~Card Quality~~ | — | PSP N/A: VRAM constraints prevent multi-resolution textures |
| Particle Effects | Checkbox toggle | ref: `&g_settings.move_cards` |

#### 5. Audio tab controls (shown when `g_settings.settings_tab == 3`)

| Row label | Component | Details |
|-----------|-----------|---------|
| Master Volume | Slider | ref: `&g_settings.master_volume`, format `"%d/10"` |
| Music Volume | Slider | ref: `&g_settings.music_volume`, format `"%d/10"` |
| SFX Volume | Slider | ref: `&g_settings.sfx_volume`, format `"%d/10"` |

#### 6. Back button
- See `../../component-library.md` section 1 "Standard action button"
- Text: "← Back", userdata: 0
- Color: `COLOR_BACK_ORANGE` (#FF8844)
- Action: `game_return_to_main_menu()` (or return to options popup)

### Tab visibility management

4 VBOX groups (one per tab), `visible` set based on `g_settings.settings_tab`:
- `g_settings.settings_tab == 0` → Game tab visible, others hidden
- `g_settings.settings_tab == 1` → Video tab visible, others hidden
- `g_settings.settings_tab == 2` → Graphics tab visible, others hidden
- `g_settings.settings_tab == 3` → Audio tab visible, others hidden

---

## 3. Input

- See `../../input-matrix.md`
- Exceptions: LB/RB = previous/next tab (`g_settings.settings_tab--` / `++`, wrap 0-3)

---

## 4. Visual styling

- Modal/backdrop: See `../../component-library.md` section 2 "Standard modal panel" / section 4 "Standard backdrop"
- Tab bar: See `../../component-library.md` section 7 "Tab bar"
- CRT overlay + vignette: Yes (behind modal, main menu visible)

### Colors

| Role | Constant | Hex |
|------|----------|-----|
| Modal bg | `COLOR_DARK_GREY` | `0xFF666666` |
| Modal border | `COLOR_WHITE` | `0xFFFFFFFF` |
| Active tab text | `COLOR_WHITE` | `0xFFFFFFFF` |
| Inactive tab text | `COLOR_TEXT_DIM` | `0xFF888888` |
| Active tab underline | `COLOR_BLIND_RED` | `0xFFCC4444` |
| Carousel arrow | `COLOR_BLIND_RED` | `0xFF4444FF` |
| Slider fill | `COLOR_BLIND_RED` | `0xFF4444FF` |
| Slider empty | `COLOR_PANEL_BG` | `0xFF333333` |
| Checkbox on | `COLOR_ACCENT_BLUE` | `0xFFE0A82B` |
| Checkbox off | `COLOR_DARK_GREY_2` | `0xFF444444` |
| Back button | `COLOR_BACK_ORANGE` | `0xFF4488FF` |

---

## 5. Transitions

- See `../../animation-timing.md` section 2 "Overlay animations" — no entrance animation: the panel is its own full-screen root and paints its own chrome (`ui_build_settings_screen()`, `src/ui/ui_settings.c:744`). The "standard spring fade-in/out (0.3s/0.2s)" this line used to claim was never shipped — the container's show/hide is instant by design
- Tab switch: Instant (children visible toggle, no animation)

---

## 6. State variables

| Variable | Type | Purpose |
|----------|------|---------|
| `g_settings.settings_tab` | int | Active tab index (0-3) |
| `g_settings.speed` | int | Game speed (1-4) |
| `g_settings.crt_effect` | bool | CRT overlay toggle |
| `g_settings.screen_shake` | int | Screenshake intensity (0-10) |
| `g_settings.master_volume` | int | Master volume (0-10) |
| `g_settings.music_volume` | int | Music volume (0-10) |
| `g_settings.sfx_volume` | int | SFX volume (0-10) |
| `g_settings.high_contrast` | bool | High contrast cards (add to Settings struct) |
| `g_settings.reduced_motion` | bool | Reduced motion (add to Settings struct) |

---

## 7. Agent notes

### Files to create/modify
- `src/ui/ui_settings.c` — rewrite to tabbed layout with ScreenDef approach
- `src/types.h` — add `high_contrast` and `reduced_motion` fields to `struct Settings`

### Helpers to use
- `ui_create_subpage_panel(320, 240)` for modal container
- `ui_toggle_default_handler` for checkbox toggles
- `on_int_cycle` for carousel/slider increment (pattern in ui_settings.c)
- `ui_create_subpage_label` for row labels
- `graphics_draw_solid_quad` for slider segments and tab underline

### Edge cases
- Tab with no focusable controls: skip navigation
- Slider wraps at both ends (0→10→0 via `on_int_cycle`)
- Carousel arrows should be focusable only when their tab is active
- Setting changes persist to save file via `game_save_settings()`
- Audio tab sliders use existing volume fields; no audio init needed yet

## See Also
- [[docs/design/component-library|Component Library]]
- [[docs/architecture/screen-lifecycle|Screen Lifecycle]]
- [[docs/design/specs/_template|Spec Template]]
