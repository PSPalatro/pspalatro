---
type: doc
status: done
area: project
tags: [run,config]
---

# Screen: Run Configuration

**Current** — Screen: Run Configuration.
**Purpose:** Deck + stake selection before starting a run. Tab-bar layout with carousels and seed input.
**Source:** Original Balatro — PLAY from main menu
**Build approach:** `ui_build_from_def()` with ScreenDef declarative format

---

## 1. Layout

```
┌──────────────────────────────────────────────────────────────┐
│  New Run    Continue    Challenges                           │
│  ═══════════                                               │
│  ────────────────────────────────────────────────────────────│
│  DECK  ◀ [🂠] Red Deck ▶  ○○○○○○○○○○○○                     │
│  +1 discard/round                                            │
│                                                              │
│  STAKE ◀ White Stake ▶  ●●●●●●●●                           │
│  Base Difficulty                                             │
│  ────────────────────────────────────────────────────────────│
│  Seeded Run  [ ]  (random)                                   │
│                                                              │
│        [ PLAY ]              [ Back ]                        │
│                                                              │
│                                                              │
└──────────────────────────────────────────────────────────────┘
```

### Coordinates

Panel: x=60, y=5, w=360, h=262 (bottom at y=267)
Screen: 480×272

| Element | X | Y | W | H | Notes |
|---------|---|---|---|---|-------|
| Modal panel | 60 | 5 | 360 | 262 | dark grey |
| New Run tab | 80 | 16 | 100 | 20 | text tab, active = white, inactive = dim |
| Continue tab | 190 | 16 | 100 | 20 | text tab, dim unless save data exists |
| Challenges tab | 300 | 16 | 100 | 20 | always available |
| Tab underline | dynamic | 33 | dynamic | 2 | red, position matches active_tab |
| Separator top | 70 | 36 | 340 | 1 | dim horizontal rule |
| **Deck row** | | | | | **hl=0** |
| Deck label "DECK" | 70 | 46 | 40 | 14 | small uppercase label |
| Deck left arrow "<" | 112 | 48 | 14 | 24 | red (`COLOR_BLIND_RED`) |
| Card preview | 128 | 50 | 20 | 28 | small card back from TEX_ENHANCERS |
| Deck right arrow ">" | 150 | 48 | 14 | 24 | red (`COLOR_BLIND_RED`) |
| Deck name | 168 | 48 | 180 | 14 | text_size=1.0f |
| Pagination dots | 168 | 64 | 180 | 8 | 15 dots, 6px, 12px apart |
| Deck effect text | 70 | 77 | 320 | 14 | description, dim |
| **Stake row** | | | | | **hl=1** |
| Stake label "STAKE" | 70 | 100 | 40 | 14 | small uppercase label |
| Stake left arrow "<" | 112 | 100 | 12 | 18 | red (`COLOR_BLIND_RED`) |
| Stake name | 126 | 100 | 160 | 18 | dynamic, text_size=1.0f |
| Stake right arrow ">" | 290 | 100 | 12 | 18 | red (`COLOR_BLIND_RED`) |
| Stake chips row | 306 | 100 | 80 | 18 | 8 chip icons, compact |
| Stake description | 70 | 120 | 320 | 14 | dim |
| **Separator bottom** | 70 | 138 | 340 | 1 | dim horizontal rule |
| **Seeded Run** | | | | | **hl=4** |
| "Seeded Run" label | 70 | 148 | 100 | 16 | |
| Checkbox | 174 | 148 | 16 | 16 | CROSS toggles seed_edit |
| Seed value text | 196 | 148 | 200 | 16 | custom draw with blinking cursor |
| **Action buttons** | | | | | |
| PLAY button | 226 | 220 | 100 | 22 | `COLOR_PLAY_BLUE`, userdata=850 |
| Back button | 201 | 244 | 78 | 22 | pattern-5 helper row (60px btn + B-icon), userdata=860 |

### Vertical tally

- Tab bar: y=16–36 (20px)
- Separator: y=36 (1px line)
- Deck row: y=46–91 (45px)
- Stake row: y=100–134 (34px)
- Separator: y=138 (1px line)
- Seeded run: y=148–164 (16px)
- Buttons: y=186–208 (22px)
- Bottom margin: 208–267 = 59px breathing room

---

## 2. Build

### Root node
- **Type:** `ui_zstack` (backdrop + modal)
- **Properties:** `expand_w=true`, `expand_h=true`
- See `../../component-library.md` section 4 "Standard modal" for backdrop + modal panel

### Elements

#### 1. Tab bar (horizontal row at y=16)

- Three 20px text labels (pattern 6, no fill): "New Run" (`rs_title`), "Continue" (`rs_tab_continue`), "Challenges" (`rs_tab_challenges`); active tab text white, inactive `COLOR_TEXT_DIM`
- Red underline drawn by `draw_tab_underline()` custom draw at y=33; position matches `active_tab`
- LB/RB triggers cycle `active_tab` (0→1→2→0, skips tab 1 when no save data)
- Continue tab text is `COLOR_TEXT_DIM` at 0xAA alpha when inactive+available, 0x44 when unavailable

#### 2. Separator top (y=38)

- 1px dim horizontal rule, custom draw or LABEL spacer
- Drawn as thin line `COLOR_TEXT_DIM` at 0x44 alpha

#### 3. Deck carousel section (hl=0, y=46–91)

- **"DECK" label**: LABEL, `text_size=0.8f`, `COLOR_TEXT_DIM`, small uppercase
- **Arrows**: `<` / `>` LABELs, `text_size=1.2f`, `COLOR_BLIND_RED` (always red, pattern 7 — same constant as the settings carousel). Cycle `g_game_state.setup.selected_back` (wrap 0..BACK_DECK_COUNT-1, skipping locked decks)
- **Card preview**: IMAGE (20×28), source texture from `TEX_ENHANCERS` with per-deck tex coords `(1 + sel_back * 71, 1)`. Falls back to `TEX_8BIT_DECK_LOW` if enhancers unavailable.
- **Deck name**: LABEL, text from `g_deck_configs[sel_back].name`, `COLOR_CREAM_BRIGHT`, `text_size=1.0f`
- **Pagination dots**: 15 dots (6px, 12px spacing), custom draw `draw_pagination_dots()`; active dot = `COLOR_WHITE`, inactive = `COLOR_TEXT_DIM`
- **Deck description**: LABEL, text from `g_deck_configs[sel_back].desc`, `COLOR_CREAM_DIM`, `text_size=0.9f`

#### 4. Stake carousel section (hl=1, y=100–134)

- **"STAKE" label**: LABEL, `text_size=0.8f`, `COLOR_TEXT_DIM`, small uppercase
- **Arrows**: `<` / `>` LABELs, `text_size=1.0f`, `COLOR_BLIND_RED` (always red, pattern 7). Cycle `g_game_state.setup.selected_stake` (clamped 0..min(STAKE_COUNT-1, max_cleared+1))
- **Stake name**: LABEL, text from `g_stake_names[sel_stake]` (or "Locked" suffix), `COLOR_CREAM_BRIGHT`, `text_size=1.0f`
- **Stake chips row**: HBOX, 8 chip icons from `g_stake_chip_colours[]`, dimmed (0x44 alpha) above current stake level
- **Stake description**: LABEL, text from `g_stake_descriptions[sel_stake]` (or unlock hint), `COLOR_CREAM_DIM`, `text_size=0.9f`

#### 5. Separator bottom (y=138)

- 1px dim horizontal rule, same style as separator top

#### 6. Seed input (hl=4, y=148–164)

- **"Seeded Run" label**: LABEL, `COLOR_WHITE`, `text_size=1.0f`
- **Checkbox**: UI_OBJECT with custom `draw_seeded_checkbox()` — filled square, blue when `seed_edit=true`, dark grey otherwise
- **Seed value text**: UI_OBJECT with custom `draw_seed_value()` callback
  - Always visible
  - When not editing: centered text, shows "(random)" if seed string is empty
  - When editing: left-aligned text with blinking white underline cursor at `seed_cursor` position (30-frame blink cycle)
- Input uses **charset scroll** (not PSP on-screen keyboard):
  - CROSS toggles `seed_edit` mode
  - UP/DOWN cycles character at cursor through `a-z0-9`
  - LEFT/RIGHT moves cursor within seed (max 20 chars)
  - CIRCLE clears seed while editing

#### 7. Action buttons (y=186–208)

**PLAY button** (userdata=850)
- See `../../component-library.md` section 1 "Primary action button"
- Color: `COLOR_PLAY_BLUE`
- Action depends on `active_tab`:
  - tab=0 (New Run): validates stake not locked → `ui_tree_destroy()` → `game_restart_game()` → `GAME_SUBSTAGE_MENU_TRANSITION_TO_BLINDS`
  - tab=1 (Continue): `game_has_save_data()` guard → `game_load_run()` → `GAME_STAGE_BLINDS` + the run-start cover (`game_start_run_cover()`; animation-timing.md section 1, #1729)
  - tab=2 (Challenges): `ui_tree_destroy()` → `GAME_SUBSTAGE_MENU_CHALLENGES`

**Back button** (userdata=860)
- See `../../component-library.md` section 1 "Back button" (pattern 5) — created via `ui_create_subpage_back_button(860)` in `ui_build_run_setup()`, `name = "rs_back_btn"`
- Color: `COLOR_BACK_AMBER`
- Action: `on_activate_rs_back` (wired on the focusable button child) → `ui_tree_destroy(&g_run_setup_root)` → `game_return_to_main_menu()`
- Focus: standard 1px white focus border (the old "brighten on focus" colour flip was removed in #643 S6)

---

## 3. Input

### Navigation order

**UP/DOWN cycling:** hl=0 (deck) → hl=1 (stake) → hl=4 (seed) → hl=2 (PLAY) → hl=3 (Back) → back to 0.

When `hl==4` and `seed_edit` is active, UP/DOWN cycle the seed character instead of navigating.

| Button | Action |
|--------|--------|
| UP/DOWN | Cycle through nav order |
| LEFT/RIGHT | hl=0: cycle decks. hl=1: cycle stakes. hl=4: move seed cursor |
| LB/RB | Cycle tabs (New Run / Continue / Challenges) |
| CROSS | hl=4: toggle seed edit. hl=2: perform tab action. hl=3: back |
| CIRCLE | hl=4 and editing: clear seed. Otherwise: back to main menu |

### Focus zones (highlighted_item)

| hl | Zone | LEFT/RIGHT action |
|----|------|-------------------|
| 0 | Deck carousel | Cycle decks (wrap, skip locked) |
| 1 | Stake carousel | Cycle stakes (clamp to unlocked+1) |
| 4 | Seed input | Move cursor LEFT/RIGHT |
| 2 | PLAY button | — |
| 3 | Back button | — |

### PLAY action per tab

- **New Run (tab=0):** validate stake not locked → `game_restart_game()` → `GAME_SUBSTAGE_MENU_TRANSITION_TO_BLINDS`
- **Continue (tab=1):** `game_has_save_data()` guard → `game_load_run()` → `GAME_STAGE_BLINDS`
- **Challenges (tab=2):** `ui_tree_destroy()` → `GAME_SUBSTAGE_MENU_CHALLENGES`

---

## 4. Visual styling

- Modal/backdrop: See `../../component-library.md` section 2 "Standard modal panel" / section 4 "Standard backdrop"
- Tab underline: red bar below active tab via `draw_tab_underline()` custom draw
- Separators: dim horizontal 1px lines at y=38 and y=138
- Section labels "DECK" and "STAKE" in small caps, dim color
- Card preview: `TEX_ENHANCERS` with per-deck tex coords (row=N/7, col=N%7), fallback `TEX_8BIT_DECK_LOW`
- Chips: from `chips.png` (`TEX_CHIPS`) if available, fallback letter chips
- Focus on PLAY/Back: standard 1px white focus border (was a background-colour brighten; removed in #643 S6)
- CRT overlay + vignette: Yes (behind modal)

### Colors

| Role | Constant | Hex |
|------|----------|-----|
| Modal bg | `COLOR_DARK_GREY` | `0xFF666666` |
| Modal border | `COLOR_WHITE` | `0xFFFFFFFF` |
| Active tab text | `COLOR_WHITE` | `0xFFFFFFFF` |
| Inactive tab text | `COLOR_TEXT_DIM` | `0xFF888888` |
| Continue tab (inactive, available) | `COLOR_TEXT_DIM` 0xAA alpha | `0xAA888888` |
| Continue tab (unavailable) | `COLOR_TEXT_DIM` 0x44 alpha | `0x44888888` |
| Tab underline | `draw_tab_underline` | `0xFF162EFF` (ABGR) — #FF2E16 red |
| Section label "DECK"/"STAKE" | `COLOR_TEXT_DIM` | `0xFF888888` |
| Deck/stake arrows | `COLOR_BLIND_RED` | `0xFF4444FF` (ABGR) — red, pattern 7 |
| Deck name | `COLOR_CREAM_BRIGHT` | `0xFFEEEEFF` |
| Deck desc | `COLOR_CREAM_DIM` | `0xFFCCCCEE` |
| Stake name | `COLOR_CREAM_BRIGHT` | `0xFFEEEEFF` |
| Stake desc | `COLOR_CREAM_DIM` | `0xFFCCCCEE` |
| Pagination dot (active) | `COLOR_WHITE` | `0xFFFFFFFF` |
| Pagination dot (inactive) | `COLOR_TEXT_DIM` | `0xFF888888` |
| Separator lines | `COLOR_TEXT_DIM` 0x44 alpha | `0x44888888` |
| PLAY button | `COLOR_PLAY_BLUE` | `0xFF9E5710` |
| Back button | `COLOR_BACK_AMBER` | `0xFF0677D9` |
| Seeded checkbox on | `COLOR_ACCENT_BLUE` | blue |
| Seeded checkbox off | `COLOR_DARK_GREY_2` | `0xFF444444` |
| Seed text | `COLOR_WHITE` | `0xFFFFFFFF` |
| Seed placeholder | `COLOR_TEXT_DIM` | `0xFF888888` |
| Cursor | `COLOR_WHITE` | `0xFFFFFFFF` |

---

## 5. Transitions

| From | To | Animation |
|------|----|-----------|
| Main menu (PLAY) | Run config | Cut — `ui_menu_enter_run_setup()` writes the `sub_stage` (`src/ui/ui_menu.c:22`); run setup replaces the menu (#1434), it is not an overlay (animation-timing.md section 2) |
| Run config (PLAY, New Run) | Blind select | **Cover, not a slide** — the shuffle/deal splash plus the menu's own fade-to-black, then a direct `GAME_STAGE_BLINDS` write from `game_start_run()` (`src/game_state.c:466`) whose cover is held opaque 0.3s across the switch and eased off over 0.3s (`src/game_state.c:517`, `:883`; animation-timing.md section 1, #1724/#1729) via `GAME_SUBSTAGE_MENU_TRANSITION_TO_BLINDS` |
| Run config (PLAY, Continue) | Blind select | **Cover, not a slide** — the same cover armed by the bare `GAME_STAGE_BLINDS` write (`src/input/input_menu.c:212`; the main-menu copies at `:583` and `:747`): opaque on the switch, held 0.3s, then eased off over 0.3s (animation-timing.md section 1, #1729). No splash — the cover is the whole transition |
| Run config (PLAY, Challenges) | Challenge list | Cut — direct `sub_stage` write (`src/input/input_menu.c:218`, main-menu copy at `:602`), destroy run setup |
| Run config (Back) | Main menu | Cut — direct `sub_stage` write (`game_return_to_main_menu()`); run setup is not an overlay (#1434) |
| Tab switch | Tab switch | Instant |

---

## 6. State variables

| Variable | Type | Purpose |
|----------|------|---------|
| `g_game_state.setup.active_tab` | int | Active tab (0=NewRun, 1=Continue, 2=Challenges) |
| `g_game_state.setup.selected_back` | int | Current deck index (0..BACK_DECK_COUNT-1) |
| `g_game_state.setup.selected_stake` | int | Current stake index (0..STAKE_COUNT-1) |
| `g_game_state.setup.seed_edit` | bool | Whether seed input is active |
| `g_game_state.setup.seed_cursor` | int | Cursor position within seed (0-19) |
| `g_game_state.run.seed` | char[21] | Seed string (max 20 chars + null) |
| `g_profiles[].max_stake[deck]` | int | Highest unlocked stake per deck |
| `g_game_state.ui_anim.highlighted_item` | int | Focus zone (0=deck, 1=stake, 4=seed, 2=play, 3=back) |

---

## 7. Agent notes

### Files to create/modify
- `src/ui/ui_run_setup.c` — build, draw, update, destroy for the screen
- `src/input/input_menu.c` — `game_input_update_run_setup()` for run setup input handling

### Helpers to use
- `ui_build_from_def()` — build tree from `ScreenDef` array in `run_setup_def[]`
- `post_build_card_preview()` — creates IMAGE child for card back (from `TEX_ENHANCERS` or `TEX_8BIT_DECK_LOW`)
- `post_build_chips_row()` — builds the current-stake chip from `g_stake_chip_colours[]`
- `draw_stake_column()` — custom draw of the per-deck 8-stake win column (#1058, reference `G.UIDEF.deck_stake_column`): won stakes filled with the stake colour, unwon-but-unlockable dimmed, locked stakes greyed + smaller, selected stake outlined
- `ui_update_run_setup_data()` — updates dynamic labels every frame (deck name/desc, stake name/desc, arrow colors, pagination, card preview on deck change, tab colors, focus sync)
- `draw_seed_value()` — custom draw for seed text with blinking cursor
- `draw_tab_underline()` — custom draw for active tab red underline
- `draw_pagination_dots()` — custom draw for 15 deck indicator dots
- `draw_seeded_checkbox()` — custom draw for seed edit toggle
- `draw_separator_line()` — custom draw for 1px horizontal rule
- `position_nodes()` — fixed layout after build
- `game_restart_game()` — resets game state before PLAY transition (New Run)
- `game_load_run()` — loads saved game (Continue tab)
- `game_has_save_data()` — guards Continue tab focusability

### Edge cases
- Continue tab: non-focusable when `!game_has_save_data()`, LB/RB skips it during tab cycling
- Challenges tab: always available
- Stake locked: PLAY button has no effect, stake name shows "(Locked)" suffix, description shows unlock hint
- Deck navigation: arrows skip locked decks (wrap at both ends)
- Stake clamp: min 0, max `min(STAKE_COUNT-1, max_cleared+1)` when using unlocked-only mode
- Pagination: 15 dots, active dot highlighted white, rest dim
- Card preview: uses `TEX_ENHANCERS` with per-deck texture coords `(1 + sel_back * 71, 1)`, falls back to `TEX_8BIT_DECK_LOW` generic back
- Seed input: charset scroll (a-z, 0-9) via UP/DOWN when editing; max 20 chars; CROSS toggles edit mode; CIRCLE clears seed while editing
- Seed field always visible — "(random)" placeholder when empty and not editing
- Focus sync: `ui_sync_overlay_focus()` called inside input handler so tree focus follows immediately in same frame
- Separator lines: drawn at y=38 and y=138, 1px with 0x44 alpha
- Arrow colors: always red (`COLOR_BLIND_RED`, pattern 7) — both deck and stake arrows, matching the settings carousel styling (#812)

## See Also
- [[docs/design/specs/_template|Spec Template]]
- [[docs/architecture/game-systems|Game Systems]]
- [[docs/feature-parity|Feature Parity]]
