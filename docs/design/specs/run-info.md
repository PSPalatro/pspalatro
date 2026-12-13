---
type: doc
status: done
area: project
tags: [run,info]
---

# Screen: Run Info

**Current** — Screen: Run Info.
**Purpose:** Player inspects poker-hand levels/chips/mult/play-counts and a live run summary mid-run.
**Source:** Original Balatro — Run Info overlay (SELECT)
**Build approach:** `ui_create_subpage_root()` + `ui_create_subpage_panel()` manual tree; `g_runinfo_root` drawn on `LAYER_RUN_INFO` over the base stage

---

## 1. Layout

```
┌──────────────────────────────────────────────────────────┐
│  (base stage — INGAME/BLINDS/SHOP — visible behind)      │
│                                                          │
│                 ┌──────────────────────────────┐         │
│                 │        Poker Hands           │         │
│                 │  Ante: 3  Round: 4  Money: $12│         │
│                 │  Score: 12000  Hands: 2/4  Disc: 3/3  │
│                 │  ──────────────────────────── │         │
│                 │  Lv  Hand            Ch  Mu Pl│         │
│                 │   1  High card       5   1  0 │         │
│                 │   2  Pair           10   2  3 │         │
│                 │   1  Two pair       20   2  0 │         │
│                 │  ▓   scroll  ▓                 │         │
│                 │            [ ← Back ]         │         │
│                 └──────────────────────────────┘         │
└──────────────────────────────────────────────────────────┘
```

### Coordinates

| Element | X | Y | W | H | Notes |
|---------|---|---|---|---|-------|
| Modal panel | 90 | 16 | 300 | 240 | Centered (`pw=300, ph=240`) |
| Title "Poker Hands" | 90 | 16 | 300 | 18 | Centered |
| Summary line 1 | 96 | 40 | 288 | 13 | `userdata=100`, yellow |
| Summary line 2 | 96 | 55 | 288 | 13 | `userdata=101`, white |
| Separator | 96 | 70 | 288 | 2 | `COLOR_SEPARATOR` |
| Column header | 96 | 76 | 288 | 12 | Lv / Hand / Ch / Mu / Pl |
| Scroll container | 96 | 92 | 288 | 118 | 10 visible rows |
| Hand row (each) | 96 | 92.. | 288 | 12 | `COLOR_ROW_BG` |
| Close button | 190 | 230 | 100 | 22 | Amber, `userdata=3000` |

### Column widths (header + rows)

| Column | Width | Align | Header | Content |
|--------|-------|-------|--------|---------|
| Lv | 24 | center | "Lv" | `poker_hand_level[i]` (white) |
| Hand | expand | left | "Hand" | `g_poker_hand_names[i]` (white) |
| Ch | 32 | center | "Ch" | `poker_hand_base_chips[i]` (yellow) |
| Mu | 28 | center | "Mu" | `poker_hand_base_mult[i]` (red) |
| Pl | 24 | center | "Pl" | `stats.poker_hands_played[i]` (red) |

---

## 2. Build

### Root node
- **Type:** `ui_zstack` — `ui_create_subpage_root()`, held in `g_runinfo_root`.
- **Properties:** `expand_w=true`, `expand_h=true`. Positioned via `ui_layout(g_runinfo_root, left, top, pw, ph)` (centered 300×240).

### Elements (ALL content children inside the modal VBOX)

> **Requirement:** title, summary lines, separator, header, scroll table, and close button must be children of the `modal` VBOX so the panel contains them. Do NOT attach content to the root ZSTACK — ZSTACK children lay out at the stack origin and overlap the centered panel.

#### 1. Backdrop
- Standard full-screen overlay (`OVERLAY_BACKDROP_COLOR`, layer `OVERLAY_LAYER_BACKDROP`).

#### 2. Modal panel
- `ui_create_subpage_panel(300, 240)`.

#### 3. Title
- `ui_create_subpage_title("Poker Hands")`.

#### 4. Summary line 1
- `ui_label("", COLOR_TEXT_YELLOW, 0.55f)`, `userdata=100`, `min_h=13`, `margin[3]=4`.
- Text: `"Ante: %d  Round: %d  Money: $%d"` (`run.ante`, `run.round`, `economy.wealth`).

#### 5. Summary line 2
- `ui_label("", COLOR_WHITE, 0.50f)`, `userdata=101`, `min_h=13`, `margin[3]=4`.
- Text: `"Score: %.0f  Hands: %d/%d  Disc: %d/%d  Jokers: %d"` (`scoring.score`, `scoring.current_hands`, `run.total_hands`, `scoring.current_discards`, `run.total_discards`, `jokers.joker_count`).

#### 6. Separator
- `ui_hbox(0, 2, 0)`, `expand_w=true`, `color=COLOR_SEPARATOR`, margins 4.

#### 7. Column header (HBOX)
Lv (24) / Hand (expand) / Ch (32) / Mu (28) / Pl (24), `COLOR_GREY_MID`, `text_size=0.50f`, centered values.

#### 8. Scroll container (VBOX)
- `expand_w=true`, `expand_h=true`, margin 4. `VISIBLE_HAND_ROWS = 10` fixed rows; row index `hand_idx = 1 + g_runinfo_scroll + visible_row` (skips `GAME_POKER_HAND_NONE` = index 0, so the 12 playable hands render).
- Each row is an HBOX (`COLOR_ROW_BG`, `layer=2`) with 5 labels at `userdata = 310 + v*5 + slot`.
- Values from `g_game_state.poker_hands.*[hand_idx]` and `g_game_state.stats.poker_hands_played[hand_idx]`.

#### 9. Close button
- `ui_create_subpage_back_button(3000)`, `margin[2]=4`.

### Focus navigation

| Zone | UP | DOWN | CROSS | CIRCLE |
|------|----|------|-------|--------|
| `INPUT_FOCUSED_ZONE_RUN_INFO` (table) | scroll up | scroll down | — | close |
| `INPUT_FOCUSED_ZONE_RUN_INFO_CLOSE` (Back) | — | back to table | close | close |

- UP at scroll 0 → jump to close button (zone → `RUN_INFO_CLOSE`).
- DOWN in close → return to table (zone → `RUN_INFO`).
- Scroll range: `max_scroll = GAME_POKER_HAND_COUNT - 1 - VISIBLE_HAND_ROWS` (12 - 10 = 2).
- The close button's `focused` flag is set when zone == `RUN_INFO_CLOSE`; the table itself is scroll-driven (no per-row focus).
- Scroll arrows (▲/▼) at the table edges, dimmed at bounds — cosmetic indicator.

---

## 3. Input

Routed through `game_input_update_run_info()` / `game_input_update_run_info_close()` (zone `RUN_INFO`/`RUN_INFO_CLOSE`). Entry via `game_input_update_run_info_trigger()` — SELECT on INGAME / BLINDS / SHOP (incl. cash-out layer), excluded on pause, deck info, and booster-open sub-stages.

| Button | Action |
|--------|--------|
| SELECT | Open → `game_go_to_stage(stage, RUN_INFO)` → `LAYER_RUN_INFO` |
| UP / DOWN | Scroll the hand table (bounds-clamped); UP-at-top → close button |
| CROSS | On close → `game_go_back_to_previous_stage()` |
| CIRCLE | Close → `game_go_back_to_previous_stage()` |
| (base stage input) | Base stage continues to run behind the overlay |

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
| Row bg | `COLOR_ROW_BG` | — |
| Summary line 1 | `COLOR_TEXT_YELLOW` | `0xFFFFFF44` |
| Column header | `COLOR_GREY_MID` | — |
| Level / Hand | `COLOR_WHITE` | `0xFFFFFFFF` |
| Chips | `COLOR_TEXT_YELLOW` | `0xFFFFFF44` |
| Mult / Played | `COLOR_SHOP_RED` | — |
| Separator | `COLOR_SEPARATOR` | `0xFF444444` |
| Close button | `COLOR_BACK_AMBER` | `0xFFF08A00` |

---

## 5. Transitions

| From | To | Animation |
|------|----|-----------|
| INGAME/BLINDS/SHOP (SELECT) | Run Info | Instant — `game_go_to_stage(stage, RUN_INFO)` → `LAYER_RUN_INFO` (base stage still drawn) |
| Run Info (close / CIRCLE) | Base stage | Instant — `game_go_back_to_previous_stage()` |

---

## 6. State variables

| Variable | Type | Purpose |
|----------|------|---------|
| `g_runinfo_root` | `UINode*` | Overlay tree root |
| `g_runinfo_scroll` | int | Scroll offset (0..2) for the hand table |
| `g_game_state.poker_hands.poker_hand_level[]` | int[13] | Hand level (index 0 = NONE, skipped) |
| `g_game_state.poker_hands.poker_hand_base_chips[]` | int[13] | Base chips |
| `g_game_state.poker_hands.poker_hand_base_mult[]` | int[13] | Base mult |
| `g_game_state.stats.poker_hands_played[]` | int[13] | Times each hand played |
| `g_game_state.run.ante/round`, `economy.wealth`, `scoring.*`, `jokers.joker_count` | — | Summary line values |

---

## 7. Agent notes

### Files to modify
- `src/screen/runinfo.c` — `ui_build_run_info()`: move summary/separator/header/scroll children from `g_runinfo_root` into the `modal` VBOX so content is contained by the panel. `ui_update_run_info()` + `game_draw_run_info()` already work.

### Helpers to use
- `ui_create_subpage_root()` / `ui_create_subpage_panel()` / `ui_create_subpage_title()` / `ui_create_subpage_back_button()`

### Edge cases
See `../../edge-states.md` section 16 (Run Info) — fresh run, scroll bounds.

Additional screen-specific edge cases:
- **Index skip** — `hand_idx = 1 + scroll + vis_row` correctly skips `GAME_POKER_HAND_NONE`; 12 playable hands across 10 visible rows → 2 scroll steps.
- **Fresh run** — all levels 1, base chips/mult, plays 0.
- **Scroll clamping** — `ui_update_run_info()` clamps `g_runinfo_scroll` to `[0, max_scroll]` every frame; input handler must do the same.
- **Content containment** — children must live in the modal VBOX, not the root ZSTACK (ZSTACK lays children at the stack origin, overlapping the centered panel and the title).

---

## 8. Interaction rules (modal behavior)

- The base stage remains interactive behind the overlay — its input zone still fires (RUN_INFO is a layer, not a pause).
- SELECT re-trigger while open is suppressed (`game_input_update_run_info_trigger()` returns early on `LAYER_RUN_INFO`).
- Close via close-button CROSS or CIRCLE both restore the previous stage/sub-stage.

## See Also
- [[docs/design/specs/_template|Spec Template]]
- [[docs/architecture/game-systems|Game Systems]]
- [[docs/feature-parity|Feature Parity]]
