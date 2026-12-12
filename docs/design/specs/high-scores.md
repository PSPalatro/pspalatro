---
type: doc
status: done
area: project
tags: [high,scores]
---

# Screen: High Scores

**Current** — Screen: High Scores.
**Purpose:** Player views lifetime best scores — best hand, best round, best ante, most money, win streak, and per-deck best-round scores.
**Source:** Original Balatro — HIGH SCORES from main menu
**Build approach:** `ui_create_subpage_panel()` + manual tree with `ui_ref_label` value rows (hosted on a dedicated subpage root, NOT the shared overlay root)

---

## 1. Layout

```
┌──────────────────────────────────────────────────────────┐
│  (dimmed main menu behind)                               │
│                                                          │
│              ┌──────────────────────────────────────┐    │
│              │        HIGH SCORES                    │    │
│              │  ┌─────────────────┬──────────────┐   │    │
│              │  │  RECORDS        │ BEST ROUND   │   │    │
│              │  │  Best Hand      │  BY DECK     │   │    │
│              │  │    12,340       │  Red  12,000  │   │    │
│              │  │  Best Round     │  Blue  9,500  │   │    │
│              │  │    1,050,000    │  Yellow  4,200│   │    │
│              │  │  Best Ante      │  ▓ scroll ▓   │   │    │
│              │  │    8            │               │   │    │
│              │  │  Best Total     │               │   │    │
│              │  │    2,400,000    │               │   │    │
│              │  │  Most Money     │               │   │    │
│              │  │    $61          │               │   │    │
│              │  │  Win Streak     │               │   │    │
│              │  │    3            │               │   │    │
│              │  │  Total Wins     │               │   │    │
│              │  │    7            │               │   │    │
│              │  └─────────────────┴──────────────┘   │    │
│              │     X / O to close                     │    │
│              └──────────────────────────────────────┘    │
└──────────────────────────────────────────────────────────┘
```

### Coordinates

| Element | X | Y | W | H | Notes |
|---------|---|---|---|---|-------|
| Modal panel | 60 | 14 | 360 | 244 | Centered, near-full height |
| Title "HIGH SCORES" | 60 | 14 | 360 | 18 | Centered |
| Left column panel | 70 | 40 | 160 | 190 | Records, white border |
| Right column panel | 250 | 40 | 160 | 190 | Per-deck list, white border |
| Column header "RECORDS" | 70 | 44 | 160 | 14 | Left-aligned, dim |
| Column header "BEST ROUND BY DECK" | 250 | 44 | 160 | 14 | Left-aligned, dim |
| Stat row (label+value) | 76 | 62..182 | 148 | 16 | 7 rows, label dim / value bright |
| Deck row (name+score) | 256 | 62.. | 148 | 14 | 12 visible rows, scrollable |
| Scroll arrows | 250 | 216 | 160 | 10 | Top/Bottom dimmed at bounds |
| Close hint | 60 | 240 | 360 | 12 | "X / O to close", centered, dim |

---

## 2. Build

### Root node
- **Type:** `ui_zstack` (backdrop + modal)
- **Properties:** `expand_w=true`, `expand_h=true`
- **Host:** dedicated `g_high_scores_root` via `ui_create_subpage_root()` — NOT `g_overlay_root` (the overlay system owns `g_overlay_root` and destroys its children on `ui_show_overlay()`/`ui_hide_overlay()`).

### Elements

#### 1. Modal panel
- `ui_create_subpage_panel(360, 244)` — centered VBOX
- See `../../component-library.md` section 2 (Standard modal panel).

#### 2. Title
- `ui_create_subpage_title("HIGH SCORES")` — centered.

#### 3. Split container (HBOX)
- **Type:** `HBOX`, `expand_w=true`, `expand_h=true`, `gap=8`
- Two child VBOX panels: left Records column, right Deck column.

#### 4. Left column — Records
- **Type:** `VBOX`, `min_w=160`, `expand_h=true`, `gap=2`
- Base panel styling (component-library §2), `COLOR_DARK_GREY_2`, `border=1`, `corner_r=4`, padding `{4,4,4,4}`.

Each row is an HBOX: label (`COLOR_TEXT_DIM`, `text_size=0.6f`, `min_w=80`) + value (`text_size=0.65f`, `expand_w=true`).

| Row | Value source | Value color | Format |
|-----|-------------|-------------|--------|
| Best Hand | `g_high_scores.best_hand_score` | `COLOR_BLIND_RED` | `"%.0f"` |
| Best Round | `g_high_scores.best_round_score` | `COLOR_ORANGE` | `"%.0f"` |
| Best Ante | `g_high_scores.best_ante` | `COLOR_ORANGE` | `"%d"` |
| Best Total | `g_high_scores.best_total_score` | `COLOR_ORANGE` | `"%.0f"` |
| Most Money | `g_high_scores.most_money` | `COLOR_MONEY_YELLOW` | `"$%d"` |
| Win Streak | `g_high_scores.win_streak` | `COLOR_WHITE` | `"%d"` |
| Total Wins | `g_high_scores.total_wins` | `COLOR_WHITE` | `"%d"` |

Use `ui_ref_label(&field, UI_REF_DOUBLE/UI_REF_INT, fmt, color, size)` for live values where the source is a `double`, else a normal `ui_label` updated in the draw path.

#### 5. Right column — Best Round by Deck
- **Type:** `VBOX`, `min_w=160`, `expand_h=true`, `gap=1`
- Same panel styling as left column.

Rows are HBOX: deck name (`COLOR_CREAM_TEXT`, `text_size=0.55f`, `expand_w=true`) + score (`text_size=0.55f`, right-aligned). One row per deck with `best_deck_score[i] > 0`, in deck order (`g_deck_configs[i].name`). Scroll container shows at most 12 rows at once with up/down arrows (dimmed at bounds). Header row `g_deck_configs` names come from `src/game_data.c`.

#### 6. Close hint
- `ui_label("X / O to close", COLOR_DARK_GREY_2, 0.5f)`, `halign=UI_ALIGN_CENTER`, `FONT_ROLE_TINY`.

---

## 3. Input

| Button | Action |
|--------|--------|
| CROSS | Close → `game_return_to_main_menu()` |
| CIRCLE | Close → `game_return_to_main_menu()` |
| UP/DOWN | No-op (read-only; deck column scroll via arrows if list exceeds panel) |
| LEFT/RIGHT | No-op |

- Screen is read-only — no focusable nodes, no focus zone. Route the sub-stage through `game_input_update_high_scores()` (MENU zone, sub-stage guard).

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
| Column bg | `COLOR_DARK_GREY_2` | `0xFF444444` |
| Stat label | `COLOR_TEXT_DIM` | `0xFF888888` |
| Best Hand value | `COLOR_BLIND_RED` | `0xFFCC4444` |
| Round/Ante/Total values | `COLOR_STAKE_ORANGE` | `0xFF4488FF` |
| Most Money value | `COLOR_MONEY_YELLOW` | `0xFFFFDD44` |
| Deck name | `COLOR_CREAM_TEXT` | `0xFFEEDDCC` |
| Close hint | `COLOR_DARK_GREY_2` | `0xFF444444` |

---

## 5. Transitions

| From | To | Animation |
|------|----|-----------|
| Main menu (High Scores) | High scores | Instant (sub-stage switch) |
| High scores (CROSS/CIRCLE) | Main menu | Instant via `game_return_to_main_menu()` |

---

## 6. State variables

| Variable | Type | Purpose |
|----------|------|---------|
| `g_high_scores` | `struct HighScores` | All lifetime records (loaded via `game_load_high_scores()`, updated via `game_update_high_scores()`) |
| `g_high_scores.best_deck_score[15]` | double[] | Per-deck best round score (`BACK_DECK_COUNT`) |
| `g_deck_configs[i].name` | char* | Deck display name for the deck column |

---

## 7. Agent notes

### Files to modify
- `src/ui/ui_high_scores.c` — wire `ui_build_high_scores()` (currently never called), move host from `g_overlay_root` to a dedicated root, add the two-column layout, per-deck list, and remaining fields (`best_total_score`, `win_streak`, `total_wins`).
- `src/screen/menu.c` — sub-stage dispatch already routes `GAME_SUBSTAGE_MENU_HIGH_SCORES` → `ui_high_scores_draw()`; ensure the builder runs before draw.

### Helpers to use
- `ui_create_subpage_root()` / `ui_create_subpage_panel()` / `ui_create_subpage_title()`
- `ui_ref_label()` for live `double`/`int` values
- `ui_label()` + draw-path update for the deck column

### Edge cases
See `../../edge-states.md` section 12 (High Scores) — fresh install, version-mismatch reset, empty deck column.

Additional screen-specific edge cases:
- **Empty records** — `game_load_high_scores()` zeroes the struct on missing/corrupt file; all values render `0` / `$0`, never `—`. Only the deck column uses an em dash for "no best yet".
- **Deck column overflow** — 15 decks vs 12 visible rows → scroll with arrow indicators; arrow dimmed at top/bottom.
- **Large doubles** — format with `"%.0f"`; values can reach millions.
- **Shared overlay collision** — the screen must NOT attach its panel to `g_overlay_root`; `ui_show_overlay()` destroys overlay children, and the overlay fader would fight the sub-stage draw.

## See Also
- [[docs/design/specs/_template|Spec Template]]
- [[docs/architecture/game-systems|Game Systems]]
- [[docs/feature-parity|Feature Parity]]
