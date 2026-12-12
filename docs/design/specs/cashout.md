---
type: doc
status: done
area: project
tags: [cashout]
---

# Screen: Cash Out

**Current** — Screen: Cash Out.
**Purpose:** Show round earnings breakdown and confirm money added to wallet before proceeding to shop.
**Source:** `LAYER_CASH_OUT`, `game_go_to_stage(INGAME, INGAME_WON)` → `SUBSTAGE_INGAME_WON`
**Build approach:** `ScreenDef` + legacy overlay (src/ui/ui_cashout.c) + sidebar via `ui_build_sidebar()`

---

## 1. Layout

```
┌──────────────────────────────────────────────────┐
│ ┌──────────────┐                                 │
│ │ Round score  │  ┌────────────────────────┐     │
│ │ 304          │  │                        │     │
│ │   ●          │  │    Score at least 300  │     │
│ │ Hands: 3     │  │      $$$  +$3          │     │
│ │ Discards: 3  │  │                        │     │
│ │ Money: $4    │  │    Remaining Hands     │     │
│ │ Ante: 1/8    │  │    ($1 each)           │     │
│ │ Round: 1     │  │      3 x $1 = +$3      │     │
│ │              │  │                        │     │
│ │ [Run Info]   │  │  ┌──────────────────┐  │     │
│ │ [Options]    │  │  │ Cash Out: $6    │  │     │  ← focused
│ │              │  │  └──────────────────┘  │     │
│ │ Jokers: 0/5  │  │                        │     │
│ │ Vouchers:0/2 │  └────────────────────────┘     │
│ │ Deck: 52/52  │                                 │
│ └──────────────┘                                 │
└──────────────────────────────────────────────────┘
```

### Coordinates

> **Superseded for design (21 Oct).** Cash-out draws **over the panel** (`sidebar.md` §7): 32 is
> visible, the overlay fills its rect `112,82 300×190`, and the payout breakdown below moves into it.
> The modal rect in this table — `140,20 320×230`, sliding up from the bottom — is what `v3852` draws.

| Element | X | Y | W | H | Notes |
|---------|---|---|---|---|-------|
| Sidebar | 4 | 0 | 118 | 272 | `see sidebar.md section 3 (in-game variant)` |
| Content area | 122 | 0 | 358 | 272 | Right of sidebar |
| Cash out panel | 140 | 20 | 320 | 230 | Centered, bottom-aligned |
| Panel title "CASH OUT" | center | 30 | auto | 24 | Yellow, 1.3f |
| Blind reward line | center | 60 | auto | 18 | `"Blind: $N"` |
| Hands bonus line | center | 80 | auto | 18 | `"Hands: $N"` |
| Discards bonus | center | 98 | auto | 16 | `"Discards: $N"` (Green Deck) |
| Interest line | center | 116 | auto | 18 | `"Interest: $N"` |
| Joker earnings | center | 134 | auto | 16 | `"Jokers: $N"` |
| Per-joker breakdown | center+12 | 150 | auto | 14 | Indented, orange |
| Spacer | — | — | — | auto | Expand to fill |
| **Total label** | center | — | auto | 24 | `"TOTAL: $6"`, yellow, 1.2f |
| Continue prompt | center | — | auto | 18 | `"Press X to continue"` |

#### Payout breakdown

| Source | Label | Value | Notes |
|--------|-------|-------|-------|
| Blind completion | `cash_out_blind` | `$N` | 3/4/5 per ante |
| Hands remaining | `cash_out_hands` | `$N` | $1 per remaining hand |
| Discards remaining | `cash_out_discards` | `$N` | $1 per discard (Green Deck) |
| Interest | `cash_out_interest` | `$N` | $1 per $5 held, cap $5 |
| Joker earnings | `cash_out_jokers` | `$N` | Bull, Rocket, Golden, etc. |
| **Total** | `cash_out_value` | `$N` | Sum of all sources |

---

## 2. Build

### Root node
- **Type:** Direct draw (legacy `ui_cashout_draw()` in `ui/ui_cashout.c`) + sidebar tree

### Elements (ordered by z-index)

#### 1. Background
- **See:** component-library.md section 4 (standard overlay — full-screen dark overlay layer)
- **Function:** `game_draw_animated_background()` (green swirling liquid)
- **Vignette:** `TEX_BG_VIGNETTE`
- **CRT overlay:** `TEX_GEN_CRT_OVERLAY`, ~12% opacity

#### 2. Sidebar
- **See:** sidebar.md section 3 (in-game variant — `SIDEBAR_PLAIN` with blind summary)
- **Data:** Updated via `ui_update_sidebar_data()` — round score (4), hands (9), discards (10), money (11), ante (12), round (13)

#### 3. Cash out panel (overlay)

> **Superseded for design (21 Oct).** The centred, bottom-aligned modal specified below is what
> `v3852` draws. The design puts this content **inside the panel** — `sidebar.md` §7, rect
> `112,82 300×190` — with no backdrop of its own.
- **Type:** `UI_ZSTACK` full-screen root, built from `ScreenDef` array
- **Backdrop:** Semi-transparent dark overlay — `see component-library.md section 4 (standard backdrop)`
- **Panel VBOX:** `see component-library.md section 2 (standard modal panel: `COLOR_DARK_GREY`, corner radius 6, shadow 4px)`
- **Position:** `{halign=center, valign=end}`, padding `{10,30,10,0}`, gap 4

##### Panel title
- **See:** component-library.md section 3 (title label)
- **Text:** `"CASH OUT"`
- **Color:** `COLOR_TEXT_YELLOW`

##### Blind reward label
- **See:** component-library.md section 3 (body text) + font-hierarchy.md section 3
- **Font size:** JSON font_size 12
- **Format:** `"Blind: $%d"` via `g_game_state.cashout.cash_out_blind`
- **Color:** `COLOR_WHITE`

##### Hands bonus label
- **See:** component-library.md section 3 (body text)
- **Font size:** JSON font_size 12
- **Format:** `"Hands: $%d"` via `g_game_state.cashout.cash_out_hands`
- **Color:** `COLOR_WHITE`

##### Discards label (conditional — Green Deck only)
- **See:** component-library.md section 3 (body text)
- **Font size:** JSON font_size 8
- **Format:** `"Discards: $%d"` via `g_game_state.cashout.cash_out_discards`
- **Color:** `COLOR_WHITE`

##### Interest label
- **See:** component-library.md section 3 (body text)
- **Font size:** JSON font_size 12
- **Format:** `"Interest: $%d"` via `g_game_state.cashout.cash_out_interest`
- **Color:** `COLOR_WHITE`

##### Joker earnings label
- **See:** component-library.md section 3 (body text)
- **Font size:** JSON font_size 11
- **Format:** `"Jokers: $%d"` via `g_game_state.cashout.cash_out_jokers`
- **Color:** `COLOR_TEXT_YELLOW`
- **Visible:** when `cash_out_jokers > 0`

##### Per-joker breakdown labels (indented, conditional)
- **See:** component-library.md section 3 (sub-label)
- **Font size:** JSON font_size 7
- **Formats:** `"  Rocket: $%d"`, `"  Gold: $%d"`, etc.
- **Color:** `0xFF4488FF` (orange)
- **Visible:** only when respective value > 0

##### TOTAL label
- **See:** component-library.md section 3 (title label)
- **Font size:** JSON font_size 14
- **Format:** `"TOTAL: $%d"` via `g_game_state.cashout.cash_out_value`
- **Color:** `COLOR_TEXT_YELLOW`

##### Spacer
- **Type:** `UI_SPACER`, `expand_h=true`

##### Continue prompt
- **See:** component-library.md section 3 (body text)
- **Font size:** JSON font_size 11
- **Text:** `"Press X to continue"`
- **Color:** `COLOR_LIGHT_GREY`

#### 4. Money tween animation
- **See:** animation-timing.md section 4 (money tween: 0.3s, `EASE_OUT_CUBIC`, `anim_to()` track)
- **Type:** Animated via `g_game_state.misc.cash_out_panel_y` (drives panel slide-in)
- **Range:** 100 → 160 (clamped), offset = `160 - y` (0 = fully visible, +60 = started below the screen edge). #2461: the formula was documented as `y - 160`, which is a drop from *above* with the title cut off — the opposite of §5's "slide-in from bottom" and the `CASHOUT_RISE` stage's name; the code now implements the rise.
- **Money count-up:** Pre-cashout wealth → post-cashout `wealth + cash_out_value`
- **Tween:** Implemented in `events_actions.c` cashout coroutine (via `#463`)

---

## 3. Input
- **See:** input-matrix.md section 2 for full per-screen table

### Screen-specific overrides

| Button | Action |
|--------|--------|
| CROSS/A | Confirm cash out → `game_go_to_stage(SHOP, SUBSTAGE_SHOP)` |
| Y/TRIANGLE | Confirm cash out (alternate) |
| CIRCLE/B | No action (cannot go back from cash out) |

### Focus zones

| Zone | Highlighted |
|------|-------------|
| `INPUT_FOCUSED_ZONE_CASH_OUT_PANEL` | "Press X to continue" prompt |

---

## 4. Visual styling

| Property | Value |
|----------|-------|
| **Background** | Green swirling liquid (`game_draw_animated_background()`) |
| **Panel/overlay** | Dark grey rounded panel, semi-transparent backdrop |
| **CRT overlay** | Yes — `TEX_GEN_CRT_OVERLAY`, ~12% opacity |
| **Vignette** | Yes — `TEX_BG_VIGNETTE` |

### Colors

| Role | Constant | Hex |
|------|----------|-----|
| Panel backdrop | `OVERLAY_BACKDROP_COLOR` | `0xA0000000` |
| Panel bg | `COLOR_DARK_GREY` | `0xFF333333` |
| Title / Total | `COLOR_TEXT_YELLOW` | `0xFFFFAA00` |
| Stat text | `COLOR_WHITE` | `0xFFFFFFFF` |
| Joker breakdown | — | `0xFF4488FF` |
| Continue prompt | `COLOR_LIGHT_GREY` | `0xFFAAAAAA` |
| Panel shadow | — | `0x90000000` |
| Border (inner) | — | `0xFFFFFFFF` (1px) |

---

## 5. Transitions
- **See:** animation-timing.md section 1 (screen transitions) + section 2 (cash out modal: the same-stage switch is made from inside the cash-out coroutine, where the #844 mask is skipped (`src/game_state.c:894`), so it is a cut and the panel's own rise carries the motion — `src/events_actions.c:411-417`; the "spring fade-in, 0.3s" this line used to claim was never shipped)

| From | To | Animation |
|------|----|-----------|
| In-Game (WON) | Cash Out | Panel slide-in from bottom (`cash_out_panel_y` tween) |
| Cash Out | Shop | Confirm → pane slide-off → shop init (#1676) |

### Money tween flow
1. Pre-cashout: sidebar shows `wealth` (e.g., $4)
2. CROSS pressed: `wealth += cash_out_value` ($4 + $6 = $10)
3. Sidebar money animates via count-up tween
4. Transition to shop after tween completes

---

## 6. State variables

| Variable | Type | Purpose |
|----------|------|---------|
| `g_game_state.cashout.cash_out_value` | int | Total cash out amount |
| `g_game_state.cashout.cash_out_blind` | int | Blind completion reward |
| `g_game_state.cashout.cash_out_hands` | int | Remaining hands bonus |
| `g_game_state.cashout.cash_out_discards` | int | Discards bonus (Green Deck) |
| `g_game_state.cashout.cash_out_interest` | int | Interest from held money |
| `g_game_state.cashout.cash_out_jokers` | int | Total joker earnings |
| `g_game_state.cashout.cash_out_rocket` | int | Rocket contribution |
| `g_game_state.cashout.cash_out_golden` | int | Golden Joker contribution |
| `g_game_state.cashout.cash_out_moon` | int | To The Moon contribution |
| `g_game_state.cashout.cash_out_satellite` | int | Satellite contribution |
| `g_game_state.cashout.cash_out_done` | bool | Cash out completed |
| `g_game_state.misc.cash_out_panel_y` | float | Panel slide animation offset |
| `g_game_state.economy.wealth` | int | Player money (pre/post cash out) |
| `g_game_state.scoring.current_hands` | int | Hands remaining this round |
| `g_game_state.scoring.current_discards` | int | Discards remaining this round |

---

## 7. Agent notes

### Files to modify
- `src/ui/ui_cashout.c` — `ScreenDef` build, `ui_cashout_draw()` entry point
- `src/events_actions.c` — cashout coroutine in `automated_event_cash_out()`
- `src/input/input_game.c` — `game_input_update_cash_out()` input handler
- `src/game_state.c` — `LAYER_CASH_OUT` stage/substage routing

### Existing helpers
- `ui_build_from_def()` — builds tree from `ScreenDef` array
- `ui_tree_destroy(&g_cashout_root)` — rebuild each frame
- `game_go_to_stage(SHOP, SUBSTAGE_SHOP)` — transition on confirm
- `ui_build_sidebar(root, &spec)` — sidebar with run metrics
- `ui_update_sidebar_data(root)` — updates sidebar data each frame
- `ui_draw_focus_pass()` — draws focus border on active element

### Edge cases
- **See:** edge-states.md section 10 (Cash Out — no hands, max ante, $0 pre-cashout)
- Zero joker earnings: per-joker breakdown labels hidden
- No interest (wealth < 5): interest label shows $0
- Green Deck only: discards bonus line shown
- Panel re-built every frame: avoids stale refs, keeps simple
- Cash out value = 0: can still happen, total shows $0
- Money tween must complete before transition to shop
- `cash_out_panel_y` range: 100–160, offset `160 - y` (0 at 160 = fully visible; +60 at 100 = the sheet starts below the screen edge and rises over 24 frames)

---

## 8. Inside the panel (21 Oct)

Cash-out draws **over the panel** (`sidebar.md` §7), in the panel's rect `112,82 300×190`, with no
backdrop of its own — the sidebar, the owned row and the deck stay visible around it.

Contents, in order: blind reward, hands bonus, discards bonus (Green Deck), interest, joker earnings, a
total, and **Continue as a button**. The shipped "Press X to continue" line is not the design.

All seven fit: at `FONT_ROLE_TINY` (3×6) with the panel's inner padding, the breakdown is five rows of
~16 px plus the total and the button — 190 px is the constraint, and it holds.

## 9. Interest & Economy Mechanics

### Interest Formula

Base formula: `interest = floor(wealth / 5)` capped at $5 per round.
- $1 interest earned for every $5 held at end of round
- Maximum base interest: $5 (requires $25+)

### Interest Cap Modifiers

| Voucher | Cap | Max wealth required |
|---------|-----|---------------------|
| None (base) | $5 | $25 |
| Seed Money | $10 | $50 |
| Seed Money + Money Tree | $20 | $100 |

### To The Moon Interaction

To The Moon joker: Extra $1 interest per $5 held (in addition to base).

| Setup | Per $5 interest | Max per round | Wealth needed |
|-------|----------------|---------------|---------------|
| Base | $1 | $5 | $25 |
| Base + To The Moon | $2 | $10 | $25 |
| Seed Money | $1 | $10 | $50 |
| Seed Money + To The Moon | $2 | $20 | $50 |
| Seed Money + Money Tree | $1 | $20 | $100 |
| Seed Money + Money Tree + To The Moon | $2 | $40 | $100 |

### Interest Disabling

Interest is completely disabled by:
- **Green Deck**: `Earn no Interest` deck modifier
- **The Omelette challenge**: All blinds give no reward money, extra hands no money, no interest
- **Mad World challenge**: Extra hands no money, no interest
- Any run with `modifiers.no_interest = true`

When interest is disabled, Seed Money, Money Tree, and To The Moon are useless (and banned in The Omelette).

### Interest Timing

- Interest is calculated at the END of the round, as part of cashout
- Interest uses wealth BEFORE economy jokers that trigger "at end of round" (Golden Joker, Rocket, Satellite)
- Interest DOES include:
  - Gold cards held in hand at end of round ($3 each)
  - Reserved Parking money (face cards held in hand)
  - Any other money earned DURING the round
- Economy jokers that fire after the round ends do NOT count towards interest for that round

### Source References

- Interest cap stored in: `g_game_state.economy.interest_cap` or similar
- Interest calculation: cashout stage in scoring coroutine
- Green Deck no-interest flag: `g_game_state.modifiers.no_interest`
- Interest field in cashout struct: `g_game_state.cashout.cash_out_interest`
- Wealth: `g_game_state.economy.wealth`

### See Also

- `vouchers.md` — Seed Money, Money Tree voucher details
- `stakes.md` — stake modifiers that interact with economy
- `decks.md` — Green Deck no-interest mechanic
- `shop-pricing.md` — shop economy system
