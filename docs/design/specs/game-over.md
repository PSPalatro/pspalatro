---
type: doc
status: done
area: project
tags: [game,over]
---

# Screen: Game Over

**Current** — Screen: Game Over.
**Purpose:** Show run statistics, defeat details, and offer new run / main menu options after losing.
**Source:** `GAME_STAGE_GAME_OVER`, `game_go_to_stage(INGAME, INGAME_LOST)` → `SUBSTAGE_INGAME_LOST`
**Build approach:** Manual tree (src/screen/endgame.c) + subpage panel

---

## 1. Layout

```
┌──────────────────────────────────────────────────┐
│          ┌──────────────────────────┐             │
│          │       GAME OVER         │             │  ← red pixel font
│          │                          │             │
│          │  Best Hand       5,022   │             │
│          │  Most Played    Flush(13)│             │
│          │  Cards Played         146│             │
│          │  Cards Discarded       97│             │
│          │  Cards Purchased       18│             │
│          │  Times Rerolled         0│             │
│          │  New Discoveries        2│             │
│          │  Ante                   5│             │
│          │  Round                 14│             │
│          │                          │             │
│          │  Seed PI9729W7  [Copy]   │             │
│          │                          │             │
│          │  Defeated By            │             │
│          │    Big Blind    🟡       │             │
│          │                          │             │
│          │  [  New Run  ]          │             │  ← focused
│          │  [ Main Menu ]          │             │
│          │                          │             │
│          └──────────────────────────┘             │
│                                                   │
│  Background: the run-end wash, failed run details │
│  "Big Blind — 15919/16500" behind modal           │
└──────────────────────────────────────────────────┘
```

### Coordinates

| Element | X | Y | W | H | Notes |
|---------|---|---|---|---|-------|
| Background overlay | 0 | 0 | 480 | 272 | The run-end wash — `#FE5F55` @ 80% on a loss, `#4F6367` @ 80% on a win (see §4) |
| Modal panel | center | center | 320 | 270 | Dark charcoal rounded rect with 1px white border |
| Title "GAME OVER" | center | 8 | auto | 22 | `COLOR_TEXT_RED`, large pixel font, black outline |
| Ante stat | 26 | 36 | auto | 12 | N=2, `COLOR_WHITE`, 0.75f |
| Round stat | 26 | 50 | auto | 12 | N=3 |
| Best Hand stat | 26 | 64 | auto | 12 | N=4, from `g_high_scores.best_hand_score` |
| Cards Played stat | 26 | 78 | auto | 12 | N=5, from `g_game_state.stats.cards_played` |
| Hands Played stat | 26 | 92 | auto | 12 | N=6, from `g_game_state.run.total_hands` |
| Discarded stat | 26 | 106 | auto | 12 | N=7 |
| Purchased stat | 26 | 120 | auto | 12 | N=8 |
| Jokers stat | 26 | 134 | auto | 12 | N=9 |
| Skipped stat | 26 | 148 | auto | 12 | N=10 |
| Rerolled stat | 26 | 162 | auto | 12 | N=11 |
| Seed label | 26 | 180 | auto | 14 | `"Seed PI9729W7"` |
| [Copy] button | 190 | 180 | 50 | 14 | Blue, inline |
| Defeated By label | 26 | 200 | auto | 12 | `"Defeated By"` |
| Blind name + chip | 26 | 214 | auto | 14 | e.g. `"Big Blind"` + yellow chip icon |
| New Run button | center | 236 | 120 | 28 | Bright red, focused, userdata=50 |
| Main Menu button | center | 264 | 120 | 28 | Bright red, idle, userdata=51 |

#### Stat line IDs (for update loop)

| Stat | userdata | Source |
|------|----------|--------|
| Ante | 2 | `g_game_state.run.ante` |
| Round | 3 | `g_game_state.run.round` |
| Best Hand | 4 | `g_high_scores.best_hand_score` |
| Cards Played | 5 | `g_game_state.stats.cards_played` |
| Hands Played | 6 | `g_game_state.run.total_hands` |
| Discarded | 7 | `g_game_state.stats.cards_discarded` |
| Purchased | 8 | `g_game_state.stats.cards_purchased` |
| Joker count | 9 | `g_game_state.jokers.joker_count` |
| Skipped | 10 | `g_game_state.run.skips` |
| Rerolled | 11 | `g_game_state.stats.times_rerolled` |
| Title | 502 | `"GAME OVER"` (or `"YOU WIN"`) |

---

## 2. Build

### Root node
- **Type:** Manual tree via `ui_create_subpage_root()` + `ui_create_subpage_panel()`
- **Entry point:** `game_draw_end_game_info(title, color)` in `src/screen/endgame.c`

### Elements (ordered by z-index)

#### 1. Background
- **Type:** Direct draw
- **Function:** `game_draw_animated_background()` with the in-game tune — the endgame
  panel is a **substage of INGAME**, so the stage background is still the in-game
  vortex, not a run-end fill
- **Overlay:** the run-end wash — the panel root's own backdrop node, coloured from
  the outcome by `ui_build_endgame_panel(bool won)` (see §4). One full-screen layer
  with the panel above it; nothing is drawn under a second dim (#2453)
- **Defeat detail text behind modal:** Score achieved vs target, remaining jokers, deck count

#### 2. Modal panel
- **Type:** Subpage container via `ui_create_subpage_panel(pw=320, ph=270)`
- **Color:** `COLOR_DARK_GREY` (dark charcoal)
- **Border:** 1px white inner stroke
- **Position:** Centered

##### 3. Title
- **Type:** `LABEL`
- **Text:** `"GAME OVER"` (dynamic — also used for `"YOU WIN"`)
- **Color:** `COLOR_TEXT_RED`
- **Text size:** `1.0f` (pulses to 1.08f on YOU WIN)
- **Font:** `FONT_ROLE_LARGE` (pixel font)
- **Shadow:** Black outline via `COLOR_TEXT_SHADOW2`
- **Position:** `{halign=center, min_h=22}`
- **userdata:** `502`

##### 4. Stat lines (compact, ~12px each)
- **Type:** `LABEL` (9 lines)
- **Text size:** `0.75f`
- **Color:** `COLOR_WHITE`
- **Position:** Each `expand_w=true, min_h=12`
- **userdata:** 2–11 (see section 1)
- **Format strings:** `"Ante: %d"`, `"Round: %d"`, `"Best Hand: $%g"`, `"Cards Played: %d"`, etc.

##### 5. Seed + Copy zone
- **Type:** HBOX
- **Seed label:** `"Seed PI9729W7"`, `COLOR_WHITE`, 0.75f
- **Copy button:** Blue, `"Copy"`, inline — copies seed to profile save slot

##### 6. Defeated By zone
- **Type:** VBOX
- **Label:** `"Defeated By"`, `COLOR_WHITE`, 0.7f
- **Blind name + chip:** `g_game_util_get_blind_name()`, e.g. `"Big Blind"` + yellow chip icon

##### 7. Button row
- **Type:** `HBOX`, gap `10`, centered
- **Size:** `pw - 24 = 296` × `28`

###### New Run button
- **Type:** `BUTTON`
- **Text:** `"New Run"`
- **Color:** `COLOR_TEXT_RED` (bright red)
- **Text color:** `COLOR_WHITE`
- **Text size:** `0.85f`
- **Size:** `min_w=120, min_h=28`
- **Focus:** focused on entry, 2px white border
- **Action:** `game_restart_game()` + transitions to Run Config (`GAME_STAGE_MENU, SUBSTAGE_RUN_CONFIG`)
- **userdata:** `50`

###### Main Menu button
- **Type:** `BUTTON`
- **Text:** `"Main Menu"`
- **Color:** `COLOR_TEXT_RED` (bright red)
- **Text color:** `COLOR_WHITE`
- **Text size:** `0.85f`
- **Size:** `min_w=120, min_h=28`
- **Focus:** idle state
- **Action:** `game_go_to_stage(MENU, DEFAULT)`
- **userdata:** `51`

---

## 3. Input

| Button | Action |
|--------|--------|
| LEFT/RIGHT | Switch between New Run / Main Menu buttons |
| CROSS/A | Activate focused button |
| Y/TRIANGLE | New Run (shortcut) |
| CIRCLE/B | No action (cannot undo game over) |

### Focus zones

| Zone | Highlighted |
|------|-------------|
| `INPUT_FOCUSED_ZONE_GAME_OVER_PANEL` | Button row (left/right) |

---

## 4. Visual styling

| Property | Value |
|----------|-------|
| **Background** | The run-end wash over the still-visible board — `#FE5F55` @ 80% for a loss, `#4F6367` @ 80% for a win (#2453; see below) |
| **Panel/overlay** | Dark charcoal rounded rect, 1px white inner stroke, sized 320×270 |
| **CRT overlay** | Yes — `TEX_GEN_CRT_OVERLAY`, ~12% opacity |
| **Vignette** | Yes — `TEX_BG_VIGNETTE` |

### Run-end wash (#2453)

One full-screen layer, and it is the panel root's **own backdrop node** — the
reference's structure, where the run-end panel's colour is its own background
(`create_UIBox_generic_options()`'s ROOT box, `colour = args.bg_colour`,
`functions/UI_definitions.lua:6054`) rather than a tint beneath a separate dim.

`ui_build_endgame_panel(bool won)` sets it, so the outcome picks the colour:

| Outcome | Wash | Reference |
|---------|------|-----------|
| GAME OVER | `G.C.RED` `#FE5F55` @ 80% | `create_UIBox_game_over()`, `functions/UI_definitions.lua:2856-2859` |
| YOU WIN | `G.C.BLIND.won` `#4F6367` @ 80% | the `G.GAME.won` branch of `ease_background_colour_blind()`, `functions/common_events.lua:342-343`; `globals.lua:390` |

The win's panel wash in the reference is `G.C.GREEN` (`#4BC292`) at 0.5 over a
background the reference has already eased to `G.C.BLIND.won`. This screen is a
substage of INGAME, so it keeps the in-game vortex as its background and its one
wash has to carry the win's identity colour — the blue-ish tone — which is
`G.C.BLIND.won`. CHG-2453 records the measurements and the alternative.

### Colors

| Role | Constant | Hex |
|------|----------|-----|
| Background overlay | — | loss `#FE5F55` (`G.C.RED`) @ 80%; win `#4F6367` (`G.C.BLIND.won`) @ 80% |
| Modal bg | `COLOR_DARK_GREY` | `0xFF333333` |
| Title text | `COLOR_TEXT_RED` | `0xFFFF6666` |
| Title outline | `COLOR_TEXT_SHADOW2` | `0xAA000000` |
| Stat text | `COLOR_WHITE` | `0xFFFFFFFF` |
| Seed text | `COLOR_WHITE` | `0xFFFFFFFF` |
| Copy button | — | `0xFF4488CC` (blue) |
| Defeated label | `COLOR_TEXT_DIM` | `0xFF888888` |
| Blind name | `COLOR_WHITE` | `0xFFFFFFFF` |
| New Run button | `COLOR_TEXT_RED` | `0xFFFF6666` |
| Main Menu button | `COLOR_TEXT_RED` | `0xFFFF6666` |
| Button focus border | — | `0xFFFFFFFF` (2px) |

---

## 5. Transitions

- **See:** animation-timing.md section 1 — only a **stage change** slides a pane (#1676); a same-stage `sub_stage` switch does not, and the #844 mask is skipped from inside an event coroutine

| From | To | Animation |
|------|----|-----------|
| In-Game (LOST) | Game Over | Cut — the loss is INGAME + `GAME_SUBSTAGE_INGAME_LOST_END`, not a stage change (`automated_event_goto_lost_end()`, `src/events_actions.c:702`); no pane slide, and the #844 mask is skipped from inside the event coroutine. The game-over panel slides in over 0.33s (`src/events_actions.c:709`) over the run-end wash (`src/screen/endgame.c`, §4) — animation-timing.md section 1 |
| Game Over | Main menu (New Run) | Cut, and to the **main menu** rather than run config — New Run calls `game_restart_game()` (`src/input/input_game.c:627`; TRIANGLE shortcut at `src/input/input_game.c:645`), which writes `GAME_STAGE_MENU` + `GAME_SUBSTAGE_MENU_DEFAULT` directly (`game_init_logic()`, `src/game_state.c:244`, `src/game_state.c:251`) and clears the transition state. Run config is then reached from the menu via PLAY, the way animation-timing.md section 1's Menu → Run Config row describes |
| Game Over | Main menu (Main Menu) | Pane slide — a **stage change** (INGAME → MENU) through `game_go_to_stage()`, sliding the outgoing pane off to the right (`game_transition_dir()`, `src/game_state.c:590`): `game_input_update_game_over_panel()` (`src/input/input_game.c:666`; CIRCLE at `src/input/input_game.c:671`) — animation-timing.md section 1 |

---

## 6. State variables

| Variable | Type | Purpose |
|----------|------|---------|
| `g_game_state.run.ante` | int | Ante reached this run |
| `g_game_state.run.round` | int | Round number this run |
| `g_game_state.run.seed` | char[21] | Run seed string |
| `g_game_state.run.total_hands` | int | Total hands played |
| `g_game_state.run.skips` | int | Blinds skipped this run |
| `g_game_state.stats.cards_played` | int | Cards played this run |
| `g_game_state.stats.cards_discarded` | int | Cards discarded this run |
| `g_game_state.stats.cards_purchased` | int | Cards purchased this run |
| `g_game_state.stats.times_rerolled` | int | Shop rerolls this run |
| `g_game_state.stats.poker_hands_played[]` | int | Per-hand-type play counts |
| `g_game_state.stats.most_played_poker_hand` | int | Most frequent hand type |
| `g_game_state.jokers.joker_count` | int | Jokers owned at game over |
| `g_game_state.boss.current_boss` | int | Boss blind type defeated by |
| `g_high_scores.best_hand_score` | double | Best single hand score |
| `g_game_state.scoring.score` | double | Score from final hand |

---

## 7. Agent notes

### Files to modify
- `src/screen/endgame.c` — tree build (`ui_build_endgame_panel()`), data update (`ui_update_endgame_panel()`), draw entry (`game_draw_end_game_info()`)
- `src/input/input_game.c` — `game_input_update_game_over_panel()` input handler
- `src/game_state.c` — `GAME_STAGE_GAME_OVER` stage routing, `game_restart_game()` for new run

### Existing helpers
- `ui_create_subpage_root()` — creates root zstack node
- `ui_create_subpage_panel(w, h)` — creates modal panel container
- `ui_create_subpage_title(text)` — creates title label
- `ui_create_subpage_action_button(text, userdata)` — creates action button
- `ui_create_subpage_back_button(userdata)` — creates back button (reused for Main Menu)
- `ui_label(text, color, size)` — create stat line label
- `ui_hbox(w, h, gap)` — create horizontal button row
- `game_restart_game()` — resets all state, transitions to menu
- `game_go_to_stage(MENU, DEFAULT)` — return to main menu
- `game_util_get_blind_name(type)` — blind name for "Defeated By"
- `game_util_get_poker_hand_name(type)` — hand name for "Most Played"
- `ui_pool_fmt(format, ...)` — format text from pool allocator (used in update loop)
- `ui_destroy()` / `ui_tree_destroy()` — destroy and rebuild tree
- `ui_focus_first()` — set initial focus on tree build
- `ui_sort_layer_walk()` — ensure correct draw order
- `ui_build_focus_list()` — build focusable element list

### Most Played Hand calculation
- Scan `g_game_state.stats.poker_hands_played[]` for max
- Store index in `g_game_state.stats.most_played_poker_hand`
- Display as `"Most Played: Two Pair (13)"` using `game_util_get_poker_hand_name()`

### New Discoveries
- Tally from `g_game_state.discoveries.*` arrays
- Count entries > 0 in `discovered_jokers[]`, `discovered_tarots[]`, `discovered_planets[]`, `discovered_spectrals[]`
- Display as integer on stat line

### Edge cases
- Zero runs: all stats show 0, seed shows "N/A"
- Defeated by small/big blind rather than boss: blind index from `g_game_state.run.blind`
- YOU WIN variant: title changes to "YOU WIN" in `COLOR_LIGHT_BLUE` with pulsing animation
- Title pulsing (YOU WIN only): `1.0f + 0.08f * sinf(menu_ticks * 0.06f)`
- Tree destroyed and rebuilt on each `ui_build_endgame_panel()` call to avoid stale data
- Seed entry field not needed here — seed is read-only display on game over
- No sidebar on game over screen — full-screen modal layout

## See Also
- [[docs/design/specs/_template|Spec Template]]
- [[docs/architecture/game-systems|Game Systems]]
- [[docs/feature-parity|Feature Parity]]
