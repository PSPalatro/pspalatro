---
type: doc
status: done
area: project
tags: [profile]
---

# Screen: Profile Select

**Current** — Screen: Profile Select.
**Purpose:** Player picks their active profile (save slot) — shown name, wins, and best hand per slot.
**Source:** Original Balatro — profile selector overlay (main menu → profile)
**Build approach:** Overlay tree on `g_overlay_root` via `ui_build_profile_overlay()` + manual buttons

---

## 1. Layout

```
┌──────────────────────────────────────────────────────────┐
│  (dimmed main menu behind)                               │
│                                                          │
│              ┌──────────────────────────────────────┐    │
│              │         Select Profile               │    │
│              │                                      │    │
│              │   ┌──────────────────────────────┐   │    │
│              │   │  P1   W:3   Best: 12,340    │   │    │
│              │   ├──────────────────────────────┤   │    │
│              │   │  P2   W:1   Best: 8,050     │   │    │
│              │   ├──────────────────────────────┤   │    │
│              │   │  P3   W:0   Best: 0         │   │    │
│              │   └──────────────────────────────┘   │    │
│              │                                      │    │
│              │          [ ← Back ]                  │    │
│              └──────────────────────────────────────┘    │
└──────────────────────────────────────────────────────────┘
```

### Coordinates

| Element | X | Y | W | H | Notes |
|---------|---|---|---|---|-------|
| Modal panel | 100 | 40 | 280 | 190 | Centered |
| Title "Select Profile" | 100 | 40 | 280 | 18 | Centered |
| Profile button (P1) | 110 | 70 | 260 | 30 | Blue, `border=1`, focused by default |
| Profile button (P2) | 110 | 104 | 260 | 30 | — |
| Profile button (P3) | 110 | 138 | 260 | 30 | — |
| Active marker | 112 | 70..168 | 4 | 30 | Left edge highlight on active profile |
| Back button | 150 | 196 | 180 | 22 | Amber, centered |

---

## 2. Build

### Root node
- **Type:** `ui_zstack` — created by `ui_show_overlay(OVERLAY_PROFILE)` → `ui_build_profile_overlay()`.
- **Properties:** `expand_w=true`, `expand_h=true`, on `g_overlay_root`.

### Elements

#### 1. Backdrop
- Standard full-screen overlay (`OVERLAY_BACKDROP_COLOR`, layer `OVERLAY_LAYER_BACKDROP`).
- See `../../component-library.md` section 4 (Standard backdrop).

#### 2. Modal panel
- `ui_create_subpage_panel(280, 0)` — centered VBOX, auto height.

#### 3. Title
- `ui_create_subpage_title("Select Profile")`.

#### 4. Profile buttons (PROFILE_COUNT × )
- `ui_button(label, COLOR_BALATRO_BLUE, COLOR_WHITE, 0.85f, PROFILE_UD_BASE + i)` where `PROFILE_UD_BASE = 900`.
- `min_w=260`, `min_h=30`, `expand_w=true`, `border=1`, `focusable=true`.
- Label format: `"%s   W:%d  Best:%d"` from `g_profiles[i].name`, `g_profiles[i].wins`, `g_profiles[i].high_score_hand`.
- **Active profile** (`i == g_settings.profile`): brighter fill + left-edge highlight bar (4px `COLOR_WHITE`).

#### 5. Back button
- `ui_create_subpage_back_button(PROFILE_UD_CLOSE)` (`PROFILE_UD_CLOSE = 903`), `min_w=120`.

### Focus navigation

| Zone | UP | DOWN | CROSS | CIRCLE |
|------|----|------|-------|--------|
| Profile list | prev / wrap | next / wrap | select profile | close |
| Close (idx 3) | P3 | P1 | close | close |

- `PROFILE_COUNT = 3` → list size 3, plus Back = item index 3.
- UP/DOWN via `input_nav_list(&highlighted_item, 4, ±1, wrap=true)`.
- Visual focus must sync the tree (`g_focused_node`/`focused` flag) with `highlighted_item` each frame so the highlight follows the d-pad.

---

## 3. Input

| Button | Action |
|--------|--------|
| UP/DOWN | Move selection (wrap: P1⇄P2⇄P3⇄Back) |
| CROSS | If profile (< PROFILE_COUNT): set `g_settings.profile`, `profile_load()`, `game_save_settings()`, close → main menu. If Back: close → main menu |
| CIRCLE | Close → main menu (no change) |

- On entry the active profile (or P1) is selected by default.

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
| Profile button | `COLOR_BALATRO_BLUE` | `0xFF4488CC` |
| Profile button (active) | `COLOR_BALATRO_BLUE` brightened | — |
| Button text | `COLOR_WHITE` | `0xFFFFFFFF` |
| Active marker | `COLOR_WHITE` | `0xFFFFFFFF` |
| Back button | `COLOR_BACK_AMBER` | `0xFFF08A00` |

---

## 5. Transitions

| From | To | Animation |
|------|----|-----------|
| Main menu (Profile) | Profile overlay | Instant (`ui_show_overlay(OVERLAY_PROFILE)`) |
| Profile (select / close) | Main menu | Instant (`game_return_to_main_menu()` → `ui_hide_overlay()`) |

---

## 6. State variables

| Variable | Type | Purpose |
|----------|------|---------|
| `g_profiles[PROFILE_COUNT]` | `struct Profile[]` | Per-slot name, wins, high scores |
| `g_settings.profile` | int | Active profile index (0..2) |
| `g_game_state.profile.active_profile` | int | Mirrors `g_settings.profile` at runtime |
| `g_game_state.ui_anim.highlighted_item` | int | Focused slot (0..3) |

---

## 7. Agent notes

### Files to modify
- `src/ui/ui.c` — `ui_build_profile_overlay()` (existing): sync tree focus to `highlighted_item`, add active-profile highlight + marker, ensure builder sizes buttons to `min_h=30`.
- `src/input/input_menu.c` — `game_input_update_profile()` (existing): correct (UP/DOWN/CROSS/CIRCLE); add focus sync after nav.
- `src/screen/menu.c` — `ui_update_profile()` (existing) rebuild trigger on wins/active change: extend to any profile stat change.

### Helpers to use
- `ui_create_subpage_panel()` / `ui_create_subpage_title()` / `ui_create_subpage_back_button()`
- `input_nav_list()` for wrap navigation
- `ui_set_focused_node()` / focus-flag sync for visual highlight

### Edge cases
See `../../edge-states.md` section 13 (Profile) — fresh profiles, empty names, active slot.

Additional screen-specific edge cases:
- **Fresh install** — all profiles default `W:0  Best:0`; active = slot 0.
- **Empty name** — `g_profiles[i].name` falls back to `"P1"/"P2"/"P3"` in the button label.
- **Active profile** — always visually distinct; switching persists via `game_save_settings()`.
- **Focus sync** — the tree's `focused` flag must track `highlighted_item`, or the blue button highlight won't move with the d-pad.
- **Overlay rebuild** — `ui_update_profile()` destroys and rebuilds overlay children when profile stats change; rebuilt tree must preserve focus.

## See Also
- [[docs/design/specs/_template|Spec Template]]
- [[docs/architecture/game-systems|Game Systems]]
- [[docs/feature-parity|Feature Parity]]
