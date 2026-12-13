---
type: doc
status: done
area: project
tags: [ingame]
---

# Screen: In-Game Playfield

**Current** — Screen: In-Game Playfield.
**Purpose:** Main gameplay screen — play hands, discard, sort, and peek at deck during an active round.
**Source:** `GAME_STAGE_INGAME` / `GAME_SUBSTAGE_INGAME_PICK_HAND`
**Build approach:** `ScreenDef` + tree (src/screen/ingame.c)

---

## 1. Layout

> **Pre-panel record.** The diagram and the coordinates table below are the frame as
> measured before the panel landed (`ingame_frame_120.png`, `v3852`): they still place the
> action bar in the playzone's bottom rail and the hand fan at its pre-panel position.
> **§8** and #2562 replaced both — 53 and 54 own the table and the dock, and the rail is
> 54's content — so read the rail and hand rows here as history rather than as the design,
> and re-measure them when the `ingame` golden is next recorded.

```
┌──────────────────────────────────────────────────┐
│ ┌──────────────┐                                 │
│ │Small Blind   │  ┌────┐ ┌────┐ ┌────┐ ┌────┐  │
│ │ ●300 $$$     │  │    │ │    │ │    │ │    │  │  │  ← joker slots (5)
│ │ Hands: 4     │  │Jkr │ │Jkr │ │Jkr │ │Jkr │  │  │     (empty outlines)
│ │ Discards: 4  │  │ 1  │ │ 2  │ │ 3  │ │ 4  │  │
│ │ Money: $4    │  └────┘ └────┘ └────┘ └────┘  │
│ │ Round: 1     │  ┌────┐ ┌────┐                 │
│ │ Score: 0     │  │Vouc│ │Vouc│                 │  ← voucher slots (2)
│ │ Ante: 1/8    │  │ 1  │ │ 2  │                 │     (empty)
│ │ Deck: 44/52  │  └────┘ └────┘                 │
│ │ [Run Info]   │  ♥ ♥ ♥ ♣ ♣ ♣ ♥ ♦          ┌──┐  │  ← hand fan (8 cards)
│ │ [Options]    │  8♥ 7♥ 6♥ 8♣ 5♣ 3♣ 9♦ K♠  │▓▓│  │     fan clamped short of
│ └──────────────┘                           └──┘  │     the deck column
│           [PLAY] [Rank│Suit] [DISCARD]           │  ← action bar, left of deck
└──────────────────────────────────────────────────┘
```

### Coordinates

| Element | X | Y | W | H | Notes |
|---------|---|---|---|---|-------|
| Sidebar | 4 | 0 | 118 | 272 | `see sidebar.md section 3 (in-game variant)` |
| Playzone | 126 | 0 | 354 | 272 | Right canvas area; tree content width (`CANVAS_W − margin[3]=4`) |
| Joker zone | 130 | 4 | 268 | 56 | Semi-transparent dark bg, corner_r=4 |
| Joker slots (×5) | 134 | 8 | 34 | 46 | Per slot, `CARD_WIDTH × CARD_HEIGHT`, gap=4 |
| Joker counter | right | bottom | auto | 10 | "0/5", `text_size=0.6f` |
| Consumable zone | 402 | 4 | 74 | 56 | Fixed 88px wide (was 88, now 74) |
| Consumable slots (×2) | 406 | 8 | 34 | 46 | 2 slots |
| Consumable counter | right | bottom | auto | 10 | "0/2" |
| Hand container | 126 | 56 | 354 | 188 | Fills between joker row and bottom rail (tree-derived) |
| Deck pile | 407 | 195 | 34 | 48 | Screen coords (`CANVAS_X + DECK_PILE_X`, `DECK_PILE_Y`). Alone in its own column at the right of the playzone; the rail's gutter reserves it |
| Bottom rail | 164 | 244 | 209 | 22 | Buttons only, `COLOR_BOTTOM_RAIL_BG`, corner_r=5. Tree-derived: content-width (`min_w=209`, `max_w=DECK_PILE_X`) centred in the space left of the deck column. Measured x 164..372 |
| Sort Rank btn | 229 | 244 | 36 | 22 | Tree-derived; measured. `0xCC8A6A4A`, `text_size=0.5f` |
| Sort Suit btn | 268 | 244 | 36 | 22 | Tree-derived; measured. `0xCC8A6A4A`, `text_size=0.5f` |
| Play Hand btn | 164 | 244 | 62 | 22 | Tree-derived; measured. `COLOR_PLAY_GREEN`, `text_size=0.7f` |
| Discard btn | 307 | 244 | 66 | 22 | Tree-derived; measured. `COLOR_DISCARD_RED`, `text_size=0.6f` |
| Hand type preview | center | 68 | auto | 14 | "Flush (Lv.1)", visible when cards selected |

---

## 2. Build

### Root node
- **Type:** `ui_hbox`
- **Properties:** `expand_w=true`, `expand_h=true`

### Elements (ordered by z-index)

#### 1. Background — green felt
- **Type:** Direct draw (`game_draw_ingame()`)
- **Function:** `graphics_draw_solid_quad(CANVAS_X, 0, CANVAS_W, SCREEN_HEIGHT, COLOR_FELT_STANDARD)`
- **Boss blind variant:** `COLOR_FELT_BOSS` (`0xFF3A2E20`)

#### 2. Vignette + CRT overlay
- **Type:** Direct draw
- **Vignette:** `TEX_BG_VIGNETTE`
- **CRT:** `TEX_GEN_CRT_OVERLAY`, ~12% opacity

#### 3. Left margin spacer
- **Type:** `ui_spacer`
- **Size:** `4 × 0`

#### 4. Sidebar
- **See:** sidebar.md section 3 (in-game variant — active blind summary with score/chips/mult)
- **Data walk:** `ui_update_sidebar_data()` handles userdata 2-15, 18-22 and 23-28 (blind info, score, chips/mult, hands, discards, money, ante, round, hand level, xMult, button labels; and the in-game header's box — the box background, the blind chip badge, "Score at least", the reward line and the two debuff rows). The blind chip badge is ud 24: the reference's current-blind sprite (`G.GAME.blind.children.animatedSprite`) in `create_UIBox_HUD_blind()`, the box that is also the port's in-game header (#1666 follow-up).
- **IDs:** sidebar root=`509`, score panel=`504`, chips block=`505`, mult block=`506`, separator=`507`, hands tile=`520`, discards tile=`521`, wallet tile=`522`, ante tile=`523`, round tile=`524`, run info btn=`502`, options btn=`503` (shop: info box=`511`, sign host=`510`); the in-game header's box is addressed by userdata rather than id — `23` the box, `24` the blind chip badge (the reference's current-blind sprite, drawn since #1666's follow-up), `25` "Score at least", `26` the reward line, `27`/`28` the debuff rows.

#### 5. Playzone (right column)
- **Type:** `VBOX`
- **Position:** `{expand_w=true, expand_h=true, margin[3]=4, layer=2}`

##### 5a. Joker + consumable row
- **Type:** `HBOX`
- **Size:** `expand_w=true, min_h=56`

###### Joker zone
- **Type:** `VBOX`
- **Size:** `expand_w=true, h=56`
- **Surface:** no fill — the zone is the shared `panel_shadow` (0.20 black, radius 8, offset 0), so the felt
  shows through. `COLOR_ZONE_BG` is no longer painted here (#2746).
- **Corner radius:** `12` (the shadow's), **margin:** `{4,4,4,4}`, **layer:** `3`
- **Joker slots (×5):** `HBOX` at `{expand_w=true, expand_h=true, halign=start, valign=center}`
  - Each slot: `VBOX(CARD_WIDTH, CARD_HEIGHT)`, `userdata=200+N`, `no_fill=true`
  - Card art drawn directly by `game_draw_item_cards()` using `game_item_tile(ITEM_TYPE_JOKER, ...)`
- **Joker counter:** `LABEL`, userdata `100`, `halign=end`, `valign=end`

###### Consumable zone
- **Type:** `VBOX`
- **Size:** `88 × 56` (expand_h)
- **Surface:** the shared `panel_shadow` again (no fill, #2746), **margin:** `{4,4,4,4}`, **layer:** `3`
- **Consumable slots (×2):** `HBOX`, same pattern as jokers
  - Each slot: `userdata=205+N`, `no_fill=true`
  - Card art drawn directly by `game_draw_item_cards()` using `game_item_tile(ITEM_TYPE_TAROT/PLANET/SPECTRAL, ...)`
- **Consumable counter:** `LABEL`, userdata `101`

##### 5b. Hand type preview label
- **See:** component-library.md section 3 (body text)
- **Font size:** JSON font_size 11 → `text_size 0.85f`
- **Text:** Dynamic — e.g. `"Flush (Lv.1)"`
- **Userdata:** `132`
- **Visible:** when `selected_cards_count > 0 && current_poker_hand != NONE`
- **Layer:** `3`

##### 5c. Hand container (placeholder)
- **Type:** `VBOX`
- **Properties:** `expand_w=true, expand_h=true, layer=1`
- **Superseded for the hand's position (22 Oct, #2562).** The container is still the
  flow host that fills the space between the joker row and the dock, but the cards no
  longer position themselves from it: the hand is region 53's content and draws inside
  it (§8), so the fan's area is 53's rect, its rest band is the region's band, and the
  popover follows the focused card's rect. `game_draw_ingame_hand()` is now 53's paint
  hook, not a screen-level draw. The fan's shape is still `hand_layout_fan_slot()`
  (#2473); the draw reads it, it does not compute it.

##### 5d. Bottom rail (action bar)

> **Landed 22 Oct (#2562), reworked #2744.** The rail is the play area's (53) last band: the four buttons
> are children of `UI_ID_PANEL_TABLE_RAIL`, **154 × 18, centred at 185,248**, six pixels above the
> screen's bottom edge. No tray, no fill, no shadow — the buttons are the only chrome. The dock (54) that
> held the bar is gone (`§8`). What follows is the rail this replaces (`v3852`, then #2562's dock bar).

- **Type:** `HBOX` — **buttons only**. Hands and discards live in the sidebar (`sidebar.md` §3); the
  "Selected: N" line is drawn under the hand fan.
- **Row:** `2 × 39 + 2 × 29 + 3 × 6 = 154` wide, `18` tall, at `185,248` (`PANEL_RAIL_X/Y/W/H`).
- **No container:** `no_fill`, no corner, no shadow. The band's node is 2 px larger on each side so the
  focus ring, which draws outside the focused button, is not clipped by the band's own scissor.
- **Hidden while scoring:** the rail's row and the scoring hand's band overlap, so the whole pass has no
  rail. That is a layout rule, not an animation detail.

| Element | Type | Component variant | Color | Size | Notes |
|---------|------|-------------------|-------|------|-------|
| Play Hand | BUTTON | component-library.md §1 (primary button) | `COLOR_PLAY_GREEN` | 39×18 | userdata `83`, `UI_ID_RAIL_PLAY`, `text_size=0.7f`, disabled when no cards selected |
| Sort Rank | BUTTON | component-library.md §1 (sort button) | `COLOR_GOLD` | 29×18 | userdata `81`, `UI_ID_RAIL_SORT_RANK`, `text_size=0.5f`, text `COLOR_TEXT_ON_GOLD` |
| Sort Suit | BUTTON | component-library.md §1 (sort button) | `COLOR_GOLD` | 29×18 | userdata `82`, `UI_ID_RAIL_SORT_SUIT`, `text_size=0.5f`, text `COLOR_TEXT_ON_GOLD` |
| Discard | BUTTON | component-library.md §1 (danger button) | `COLOR_DISCARD_RED` | 39×18 | userdata `84`, `UI_ID_RAIL_DISCARD`, `text_size=0.6f`, disabled when no cards selected |

All four carry `corner_r=4` and no border, so they read as fills rather than bevels. The labels fit at
these widths: the body font is 6 px per glyph at size 1.0, so `DISCARD` at 0.6f is ~25 px inside a 39 px
fill. The sizes are the owner's, dialled in `docs/design/wireframes/ingame-layout.html`.

#### 6. Tag queue badge (top-right corner)
- **Type:** Direct draw (`game_draw_tag_queue()`)
- **Position:** `x=SCREEN_WIDTH-5, y=5`, right-aligned
- **Size per icon:** `18 × 18`, gap=2
- **Max visible:** 5 tags; "+N" shown when >5
- **Texture:** `TEX_TAGS` atlas (34×34 cells, 6×5 grid → `TAGS_TEX_COUNT=30`)

---

## 3. Input
- **See:** input-matrix.md section 2 for full per-screen table + section 3 for d-pad navigation

### Screen-specific overrides

| Button | Action |
|--------|--------|
| LEFT/RIGHT | Move focus across hand cards |
| UP/DOWN (on card) | Toggle selection (add/remove from hand to play) |
| UP/DOWN (on action bar) | Move focus between action buttons |
| LEFT/RIGHT (on Sort) | Toggle Rank↔Suit mode |
| X / CROSS | Play selected hand (when `selected_cards_count > 0 && current_hands > 0`) |
| Y / TRIANGLE | Discard selected cards (when `selected_cards_count > 0 && current_discards > 0`) |
| L-trigger | Peek at draw deck (deck-info overlay) — from the hand and action-bar zones (`ingame_peek_deck_via_l_trigger`); the joker/consumable zones keep L for sell |
| R-trigger | (reserved) |
| CIRCLE | Deselect all cards |

### Focus zones

| Zone | Items |
|------|-------|
| `INPUT_FOCUSED_ZONE_HAND` | Cards in hand fan |
| `INPUT_FOCUSED_ZONE_JOKERS` | Joker slots (future) |
| `INPUT_FOCUSED_ZONE_CONSUMABLES` | Consumable slots (future) |
| `INPUT_FOCUSED_ZONE_SORT` | Sort Rank / Sort Suit buttons |
| `INPUT_FOCUSED_ZONE_PLAY` | Play Hand button |
| `INPUT_FOCUSED_ZONE_DISCARD` | Discard button |
| `INPUT_FOCUSED_ZONE_DECK` | Deck pile — reached with RIGHT from the rightmost hand card; CROSS opens the deck-info overlay (`game_input_update_deck`). This and L-trigger are the only peek paths — there is **no** "PEEK DECK" button |

### Card interaction

| State | Visual | Behaviour |
|-------|--------|-----------|
| Idle | Flat, base rotation | No focus |
| Focused | Raised 14px, `scale=1.2`, white 3px outline, white wash on focus entry | Popover: "8 of Clubs — +8 chips" |
| Selected | Displaced 20px forward, `scale=1.15`, gold 3px outline | Counted toward hand |
| Focused + selected | Both cues compose — gold ring at a 4px inset, the white focus ring outside it at a 7px inset (2px thick) | Focus and selection are independent states |
| Debuffed | Grey tint + X overlay | Cannot be selected |

Neighbour cards never move aside: the fan spacing is fixed (24px at n ≥ 4, 42px
at n ≤ 3, then clamped for hands too wide for the zone) and a focused or selected
card only changes its own lift, scale and outline. That matches the reference,
whose hand layout has no highlight term in X at all — the decision and its
evidence are in `docs/design/animation-timing.md` §4 (decision note #1522).

### Card popover (draw_card_popover)
```
         ┌──────────────────┐
         │  8 of Clubs      │
         │  +8 chips        │
         └──────────────────┘
              ▓  ← focused card raises up
```
- **Source:** `game_draw_card_hint()` in `draw_hints.c`
- **Position:** Above focused card (or below if too close to top of screen)

### Hand fan calculation

```
cx     = PANEL_TABLE_X + PANEL_TABLE_W / 2.0f  # 53's centre (#2562; was DRAW_HAND_X + HAND_SPLINE_W/2)
hand_y = the band the hand is in                # 117 choosing / 146→214 dropping into 54 (panel_rects.h, #2562/#2554)
spacing = 24.0f (n ≥ 4) / 42.0f (n ≤ 3)
spacing = min(spacing, (PANEL_TABLE_W - CARD_WIDTH) / (n-1))   # n > 1: clamp to the region
total_w = (n-1) * spacing
start_x = cx - total_w / 2.0f - CARD_WIDTH / 2.0f  # the BOX is centred, not the left edges (#2562)

for i in range(n):
    t = i/(n-1)                             # 0..1 across fan
    x = start_x + i * spacing
    parabola = -4 * y_rise * (t² - t)       # 0 at center, max at edges
    y = hand_y + parabola
    angle = (t - 0.5) * -fan_angle * 2.0    # rotate toward center
```

**#2562:** the area is the table region's rect, so the hand moves with 53 and `CANVAS_X` /
`HAND_SPLINE_*` stop being the hand's business. The clamp holds the fan's **box** — the first
card's left edge to the last card's right edge — inside the region: where it binds, at 13 cards in
53's 300 px (22.2 px a card), the box is the region's full width and not one pixel more. Below
that the shipped spread sets the width, so an eight-card fan is 202 px, not 300. (Before, the row
of left edges was centred, which put the fan half a card right of the area's centre and, at the
clamp, its last card 17 px outside it — the same half-card defect #1827 fixed for the played and
scored rows.) The hand's *container* is gone — 53 draws the table's background and the region's scissor is the
containment — but the band casts a shadow (#2746): the fan's bounding box plus `PANEL_SHADOW_PAD`
on each side, the `panel_shadow` radius, in the shared `COLOR_SHADOW_SOFT` (0.18 black). It is
drawn only while the hand has cards, and it does not move with the cards' selection lift.

---

## 4. Visual styling

| Property | Value |
|----------|-------|
| **Background** | Green felt `COLOR_FELT_STANDARD` (`0xFF1B5E20`) — playzone only |
| **Sidebar** | Dark charcoal `COLOR_SIDEBAR_BG` with PNG overlay backgrounds |
| **Joker zone bg** | the shared `panel_shadow` — 0.20 black over the felt, no fill (#2746); `COLOR_ZONE_BG` now only fills the booster pack's strips |
| **Bottom rail bg** | `COLOR_BOTTOM_RAIL_BG` (`0xCC0A1620`) — **no longer drawn** (#2562): the bar is 54's content and 54 draws the dock's own background; the constant is gone |
| **CRT overlay** | Yes — `TEX_GEN_CRT_OVERLAY`, ~12% opacity |
| **Vignette** | Yes — `TEX_BG_VIGNETTE` |

### Colors

| Role | Constant | Hex |
|------|----------|-----|
| Felt bg | `COLOR_FELT_STANDARD` | `0xFF1B5E20` |
| Boss felt bg | `COLOR_FELT_BOSS` | `0xFF3A2E20` |
| Play Hand btn | `COLOR_PLAY_GREEN` | `0xFF2E8B57` |
| Discard btn | `COLOR_DISCARD_RED` | `0xFF8B2020` |
| Sort btn (rail pills) | `0xCC8A6A4A` (literal) | sort-pill tint at `0xCC` alpha; nominal `COLOR_BUTTON_SORT` `0xFF4A6A8A` |
| Selection outline | `COLOR_HAND_SEL_OUTLINE` | `0xFF4488FF` |
| Gold outline (selected) | `COLOR_GOLD` | `0xFF20A5DA` |
| Warning text | `COLOR_TEXT_WARNING` | `0xFFFF6666` |

---

## 5. Transitions
- **See:** animation-timing.md section 1 (screen transitions) + section 4 (in-game animations)

| From | To | Animation |
|------|----|-----------|
| Blind Select | In-Game (PICK_HAND) | Pane slide — a **stage change** (BLINDS → INGAME): `automated_event_select_blind()` → `game_go_to_stage(GAME_STAGE_INGAME, GAME_SUBSTAGE_INGAME_PICK_HAND)` (`src/events_actions_blind_booster.c:230`, at the tail of the blind-start coroutine); 0.3s `EASE_IN_QUAD` out, 0.2s `EASE_OUT_CUBIC` in (animation-timing.md section 1, #1676) |
| In-Game | Scoring (same stage) | Cards arrange to scored row → EVENT_SHOW_NUMBER |
| In-Game | Won (WON) | Score counts up → transition to cash-out |
| In-Game | Lost (LOST_END) | Cut — the loss is INGAME + `GAME_SUBSTAGE_INGAME_LOST_END`, not a stage change (`automated_event_goto_lost_end()`, `src/events_actions.c:702`), and the #844 mask is skipped from inside the event coroutine. The red backdrop is a solid quad drawn with the layer (`game_draw_end_game_info()`, `src/screen/endgame.c:252`) and the game-over panel slides in over it (0.33s `EASE_OUT_CUBIC`, `src/events_actions.c:709`) — animation-timing.md section 1 |
| Pause overlay | In-Game | No pane slide — a same-stage `sub_stage` write (`game_input_update_pause_overlay()`, `src/input/input_pause.c:34`); the #844 mask carries the switch (0.15s black-out, `src/game_state.c:827`, then a 0.18s reveal, `src/game_state.c:817`), not an overlay fade (animation-timing.md sections 1-2) |

---

## 6. State variables

| Variable | Type | Purpose |
|----------|------|---------|
| `g_run_root` | `UINode*` | Persistent tree root (rebuilt on stage enter) |
| `g_game_state.hand.card_count` | int | Current cards in hand |
| `g_game_state.hand.cards[]` | `Card*[]` | Hand card pointers |
| `g_game_state.scoring.selected_cards_count` | int | Cards selected for play/discard |
| `g_game_state.scoring.current_poker_hand` | enum | Detected poker hand type |
| `g_game_state.scoring.current_hands` | int | Hands remaining |
| `g_game_state.scoring.current_discards` | int | Discards remaining |
| `g_game_state.scoring.score` | double | Current round score |
| `g_game_state.ui_anim.highlighted_item` | int | Currently focused card index |
| `g_game_state.jokers.joker_count` | int | Jokers owned |
| `g_game_state.consumables.item_count` | int | Consumables owned |
| `g_game_state.tags.tag_count` | int | Queue tags count |
| `g_game_state.hand_score_display.active` | bool | Scoring HUD active |
| `g_game_state.hand_score_display.anim_ticks` | int | Scoring animation ticker |

---

## 7. Agent notes

### Files to modify
- `src/screen/ingame.c` — tree build (`ui_build_run_ui`), data update (`ui_update_run_ui`), draw (`game_draw_ingame`)
- `src/input/input_game.c` — hand card selection, sort toggle, play/discard dispatch
- `src/draw_hints.c` — card popover (`game_draw_card_hint`)
- `src/ui/sidebar.c` — sidebar data update walk

### Existing helpers
- `ui_build_run_ui()` — builds full in-game tree
- `ui_update_run_ui()` — updates labels (joker count, consumable count, hand-type preview) and the sort-mode / play-discard enable state. The rail count readouts (userdata `130`/`131`) were removed; hands/discards are updated in the sidebar walk.
- `game_update_ingame_hand()` — per-frame hand layout targets + hover/select springs (#2473)
- `game_draw_ingame_hand()` — draws the card fan and the hand's own labels; it is region 53's paint hook (#2562), reads the transform, writes no targets (#2473)
- `game_draw_hand_hint()` — the card popover, drawn by the frame path rather than inside 53, because the design lets it leave the table (§3)
- `game_draw_played_hand()` — draws the played/scored row (body, edition overlay, overlays); a reader of the base transform plus the composed motion channels (#2474)
- `hand_layout_fan_slot(i, n, area)` — the hand fan's base position and angle (`src/hand_layout.c`, #2473)
- `game_draw_item_cards()` — draws joker/consumable cards at slot positions
- `game_draw_card_hint(card)` — draws the card info popover
- `draw_card(card)` — renders a single card with enhancements/editions
- `game_item_tile(ITEM_TYPE_*, data, &tex, &u, &v, &tw)` — texture lookup
- `ui_spring_update(&spring, dt)` — smooth hover/select spring animation
- `game_draw_tag_queue()` — draws tag badges

### Edge cases
- **See:** edge-states.md section 4 (In-Game — no cards selected, 0 hands, 0 discards, ante 8)
- Hand fan with 0 cards: no cards drawn, hand area shows empty bg
- Joker slots empty: show empty outlines (semi-transparent boxes)
- Consumable slots empty: show empty outlines (semi-transparent boxes)
- Boss blind variant: felt bg switches to `COLOR_FELT_BOSS`
- Tag queue >5 tags: draw first 5 + "+N" indicator
- Card popover: avoid drawing off-screen (flip to below-card if near top edge)

### Play/Discard disabled conditions
- Play Hand disabled when `selected_cards_count == 0` or `current_hands == 0`
- Discard disabled when `selected_cards_count == 0` or `current_discards == 0`
- Disabled buttons: grey out using colour change + `focusable=false`
- Sort Hand is a toggle (Rank/Suit mode); highlight active mode with brighter text

## 8. The play area (21 Oct, folded #2744)

**Design:** [panel-by-phase.html](../wireframes/panel-by-phase.html), then
`docs/design/wireframes/ingame-layout.html` (the owner's dialled array). This replaces the two-zone split.

**One region, four bands.** 53 spans the whole panel — `112,82 300×190` — and its header, scored row,
hand and rail are bands inside it, all under one scissor. The old dock (54) is gone.

| band | rect | choosing | scoring |
|---|---|---|---|
| header | 112,82 300×52 | boss warning at 96/108 (when active); hand-type preview at 120..134 | the hand name at 96 |
| scored row | 112,150 300×46 | empty | the played cards |
| hand | 112,184 300×46 · 217..263 | the hand | the remaining hand, 33 px lower |
| rail | 185,248 154×18 | the action bar | hidden |

**Why the fold.** While a hand scores, the scored row and the remaining hand are on screen together. The
hand's scoring band is `217..263`, which crosses the old `198/202` seam: inside 53 it would be clipped at
238, and a 30 px dock cannot hold a 46 px card. One region holds both legally, so the dock's swap and its
drop are retired.

**The hand's two homes are derived.** Choosing: the empty scored band's bottom (180) plus the shadow's
4 px pad. Scoring: the screen's bottom less the rail's 6 px inset, the 46 px card and the fan's 2.2 px
centre drop. The hand travels between them in 18 frames, ease-out, down as the play is committed and back
when the pass ends (`panel_hand_tick()`), and the shadow follows the band with `PANEL_SHADOW_PAD` on each
side. The scored row is centred between the header's bottom and the scoring hand's shadow top.

**The rail hides for the whole pass.** Its row (`248..266`) and the scoring hand's band overlap by 15 px,
so hiding is structural, not cosmetic.

**There is no blind progress bar.** The play area carried a 200×8 fill at `y138`, centred on the
table and tracking `score / blind_score` with a spring (its dark track went in #2746). The owner
asked for a clear felt (#2865), so it is removed: the sidebar already shows the blind's chip
requirement and the running score, and the bar was the only thing painting in the `134..150` gap.

**The play area paints nothing.** Its flat `#305040` fill covered the felt plasma with a rectangle
darker than the art around it — the "large shadow box" (#2746). The region is transparent; the felt
art supplies every pixel, and the only thing painted on it is `panel_shadow`: the hand band's
shadow (the fan's box plus the pad) and the trays' (offset 2).

**Overflow — one rule for both card bands.** Cards are a fan when they fit and a straight scrolling row
when they do not:

- five fit on the band (`5 × 46 + 4 × 8 = 262`), six do not (`316`);
- one press moves **one card**, and focus moves with it;
- the affordance is the next card, half-visible at the edge.

**Scoring locks input** until the pass ends. A played hand is at most five cards, so the cards on the
scored row keep their fan while they score.

## See Also
- [[docs/card_rendering|Card Rendering]]
- [[docs/architecture/game-systems|Game Systems]]
- [[docs/design/specs/poker-hands|Poker Hands]]
