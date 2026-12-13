---
type: doc
status: done
area: project
tags: [booster,open]
---

# Screen: Booster Pack Opening

**Current** — Screen: Booster Pack Opening.
**Purpose:** Open a purchased booster pack — select a card to add to your run.
**Source:** `INPUT_FOCUSED_ZONE_BOOSTER_ITEMS` active, `g_game_state.shop.opened_booster` set
**Build approach:** `ScreenDef` + tree (src/screen/booster.c) + legacy overlay draw

---

## 1. Layout

```
┌──────────────────────────────────────────────────┐
│ ┌──────────────┐                                 │
│ │ SHOP         │                                 │
│ │ Improve run! │  Standard Pack — Choose 1       │
│ │              │                                 │
│ │ Round score  │    ┌──────┐ ┌──────┐ ┌──────┐  │
│ │ 0            │    │♠ J♦  │ │ 10♠  │ │  7♠  │  │
│ │   ●          │    │+10ch │ │      │ │      │  │
│ │ Hands: 4     │    │ ▓    │ │      │ │      │  │
│ │ Discards: 4  │    │SELECT│ │      │ │      │  │  ← 3 cards
│ │ Money: $3    │    └──────┘ └──────┘ └──────┘  │
│ │ Ante: 2/8    │                                 │
│ │ Round: 3     │        [ Skip   △ ]            │
│ │              │                                 │
│ │ Joker: 1/5 ▓ │                                 │
│ │ Voucher:0/2  │                                 │
│ │ Deck: 52/52  │                                 │
│ └──────────────┘                                 │
│     Background: red/black swirl + confetti       │
└──────────────────────────────────────────────────┘
```

### Coordinates

| Element | X | Y | W | H | Notes |
|---------|---|---|---|---|-------|
| Sidebar (SHOP variant) | 4 | 0 | 118 | 272 | Shop sign + metrics |
| Content area | 122 | 0 | 358 | 272 | Right of sidebar |
| Prompt text | center | 28 | auto | 18 | "Standard Pack — Choose 1" |
| Card row | center | 112 | auto | 66 | HBOX, 3-5 cards (VBOX-centred) |
| Card slot (each) | — | — | 49 | 66 | `BOOSTER_CARD_WIDTH × BOOSTER_CARD_HEIGHT` (~49×66, reference ratio) |
| Card row gap | — | — | 8 | — | Between cards |
| Skip button | center | 124 | 80 | 20 | Grey, Y/TRIANGLE |
| Joker slots (real) | 4 | 4 | — | 56 | Behind overlay, owned jokers visible |
| Voucher slots (real) | — | — | — | — | Behind overlay, owned vouchers visible |

### Card row layout

```
pack_size = booster_total_items  # typically 3 (standard/jumbo) or 5 (mega)
total_w = pack_size * BOOSTER_CARD_WIDTH + (pack_size - 1) * 8
start_x = CANVAS_X + (CANVAS_W - total_w) / 2.0f

for i in range(pack_size):
    x = start_x + i * (BOOSTER_CARD_WIDTH + 8)
    y = 112  # VBOX-centred; the host suite measures 112.1 for the standard pack
```

`BOOSTER_CARD_SCALE` is 1.43: the gameplay card is 34×46, the reference
card-to-screen ratio on 480×272 is about 49×65, and a uniform scale preserves
the atlas's 69:93 aspect (48.6×65.8). Five cards at 49 + 4×8 gaps = 277 px,
inside the 358 px content column.

---

## 2. Build

### Root node
- **Type:** `ui_zstack` (background → sidebar → content → skip button)
- **Properties:** `expand_w=true, expand_h=true`

### Elements (ordered by z-index)

#### 1. Background — red/black swirl + confetti
- **Type:** Direct draw
- **Override:** Switch from standard green gameplay bg to red/black palette
- **Function:** `game_draw_animated_background()` with colour override
- **Confetti:** Particle effect (existing `game_draw_confetti()` or procedural)
- **CRT:** Active
- **Vignette:** Active

#### 2. Sidebar (SHOP variant)
- See ../specs/sidebar.md — SHOP variant
- **Build:** VBOX via `ui_build_sidebar(root, &spec)`
- **Spec:** `variant=SIDEBAR_SHOP, sign.kind=SIGN_KIND_SHOP, show_shop_subtitle=1, subtitle="Improve your run!"`
- **Data walk:** `ui_update_sidebar_data()` — hands, discards, money, ante, round
- **Joker counter:** userdata `100` — "1/5"
- **Voucher counter:** userdata `101` — "0/2"

#### 3. Overlay backdrop
- See ../../component-library.md section 4 (Standard backdrop). Layer: `OVERLAY_LAYER_MODAL`.

#### 4. Content VBOX (centered)
- **Type:** `VBOX`
- **Properties:** `expand_w=true, expand_h=true, layer=OVERLAY_LAYER_MODAL`

##### 4a. Top spacer (flex)
- **Type:** `ui_spacer`, `expand_h=true`

##### 4b. Prompt label
- **Type:** `LABEL`. See ../../component-library.md section 3 (Section header). `text_size=0.9f`, `COLOR_WHITE`.
- **Text:** `"Standard Pack — Choose 1"` / `"Buffoon Pack — Choose 1"` / `"Choose 2"` (mega)
- **Userdata:** `200`
- **Update logic:**
  ```c
  if (g_game_state.shop.opened_booster.size == BOOSTER_PACK_SIZE_MEGA)
      text = "Choose 2";
  else
      text = "Choose 1";
  ```

##### 4c. Card item row
- **Type:** `HBOX`
- **Userdata:** `201`
- **Properties:** `expand_w=true, min_h=BOOSTER_CARD_HEIGHT, halign=center, valign=center`
- **Gap:** `8`
- **Max slots:** `5` (`MAX_BOOSTER_SLOTS`)

###### Card slot (repeated up to 5)
- **Type:** `IMAGE`
- **Size:** `BOOSTER_CARD_WIDTH × BOOSTER_CARD_HEIGHT` (~49×66)
- **Userdata:** `210 + i` (i = 0..4)
- **Color:** `COLOR_DIM_HINT`
- **Visible:** `false` (set per-frame in update)
- **Texture:** Set per-frame based on item type and reveal state:
  - **Unrevealed** (`booster_reveal_tick < (i+1) * BOOSTER_REVEAL_FRAMES`):
    - Texture: `TEX_8BIT_DECK_LOW`
    - UV: `{0, 0, TEXTURE_CARD_WIDTH, TEXTURE_CARD_HEIGHT}`
    - Color: `COLOR_WHITE`
  - **Revealed + Joker** (`ITEM_TYPE_JOKER`):
    - Texture: `TEX_JOKERS`
    - UV: `g_joker_types[item->info.joker.type].u/v` via `ui_set_atlas_uv(n, u, v, 7)`
  - **Revealed + Tarot** (`ITEM_TYPE_TAROT`):
    - Texture: From `game_item_tile(ITEM_TYPE_TAROT, ...)`
    - UV: From tile lookup
  - **Revealed + Planet** (`ITEM_TYPE_PLANET`):
    - Texture: From `game_item_tile(ITEM_TYPE_PLANET, ...)`
    - UV: From tile lookup
  - **Revealed + Spectral** (`ITEM_TYPE_SPECTRAL`):
    - Texture: From `game_item_tile(ITEM_TYPE_SPECTRAL, ...)`
    - UV: From tile lookup
  - **Revealed + Card** (`ITEM_TYPE_CARD`):
    - Texture: `TEX_8BIT_DECK_LOW`
    - UV: Rank/suit based — `rank_in_row = rank % 7`, `rank_row = rank / 7`
    - `uv[0] = rank_in_row * TEXTURE_CARD_WIDTH`
    - `uv[1] = (suit * 2 + rank_row) * TEXTURE_CARD_HEIGHT`

##### 4d. Bottom spacer (flex)
- **Type:** `ui_spacer`, `expand_h=true`

##### 4e. Skip button
- See ../../component-library.md section 1 (Danger button). Overrides below.
- **Text:** `"Skip"`, see ../../font-hierarchy.md section 3 (Body text), `font_size=9`.
- **Color:** `COLOR_BUTTON_GREY` (`0xFF555555`)
- **Size:** `80 × 20`, `position: {halign=center}`
- **Input:** Y / TRIANGLE
- **Action:** Skip pack, receive $ (`g_game_state.economy.wealth += skip_value`)

#### 5. SELECT overlay on focused card
- **Type:** Direct draw (legacy `game_draw_booster_selected_item()`)
- **Condition:** When `input_focused_zone == INPUT_FOCUSED_ZONE_BOOSTER_ITEMS`
- **Content:** "SELECT" label + arrow indicator below focused card
- **Position:** Below focused card slot (card_y + BOOSTER_CARD_HEIGHT + 2)
- **Color:** `COLOR_ACCENT_BLUE`
- **Trigger:** R-trigger calls `game_use_booster_item()`

---

## 3. Input

See ../../input-matrix.md section 2 (Booster Open) for per-screen mapping. Override notes in section 4.

### Focus management

- Focus zone: `INPUT_FOCUSED_ZONE_BOOSTER_ITEMS`
- Highlighted item: `g_game_state.ui_anim.highlighted_item` (0..pack_size-1)
- Focused card raises via spring animation + shows SELECT overlay
- `g_focused_node` pointer managed in `ui_update_booster_open()`:
  ```c
  if (g_focused_node) { g_focused_node->focused = false; g_focused_node = NULL; }
  // ...
  if (zone == BOOSTER_ITEMS && idx == highlighted_item)
      n->focused = true;
  ```

---

## 4. Visual styling

| Property | Value |
|----------|-------|
| **Background** | Red/black swirl + confetti (override default green gameplay bg) |
| **Sidebar** | SHOP variant — baked PNG overlays, shop sign animation |
| **Overlay** | Semi-transparent dark backdrop (`OVERLAY_BACKDROP_COLOR`) |
| **CRT overlay** | Yes |
| **Vignette** | Yes |

### Colors

| Role | Constant | Hex |
|------|----------|-----|
| Sidebar bg | `COLOR_SIDEBAR_BG` | `0xFF1A1A2E` |
| Sidebar lower panel | `COLOR_SIDEBAR_PANEL_BG` | `0xFF5E5A54` |
| Prompt text | `COLOR_WHITE` | `0xFFFFFFFF` |
| Skip button | `COLOR_BUTTON_GREY` | `0xFF555555` |
| SELECT overlay | `COLOR_ACCENT_BLUE` | `0xFFE0A82B` |
| Card back (unrevealed) | `COLOR_WHITE` | `0xFFFFFFFF` |
| Unavailable item tint | `COLOR_DIM_HINT` | `0x44000000` |

### Card states

| State | Visual | Description |
|-------|--------|-------------|
| **Unrevealed** | Card back (generic, `TEX_8BIT_DECK_LOW`) | Flip animation in progress |
| **Revealed** | Full card art (joker/tarot/planet/spectral/playing card) | Shown after `(i+1) * BOOSTER_REVEAL_FRAMES` ticks |
| **Focused** | Raised position, SELECT overlay, popover hint | `game_draw_booster_selected_item()` draws indicator |
| **Selected** | Card disappears from row (added to hand/collection) | `available=false` |

---

## 5. Transitions

See ../../animation-timing.md section 2 — the switch into the booster sub-stage is made from inside the booster's event coroutine, where the #844 mask is skipped (`src/game_state.c:894`), so it is a cut. The "spring fade-in/out timing" this line used to claim was never shipped — the container's show/hide is instant by design.

| From | To | Animation |
|------|----|-----------|
| Shop screen | Booster open | Pack slides down from top (0.3s), reveal animation starts |
| Pack initial | Cards revealed | Sequential flip: card 0 at `BOOSTER_REVEAL_FRAMES`, card 1 at `2×BOOSTER_REVEAL_FRAMES`, etc. |
| Card selected (R) | Return to shop | Card flies to joker/consumable slot → modal closes |
| Skip (Y) | Return to shop | Pack slides up, money counter +$N |
| CIRCLE (confirm) | Return to shop | Overlay fades out |

### Reveal timing

```
BOOSTER_REVEAL_FRAMES = 15  (at 60fps = 250ms per card)
card_0 revealed at tick 15
card_1 revealed at tick 30
card_2 revealed at tick 45
(etc.)
```

---

## 6. State variables

| Variable | Type | Purpose |
|----------|------|---------|
| `g_booster_root` | `UINode*` | Persistent tree root |
| `g_game_state.shop.opened_booster` | `ShopOpenedBooster` | Current pack type/size |
| `g_game_state.shop.opened_booster.size` | int | Pack size: standard=1, mega=2 |
| `g_game_state.shop.booster_total_items` | int | Number of items in pack (3 or 5) |
| `g_game_state.shop.booster_items[5]` | `Item[]` | Items in the pack, each with `type`, `info`, `available` |
| `g_game_state.shop.booster_reveal_tick` | int | Incremented each frame, drives flip animation |
| `g_game_state.ui_anim.highlighted_item` | int | Currently focused slot index |
| `g_game_state.input_state.input_focused_zone` | enum | `INPUT_FOCUSED_ZONE_BOOSTER_ITEMS` |
| `g_game_state.shop.display_wealth` | float | Lerped money display value |

### Pack type → prompt mapping

| Pack type | Prompt text | Size |
|-----------|-------------|------|
| Standard Pack | "Standard Pack — Choose 1" | 1 |
| Buffoon Pack | "Buffoon Pack — Choose 1" | 1 |
| Mega Standard Pack | "Mega Standard Pack — Choose 2" | 2 |
| Mega Buffoon Pack | "Mega Buffoon Pack — Choose 2" | 2 |
| Jumbo Standard Pack | "Standard Pack — Choose 1" | 1 |
| Jumbo Buffoon Pack | "Buffoon Pack — Choose 1" | 1 |

---

## 7. Agent notes

### Files to modify
- `src/screen/booster.c` — tree build (`ui_build_booster_open`), data update (`ui_update_booster_open`)
- `src/draw_gameplay.c` — `game_draw_booster_items()` for legacy overlay draws (focus SELECT indicator, popover)
- `src/input/input_game.c` — `game_input_update_booster_items()` for navigation + selection
- `src/events_actions.c` / `src/events_actions_shop_buy.c` — booster item use dispatch
- `src/screen/shop.c` — transition to booster open mode

### Existing helpers
- `ui_build_booster_open()` — builds the overlay tree (prompt, card slots, skip button)
- `ui_update_booster_open()` — updates all card textures, reveal state, focus per frame
- `game_draw_booster_items()` — legacy draw for SELECT overlay and hint popover
- `game_draw_booster_selected_item()` — draws the SELECT indicator below focused card
- `game_input_update_booster_items(bool no_input)` — handles LEFT/RIGHT navigation, R-trigger select, Y skip
- `game_use_booster_item()` — processes selected item (adds joker/tarot/planet/spectral/card)
- `game_item_tile(ITEM_TYPE_*, data, &tex, &u, &v, &tw)` — texture/UV lookup for all item types
- `g_booster_draw_dispatch[]` — per-item-type draw function table
- `g_booster_hint_dispatch[]` — per-item-type hint function table
- `BOOSTER_REVEAL_FRAMES = 15` — flip animation duration constant
- `MAX_BOOSTER_SLOTS = 5` — max items in any pack

### Background switch
- On booster open: override `game_draw_animated_background()` palette to red/black
- Restore green gameplay bg when booster closes
- Use existing particle system for confetti fragments (or `game_draw_confetti()`)

### Edge cases
See ../../edge-states.md section 6 (Booster Open) for pack size, reveal, and selection states.

Additional screen-specific edge cases:
- Pack with fewer than `MAX_BOOSTER_SLOTS` items: remaining slots stay invisible
- All items already taken (`available == false`): pack auto-closes
- Mega pack (Choose 2): first selection reduces pick count; second selection closes pack
- Skip confirmation: show brief "Are you sure?" dialog on CIRCLE
- Popover hint: show card info (rank/suit, chips, enhancement, edition) for focused card
- Focus indicator synced between tree node and legacy overlay draw (position copied via `item->info.draw.x/y`)

## See Also
- [[docs/design/specs/ingame|In-Game]]
- [[docs/architecture/game-systems|Game Systems]]
- [[docs/feature-parity|Feature Parity]]
