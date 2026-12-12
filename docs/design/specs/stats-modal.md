---
type: doc
status: done
area: project
tags: [stats,modal]
---

# Screen: Stats Modal

**Current** — Screen: Stats Modal.
**Purpose:** Display gameplay statistics and progress metrics.
**Source:** Original Balatro — Options → Stats
**Build approach:** `ui_create_subpage_panel()` + manual children

---

## 1. Layout

```
┌──────────────────────────────────────────────────────────┐
│  (dimmed main menu behind)                               │
│                                                          │
│              ┌──────────────────────────────────────┐    │
│              │  ┌────────────┐  ┌──────────────┐   │    │
│              │  │ STATISTICS │  │               │   │    │
│              │  │            │  │ Progress ▓░ 10% │   │    │
│              │  │ Best Hand  │  │ Collection ▓▓ 40%│   │    │
│              │  │    10,220  │  │ 138/340          │   │    │
│              │  │ Highest    │  │ Challenges ░░ 0% │   │    │
│              │  │  Round 17  │  │ 0/20             │   │    │
│              │  │ Highest    │  │ Jkr Stickers ░ 0%│   │    │
│              │  │  Ante   6  │  │ 0/1200           │   │    │
│              │  │ Most       │  │ Deck Stake ░░ 0% │   │    │
│              │  │  Played    │  │ 0/120            │   │    │
│              │  │  2Pr (117) │  │                  │   │    │
│              │  │ Most Money │  │ [ Card Stats ]  │   │    │
│              │  │  $61       │  └──────────────┘   │    │
│              │  │ Best Win   │                      │    │
│              │  │  Streak 0  │                      │    │
│              │  │            │                      │    │
│              │  └────────────┘                      │    │
│              │          [ ← Back ]                   │    │
│              └──────────────────────────────────────┘    │
└──────────────────────────────────────────────────────────┘
```

### Coordinates

| Element | X | Y | W | H | Notes |
|---------|---|---|---|---|-------|
| Modal panel | 30 | 11 | 420 | 250 | Nearly full screen |
| Left column | 45 | 30 | 180 | 200 | VBOX of stat labels |
| Right column | 235 | 30 | 200 | 200 | VBOX of progress bars |
| Best Hand | 45 | 30 | 180 | 14 | "Best Hand" label |
| Best Hand value | 45 | 44 | 180 | 14 | "10,220" — red |
| Highest Round | 45 | 62 | 180 | 14 | "17" — orange |
| Highest Ante | 45 | 80 | 180 | 14 | "6" — orange |
| Most Played Hand | 45 | 98 | 180 | 14 | "Two Pair (117)" — white |
| Most Money | 45 | 116 | 180 | 14 | "$61" — yellow |
| Best Win Streak | 45 | 134 | 180 | 14 | "0 (0)" — white |
| Overall progress | 235 | 30 | 200 | 26 | "Progress" + bar + "%" |
| Collection | 235 | 60 | 200 | 26 | "Collection" + bar + count |
| Challenges | 235 | 90 | 200 | 26 | "Challenges" + bar + count |
| Joker Stickers | 235 | 120 | 200 | 26 | "Joker Stickers" + bar + count |
| Deck Stake Wins | 235 | 150 | 200 | 26 | "Deck Stake Wins" + bar + count |
| Card Stats btn | 260 | 190 | 150 | 24 | Red button, stub |
| Back button | 220 | 234 | 160 | 22 | Orange, centered |

---

## 2. Build

### Root node
- **Type:** `ui_zstack` (backdrop + modal)
- **Properties:** `expand_w=true`, `expand_h=true`
- See `../../component-library.md` section 4 "Standard modal" for backdrop + modal panel

### Elements

#### 1. Header / Split container
- **Type:** `VBOX`, `expand_w=true`, `expand_h=true`, `gap=4`
- Children: HBOX (left + right columns), spacer, Back button

#### 2. Left column — Gameplay stats (VBOX)

**"STATISTICS" header**
- `ui_create_subpage_title("STATISTICS")` — centered, `text_size=1.0f`

**Stat rows** (6 items, each label pair stacked or side-by-side)

Each stat row is an HBOX with label (`COLOR_TEXT_DIM`, `text_size=0.6f`, `min_w=90`) + value (`text_size=0.65f`, `expand_w=true`).

| Stat | Value source | Value color | Format |
|------|-------------|-------------|--------|
| Best Hand | `g_high_scores.best_hand_score` | `COLOR_BLIND_RED` | `"%.0f"` |
| Highest Round | `g_high_scores.best_round` | `COLOR_STAKE_ORANGE` | `"%d"` |
| Highest Ante | `g_high_scores.best_ante` | `COLOR_STAKE_ORANGE` | `"%d"` |
| Most Played Hand | `g_profiles[].most_played_hand` | `COLOR_WHITE` | `"%s (%d)"` |
| Most Money | `g_high_scores.most_money` | `COLOR_GAME_MONEY` | `"$%d"` |
| Best Win Streak | `g_high_scores.win_streak` | `COLOR_WHITE` | `"%d (%d)"` |

#### 3. Right column — Progress metrics (VBOX)

All progress bars follow `../../component-library.md` section 6 "Full-size bar" pattern (80×10px, blue fill, dark bg). Each metric row: label (`COLOR_WHITE`, `text_size=0.6f`) + bar + count (`COLOR_CREAM_DIM`, `text_size=0.5f`).

| Metric | Fraction | Count format |
|--------|----------|-------------|
| Progress | total_discovered / total_possible | `"%d%%"` |
| Collection | `138.0/340.0` (example) | `"%d/340"` |
| Challenges | `0.0/20.0` | `"%d/20"` |
| Joker Stickers | `0.0/1200.0` | `"%d/1200"` |
| Deck Stake Wins | `0.0/120.0` | `"%d/120"` |

#### 4. Card Stats button (stub)
- See `../../component-library.md` section 1 "Danger action button"
- Text: "Card Stats", color: `COLOR_BUTTON_DANGER` (red)
- Action: stub — `LOG_INFO("Card Stats: not implemented yet")`

#### 5. Back button
- See `../../component-library.md` section 1 "Standard action button"
- Text: "← Back", color: `COLOR_BACK_ORANGE` (#FF8844), userdata: 0
- Action: `game_return_to_main_menu()`

### Focus navigation

- UP/DOWN cycles through: left column stats (read-only, focus skips) → right column progress (read-only, focus skips) → Card Stats button → Back button
- Card Stats and Back are the only focusable nodes
- CROSS on Card Stats → stub (log + toast "Coming soon")
- CROSS on Back → return to options popup
- CIRCLE → return to options popup

---

## 3. Input

- See `../../input-matrix.md` — no screen-specific exceptions

---

## 4. Visual styling

- Modal/backdrop: See `../../component-library.md` section 2 "Standard modal panel" / section 4 "Standard backdrop"
- CRT overlay + vignette: Yes (behind modal)

### Colors

| Role | Constant | Hex |
|------|----------|-----|
| Modal bg | `COLOR_DARK_GREY` | `0xFF666666` |
| Left column header | `COLOR_WHITE` | `0xFFFFFFFF` |
| Stat name text | `COLOR_TEXT_DIM` | `0xFF888888` |
| Best Hand value | `COLOR_BLIND_RED` | `0xFF4444FF` |
| Round/Ante values | `COLOR_STAKE_ORANGE` | `0xFF4488FF` |
| Most Played value | `COLOR_WHITE` | `0xFFFFFFFF` |
| Most Money value | `COLOR_GAME_MONEY` | `0xFF58B9F3` |
| Progress bar fill | `COLOR_STATS_BLUE` | `0xFF886655` |
| Progress bar bg | `COLOR_DARK_GREY_2` | `0xFF444444` |
| Card Stats button | `COLOR_BUTTON_DANGER` | `0xFFCC5555` |
| Back button | `COLOR_BACK_ORANGE` | `0xFF4488FF` |

### Progress bar formula

Each bar: `ui_draw_progress_bar(x, y, w, h, fraction, fill_color)`
- fraction = `(float)collected / (float)total`

---

## 5. Transitions

- See `../../animation-timing.md` section 2 "Overlay animations" — no entrance animation: the menu writes the `sub_stage` directly (`src/input/input_menu.c:611`) and the panel is drawn as a sub-page (`src/screen/stats.c:686`). The "standard spring fade-in/out (0.3s/0.2s)" this line used to claim was never shipped — the container's show/hide is instant by design

---

## 6. State variables

| Variable | Type | Purpose |
|----------|------|---------|
| `g_high_scores.best_hand_score` | double | Highest scoring hand ever |
| `g_high_scores.best_round` | int | Highest round number reached |
| `g_high_scores.best_ante` | int | Highest ante reached |
| `g_high_scores.most_money` | int | Most money held at once |
| `g_high_scores.win_streak` | int | Best win streak |
| `g_profiles[profile].most_played_hand` | int | Most played poker hand index |
| `g_profiles[profile].most_played_count` | int | Times that hand was played |
| `g_game_state.discoveries` | struct | Discovery counts for progress bars |

---

## 7. Agent notes

### Files to create/modify
- `src/screen/stats.c` — stats modal build + draw
- `src/screen/menu.c` — route STATS from options popup to stats substage (`GAME_SUBSTAGE_MENU_STATS`)

### Helpers to use
- `ui_create_subpage_panel(420, 250)` for modal
- `ui_create_subpage_label()` for stat rows
- `ui_create_subpage_title("STATISTICS")` for header
- `ui_draw_progress_bar()` for each progress metric
- `ui_create_subpage_action_button_color()` for Card Stats stub and Back button

### Edge cases
- Zero stats (fresh profile): show 0, $0, empty hand name, 0% bars
- Discovery counts: tally all `discovered_*` arrays to compute total collected / total possible
- Hand name resolution: use `g_poker_hand_names[hand_index]`
- Card Stats is a stub — implement as a separate grid-view screen later
- Progress bars: fraction computed from `g_game_state.discoveries` sums (jokers + tarots + planets + spectrals)
- Large numbers: `g_high_scores.best_hand_score` is a double; format as `"%.0f"` for display

## See Also
- [[docs/design/specs/_template|Spec Template]]
- [[docs/architecture/game-systems|Game Systems]]
- [[docs/feature-parity|Feature Parity]]
