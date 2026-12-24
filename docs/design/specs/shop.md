---
type: doc
status: done
area: project
tags: [shop]
---

# Screen: Shop

**Current** — Screen: Shop.
**Purpose:** Buy jokers, consumables, vouchers, and booster packs between rounds.
**Source:** Original Balatro — post-blind shop phase
**Build approach:** `ScreenDef` + tree (src/game_shop.c) + sidebar via `ui_build_sidebar()`

---

## 1. Layout

> **Superseded for design (21 Oct).** The coordinates below are what the shipped build draws — one
> content area to the right of a 118 px sidebar, with the buttons in a column at the far right. The
> design is **§8**: the shop is an overlay *inside the panel's rect*, `112,82 300×190`, with the owned
> row above it and the deck column beside it. Read §8 for geometry; read this for what `v3852` does.

```
┌──────────────────────────────────────────────────┐
│ ┌──────────────┐                                 │
│ │ SHOP         │           ┌─────── Next Round ──┤
│ │ Improve your │           │  [ ▶ Next Round ]   │  ← focused
│ │ run!         │           │  [ 🔄 Reroll $5 ]   │
│ │              │           │                      │
│ │ Round score  │           │  ┌─────┐ ┌──────┐   │  ← upper shelf
│ │ 0            │           │  │JOKER│ │Venus │   │
│ │   ●          │           │  │ $5  │ │  $3  │   │
│ │ Hands: 4     │           │  └─────┘ └──────┘   │
│ │ Discards: 4  │           │                      │
│ │ Money: $10   │           │  ┌────────┐ ┌─────┐ │  ← lower shelf
│ │ Ante: 1/8    │           │  │BUFFOON │ │STD  │ │
│ │ Round: 1     │           │  │ PACK   │ │PACK │ │
│ │              │           │  │  $4    │ │ $4  │ │
│ │              │           │  └────────┘ └─────┘ │
│ │              │           │  ┌────────────────┐  │
│ │              │           │  │ ANTE 1 VOUCHER │  │  ← voucher
│ │              │           │  │ (coupon)  $10  │  │
│ │              │           │  └────────────────┘  │
│ │ Jokers: 0/5  │           │                      │
│ │ Vouchers:0/2 │           │                      │
│ │ Deck: 52/52  │           │                      │
│ └──────────────┘           └──────────────────────┘
│              Background: green swirling liquid    │
└──────────────────────────────────────────────────┘
```

### Coordinates

| Element | X | Y | W | H | Notes |
|---------|---|---|---|---|-------|
| Sidebar | 4 | 0 | 118 | 272 | `see sidebar.md section 3 (shop variant)` |
| Content area | 122 | 0 | 358 | 272 | Right of sidebar |
| Next Round button | 335 | 10 | 115 | 26 | Dark red, `SHOP_RED`, focused on entry |
| Reroll button | 335 | 40 | 115 | 26 | Green, `SHOP_GREEN`, $5 cost |
| Upper shelf item 0 | 175 | 110 | 80 | 96 | `game_item_tile()` for joker |
| Upper shelf item 1 | 265 | 110 | 80 | 96 | `game_item_tile()` for planet card |
| Buffoon pack | 175 | 170 | 55 | 60 | Booster slot |
| Standard pack | 240 | 170 | 55 | 60 | Booster slot |
| Voucher | 320 | 170 | 55 | 60 | Voucher slot |
| Joker zone (live) | 4 | 4 | 110 | 56 | Owned jokers 0/5 |
| Voucher zone (live) | 4 | 60 | 110 | 40 | Owned vouchers 0/2 |
| Deck indicator | 4 | 240 | 110 | 18 | "Deck: 52/52" |

#### Shop shelf layout

| Element | Rel X (from content) | Y | W | H | Notes |
|---------|---------------------|---|----|---|-------|
| Upper shelf item 0 | center - 90 | 110 | 80 | 96 | Item from `g_game_state.shop.items[0]` |
| Upper shelf item 1 | center + 10 | 110 | 80 | 96 | Item from `g_game_state.shop.items[1]` |
| Lower shelf booster 0 | center - 100 | 175 | 60 | 60 | `g_game_state.shop.boosters[0]` |
| Lower shelf booster 1 | center - 25 | 175 | 60 | 60 | `g_game_state.shop.boosters[1]` |
| Voucher slot | center + 90 | 175 | 80 | 60 | `g_game_state.shop.voucher` |

---

## 2. Build

### Root node
- **Type:** `ui_hbox` (sidebar + content)
- **Properties:** `expand_w=true`, `expand_h=true`

### Elements (ordered by z-index)

#### 1. Background
- **See:** component-library.md section 4 (standard overlay — full-screen dark overlay layer)
- **Function:** `game_draw_animated_background()` (green swirling liquid)
- **Vignette:** `TEX_BG_VIGNETTE`
- **CRT overlay:** `TEX_GEN_CRT_OVERLAY`, ~12% opacity

#### 2. Sidebar
- **See:** sidebar.md section 3 (shop variant — `SIDEBAR_SHOP` with marquee sign)
- **Texture:** Baked PNG overlays, SHOP marquee sign via `SIDEBAR_TEX_SHOP_SIGN`
- **Data:** Updated via `ui_update_sidebar_data()` — round score (4), hands (9), discards (10), money (11), ante (12), round (13)

#### 3. Content VBOX
- **Type:** `VBOX`
- **Position:** `{halign=end, valign=start, min_w=240, expand_w=true}`
- **Gap:** `4`

##### 4. Next Round button
- **See:** component-library.md section 1 (standard action button)
- **Color:** `COLOR_SHOP_RED` (`0xFF2424D4`)
- **Text:** `"Next Round"` with `"▶"` icon
- **Position:** `{halign=end, margin[3]=4, min_w=115, min_h=26}`
- **Focus:** `sel_focused=1` (focused on entry), zone `INPUT_FOCUSED_ZONE_SHOP_NAV`
- **Action:** `game_go_to_next_blind()`

##### 5. Reroll button
- **See:** component-library.md section 1 (secondary button)
- **Color:** `COLOR_SHOP_GREEN` (`0xFF40A82B`)
- **Text:** `"Reroll $5"` (dynamic cost from `g_game_state.shop.reroll_cost`)
- **Position:** `{halign=end, min_w=115, min_h=26}`
- **Visible:** when `g_game_state.economy.wealth >= g_game_state.shop.reroll_cost`
- **Disabled:** grey when unaffordable (`COLOR_SHOP_UNAFFORDABLE`)
- **Action:** `game_shop_reroll()`

##### 6. Upper shelf HBOX
- **Type:** `HBOX`
- **Position:** `{expand_w=true, expand_h=true, halign=center, valign=center}`
- **Gap:** `12`
- **IDs:** 2 item slots

###### Item tile (per slot, 0-1)
- **See:** component-library.md section 1 (standard action button)
- **See:** component-library.md section 2 (standard modal panel — used as tile container)
- **Texture:** `game_item_tile()` for joker/planet/spectral/tarot
- **Size:** `80 × 96`
- **Color:** `COLOR_DARK_PANEL` (price bg)
- **Price label:** bottom of tile — `see component-library.md section 3 (sub-label)`, font_size 7
- **Focus:** zone `INPUT_FOCUSED_ZONE_SHOP_ITEMS`
- **Buy:** CROSS/A → `game_buy_shop_item(idx)`
- **Buy+Use:** R-trigger → `game_buy_use_item(idx)` (consumables only)

##### 7. Lower shelf HBOX
- **Type:** `HBOX`
- **Position:** `{expand_w=true, halign=center}`
- **Gap:** `10`

###### Booster tile (per slot, 0-1)
- **See:** component-library.md section 1 (standard action button)
- **Texture:** booster pack art from `TEX_BOOSTER`
- **Size:** `60 × 60`
- **Price label:** `see component-library.md section 3 (sub-label)`
- **Focus:** zone `INPUT_FOCUSED_ZONE_SHOP_BOOSTERS`
- **Action:** CROSS → `game_buy_booster(idx)` → transition to booster-open

###### Voucher tile
- **See:** component-library.md section 1 (standard action button)
- **Texture:** voucher from `game_item_tile(VOUCHER, ...)`
- **Size:** `80 × 60`
- **Price label:** `"$N"` on purple gradient bg
- **Color:** `COLOR_SHOP_VPRICE_BG`
- **Focus:** zone `INPUT_FOCUSED_ZONE_SHOP_VOUCHER`
- **Action:** CROSS → `game_buy_voucher()`

#### 8. Joker zone strip
- **Type:** HBOX (rendered above shop shelves, behind overlay)
- **Position:** Owned jokers shown as mini cards in a slot strip
- **IDs:** `9000+N` — N per joker slot

#### 9. Voucher zone strip
- **Type:** HBOX
- **Position:** Owned vouchers, below joker zone

#### 10. SOLD overlay
- **Condition:** Applied to purchased items (via existing shimmer logic)
- **Visual:** Semi-transparent "SOLD" text + dimmed card

---

## 3. Input
- **See:** input-matrix.md section 2 for full per-screen table + section 3 for d-pad navigation

### Screen-specific overrides

| Button | Action |
|--------|--------|
| UP/DOWN | Navigate: items → boosters → voucher → nav buttons |
| LEFT/RIGHT | Move within shelf row |
| CROSS/A | Buy focused item / Reroll / Next Round |
| Y/TRIANGLE | Next Round (shortcut from any zone) |
| R-trigger | Buy + use consumable (tarot/planet/spectral) |
| L-trigger | Peek deck |
| CIRCLE/B | Back (are you sure?) |

### Focus zones

| Zone | Highlighted | Items |
|------|-------------|-------|
| `INPUT_FOCUSED_ZONE_SHOP_ITEMS` | Items 0-1 | Upper shelf |
| `INPUT_FOCUSED_ZONE_SHOP_BOOSTERS` | Boosters 0-1 | Lower shelf left |
| `INPUT_FOCUSED_ZONE_SHOP_VOUCHER` | Voucher 0 | Lower shelf right |
| `INPUT_FOCUSED_ZONE_SHOP_NAV` | Next Round / Reroll | Right column |

### Zone switching (UP/DOWN)
- Items → Boosters → Voucher → Nav (Next Round, Reroll) → Items (wrap)

---

## 4. Visual styling

| Property | Value |
|----------|-------|
| **Background** | Green swirling liquid (`game_draw_animated_background()`) |
| **Panel/overlay** | Sidebar baked PNG overlays + SHOP marquee sign |
| **CRT overlay** | Yes — `TEX_GEN_CRT_OVERLAY`, ~12% opacity |
| **Vignette** | Yes — `TEX_BG_VIGNETTE` |

### Shop container
- **Type:** `UIBox`, widget_id `root_shop_play_area_container`
- **See:** component-library.md section 2 (standard modal panel — container styling)
- **Background:** `#1F2326` (PR #1768: generated assets now match spec)
- **Border:** 1px `#3E4346`, radius 4
- **Layout:** `freeform_canvas` (absolute positioning)

### Colors

| Role | Constant | Hex |
|------|----------|-----|
| Container bg | `COLOR_SHOP_CONTAINER_BG` | `#1F2326` |
| Container border | — | `#3E4346` |
| Next Round button | `COLOR_SHOP_RED` | `#D2232A` |
| Reroll button | `COLOR_SHOP_GREEN` | `#00A859` |
| Price tag bg | — | `#111111` |
| Price text | — | `#F3C828` (gold) |
| Voucher bg | — | `#A62B6E` (purple) |
| Planet card bg | — | `#62B2CC` (blue) |
| Skip btn disabled | — | `#2D1D1E` |
| Dim text | — | `#5D6265` |
| Voucher label | — | `#5D6265`, rotation 270° |

---

## 5. Transitions
- **See:** animation-timing.md section 1 (screen transitions) + section 4 — the **shop item fly-in** is the shop shelf's own arrival and is the row below; it is not the booster-open motion

| From | To | Animation |
|------|----|-----------|
| Cash Out | Shop | Pane slide — a **stage change** (INGAME → SHOP): `automated_event_cash_out()` → `game_go_to_stage(GAME_STAGE_SHOP, GAME_SUBSTAGE_SHOP_MAIN)` (`src/events_actions.c:675`); 0.3s `EASE_IN_QUAD` out, 0.2s `EASE_OUT_CUBIC` in (animation-timing.md section 1, #1676) |
| Cash Out | Shop (shelf contents) | **Shop item fly-in** — the second half of the leg above, and not a transition: `ui_build_shop()` starts the clock when it builds the shelf (`g_shop_anim_frame = 0`, `src/screen/shop.c:1337`), and the shelf's draw loop then slides every card up from 60px below with 6 frames of stagger per card index, 24 frames (0.4s) each, `ease_out_cubic` (`src/screen/shop.c:472-478`); the clock runs to frame 60 and stops (`src/screen/shop.c:258-263`). This row is animation-timing.md section 4's "Shop item fly-in" — the shop's own contents arriving |
| Shop | Next Blind (Next Round) | Pane slide — a stage change (SHOP → BLINDS) and the loop's forward step (`game_transition_dir()`, `src/game_state.c:590`): `game_input_update_shop_next_round()` → `game_go_to_stage(GAME_STAGE_BLINDS, GAME_SUBSTAGE_BLINDS_DEFAULT)` (`src/input/input_shop.c:16`; TRIANGLE shortcut at `src/input/input_shop.c:10`); 0.3s/0.2s (animation-timing.md section 1) |
| Shop | Shop (Reroll) | Cut — no motion, and the fly-in does not replay: `game_shop_reroll()` re-rolls the singles in place (`game_shop_set_singles()`, `src/game_shop.c:855`) and never invalidates `UI_SCREEN_SHOP`, so the screen is not rebuilt and `g_shop_anim_frame` is still -1 — the new stock draws at its slot on the next frame (`src/screen/shop.c:262`) |
| Shop | Booster Open (buy booster) | Cut, not a slide-up overlay — a same-stage `sub_stage` switch made from inside an event coroutine, so the #844 mask is skipped too: `automated_event_open_booster()` → `game_go_to_stage(GAME_STAGE_SHOP, GAME_SUBSTAGE_SHOP_BOOSTER_HAND)` (`src/events_actions_blind_booster.c:414`). The leg's motion is the pack's own rip-open — the #921 **materialize**, not a fly-in: the pack pops (`BOOSTER_TEAR`, `src/events_actions_blind_booster.c:322`), its on-screen position is remembered (`src/events_actions_blind_booster.c:338`) and the explode burns it away (`src/events_actions_blind_booster.c:366`; the 78-frame wait is `src/events_actions_blind_booster.c:373`); the contents then spawn where it stood — the pair is written into each card's `initial_*` **and** `final_*` (`src/game_shop.c:383-384`) — dissolve in over 54 frames (`src/game_shop.c:406`) and only afterwards glide out to the pick slots over 10 ticks (`src/events_actions_blind_booster.c:471-477`). The return is not a transition either: a direct `GAME_STAGE_BLINDS` + `GAME_SUBSTAGE_BLINDS_DEFAULT` write for tag boosters (`src/events_actions_blind_booster.c:543-544`) or `game_go_to_stage(GAME_STAGE_SHOP, GAME_SUBSTAGE_SHOP_MAIN)` (`src/events_actions_blind_booster.c:549`) (animation-timing.md section 4) |
| Shop | Shop (buy voucher) | Redeemed in place — no transition and no fly-in: `game_shop_buy_voucher()` queues `AUTOMATED_EVENT_BUY_VOUCHER` (`src/game_shop.c:891`), which kicks the card over 24 frames (`JUICE_DURATION_FRAMES`, `src/events_api.h:160`), shakes the screen 0.6 (`src/events_actions_shop_buy.c:623`), sprays a sparkle burst at the slot (`src/events_actions_shop_buy.c:628`), reveals the name + REDEEMED label per letter (`src/events_actions_shop_buy.c:639`) and re-arranges the row over 10 ticks (`src/events_actions_shop_buy.c:613`) |

---

## 6. State variables

| Variable | Type | Purpose |
|----------|------|---------|
| `g_game_state.shop.items[]` | `struct Item[]` | 2 shop item slots |
| `g_game_state.shop.item_count` | int | Active item count |
| `g_game_state.shop.boosters[]` | `struct ShopBoosterSlot[]` | 2 booster slots |
| `g_game_state.shop.booster_count` | int | Active booster count |
| `g_game_state.shop.voucher_type` | int | Voucher type in slot |
| `g_game_state.shop.voucher_available` | bool | Voucher present |
| `g_game_state.shop.reroll_cost` | int | Current reroll price |
| `g_game_state.shop.rerolls` | int | Rerolls used this shop |
| `g_game_state.economy.wealth` | int | Player money |
| `g_game_state.run.ante` | int | Current ante |
| `g_game_state.run.round` | int | Current round |
| `g_game_state.input_state.input_focused_zone` | enum | Active focus zone |

---

## 7. Agent notes

### Files to modify
- `src/game_shop.c` — tree build, item layout, buy/reroll handlers
- `src/game_input.c` — input routing for `INPUT_FOCUSED_ZONE_SHOP_*` zones
- `src/ui/sidebar.h` — uses `SIDEBAR_SHOP` variant + `SIGN_KIND_SHOP`
- `src/draw_api.h` — constants `DRAW_SHOP_SINGLE_X/Y`, `DRAW_SHOP_BOOSTER_X/Y`, `DRAW_VOUCHER_X/Y`, `DRAW_SHOP_ROW2_Y`

### Existing helpers
- `ui_build_sidebar(root, &spec)` — builds sidebar with SHOP variant
- `game_item_tile(item_type, data, &tex, &u, &v, &tw)` — gets texture for any item
- `game_shop_reroll()` — re-rolls shop inventory, deducts money
- `game_go_to_next_blind()` — transitions to blind selection
- `game_buy_shop_item(idx)` — buy from item shelf
- `game_buy_use_item(idx)` — buy + use consumable (R-trigger)
- `game_buy_booster(idx)` — buy booster pack, transitions to booster-open
- `game_buy_voucher()` — buy voucher, applies effect
- `game_go_to_stage(SHOP, SUBSTAGE_SHOP)` — stage transition
- `ui_update_sidebar_data(root)` — updates all sidebar data fields

### Edge cases
- **See:** edge-states.md section 5 (Shop — all purchased, insufficient funds, no voucher/booster, reroll cost, slots full)
- Wrap-around nav: bottom zone wraps to top
- R-trigger on non-consumable: falls through to regular buy
- Next Round transitions even if shop items remain — player can skip purchases

## 8. Shop as an overlay (21 Oct)

The shop is **not** a panel of its own. It draws **over the generic panel** described in [sidebar.md](sidebar.md) §7, inside the panel's rect, with the owned row above it and the deck column beside it still visible.

**Rows:** row 1 = buttons : shop cards = **1 : 3**. Row 2 = voucher : boosters = **2 : 2**, with the trays sized proportionally to the tree (voucher `2.1 × CARD_W`, boosters `2.4 × CARD_W`).

**The top shelf holds shop cards of any type** — joker, tarot, planet, spectral, playing card — not jokers. The count is `G.GAME.shop.joker_max` (2, `game.lua:1972`), so the tray is `2.04 × CARD_W` wide, not three-quarters of the panel.

**The owned row above the panel is a different zone**: what the player already owns, jokers and consumables, permanent in every phase.

**Wireframe:** [shop-overlay.html](../wireframes/shop-overlay.html)

**Surfaces and prices (#2748).** The baked shop box is gone. Each zone is a tray with its name on it,
and each carries its type's accent — the same `G.C.` mapping `sidebar.md` §6.3 records:

| zone | tray | label |
|---|---|---|
| `CARDS` | `panel_shadow` (0.20 black, radius 8) | `COLOR_SHOP_TEXT_MUTED` |
| `VOUCHER` | `G.C.VOUCHER` #CB724C at 18% | #CB724C |
| `BOOSTERS` | `G.C.BOOSTER` #646EB7 at 18% | #646EB7 |

The box's top line carries `SHOP` and the wallet (`COLOR_GAME_MONEY`). **Buttons** use the game's
semantics rather than the port's invented colours: Next Round is `G.C.GREEN` #4BC292 (forward),
Reroll is `COLOR_BUTTON_DANGER` #CC5555 (the spend). Prices are gold tags (`G.C.MONEY` fill,
`COLOR_TEXT_ON_GOLD` ink); an unaffordable price keeps its tag in `COLOR_SHOP_UNAFFORDABLE`.

**Reused, not repeated.** The overlay is a component applied *within* a screen — any screen whose panel
holds a shop uses this same drawing, with the sidebar in its shop variant. It is not drawn as a screen of
its own, and the earlier standalone shop panel was deleted so its rects cannot be copied by mistake.

**Shelf compaction keeps survivors visible (#2876).** Opening a pack compacts `shop.boosters[]` and
shrinks the live `booster_count`; the surviving pack is re-centred on that live count. Because the shelf
is a value array whose elements move, any active animation event targeting a `DrawObject` inside the
shelf is cancelled before the compaction — otherwise the pack that shifted onto the old address would
inherit the opened pack's explode/dissolve state and finish with `alpha == 0`.

## 9. Typography and focus (21 Oct)

| content | role | size |
|---|---|---|
| prices | `FONT_ROLE_BODY` | 6×11 — #2748: TINY (3×6) was unreadable on the PSP |
| shelf labels | `FONT_ROLE_BODY` at 0.6f | ~4×7, caps |
| card names | `FONT_ROLE_MED` | 5×7 |
| the shop sign | `FONT_ROLE_BODY` | 6×11 |

**Focus is spatial**, because the rows already are: **up/down** moves between row 1 and row 2,
**left/right** moves within a row. The four buttons of the action column are one row; the shop cards, the
voucher and the boosters are the other.

## See Also
- [[docs/design/specs/jokers|Jokers]]
- [[docs/design/specs/consumables|Consumables]]
- [[docs/architecture/game-systems|Game Systems]]

---
