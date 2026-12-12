---
type: doc
status: done
area: project
tags: [pause,overlay]
---

# Screen: Pause Overlay

**Current** — Screen: Pause Overlay.
**Purpose:** Suspend the run — show seed, continue, open settings, restart run, return to main menu, or exit.
**Source:** Original Balatro — PAUSED modal (START)
**Build approach:** `ui_create_subpage_root()` + `ui_create_subpage_panel()` manual tree; `g_pause_root` overlay tree drawn on `LAYER_PAUSE`

---

## 1. Layout

```
┌──────────────────────────────────────────────────────────┐
│  (base stage — INGAME/BLINDS/SHOP — dimmed behind)       │
│                                                          │
│                     ┌──────────────────────────┐         │
│                     │         PAUSED            │         │
│                     │   Seed: abc123            │         │
│                     │                           │         │
│                     │   ┌────────────────────┐  │         │
│                     │   │  Continue          │  │         │
│                     │   │  Settings          │  │         │
│                     │   │  Restart Run       │  │         │
│                     │   │  Main Menu         │  │         │
│                     │   │  Exit Game         │  │         │
│                     │   └────────────────────┘  │         │
│                     │                           │         │
│                     │   [X] Select   [O] Back   │         │
│                     └──────────────────────────┘         │
└──────────────────────────────────────────────────────────┘
```

### Coordinates

| Element | X | Y | W | H | Notes |
|---------|---|---|---|---|-------|
| Modal panel | 100 | 26 | 280 | 220 | Spec min 280×220 (was `SCREEN_HEIGHT - 80` = 192; fixed by #804). Y positions below are content-driven via `layout_vbox` and drift from this table |
| Title "PAUSED" | 100 | 40 | 280 | 24 | Centered, `margin[3]=8` |
| Seed label | 100 | 68 | 280 | 14 | Dim, `userdata=6001` |
| Continue button | 112 | 94 | 256 | 28 | Primary, `userdata=4000`, focused by default |
| Settings button | 112 | 124 | 256 | 28 | `userdata=315` |
| Restart Run button | 112 | 154 | 256 | 28 | `userdata=4001` |
| Main Menu button | 112 | 184 | 256 | 28 | `userdata=4002` |
| Exit Game button | 112 | 214 | 256 | 28 | `userdata=4003` |
| Footer hint | 100 | 232 | 280 | 12 | "[X] Select   [O] Back", centered, dim |

---

## 2. Build

### Root node
- **Type:** `ui_zstack` — `ui_create_subpage_root()`, held in `g_pause_root`.
- **Properties:** `expand_w=true`, `expand_h=true`.

### Elements

#### 1. Backdrop
- Standard full-screen overlay (`OVERLAY_BACKDROP_COLOR`, layer `OVERLAY_LAYER_BACKDROP`).

#### 2. Modal panel
- `ui_create_subpage_panel(280, 220)`.

#### 3. Title
- `ui_create_subpage_title("PAUSED")`, `min_h=24`, `margin[3]=8`.

#### 4. Seed label
- `ui_create_subpage_label("", COLOR_TEXT_DIM, 1.0f)`, `userdata=6001`.
- Text: `"Seed: %s"` when `g_game_state.run.seed[0]` set, empty otherwise.

#### 5. Action buttons (5)
`ui_button(label, color, COLOR_WHITE, 0.7f, userdata)` — `expand_w=true`, `min_h=28`, `halign/valign=CENTER`, `layer=OVERLAY_LAYER_CONTENT`. Per-index colours (aligned with `userdata`): Continue 4000 + Settings 315 → `COLOR_BUTTON_PRIMARY`; Restart Run 4001 + Main Menu 4002 → `COLOR_BUTTON_GREY`; Exit Game 4003 → `COLOR_BUTTON_DANGER`.

| Label | userdata | Action |
|-------|----------|--------|
| Continue | 4000 | Resume → `game_go_to_stage(previous_stage, previous_sub_stage)` |
| Settings | 315 | Open settings sub-overlay (`g_pause_show_settings=true`) |
| Restart Run | 4001 | `game_restart_game()` |
| Main Menu | 4002 | Restore wealth, → MENU_DEFAULT, hide overlay |
| Exit Game | 4003 | Exit app (`hal_kernel_exit_game()`) |

#### 6. Footer hint
- `ui_create_subpage_label("[X] Select   [O] Back", COLOR_TEXT_DIM, 1.0f)`, `margin[2]=4`.

### Focus navigation

| Zone | UP | DOWN | CROSS | CIRCLE |
|------|----|------|-------|--------|
| 5-button list | prev / wrap | next / wrap | activate | resume |

- Continue (index 0) is default focus on entry (`highlighted_item=0` set by the pause trigger).
- UP/DOWN via `input_nav_list(&highlighted_item, 5, ±1, wrap=true)`.
- Tree focus sync in `ui_update_pause_overlay()` maps `highlighted_item` → button `focused` flag (Continue→4000, Settings→315, Restart→4001, Main Menu→4002, Exit→4003).

### Settings sub-overlay
- While `g_pause_show_settings` is true, `ui_settings_draw()` renders over the paused backdrop.
- CIRCLE returns to the pause menu via `ui_pause_back_to_pause()`; focus returns to Settings (index 1).

---

## 3. Input

Routed through `game_input_update_pause_overlay()` — this runs exclusively because `LAYER_PAUSE` short-circuits the whole input dispatcher.

| Button | Action |
|--------|--------|
| UP/DOWN | Move selection (wrap) |
| CROSS | Activate focused item (see table) |
| CIRCLE | Resume → `game_go_back_to_previous_stage()` |
| START | No-op (already paused) |
| (sub-overlay) CIRCLE | Return to pause menu |

---

## 4. Visual styling

| Property | Value |
|----------|-------|
| **Background** | Dimmed base stage (OVERLAY_BACKDROP_COLOR) |
| **Modal** | Dark charcoal, corner_r=6, shadow_offset=4, 1px white border |
| **CRT overlay** | Yes (behind modal) |
| **Vignette** | Yes |

### Colors

| Role | Constant | Hex |
|------|----------|-----|
| Modal bg | `COLOR_DARK_GREY` | `0xFF666666` |
| Button | `COLOR_BUTTON_PRIMARY` | `0xFF55AADD` (gold/amber) |
| Button text | `COLOR_WHITE` | `0xFFFFFFFF` |
| Seed / footer | `COLOR_TEXT_DIM` | `0xFF888888` |

---

## 5. Transitions

- **See:** animation-timing.md section 1 — only a **stage change** slides a pane (#1676); a same-stage `sub_stage` switch does not and is masked by the #844 black-out instead

| From | To | Animation |
|------|----|-----------|
| INGAME/BLINDS/SHOP (START) | Pause overlay | No pane slide — a same-stage `sub_stage` write (`game_input_update_pause_trigger()`, `src/game_input.c:81`) → `LAYER_PAUSE`; the #844 mask carries it (0.15s black-out, `src/game_state.c:827`, then a 0.18s reveal, `src/game_state.c:817`) (animation-timing.md section 1) |
| Pause (Continue/CIRCLE) | Base stage | No pane slide — CROSS resumes via `game_go_to_stage(previous_stage, previous_sub_stage)` (`src/input/input_pause.c:34`), masked by the #844 black-out; CIRCLE restores the saved stage directly (`game_go_back_to_previous_stage()`, `src/game_state.c:511`), a cut. No overlay fade either way (animation-timing.md sections 1-2) |
| Pause → Settings sub-overlay | Settings | Instant toggle (`g_pause_show_settings`) |
| Pause → Restart Run | Main menu (run reset) | Cut — `game_restart_game()` (`src/input/input_pause.c:40`) writes `GAME_STAGE_MENU` + `GAME_SUBSTAGE_MENU_DEFAULT` directly (`game_init_logic()`, `src/game_state.c:244`). Same destination as Pause → Main Menu, but the run state is reset |
| Pause → Main Menu | Main menu | Pane slide — a **stage change** (INGAME/BLINDS/SHOP → MENU): `game_go_to_stage(GAME_STAGE_MENU, GAME_SUBSTAGE_MENU_DEFAULT)` (`src/input/input_pause.c:44`), with the pause overlay hidden immediately (`src/input/input_pause.c:45`). Not a cut (animation-timing.md section 1) |
| Pause → Exit Game | App exit | `hal_kernel_exit_game()` |

---

## 6. State variables

| Variable | Type | Purpose |
|----------|------|---------|
| `g_pause_root` | `UINode*` | Overlay tree root |
| `g_pause_show_settings` | bool | Pause menu vs settings sub-overlay |
| `g_game_state.run.seed` | char[] | Seed string for the seed line |
| `g_game_state.ui_anim.highlighted_item` | int | Focused pause item (0-4) |
| `g_game_state.stage_state.previous_*` | — | Resume target (set by `game_go_to_stage`) |

---

## 7. Agent notes

### Files to modify
- `src/screen/pause.c` — `ui_build_pause_overlay()`, `ui_update_pause_overlay()`, `ui_pause_back_to_pause()` (all present). Fix "Exit Game" to actually exit.
- `src/input/input_pause.c` — `game_input_update_pause_overlay()` (present). Settings sub-overlay currently handles only CIRCLE — wire UP/DOWN/CROSS for the settings controls, or explicitly document settings-as-view-only.

### Helpers to use
- `ui_create_subpage_root()` / `ui_create_subpage_panel()` / `ui_create_subpage_title()` / `ui_create_subpage_label()`
- `input_nav_list()`

### Edge cases
See `../../edge-states.md` section 15 (Pause) and section 11 (Overlays) — no-save-slot, no-seed, settings defaults.

Additional screen-specific edge cases:
- **No seed** — seed line renders empty (hidden).
- **Settings first visit / all defaults** — values render at defaults; no persistence surprises (see edge-states §11).
- **Restart Run** — wipes run state via `game_restart_game()`; overlay trees (`g_pause_root`, `g_runinfo_root`) must be torn down in the restart (see `game_restart_game()` in `game_state.c`).
- **Exit Game** — must terminate the app; today it returns to the menu (duplicates Main Menu). Decide: exit via `hal_kernel_exit_game()`, or drop the item to match Balatro's 4-item pause.

---

## 8. Interaction rules (modal behavior)

- Pause blocks ALL other input (the `LAYER_PAUSE` gate in `game_input_update()` returns before any zone handler fires) — no card play, no navigation while paused.
- The base stage stays visible, dimmed behind the backdrop.
- CIRCLE from any pause state resumes the run (sub-overlay CIRCLE returns to pause menu first).

## See Also
- [[docs/design/specs/_template|Spec Template]]
- [[docs/architecture/game-systems|Game Systems]]
- [[docs/feature-parity|Feature Parity]]
