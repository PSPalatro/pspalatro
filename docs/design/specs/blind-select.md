---
type: doc
status: done
area: project
tags: [blind,select]
---

# Screen: Blind Selection

**Current** — Screen: Blind Selection.
**Purpose:** Player chooses which blind to face before each round.
**Source:** `screen_state.current_menu = "Blind Select"`
**Build approach:** `ScreenDef` + tree (src/screen/blinds.c)

---

## 1. Layout

The row is **region 47's three zones** (55/56/57), 1:1:1 on a 4 px gutter (#2553), and each
card is the **reference's own card** — `create_UIBox_blind_choice()` in
`functions/UI_definitions.lua` — rebuilt from code-drawn surfaces (#2750). The three baked
100×220 panel PNGs are retired.

```
┌ blind panel (gutter at 209.33 / 310.66) ──────────────────┐
│ ┌ card block (4,4 89.3×138) ─────────────────────────────┐ │
│ │  [ SELECT / UPCOMING / DEFEATED ]  orange, state label │ │
│ │  [ THE GOAD ]  darken(blind, .3), outlined in blind    │ │
│ │                 ●  chip animation (BlindChips)          │ │
│ │              All Spade cards                            │ │
│ │              are debuffed                               │ │
│ │  ┌ score box (8,93 w−16×43) G.C.BLACK ───────────────┐  │ │
│ │  │  Score at least                                   │  │ │
│ │  │  ● 600   (G.C.RED)                                │  │ │
│ │  │  Reward: $5+  (G.C.MONEY)                         │  │ │
│ │  └───────────────────────────────────────────────────┘  │ │
│ └─────────────────────────────────────────────────────────┘ │
│ ┌ actions strip (4,146 89.3×34) ───────────────────────────┐ │
│ │  ◼  Skip Blind          (or the boss's Up the Ante lines)│ │
│ └──────────────────────────────────────────────────────────┘ │
│            panel runs past the screen's bottom edge          │
└──────────────────────────────────────────────────────────────┘
```

### Surface geometry (card-relative; the card IS the panel rect)

| Surface | X | Y | W | H | Fill |
|---------|---|---|---|---|------|
| Panel | 0 | 0 | 97.33 | 190 **+ 12** | `mix(blind_colour, G.C.L_BLACK, .45)` — the blind's colour in the grey — with a 1 px lightened outline, radius 8 **at the top only** (the bottom runs off the screen) |
| Card block | 4 | 4 | w−8 | 142 | the panel lightened 16% |
| Score box | 8 | 103 | w−16 | 39 | `#374244` (`G.C.BLACK`), 1 px `#5F7377` edge |
| Actions strip | 4 | 150 | w−8 | 34 | the panel darkened 14% |
| Name banner | 9 | 26 | w−18 | 15 | `darken(blind, .3)` with a 1 px outline in the blind's colour |

The containers are **steps off the panel's own colour**: the block lighter, the strip darker,
each a full fill with the same radius (no outline — two outlines per card, the panel's and the
score box's, is the limit before the 97 px reads as noise). The panel is not a flat grey any more: it
carries the blind's colour at 45%, so Small, Big and each boss are distinguishable at a glance.

The panel is 12 px taller than the tile so its bottom edge is **off the screen**: no bottom
rule and no bottom radius. The row therefore reads as continuous with the frame rather than
as three closed tiles.

### Card children (ids are per blind index)

| Element | ID | X | Y | W | H | Text |
|---|---|---|---|---|---|---|
| State button | `1070+i` | 9 | 9 | w−18 | 14 | `SELECT` / `UPCOMING` / `DEFEATED` |
| Name | `1020+i` | 9 | 26 | w−18 | 15 | blind name (boss: its data name) |
| Chip art | `1200+i` | centre | 45 | **34** | 34 | `TEX_BLIND_CHIPS`, one frame per blind at exactly 2× its 17 px frame, sampled NEAREST |
| Effect line 1 | `1030+i` | 6 | 84 | w−12 | 10 | boss debuff, else empty |
| Effect line 2 | `1040+i` | 6 | 93 | w−12 | 10 | boss debuff, else empty |
| "Score at least" | `1140+i` | 8 | 105 | w−16 | 9 | — |
| Score glyph | `1220+i` | left of the number | 116 | **12** | 12 | **the stake sprite** (`TEX_CHIPS`), not the blind's chip |
| Target | `1060+i` | 8 | 114 | w−16 | 14 | `300` / `450` / `600`, commas |
| Reward | `1050+i` | 8 | 129 | w−16 | 9 | `Reward: $N+` |
| Tag icon | `1110+i` | 9 | 160 | 14 | 14 | `TEX_TAGS`, the tag the skip awards (non-boss); cell via `tag_atlas_cell()` (#2964) |
| Skip Blind | `1080+i` | 26 | 159 | w−35 | 16 | non-boss only |
| Ante lines ×3 | `1130+t` | 9 | 154 + 10t | w−18 | 10 | boss only: "Up the Ante" / "Raise all Blinds" / "Refresh Blinds" |

Retired with the rebuild: `1010` (the SMALL/BIG/BOSS badge), `1090` (skip reward), `1120`
(the "or" separator) — the state button and the actions strip are that structure now.

### Palette — read from the reference, not chosen

| Role | Reference expression | Hex |
|---|---|---|
| Panel | `mix(G.C.BLACK, G.C.L_BLACK, .5)` | `#435356` |
| Panel outline | `G.C.L_BLACK` | `#4F6367` |
| Card block | panel at 22% black | `#344143` |
| Strip | panel at 34% black | `#2C3739` |
| Score box | `G.C.BLACK` | `#374244` |
| State button | `G.C.ORANGE` | `#FDA200` |
| State text | `G.C.UI.TEXT_LIGHT` | `#FFFFFF` |
| Small blind | `mix(G.C.BLUE, G.C.BLACK, .6)` | `#1679B4` |
| Big blind | `mix(G.C.ORANGE, G.C.BLACK, .6)` | `#AE7C1B` |
| Boss blind | the boss's `boss_colour` | e.g. `#B95C96` (The Goad) |
| Target number | `G.C.RED` | `#FE5F55` |
| Reward | `G.C.MONEY` | `#F3B958` |
| Chip glyph / chips | `G.C.BLUE` | `#009DFF` |
| Skip button | `G.C.UI.BACKGROUND_INACTIVE` | `#666666` |
| Skip text | `G.C.UI.TEXT_INACTIVE` | `#888888` |
| Boss "Up the Ante" | `G.C.FILTER` | `#FF9A00` |

The blind colours are **mixes, not constants**, and the boss has no single colour: it takes
`boss_colour` from its own data (`g_boss_colours[]`, `src/util_boss.c`). The port's earlier
teal (`COLOR_TEAL_ACCENT`) and forest green (`COLOR_SHOP_GREEN`) were neither.

### Assets

| Element | Asset |
|---|---|
| Chip art | `TEX_BLIND_CHIPS` (BlindChips.png, 3-row atlas, 17×17 frames) |
| Score-box glyph | **the stake sprite** — `TEX_CHIPS` with `g_stake_chip_tex_index[]` / `g_stake_chip_colours[]`, the same art run setup draws (`get_stake_sprite()` in the reference) |
| Skip token | `TEX_TAGS` (tags.png, 34×34 cells, drawn at 14×14) |
| Boss chip art | the boss's own `BlindChips` cell — `G.P_BLINDS[k].pos` (`game.lua:269-299`), one row per boss; no stand-in |
| Panel, card block, strip, score box, banner | code-drawn rounded rects — **no baked PNG** |

### States and focus

- **SELECT** on the blind being chosen; **UPCOMING** after it; **DEFEATED** or **SKIPPED** before
  it. The word is the run's recorded state per blind (`g_game_state.blind_states[]`, saved as a
  v15 field — #2751): the cash-out event writes DEFEATED, the skip event writes SKIPPED, and a
  pre-v15 save loads its passed blinds as DEFEATED.
- The state button is `G.C.ORANGE` on a selectable blind and the inactive grey pair on a
  settled one. It is the card's only control; the skip link is the second focus stop.
- Non-current cards are dimmed to 75% (upcoming) or 58% (settled) by scaling the surface
  colours — 60/45 read as "very dark" on the handheld (review pass 1).
- Type is **one size per row**, never per string: the name row shares a scale across the three
  cards and a boss's two effect lines share one, so the row reads as a grid.
- While the state button holds focus the card lifts and zooms 5% (`k = 1.05`), surfaces and
  children through one transform, with every surface rect snapped to whole pixels. The ring follows the **cursor**, not the current blind —
  LEFT/RIGHT can rest on a later card, and a cursor with no visual is worse than a ring on a
  card whose label says UPCOMING (CROSS there refuses and re-aligns).
- **Boss as current**: the skull replaces the chip art, the strip shows the ante lines, and
  the Director's Cut reroll pill takes that strip when the voucher is owned.

---

## 2. Build

### Root node
- **Type:** `ui_hbox` — sidebar, panel regions, content
- **Properties:** `expand_w=true`, `expand_h=true`
- The `SELECT BLIND — Ante N` header is gone (#84-9): the ante is on the sidebar's blind
  badge and the state word is on the card.

### Elements (ordered by z-index)

1. **Background** — `game_draw_animated_background()` (green swirling liquid),
   `TEX_BG_VIGNETTE`, `TEX_GEN_CRT_OVERLAY` at ~12%.
2. **Sidebar** — `ui_build_sidebar(root, SIDEBAR_PHASE_BLIND)`, own frame at `4,0 100×272`
   (see sidebar.md §3).
3. **Panel regions** — `ui_panel_build(root, SIDEBAR_PHASE_BLIND)`: 47 holds 55/56/57, and
   each blind's card is parented **into** its zone (the re-parenting rule), so the row cannot
   drift and a passed panel keeps its rect.
4. **Cards** — `build_blind_card(zone, i, PANEL_BLIND_W, PANEL_BLIND_H)`: a `UI_ZSTACK` of the
   slots above. There is no VBOX fallback; the baked panels that forked the shape are gone.
5. **Boss reroll area** — an 18 px pill pinned inside the boss card's actions strip
   (`boss->x + 4`, `boss->y + 146 + 8`), built hidden and laid out with its rect so the
   button has geometry before it is ever shown.
6. **Surfaces** — `game_draw_blind_select()` draws panel → card block → strip → score box →
   banner under the tree, then `ui_draw()`. The same reveal/zoom transform is applied to the
   children in that pass, so a fill and the text on it cannot part.

---

## 3. Font Convention — Full Audit

All blind panel text is **FONT_ROLE_BODY (6×11)**, and since #2750 each row has its own
scale — `ui_draw()` multiplies the font by `text_size`, so the sizes below are the design's
(6 px per glyph at 1.0).

| Element | ID | Type | text_size | Rendered |
|---------|----|------|-----------|----------|
| State button ("SELECT") | 1070 | UI_BUTTON (card_button) | 0.9 | ~9 px |
| Blind name | 1020 | UI_LABEL (card_label) | 0.9 | ~9 px (13-glyph boss names fit the 79 px banner) |
| desc0, desc1 | 1030, 1040 | UI_LABEL (card_label) | 0.75 | ~8 px |
| "Score at least" | 1140 | UI_LABEL (card_label) | 0.75 | ~8 px |
| Target number | 1060 | UI_LABEL (card_label) | **1.4** | ~14 px — the card's loudest number |
| Reward | 1050 | UI_LABEL (card_label) | 0.75 | ~8 px |
| Skip Blind | 1080 | UI_BUTTON (card_button) | 0.8 | ~8 px |
| Boss ante lines (×3) | 1130-1132 | UI_LABEL (card_label) | 0.7 | ~7 px |
| Reroll button | 3010 | UI_BUTTON (ui_button) | 0.6 | ~13 px (FONT_ROLE_BODY via the builder) |

### Resolution paths
| Node type | Fallback chain |
|-----------|---------------|
| **UI_LABEL** | `(font_id >= 0) ? font_id : g_font_slots[FONT_ROLE_BODY]` → Slot 1 (6×11) |
| **UI_BUTTON** | `(font_id >= 0) ? font_id : g_font_slots[FONT_ROLE_LARGE]` → Slot 2 (22px) |
| **card_button** | Overrides: sets `font_id = g_font_slots[FONT_ROLE_BODY]` → Slot 1 (6×11) |

### Font loading order (at boot)
1. TINY (font_atarismall) → FAILS on PPSSPP (ms0: path issue) → g_font_slots[0] = **-1**
2. SMALL (font_6×11) → SUCCESS → slot 0 → g_font_slots[1] = **0**
3. BODY (font_6×11) → SUCCESS → slot 1 → g_font_slots[2] = **1**
4. LARGE (font_22px) → SUCCESS → slot 2 → g_font_slots[3] = **2**
5. TITLE (font_33px) → SUCCESS → slot 3 → g_font_slots[4] = **3**
6. MED (font_5x7_psp) → FAILS (file doesn't exist: `font_5x7_psp.*` vs actual `font_5x7.*`) → g_font_slots[5] = **-1**

### Critical requirement
`card_label` and `card_button` set a default face (`FONT_ROLE_BODY`) and size; a caller may
override `text_size` — #2750 does, for the 1.4 target and the 0.7 boss lines — but it must
override it **once, at construction**. The update pass must never reassign it, or the row
would change height between frames and the slots around it would drift.

## 4. Input
- **See:** input-matrix.md section 2 for full per-screen table + section 3 for d-pad navigation

### Screen-specific overrides

| Button | Action |
|--------|--------|
| LEFT/RIGHT | Switch between blind columns (wraps); on Skip Blind, LEFT focuses the awarded-tag icon and RIGHT returns to Skip Blind |
| CROSS/A | SELECT on focused blind → `game_start_blind()`; on the tag icon, inspects only (no skip) |
| UP (on tag) | Returns to the current blind card |
| Y/TRIANGLE | SKIP BLIND → tag selection overlay |
| CIRCLE/B | Back to Run Configuration |

### Focus zones

| Zone | Highlighted |
|------|-------------|
| `INPUT_FOCUSED_ZONE_BLIND` | Blind cards (left/right) — also hits SELECT when CROSS |
| `INPUT_FOCUSED_ZONE_BLIND_SKIP` | SKIP button on current blind |
| `INPUT_FOCUSED_ZONE_BLIND_TAG` | Awarded-tag icon on the current non-boss blind (reachable with LEFT from Skip Blind) — rings the icon and draws `game_draw_tag_hint_at()` with its name and description (#2964) |
| `INPUT_FOCUSED_ZONE_BLIND_REROLL` | Boss reroll button (when visible) |

---

## 4. Visual styling

| Property | Value |
|----------|-------|
| **Background** | Green swirling liquid (`game_draw_animated_background()`) |
| **Panel/overlay** | Sidebar has PNG background overlays |
| **CRT overlay** | Yes — `TEX_GEN_CRT_OVERLAY`, ~12% opacity |
| **Vignette** | Yes — `TEX_BG_VIGNETTE` |

### Colors

#2750 replaced the invented palette with the reference's own; §1 carries the full table
(panel `#435356`, block, strip, score box, per-blind mixes, boss `boss_colour`, `G.C.RED`
target, `G.C.MONEY` reward, inactive skip). The constants live in `src/colors.h`
(`COLOR_BLIND_*`) and `src/types.h` (`COLOR_GAME_*`).

| Role | Constant | Hex |
|------|----------|-----|
| Panel | `COLOR_BLIND_CARD` | `#435356` |
| Card block | `COLOR_BLIND_BLOCK` | `#344143` |
| Actions strip | `COLOR_BLIND_STRIP` | `#2C3739` |
| Score box | `COLOR_GAME_BLACK` | `#374244` |
| State button | `COLOR_GAME_ORANGE` | `#FDA200` |
| Settled button / text | `COLOR_BLIND_SKIP_BG` / `COLOR_BLIND_SKIP_TEXT` | `#666666` / `#888888` |
| Small / Big blind | `COLOR_BLIND_SMALL` / `COLOR_BLIND_BIG` | `#1679B4` / `#AE7C1B` |
| Boss blind | `game_util_get_boss_colour()` | per boss |
| Target | `COLOR_GAME_MULT` | `#FE5F55` |
| Reward | `COLOR_GAME_MONEY` | `#F3B958` |
| Boss "Up the Ante" | `COLOR_GAME_FILTER` | `#FF9A00` |
| Boss glow | inline `255,30,30` / `255,80,80` | pulsing ring |

## 5. Transitions
- **See:** animation-timing.md section 1 — only a **stage change** slides a pane (#1676); a same-stage `sub_stage` switch does not
- **See:** animation-timing.md section 2 for overlay animations (tag selection)

| From | To | Animation |
|------|----|-----------|
| Run Config | Blind Select | **Cover, not a slide** — the shuffle/deal splash plus the menu's own fade-to-black (`src/screen/menu.c:257-311`), then a direct `GAME_STAGE_BLINDS` write (`game_start_run()`, `src/game_state.c:466`) whose cover is held **opaque 0.3s across the switch** and eased off over **0.3s** (`game_start_run_cover()`, `src/game_state.c:883`). The reference's `wipe_off` outlives the switch the same way; the Continue entries (`src/input/input_menu.c:212`, `:583`, `:747`) arm the same cover — issue #1729, animation-timing.md section 1 |
| Blind Select | In-Game (SELECT) | Pane slide out (0.3s `EASE_IN_QUAD`) + blind start coroutine, incoming pane in (0.2s `EASE_OUT_CUBIC`, #1676) |
| Blind Select | Tag selection (SKIP) | No overlay opens — SKIP queues the blind tag (`tag_add_tag()`, `src/events_actions_blind_booster.c:252`) and plays the reward as a floating text burst (`src/events_actions_blind_booster.c:286`), then `game_go_to_next_blind()` advances with a same-stage `sub_stage` write (`src/game.c:763`). Nothing slides up (animation-timing.md section 2) |
| Blind Select | Run Config (CIRCLE) | Cut — the handler writes `GAME_STAGE_MENU` + `GAME_SUBSTAGE_MENU_RUN_SETUP` directly (`game_input_update_blind()`, `src/input/input_game.c:359`), so there is no pane slide and no mask, and no overlay is hidden (animation-timing.md sections 1-2) |

---

## 6. State variables

| Variable | Type | Purpose |
|----------|------|---------|
| `g_blind_root` | `UINode*` | Persistent tree root (rebuilt on stage enter) |
| `g_game_state.run.blind` | int | Current blind index (0=small, 1=big, 2=boss) |
| `g_game_state.run.ante` | int | Current ante number |
| `g_game_state.boss.current_boss` | int | Boss type ID for debuff text |
| `g_game_state.boss.boss_rerolls_remaining` | int | Director's Cut rerolls |
| `g_game_state.tags.blind_tags[3]` | int | Tag type per blind slot |
| `g_game_state.ui_anim.menu_ticks` | int | Frame counter for chip animation |
| `g_game_state.ui_anim.highlighted_item` | int | Currently focused column (0-2) |
| `g_game_state.input_state.input_focused_zone` | enum | `BLIND`, `BLIND_SKIP`, `BLIND_TAG`, `BLIND_REROLL` |

---

## 7. Agent notes

### Files to modify
- `src/screen/blinds.c` — main tree build, data update, draw entry point
- `src/input/input_game.c` — blind select input routing (`game_input_update_blind()`, dispatched from the zone table in `src/game_input.c`)
- `src/draw_core.c` — calls `game_draw_blind_select()` via screen switch

### Existing helpers
- `ui_build_blind_select()` — builds the full tree
- `ui_update_blind_select()` — updates all data labels every frame
- `build_blind_card(parent, blind_idx, w, h)` — builds one blind card ZSTACK subtree
- `card_label(text, color, size)` — creates a blind card label
- `card_button(text, color, h)` — creates a blind card button
- `ui_build_sidebar(root, &spec)` — builds the unified sidebar
- `ui_update_sidebar_data(root)` — updates sidebar data fields
- `game_start_blind()` — starts the blind (called on SELECT)
- `game_util_get_boss_name(type)`, `game_util_get_blind_name(idx)`
- `g_boss_desc[type][0/1]` — boss debuff text lines
- `g_tags_tex_coords[tag_type]` — tag sprite UV coords
- `g_blind_chips_tex_coords[blind_idx]` — chip art base UV

### Edge cases
- **See:** edge-states.md section 3 (Blind Select — wraps, ante 8 boss)
- Boss blind with no boss assigned: fall back to "Unknown" label and no debuff text
- Reroll button hidden when not boss blind or no rerolls; when shown it takes the strip and
  the ante lines hide
- Tag icon and Skip Blind exist only on Small and Big (the boss strip has the ante lines)
- A settled blind shows `DEFEATED`, keeps its rect, and offers neither action
- All 3 blind cards always visible; non-current surfaces are dimmed 60% (upcoming) / 45%
  (settled), and the current one lifts 5% while focused
- Chip animation uses modulo 21 on a per-frame ticker (`menu_ticks/4`)
- Boss pulsing glow uses `g_global_frame_ticks` (not `menu_ticks`) for smooth oscillation

## See Also
- [[docs/design/specs/ingame|In-Game]]
- [[docs/architecture/game-systems|Game Systems]]
- [[docs/feature-parity|Feature Parity]]
