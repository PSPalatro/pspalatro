---
type: doc
status: done
area: graphics
tags: [rendering, cards]
priority: p1
effort: medium
---

# Card Rendering Pipeline — End-to-End

**Current** — Card rendering pipeline, end to end.
## Overview

Rendering a card (playing card, joker, tarot, planet, spectral, booster, or voucher) in PSPalatro involves:

1. **Card data model** — structs, enums, DrawObject transform
2. **Positioning** — layout math for hand fan, joker row, shop, consumables
3. **Texture system** — atlas tiles, 8BitDeck split, enhancement overlays
4. **Draw calls** — quad rendering via PSP GU
5. **Orchestration** — how `game_draw()` routes to per-screen draw functions
6. **Procedural rendering** — removed; was a textureless fallback in `ui_card.c` (§9)
7. **Input & selection** — how players select/deselect cards and trigger actions
8. **Event-driven animation** — lerp-based card movement via entity events
9. **Scoring sequence** — the multi-stage scoring animation pipeline

---

## 1. Card Data Model

### Playing Card — `struct Card` (defined in `src/types.h`)

```c
struct Card {
    struct DrawObject draw;           // position, scale, angle, spring animation
    uint8_t rank;                     // 0=CARD_RANK_2 ... 12=CARD_RANK_ACE
    uint8_t suit;                     // 0=HEARTS, 1=CLUBS, 2=DIAMONDS, 3=SPADES
    uint16_t extra_chips;
    uint8_t enhancement, edition, seal;  // see enums below
    bool selected;                    // selected for play
    bool debuffed;                    // boss-debuffed (red overlay)
    bool played_this_ante;
    bool forced_selection;
    bool facing;                      // false=face-up, true=face-down
};
```

**Card enums** (from `src/types.h`):
- **Rank:** `CARD_RANK_2` (0) through `CARD_RANK_ACE` (12) — 13 ranks
- **Suit:** `CARD_SUIT_HEARTS` (0), `CLUBS` (1), `DIAMONDS` (2), `SPADES` (3)
- **Enhancement:** `NONE` (0), `BONUS` (1), `MULT` (2), `WILD` (3), `GLASS` (4), `STEEL` (5), `STONE` (6), `GOLD` (7), `LUCKY` (8)
- **Edition:** `BASE` (0), `FOIL` (1), `HOLOGRAPHIC` (2), `POLYCHROME` (3), `NEGATIVE` (4)
- **Seal:** `NONE` (0), `GOLD` (1), `RED` (2), `BLUE` (3), `PURPLE` (4)

### Other Card Types

- `struct Joker` — has `struct DrawObject draw`, `int type`, `int edition`, `bool eternal`
- `struct Tarot` — has `struct DrawObject draw`, `int type`, `int edition`
- `struct Planet` — has `struct DrawObject draw`, `int type`, `int edition`
- `struct Spectral` — has `struct DrawObject draw`, `int type`, `int edition`
- `struct BoosterPack` — has `struct DrawObject draw`, `int type`, `int size`, `int image`
- `struct Voucher` — has `struct DrawObject draw`, `int type`

### DrawObject Transform — `struct DrawObject` (defined in `src/types.h`)

```c
struct DrawObject {
    float x, y;                        // screen position (top-left of card hitbox)
    float initial_x, initial_y;        // start position for animation
    float final_x, final_y;            // target position for animation
    float angle;                       // rotation in radians
    float scale;                       // uniform scale (1.0 = normal)
    float alpha;                       // opacity (1.0 = opaque)
    float white_factor;                // whiteness overlay (debuff/reveal, 0.0-1.0)
    float r;                           // random seed for floating oscillation
    SpringState draw_spring;           // hover/pop spring animation
};
```

### SpringState — `src/types.h`

```c
typedef struct {
    float value;      // current animated value (used as final_scale multiplier)
    float velocity;   // current velocity
    float target;     // spring pulls toward this (1.0 = default, 1.2 = hover)
    float tension;    // stiffness (default 4.0)
    float damping;    // damping (default 0.85)
} SpringState;
```

Updated per frame via `ui_spring_update()` (`src/ui/ui.c:964`):
```c
void ui_spring_update(SpringState *s, float delta) {
    float force = (s->target - s->value) * s->tension;
    s->velocity = (s->velocity + force * delta) * s->damping;
    s->value += s->velocity * delta;
}
```

### Initialization

`game_init_draw_object()` (`src/game.c:672`) initializes a DrawObject:
```c
void game_init_draw_object(struct DrawObject *draw) {
    draw->alpha = 1.0f;
    draw->angle = 0.0f;
    draw->scale = 1.0f;
    draw->white_factor = 0.0f;
    draw->r = random_float(0.0f, 1000.0f);   // per-card random seed for oscillation
    draw->draw_spring.value = 1.0f;
    draw->draw_spring.velocity = 0.0f;
    draw->draw_spring.target = 1.0f;
    draw->draw_spring.tension = 4.0f;
    draw->draw_spring.damping = 0.85f;
}
```

Called when cards are created (`game_init_full_deck()`), jokers/tarots/planets are initialized, and shop/booster items are placed.

---

## 2. Card Positioning

### Screen Layout Constants (`src/draw_api.h`)

```
SCREEN: 480 × 272 pixels (framebuffer stride: 512)

┌─────────────────────────────────────────────────────────────────┐
│  SIDEBAR (100px)  │            CANVAS (376px)                    │
│  ┌──────────────┐ │  ┌──────────────────────────────────────────┐│
│  │ Blind box    │ │  │ Joker row        Consumables             ││
│  │ Round score  │ │  │ ┌────┐┌────┐     ┌────┐┌────┐            ││
│  │ Chips/Mult   │ │  │ │ J1 ││ J2 │     │ C1 ││ C2 │            ││
│  │ Hands/Disc   │ │  │ └────┘└────┘     └────┘└────┘            ││
│  │ Economy      │ │  │                                            ││
│  │ Footer       │ │  │      Hand fan area                         ││
│  └──────────────┘ │  │  ┌──┐ ┌──┐ ┌──┐ ┌──┐ ┌──┐                ││
│  x=4, w=100      │  │  │H1│ │H2│ │H3│ │H4│ │H5│                ││
│                   │  │  └──┘ └──┘ └──┘ └──┘ └──┘                ││
│                   │  │     Action bar (Play/Discard)             ││
│                   │  └──────────────────────────────────────────┘│
│  x=104            │                                              │
└─────────────────────────────────────────────────────────────────┘
```

Key layout constants:
- `SIDEBAR_X=4, SIDEBAR_W=100` — left info panel
- `CANVAS_X=104, CANVAS_W=376` — right playspace, derived from the panel's footprint
- `CARD_WIDTH=34, CARD_HEIGHT=46` — rendered card size on screen
- `TEXTURE_CARD_WIDTH=69, TEXTURE_CARD_HEIGHT=93` — source texture cell size

### Hand Fan Layout (`src/hand_layout.c`, #2473)

The fan is a named module, not arithmetic inside the draw. It answers
"card at index `i` of `count` in this area — where is its base transform?":

```c
// #2562: in game the area is the table region's rect; a screen with no panel (the
// booster pack) keeps the shipped HAND_SPLINE_* span.
struct HandFanArea area = hand_layout_hand_area_for_stage(g_game_state.stage_state.stage, game_get_hand_y());
struct HandFanSlot slot = hand_layout_fan_slot(i, count, area);
// slot.x / slot.y  — DrawObject position (top-left)
// slot.angle       — radians (0 in the shipped fan)
```

The module owns the shipped constants and the two shape rules:

| Rule | Value |
|------|-------|
| Spread for a hand of four or more | `HAND_FAN_BASE_SPREAD` = 24 px |
| Spread for three or fewer | `HAND_FAN_MAX_SPREAD` = 42 px |
| Clamp | the fan's box (first left edge to last right edge) <= the area's width, centred on it |
| Parabola | edges on the baseline; the centre dips `HAND_FAN_Y_RISE` = 2.2 px |
| Fan angle | `HAND_FAN_ANGLE` = 0 (PSP `GU_TRANSFORM_3D` stretching) |

Two owners, split by concern:

- **Update/arrange** — `game_set_card_hand_final_positions()` applies the
  slot to `final_x/final_y` and the base angle on a layout change, and
  `game_update_ingame_hand()` (once per frame, before `event_run()`) keeps the
  movement-spring targets current and ticks the hover/select springs. This is
  where the old draw-time block went.
- **Draw** — `game_draw_ingame_hand()` reads `draw->x/y/angle/scale` and
  paints. It writes no targets and resets no scale or angle, so an event's
  write survives to the frame (the deal's flip pinch, the discard shrink, the
  tarot pop).

`game_get_hand_y()` is the layout's baseline input; `game_set_hand_y()` moves
the whole fan, and since #2562 the in-game caller passes the table region's band
(`PANEL_HAND_Y_CHOOSING` / `PANEL_HAND_Y_SCORING`) while the booster hand keeps
`DRAW_HAND_Y_IN_BOOSTER`.

### Legacy Linear Spread — deleted (#2473)

`game_set_card_hand_positions()` used to spread cards linearly by
`(i+1)/(count+1)` across `DRAW_HAND_WIDTH`. Its only production caller was the
render-test preset (which the fan overrode on the next frame), and one test
re-encoded its formula, so it described a layout nothing on screen used. It is
gone; the preset and the test now call the real layout. See
`docs/changes/CHG-2473-card-transform.md`.

### Played Hand Positioning (`src/game.c:182`)

> **Superseded, twice.** The block below is the pre-#1769 implementation (evenly
> divided positions, `DRAW_SCORING_CARDS_Y`/`DRAW_PLAYED_CARDS_Y`), and those two
> constants no longer exist: since #2562 the played and scored rows read the table
> region's centre, span and upper band (`ui/panel_rects.h`, `ingame.md` §8), so the
> scored row no longer lifts to `SCREEN_HEIGHT * 0.25`. The current row arithmetic is
> `game_set_card_played_hand_final_position()` / `game_set_card_scored_row_positions()`
> in `src/game.c`.

```c
void game_set_card_played_hand_final_position() {
    for (int i = 0; i < g_game_state.played_hand.card_count; i++) {
        card->draw.final_x =
            DRAW_HAND_X - (CARD_WIDTH / 2.0f) +
            (i + 1) * DRAW_HAND_WIDTH / ((float)g_game_state.played_hand.card_count + 1.0f);
        card->draw.final_y = card->selected ? DRAW_SCORING_CARDS_Y : DRAW_PLAYED_CARDS_Y;
    }
}
```

### Joker Row Positioning (`src/game_items.c:337`)

```c
void game_set_joker_position() {
    for (int i = 0; i < g_game_state.jokers.joker_count; i++) {
        g_game_state.jokers.jokers[i].draw.x =
            game_util_get_item_position(i, g_game_state.jokers.joker_count,
                DRAW_JOKERS_X, DRAW_JOKERS_WIDTH, CARD_WIDTH);
        g_game_state.jokers.jokers[i].draw.y = DRAW_JOKERS_Y;
    }
}
```

### Consumable Positioning (`src/game_items.c:348`)

```c
void game_set_initial_final_consumable_position() {
    for (int i = 0; i < g_game_state.consumables.item_count; i++) {
        draw->final_x = game_util_get_item_position(i,
            g_game_state.consumables.item_count,
            DRAW_CONSUMABLES_X, DRAW_CONSUMABLES_WIDTH, CARD_WIDTH);
        draw->final_y = DRAW_JOKERS_Y;
    }
}
```

### Shop Positioning (`src/game_shop.c:120-157`)

- **Row 1 (shop singles):** evenly distributed across `DRAW_SHOP_SINGLE_WIDTH` at `DRAW_SHOP_SINGLE_Y` (140)
- **Row 2 (voucher):** at `DRAW_VOUCHER_X` (195), `DRAW_VOUCHER_Y` (215)
- **Row 2 (boosters):** evenly distributed across `DRAW_SHOP_BOOSTER_WIDTH` at `DRAW_SHOP_BOOSTER_Y` (215)
- **Booster items:** evenly across `DRAW_BOOSTER_ITEMS_WIDTH` at `DRAW_BOOSTER_ITEMS_Y` (198)

### Item Distribution Formula (`src/util_deck.c:94`)

```c
float game_util_get_item_position(int i, int item_count,
    float start_x, float width, float item_width) {
    if (item_count * item_width > width) {
        // Items overflow the area — distribute with overlap
        return start_x + (i * (width - item_width) / (item_count - 1));
    } else {
        // Items fit — center them with equal padding
        return start_x - (item_width / 2.0f) +
            (i + 1) * width / ((float)item_count + 1.0f);
    }
}
```

### Floating Oscillation (`src/draw_gameplay.c:19`)

When `g_settings.move_cards` is enabled, cards subtly bob:

```c
void game_draw_get_oscillating_position(struct DrawObject *draw, float *x, float *y) {
    *x = draw->x;
    *y = draw->y;
    if (g_settings.move_cards && !g_freeze_cards) {
        float t = (float)(g_time + draw->r) / 40.0f;
        *x = draw->x + cosf(t) * 1.0f;     // ±1px horizontal drift
        *y = draw->y + sinf(t) * 1.1f;     // ±1.1px vertical bob
    }
}
```

---

## 3. Texture System

### Source Atlases

| Texture | Archive Size | PSP Approach |
|---------|-------------|--------------|
| `8BitDeck.png` | 923×380 (13 ranks × 4 suits + gaps) | Split into 2 direct textures at 498px boundary |
| `Enhancers.png` | Contains enhancements + editions + card back | Loaded as single 16-bit texture |
| `Jokers.png` | 710×1520 (10×16 cells of 71×95) | Split into 8 carray tiles (2×4 grid) |
| `Tarots.png` | 710×570 (10×6 cells) | Split into 4 carray tiles (2×2 grid) |
| `boosters.png` | 284×855 (4×9 cells) | Split into 2 carray tiles (1×2 grid) |
| `Vouchers.png` | 639×380 (9×4 cells) | Split into 2 carray tiles (2×1 grid) |

### 8BitDeck Texture Split (`src/draw_core.c:252-270`)

The 52-card deck texture exceeds PSP's 512px width swizzle limit. It's split at load time:

```c
// Archive 8BitDeck.png is 923×380 (13 ranks × 4 suits).
// Split at x=498: ranks 0-6 (2-8) in low, ranks 7-12 (9-A) in high.
struct Image full_8bit = graphics_load_image_from_archive("resources/textures/1x/8BitDeck.png");
g_8bit_deck_low_texture  = graphics_load_texture_from_image(&full_8bit, 0, 0);    // x=0..498
g_8bit_deck_high_texture = graphics_load_texture_from_image(&full_8bit, 498, 0);  // x=498..923
```

Currently, both textures use the low texture (1024×512) to avoid subtle UV differences between rank groups. The card face UV formula:

```c
// UV within the 8BitDeck texture
u = 1 + (TEXTURE_CARD_WIDTH + 2) * card->rank;    // 71px wide cell + 2px gap
v = 1 + (TEXTURE_CARD_HEIGHT + 2) * card->suit;   // 93px tall cell + 2px gap
```

Card back (face-down): UV at (1, 1) within the deck texture.

### Atlas Tile System (`src/draw_gameplay.c:536-591`)

For large atlases >512px wide, the pipeline uses pre-split 512×512 tiles baked as carray textures (embedded C arrays).

**Loading:** `tile_load()` matches carray texture names (`"Jokers_0_0"` etc.) and loads into handle arrays:
- `g_joker_tiles[8]` — 2 columns × 4 rows of 512×512 tiles
- `g_tarot_tiles[4]` — 2×2
- `g_booster_tiles[2]` — 1×2
- `g_voucher_tiles[2]` — 2×1

**Cell → Tile Mapping** (`tile_uv()`):

```c
// Each 512×512 tile holds 7×5 cells of 71×95px
#define TCX 7
#define TCY 5
void tile_uv(int *tile, float *tu, float *tv, int u, int v, int tw) {
    *tile = (v / TCY) * tw + (u / TCX);           // which tile
    *tu = 1 + (u % TCX) * 71.0f;                  // local U within tile
    *tv = 1 + (v % TCY) * 95.0f;                  // local V within tile
}
```

**Unified lookup** (`game_item_tile()` in `src/draw_gameplay.c:596`):
- Accepts `ITEM_TYPE_JOKER/TAROT/PLANET/SPECTRAL/VOUCHER/BOOSTER/CARD`
- Returns tile texture handle + UV coordinates
- Defaults to legacy direct-texture fallback if tile system unavailable

### Direct Textures (non-tiled)

Loaded in `game_init_draw()` (`src/draw_core.c:277-341`):
- `g_enhancers_texture` — `Enhancers.png` (enhancements, editions foil/holo/poly, card back)
- `g_chips_texture` — `chips.png` (stake chip indicators)
- `g_ui_assets_texture` — `ui_assets.png` (suit icons, chip icon, ace/face/number labels)
- `tex_balatro` — `balatro.png` (loading screen)
- `tex_blind_chips` — `BlindChips.png` (blind selection chips)
- `tex_tags` — `tags.png` (run tag icons)
- `tex_stickers` — `stickers.png` (joker stickers)

### Texture Coordinate Tables (`src/draw_core.c:80-159`)

- `g_enhancement_tex_coords[CARD_ENHANCEMENT_COUNT]` — UV offsets within Enhancers.png for each enhancement type (71×93 cells)
- `g_editions_tex_coords[CARD_EDITION_COUNT]` — UV offsets for foil/holo/poly editions within Enhancers.png
- `g_gamepad_ui_text_coords[6]` — button icons within gamepad_ui.png
- `g_ui_assets_tex_coords[8]` — chip, suit, rank icons within ui_assets.png

---

## 4. Card Rendering Pipeline

### Per-Frame Render Flow

```
game_update()
  ├─ game_input_update()              — process input
  ├─ automated_event_run()            — advance coroutine scoring/draw/discard
  ├─ game_update_ingame_hand()        — hand fan targets + hover/select springs (#2473)
  ├─ event_run()                      — tick active events → lerp card positions
  └─ game_draw()                      draw_core.c:1028]
       ├─ graphics_begin_draw()
       ├─ Animated background
       └─ stage switch
            ├─ GAME_STAGE_INGAME → game_draw_ingame()      [screen/ingame.c:403]
            │    ├─ ui_build/update/draw tree (HUD chrome)
            │    ├─ game_draw_item_cards() (jokers + consumables)
            │    └─ game_draw_ingame_hand() [screen/ingame.c]
            │         ├─ Read the layout-driven x/y/angle/scale (no writes)
            │         ├─ For each card:
            │         │    └─ draw_card(card)               card_render.c:234]
            │         │         ├─ card_get_draw_rect()      card_render.c:12]
            │         │         │    ├─ game_draw_get_oscillating_position()
            │         │         │    ├─ Apply spring scale
            │         │         │    └─ Center for scale
            │         │         ├─ game_draw_card()          card_render_atlas.c:180]
            │         │         │    ├─ Enhancement base (or white card if NONE)
            │         │         │    ├─ Face art (8BitDeck or card back)
            │         │         │    ├─ Edition overlay (foil/holo/poly shine)
            │         │         │    └─ White_factor overlay (debuff reveal)
            │         │         └─ card_draw_overlays()      card_render.c:294]
            │         │              ├─ Selected gold border
            │         │              └─ Debuffed red overlay
            │         └─ game_draw_card_hint() / hand buttons
            │
            ├─ GAME_STAGE_SHOP → game_draw_shop() (tree-based)
            ├─ GAME_STAGE_BLINDS → game_draw_blind_select()
            └─ GAME_STAGE_MENU → game_draw_menu()
```

### `draw_card()` — Unified Entry Point (`src/card_render.c:59`)

This is the single function for drawing any playing card:

```c
void draw_card(const struct Card *card) {
    float x, y, w, h;
    card_get_draw_rect(card, &x, &y, &w, &h);    // compute screen rect
    game_draw_card((struct Card *)card, NULL);     // render face/back + editions
    card_draw_overlays(card, x, y, w, h);          // selected border + debuff overlay
}
```

### `card_get_draw_rect()` — Screen Rectangle (`src/card_render.c:12`)

Computes the final screen rectangle from DrawObject state:

```c
void card_get_draw_rect(const struct Card *card, float *x, float *y, float *w, float *h) {
    float spring_scale = draw->draw_spring.value;
    if (spring_scale <= 0.0f) spring_scale = 1.0f;
    struct CardPaintScaleAngle paint = card_paint_scale_angle(draw); // #2499
    float final_scale = paint.scale * spring_scale;

    game_draw_idle_motion(draw, x, y, &scale_mod, &angle_mod);

    // Scale anchored at center
    *x -= ((CARD_WIDTH  * final_scale) - CARD_WIDTH)  / 2.0f;
    *y -= ((CARD_HEIGHT * final_scale) - CARD_HEIGHT) / 2.0f;
    *w  = CARD_WIDTH  * final_scale;
    *h  = CARD_HEIGHT * final_scale;
}
```

**The rect composes the same transform the body is painted with (#2499).** It
used to read `draw->scale` alone, so a badge, seal or outline stayed full size
through a pinch, a pop or a dissolve while the card under it shrank. The size now
comes from `card_paint_scale_angle()` — base × juice × motion, the one rule in
`src/card_motion.h` — so an overlay cannot drift from its card. The **angle** is
still not applied: these overlays are axis-aligned by construction (badge rects,
seal dots, border outlines), and the card body's own rotation is not part of
their contract. That is the one recorded limitation, not an omission.

### `game_draw_card()` — Card Face Rendering (`src/draw_gameplay.c:32`)

Renders the card face in up to 4 layers:

| Layer | Condition | Texture | Blend |
|-------|-----------|---------|-------|
| 1. Enhancement base | enhancement != NONE | `g_enhancers_texture` at enhancement UV | Full color |
| 1b. White base | enhancement == NONE | No texture (solid white rect) | Full color |
| 2. Face art (face-up) | !facing && !stone | `g_8bit_deck_low_texture` at rank/suit UV | Modulate over base |
| 2b. Card back (face-down) | facing | `g_8bit_deck_low_texture` at (1,1) card back UV | Modulate |
| 3. Edition overlay | edition != BASE && != NEGATIVE | `g_enhancers_texture` at edition UV | 50% alpha (0x7F) |
| 4. White flash | white_factor > 0 | `g_enhancers_texture` NONE cell | Alpha = white_factor * 255 |

**Notes:**
- The enhancement base fills the card area. For NONE, a solid white quad provides the card background.
- Stone cards don't show face art (they're solid stone appearance).
- White_factor is used by boss effects (Amber Acorn shuffles jokers with white flash) and debuff reveals.
- Foil/holo/poly editions overlay a semi-transparent shine pattern.
- **Owned rows are direct draws (#2875).** `src/screen/shop.c` and
  `src/screen/ingame.c` draw owned jokers/consumables from `game_item_tile()`.
  They bracket the base sprite with `card_draw_edition_begin/end()` (Negative
  inversion) and call `card_draw_edition_overlay()` (Foil/Holo/Poly) — the same
  helpers `game_draw_joker()` now uses — so editions do not disappear outside
  the legacy joker draw path.

### `card_draw_overlays()` — Post-Render Overlays (`src/card_render.c:294`)

| Overlay | Condition | Visual |
|---------|-----------|--------|
| Selected gold border | `card->selected` | 2px-thick outline, 3px margin, `COLOR_TEXT_YELLOW` |
| Debuffed red tint | `card->debuffed` | Semi-transparent red quad (`0x60FF0000`) over card face |

### Other Card-Type Draw Functions (`src/draw_gameplay.c`)

- `game_draw_joker()` — calls `game_draw_item_sprite()`, brackets the base with `card_draw_edition_begin/end()` for NEGATIVE (`GU_COPY_INVERTED`), then `card_draw_edition_overlay()` for Foil/Holo/Poly
- `game_draw_tarot()` / `game_draw_planet()` / `game_draw_spectral()` — calls `game_draw_item_sprite()` with tile lookup
- `game_draw_voucher()` — draws with `g_vouchers_texture` or voucher tile
- `game_draw_booster()` — draws with `g_boosters_texture` or booster tile
- `game_draw_card_frame()` — 2px white border around any card (for focused items)

All item draw functions (`game_draw_item_sprite()`) share the same core quad draw pattern:

```c
graphics_set_texture(tex, GRAPHICS_TEXTURE_FILTER_LINEAR);
graphics_draw_rotated_quad(x, y, w, h,
    u, v,                                    // source UV in texture
    TEXTURE_CARD_WIDTH, TEXTURE_CARD_HEIGHT,  // cell size
    COLOR_WHITE, draw->angle);               // tint + rotation
```

### Hint/Tooltip System (`src/draw_hints.c`)

The hint system draws an info panel above or below the card:

- **Card hint** (`game_draw_card_hint`): shows card name, chip value, extra chips, enhancement effects, edition effects
- **Joker/Booster/Tarot/Planet/Voucher hints**: similar panels with type-specific text
- **Positioning**: auto-flips between above/below the card based on screen edge proximity
- **Clamping**: left edge clamps to 0, right edge clamps to `SCREEN_WIDTH` to avoid overflow

---

## 5. Graphics API — Low-Level Drawing (`src/graphics_api.h`)

### Key Draw Functions

| Function | Purpose |
|----------|---------|
| `graphics_draw_quad(x, y, w, h, u, v, uw, vh, color)` | Textured quad (no rotation) |
| `graphics_draw_rotated_quad(x, y, w, h, u, v, uw, vh, color, angle)` | Textured quad with rotation |
| `graphics_draw_solid_quad(x, y, w, h, color)` | Untextured quad |
| `graphics_draw_rect_outline(x, y, w, h, thickness, color)` | Rectangular border |
| `graphics_draw_9slice(tex, x, y, w, h, border, color)` | 9-slice panel |
| `graphics_set_texture(tex, filter)` | Bind texture for subsequent draws |
| `graphics_set_no_texture()` | Disable texturing (draw solid colors) |
| `graphics_flush_quads()` | Flush batched quads (needed before state changes like blend/logic ops) |

### Quad Batching

The PSP GPU is driven via display lists. The graphics layer batches quads to minimize `sceGuDrawArray` calls. State changes (texture switches, blend mode changes) trigger a flush.

### Color Format

Colors are ABGR byte order (PSP hardware convention):
- `0xAABBGGRR` — alpha, blue, green, red
- Constants defined in `src/types.h` (e.g., `COLOR_WHITE = 0xFFFFFFFF`)

### Texture Filtering

- `GRAPHICS_TEXTURE_FILTER_LINEAR` — bilinear filtering (used for card art)
- `GRAPHICS_TEXTURE_FILTER_NEAREST` — nearest-neighbor (used for pixel art UI)

---

## 6. Automated Card Movement (Animation Events)

The automated event system (`src/automated_events.c`) orchestrates timed card movements:

| Event | Animation |
|-------|-----------|
| `AUTOMATED_EVENT_DRAW` | Cards fly from deck position into hand |
| `AUTOMATED_EVENT_SCORE` | Cards lift to scoring position, jokers activate |
| `AUTOMATED_EVENT_DISCARD` | Cards fly off screen, new cards drawn |
| `AUTOMATED_EVENT_HAND_CARD_SWAP` | Cards reposition for new hand |
| `AUTOMATED_EVENT_BUY` | Item flies from shop to joker/consumable slot |
| `AUTOMATED_EVENT_SELL` | Item flies off screen |

Movement is driven by interpolating between `initial_x/y` and `final_x/y` over a timed duration, with `VARIABLE_TIME()` speedup that accelerates as scoring chains progress.

---

## 7. UI Tree Integration

The newer UI tree system (`src/ui/`) also renders card images via `UINode` with type `UI_IMAGE`:

```c
struct UINode *n = ui_image(texture_handle);
n->x = ...; n->y = ...;              // position from tree layout
n->uv[0] = u; n->uv[1] = v;         // source UV in texture
```

Used for:
- **Shop items** (jokers, tarots, planets in shop shelf)
- **Voucher** and **booster cards** in shop
- **Joker slots** in ingame top rail (positions 200-204)
- **Consumable slots** in ingame consumable row (positions 205-206)
- **Deck pile** in ingame canvas

These are drawn by `ui_draw()` walking the UI tree, which calls `graphics_draw_textured_quad()` for each IMAGE node. The ingame screen also draws joker/consumable cards directly via `game_draw_item_cards()` using the tree node positions as layout reference.

---

## 8. Summary of Key Files

| File | Role |
|------|------|
| `src/types.h` | `struct Card`, `struct DrawObject`, `SpringState`, card enums, color constants |
| `src/draw_api.h` | Layout constants (`CARD_WIDTH/HEIGHT`, screen zones) and draw function declarations |
| `src/draw_core.c` | `game_draw()` main loop, texture loading, texture coord tables, debug overlay |
| `src/draw_gameplay.c` | `game_draw_card()`, `game_draw_joker()`, tile system, booster dispatch |
| `src/card_render.c` | `draw_card()` unified entry, `card_get_draw_rect()`, `card_draw_overlays()` |
| `src/draw_hints.c` | Tooltip/hint boxes for cards, jokers, tarots, planets, boosters, vouchers |
| `src/draw_ui.c` | UI overlay draws (deck info, run info) |
| `src/game.c` | `game_init_draw_object()`, hand position math, card draw/discard logic |
| `src/game_items.c` | Joker/consumable position math |
| `src/game_shop.c` | Shop layout positioning |
| `src/screen/ingame.c` | `game_draw_ingame()`, `game_draw_ingame_hand()` — hand fan with hover/select |
| `src/screen/shop.c` | Shop screen — tree-based UI with card images |
| `src/util_deck.c` | `game_util_get_item_position()` — generic distribution formula |
| `src/graphics_api.h` | Low-level quad/texture draw API |
| `build/generated/tex_manifest.h` | CArray texture manifest for baked tile textures (generated at build time) |
| `docs/archive/texture_pipeline.md` | Texture loading and swizzle details |
| `src/ui/ui_common.c` | Shared UI primitives |
| `src/entity_event.c` | Event-driven animation system (arrange, move, score number, shake, pop) |
| `src/events_score.c` | `automated_event_score()` — scoring animation sequence (20+ stages) |
| `src/automated_events.c` | Coroutine-based automated event queue (draw, discard, score, buy, sell) |
| `src/input/input_game.c` | `game_input_update_hand_select()` — card selection via d-pad + cross |
| `src/events_api.h` | Event type constants (`EVENT_ARRANGE_CARDS`, `EVENT_MOVE_CARD`, etc.) |
| `src/input_api.h` | Input focus zone constants (`INPUT_FOCUSED_ZONE_HAND`, etc.) |

---

## 9. Procedural Card Rendering — removed (#2284)

The retired `src/ui/ui_card.c` drew cards with solid-color quads and text, no texture
atlas. It had no callers on any shipping path — deck-info, shop, blinds and
the hand all use the atlas backend — so the file, its header decls, its
`main.c` include and its test suite were deleted. What follows in this
section's place is the record, not the design: if a textureless fallback is
ever needed again, it must be wired as the actual atlas-failure path (today a
load failure falls back to `TEX_GEN_MISSING`, not to procedure), not left as
unwired code with a test guarding nothing.
## 10. Card Input & Selection Flow

### Focus Zones

The game uses a focus zone system to route input to the correct handler. Each zone corresponds to a screen region:

| Zone | Handler | Context |
|------|---------|---------|
| `INPUT_FOCUSED_ZONE_HAND` | `game_input_update_hand_select()` | Card selection in hand |
| `INPUT_FOCUSED_ZONE_JOKERS` | `game_input_update_joker()` | Joker sell/use |
| `INPUT_FOCUSED_ZONE_CONSUMABLES` | `game_input_update_consumables()` | Tarot/planet/spectral use |
| `INPUT_FOCUSED_ZONE_SHOP_SINGLES` | `game_input_update_shop_singles()` | Shop item buy |
| `INPUT_FOCUSED_ZONE_SHOP_BOOSTERS` | `game_input_update_shop_boosters()` | Booster pack buy |
| `INPUT_FOCUSED_ZONE_BOOSTER_ITEMS` | `game_input_update_booster_items()` | Booster item select |
| `INPUT_FOCUSED_ZONE_DECK` | `game_input_update_deck()` | Deck pile inspect |
| `INPUT_FOCUSED_ZONE_DECK_INFO_CARD` | `game_input_update_deck_info_card()` | Deck info card scroll |

### Hand Card Selection Flow (`src/input/input_game.c:141`)

```
D-Pad LEFT/RIGHT:
  → input_nav_swap_card() moves highlight
  → Triggers white_factor flash animation (1.0→0.0 over 20 frames)
  → Selection lift is a draw-time spring; game_update_ingame_hand() retargets it

CROSS press + release:
  → Toggle card->selected (up to 5 cards max)
  → Update g_game_state.scoring.selected_cards_count
  → Evaluate poker hand via game_get_selected_poker_hand()
  → Update base chips/mult display
  → game_update_ingame_hand() — selected cards lift 20px via y_offset_spring

SQUARE (Play Hand):
  → Requires ≥1 selected cards + remaining hands > 0
  → Calls game_util_press_play_boss_effects()
  → Fires AUTOMATED_EVENT_SCORE
  → Decrements current_hands

CIRCLE (Clear Selection):
  → Deselects all cards
  → Resets selected_cards_count, current_poker_hand, base chips/mult

TRIANGLE (Discard):
  → Calls game_discard_selected_cards()
  → Fires AUTOMATED_EVENT_DISCARD

D-Pad UP: Focus moves to top row (jokers zone)
D-Pad DOWN: Focus moves to sort hand / action bar
```

### Sorting

When the player moves DOWN from the hand, focus enters sort zones:
- `INPUT_FOCUSED_ZONE_SORT_HAND_RANK` — sort by rank (pressed CIRCLE to confirm)
- `INPUT_FOCUSED_ZONE_SORT_HAND_SUIT` — sort by suit
- `INPUT_FOCUSED_ZONE_HAND_PLAY` / `INPUT_FOCUSED_ZONE_HAND_DISCARD` — play/discard buttons

---

## 11. Event-Driven Animation System

### Architecture (`src/entity_event.c`)

Card movement animations use a **fixed-slot event queue** with linear interpolation:

```c
#define MAX_EVENTS  10

struct Event {
    bool active;
    int type, sub_type;
    int card_location;        // where the cards are (HAND, PLAYED, JOKER, etc.)
    int card_index;
    struct Position position;
    double number;
    int duration;             // frames
    int current_time;
    float start_value, end_value;
    float *value_pointer;
    struct DrawObject *draw;
};
```

### Event Types

| Event | Init | Func | Purpose |
|-------|------|------|---------|
| `EVENT_ARRANGE_CARDS` | Sets initial/final positions for a zone | Lerps all cards from initial→final | Hand spread, played cards, joker repositioning |
| `EVENT_MOVE_CARD` | Sets single card start/end | Lerps one DrawObject | Draw-to-hand, buy animation |
| `EVENT_SHOW_NUMBER` | Configures score floater | Updates score number popup | +chips/+mult floaters |
| `EVENT_SHAKE` | — | Applies screen shake offset | Boss effects, big scores |
| `EVENT_POP` | Sets spring target | Applies pop animation | Card collect/purchase pop |
| `EVENT_INTERPOLATE_VALUE` | Records start/end | Lerps any float pointer | white_factor, scale, alpha fades |

### Card Arrangement Flow

The `EVENT_ARRANGE_CARDS` event handles repositioning after game state changes:

```
event_init_arrange_cards():
  switch card_location:
    HAND       → game_set_card_hand_initial_positions() + game_set_card_hand_final_positions()  (slots from hand_layout.c)
    PLAYED     → game_set_card_played_hand_final_position()
    JOKER      → game_set_initial_final_joker_position()
    CONSUMABLES → game_set_initial_final_consumable_position()
    BOOSTER_ITEMS → (no reposition needed)

event_func_arrange_cards():  (called each frame)
  for each card in zone:
    card->draw.x = lerp(initial_x, final_x, current_time / duration)
    card->draw.y = lerp(initial_y, final_y, current_time / duration)
```

### The Lerp Function

```c
float lerp(float start, float end, float t) {
    if (end == start) return end;
    if (t >= 1.0f) return end;
    return (end - start) * t + start;
}
```

Linear interpolation over `duration` frames. The event system ticks `current_time` every frame in `event_run()`. When `current_time >= duration`, the event deactivates.

### Timing Constants

```c
#define MOVE_TIMESPAN     10   // frames — general card movement
#define DRAW_TIMESPAN      7   // frames — card drawn to hand
#define DISCARD_TIMESPAN  10   // frames — card discarded
#define CARD_SWAP_TIMESPAN 7   // frames — card swap in hand
```

All durations are in frames at 60fps (e.g., MOVE_TIMESPAN = 167ms).

### Event Runner

`event_run()` is called every frame from `game_update()`:

```c
void event_run() {
    for (int i = 0; i < MAX_EVENTS; i++) {
        if (g_events[i].active) {
            if (g_event_types[g_events[i].type].func != NULL)
                g_event_types[g_events[i].type].func(i);
            if (g_events[i].current_time == g_events[i].duration) {
                g_events[i].active = false;
                continue;
            }
            g_events[i].current_time++;
        }
    }
}
```

---

## 12. Scoring Animation Sequence

The scoring phase is orchestrated by `automated_event_score()` in `src/events_score.c` (~1560 lines), using a Duff's-device-style coroutine with `AUTO_EVENT_START()` / `AUTO_EVENT_STAGE()` / `AUTO_EVENT_STAGE_WAIT()`.

### Stage Sequence

```
STAGE 1: Move cards to played area
  → audio_play_sfx(SFX_CARD_PLAY)
  → game_move_selected_cards_to_played_cards()
  → game_set_hand_y(PANEL_HAND_Y_SCORING)  — hand shifts to the table's lower band (#2562)
  → event_add(ARRANGE_HAND) + event_add(ARRANGE_PLAYED)
  → Wait MOVE_TIMESPAN × 3

STAGE 2: Arrange scoring cards
  → game_set_scoring_cards_in_played_hand()
  → event_add(ARRANGE_PLAYED)  — selected cards lift to scoring position
  → Wait MOVE_TIMESPAN

STAGE 3-N: Boss effects, joker triggers, card scoring
  → Per-card chip addition (+chips floater via EVENT_SHOW_NUMBER)
  → Per-joker mult triggers (each with its own animation)
  → Wait between each scoring step

STAGE N+1: Hand score tally display
  → Animate hand_score_display values (chips × mult = total)
  → Wait for player to see final score

FINAL: Clear / next hand / game over check
```

### Card Positioning Changes During Scoring

| Phase | What happens to card positions |
|-------|-------------------------------|
| Pre-score | Cards in hand fan |
| STAGE 1 | Selected cards slide from hand → the table's played band (`PANEL_PLAYED_ROW_Y`, 88 — #2562) |
| STAGE 2 | Scoring cards lift inside that band (`PANEL_PLAYED_ROW_Y - PANEL_PLAYED_LIFT`, 82 — #2562) |
| During scoring | Cards stay in scoring position; score floaters pop above them |
| Post-score | Hand re-draws remaining cards; if no hands left, round ends |

### Speedup

As scoring progresses, `g_current_speedup` accelerates:
```c
g_current_speedup = powf(SPEEDUP_STEP, (float)(g_settings.speed - 1));
```
Each batch of 6 scoring steps multiplies speedup by 0.8×, down to a minimum of 0.25× real time.

---

## 13. Draw Card Animation Flow

When the player discards and draws new cards (`automated_event_draw_cards()` in `src/events_actions.c:271`):

```
STAGE (DRAW_CARD):
  → game_draw_card_into_hand()
       Sets new card's draw.x=400, draw.y=200 (offscreen starting position)
       Sets initial_x = 400, initial_y = 200
       Adds to hand array, removes from current_deck
  → game_sort_hand() — sorts hand by rank
  → event_add(EVENT_ARRANGE_CARDS, HAND) — calculates new hand positions
       Hand initial_x/y = current on-screen position (400,200 for new card)
       Hand final_x/y = evenly distributed hand fan position
  → Wait DRAW_TIMESPAN (7 frames)

REPEAT: If more cards to draw, go to DRAW_CARD again

FINAL:
  → game_util_drawn_to_hand_boss_effects()
```

Each card is drawn one at a time with a 7-frame (117ms) pause between. The lerp smoothly moves each card from its offscreen start position to its assigned spot in the hand fan.

---

## 14. Practical Guidance for Agents

### 14.1 Unity Build Include Order (from `src/main.c`)

All `.c` files are `#include`d from `main.c`. Order matters for forward references:

```
HAL → callbacks → archive → ini → audio → font → graphics → particles
→ hal_* → debug_log → input → draw_core → draw_hints → draw_gameplay
→ draw_deck_info → card_render → draw_ui → ui/*.c → screen/*.c
→ game_util → util_* → entity_event → automated_events → game_input
→ input/*.c → save → asset → generated/*.c → game_data → game_*
→ challenge → tag* → test_runner
```

Key dependency chain: `draw_core.c` defines global textures → `draw_gameplay.c` defines `game_draw_card()` → `card_render.c` calls `game_draw_card()` → screen files call `draw_card()`. Because it's a unity build, `extern` declarations aren't needed for functions defined earlier in the chain.

**Rule:** If you add a new `.c` file, add its `#include` in `main.c` at the correct position. Run `make clean && make` after any `main.c` change.

### 14.2 Archive → Texture Loading Pipeline

```
.love archive (ZIP)
  → archive_load_file_entry("resources/textures/1x/8BitDeck.png")
  → stbi_load_from_memory() → RGBA buffer (struct Image)
  → graphics_load_texture_from_image()
       → get_closest_power_of_2() for width/height
       → malloc() texture buffer (power-of-2 sized)
       → swizzle_fast() — 16×8 block reorder for GE
       → sceGuTexImage() → GPU memory
  → graphics_destroy_image() → free stbi buffer
```

| Load function | Format | Use |
|---|---|---|
| `graphics_load_texture_from_archive()` | 32-bit GU_PSM_8888 | General purpose (now rarely used) |
| `graphics_load_texture_from_archive_16bit()` | 16-bit GU_PSM_4444 | Card art, enhancers, ui_assets, chips, tags, stickers |
| `graphics_load_texture_scaled_from_archive()` | 16-bit, bilinear-scaled to max_dim | Backgrounds, large textures (BlindChips, logos) |
| `graphics_load_texture_from_carray()` | Pre-swizzled 16-bit from C array | Atlas tiles (Jokers, Tarots, boosters, Vouchers) |

**16-bit (GU_PSM_4444) saves ~50% VRAM** vs 32-bit. Balatro's flat pixel art has no visible quality loss.

### 14.3 Texture Memory Tracking

```c
#define MAX_TEXTURES 96          // max texture slots
struct Texture {
    bool in_use;
    int width, height;
    int format;                  // GU_PSM_8888 or GU_PSM_4444
    bool owns_data;              // true: we malloc'd it and must free it
    void *data;                  // swizzled pixels in main RAM (or .rodata, see below)
};
struct Texture g_textures[MAX_TEXTURES];
int g_texture_count;             // load-minus-destroy tally
```

Textures live in **main RAM**, not VRAM: `sceGuTexImage()` is handed the pointer and the
GE reads the pixels over the bus on first bind. (PSP VRAM is 2 MB and the three
512x272x4 framebuffers already take 1.6 MB — there is no room for the texture set, which
is why this is the design rather than a shortcut.)

Two live counters in `src/texture_stats.c` replace the old single
`g_allocated_graphic_bytes`, which mixed heap pixels, `.rodata` carrays that can never be
freed, and transient decode buffers:

- `g_texture_heap_bytes` — live pixels the game allocated (freed on release)
- `g_texture_static_bytes` — carray pixels sitting in ELF `.rodata` (never freed)

`texture_stats_live_slots()` gives the honest occupancy count, which
`g_texture_count` (a load-minus-destroy tally) does not: a fragmented slot table can
report a count that no longer matches what is in use. See GH #1329.

### 14.4 The 8BitDeck Cell Layout

The playing card texture (`8BitDeck.png` in archive, 923×380 pixels) has this structure:

```
┌─────┬─────┬─────┬─────┬─────┬─────┬─────┬─────┬─────┬─────┬─────┬─────┬─────┐
│  2  │  3  │  4  │  5  │  6  │  7  │  8  │  9  │ 10  │  J  │  Q  │  K  │  A  │  ← rank 0-12
├──1px┤1px gap between each cell                                                    │
│ 71px cell width ──┤                                                               │
├─────┼─────┼─────┼─────┼─────┼─────┼─────┼─────┼─────┼─────┼─────┼─────┼─────┤
│ Hearts (suit 0) │                                                               │
├─────────────────────────────────────────────────────────────────────────────────┤
│  1px gap (93px + 2)                                                               │
├─────────────────────────────────────────────────────────────────────────────────┤
│ Clubs (suit 1)                                                                   │
├─────────────────────────────────────────────────────────────────────────────────┤
│ Diamonds (suit 2)                                                                 │
├─────────────────────────────────────────────────────────────────────────────────┤
│ Spades (suit 3)                                                                   │
└─────────────────────────────────────────────────────────────────────────────────┘
```

- **Cell:** 71×93 pixels (TEXTURE_CARD_WIDTH × TEXTURE_CARD_HEIGHT)
- **Gap:** 2px between cells (1px on each side)
- **UV offset:** `u = 1 + rank * 71`, `v = 1 + suit * 93`
- Cell (0,0) offset (1,1) = card back (face-down texture)

The texture is split at x=498 (ranks 0-6 vs 7-12) because 923px > PSP 512px swizzle limit.

### 14.5 Dual Render Backend Conflict — resolved (#2284)

The codebase had two card render paths; the procedural one (`ui_card.c`) had
no callers and was deleted, along with its test suite. One backend remains:

| Backend | Function | Used by |
|---------|----------|---------|
| **Atlas** | `draw_card()` → `game_draw_card()` | `game_draw_ingame_hand()`, `game_draw_booster_hand()`, `draw_deck_info()`, booster dispatch |

**Screen files must not reintroduce a second backend for the same card.** If a
textureless fallback is ever needed, wire it as the actual atlas-failure path
(see §9), not as unwired code.

### 14.6 Adding New Card Art / Textures

To add a new card texture:

1. **Place PNG** in the source art directory matching `resources/textures/1x/{name}.png` inside the `.love` archive
2. **If texture ≤ 512px wide:** load directly via `graphics_load_texture_from_archive_16bit("path.png", 0, 0)` in `game_init_draw()` in `draw_core.c`
3. **If texture > 512px wide:** split into 512×512 tiles using `tools/split_atlases.py`, bake to carray by adding it to `assets/manifest.json` and running `make verify-assets` (`tools/build_textures.py` is the build-path converter — `tools/convert_assets.py` is the legacy hand-baker, and the two now share one quantisation implementation with the runtime, see [`docs/ASSETS.md`](ASSETS.md)), then load via `tile_load()` / `graphics_load_texture_from_carray()`
4. **Add UV coords** to the appropriate `g_*_tex_coords[]` table in `draw_core.c`
5. **Create draw function** in `draw_gameplay.c` if a new item type, or add tile lookup to `game_item_tile()` dispatch
6. **Update the manifest** by adding an entry to `assets/manifest.json` — `build/generated/tex_manifest.{h,c}` is regenerated by every build; never hand-edit or commit it
7. **Verify:** `make clean && make`, test in PPSSPP

### 14.7 Debugging Card Rendering Issues

| Symptom | Likely Cause | Fix |
|---------|-------------|-----|
| Card renders as garbage / scrambled pixels | Swizzle limit exceeded (>512px wide) | Split texture into tiles |
| Card face missing (white square only) | Texture failed to load (archive missing) | Check `archive_load_file_entry()` in logs |
| Wrong card face shown | UV calculation off by one cell | Verify `1 + rank * 71` vs texture cell layout |
| Cards not moving during animation | Event queue full (MAX_EVENTS=10) | Check `event_get_empty_slot()` returns >= 0 |
| Hover pop not working | `ui_spring_update()` not called per frame | Ensure the spring tick in `game_update_ingame_hand()` |
| Card renders at wrong size | `card_get_draw_rect()` scale calculation | Check `draw_spring.value` initialized to 1.0 |
| FPS drop with many cards | Too many texture binds (flush per card) | Batch by texture — cards share `g_8bit_deck_low_texture` |
| Selected border not showing | `card_render.c` not included after `draw_gameplay.c` | Unity build include order in `main.c` |
| Host test compile fails on card code | Missing `#include` in test file or stubs | Add test stubs to `tests/unit/test_stubs.c` |
| LSP shows false PSP errors | SDK headers not on macOS | Ignore; verify with `make` instead |

### 14.8 Gotchas Summary

| Gotcha | Detail |
|--------|--------|
| **Stale .o after header change** | Unity build: edit a header → `make clean && make`. `make` alone won't recompile. |
| **Texture swizzle >512px** | Reading sub-regions from a texture wider than 512px produces garbled data. Split into 512-wide tiles. |
| **n->texture field corruption** | UINode `texture` field (int) sometimes reads back wrong value. Workaround: use global handles directly. |
| **16-bit swizzle caveat** | `swizzle_fast()` was designed for 32-bit. For 16-bit, the block layout differs. Load >512px as 32-bit. |
| **LSP false positives** | PSP SDK headers not available on macOS. `pspkernel.h`, `GU_*`, `sceCtrlData` all error. Trust `make` output. |
| **Hand fan_angle = 0** | The fan curve rotation is disabled (`fan_angle = 0.0f`) because `GU_TRANSFORM_3D` stretch on PSP GPU. |
| **g_freeze_cards** | Set to `true` during scoring to stop oscillation. Must be restored to `false` after scoring ends. |
| **Speedup and animation** | `g_current_speedup` scales event durations. At max speedup (0.25×), animations run 4× faster. |

---

## Summary: Complete Frame Render Path

```
game_update()
  ├─ game_input_update()      — process input → select cards, play hand, etc.
  │   └─ Fires AUTOMATED_EVENT_SCORE / DRAW / DISCARD via automated_event_set()
  ├─ automated_event_run()    — advance coroutine stages (may call event_add())
  ├─ game_update_ingame_hand()— hand fan targets + hover/select springs (#2473)
  ├─ event_run()              — tick active events → lerp card positions
  └─ game_draw()
      └─ game_draw()
          ├─ graphics_begin_draw()
          ├─ Draw animated background
          ├─ Switch by stage:
          │   INGAME → game_draw_ingame()
          │       ├─ ui_build/update/draw tree (HUD chrome)
          │       ├─ game_draw_item_cards() (jokers + consumables)
          │       └─ game_draw_ingame_hand() (hand fan + card selection)
          │           └─ draw_card() per card
          │               ├─ card_get_draw_rect() (position + spring + oscillation)
          │               ├─ game_draw_card() (atlas: enhancement + face + edition)
          │               └─ card_draw_overlays() (selected border + debuff red)
          │   SHOP → game_draw_shop() (tree-based)
          │   BLINDS → game_draw_blind_select()
          │   MENU → game_draw_menu()
          ├─ Layer overlays (deck info, run info, pause)
          ├─ particles_update_and_render()
          └─ graphics_end_draw() → swap buffers
```

## See Also

- [[docs/background_animation|Background Animation]]
- [[docs/design/visual-style-guide|Visual Style Guide]]
- [[docs/architecture/c-api-reference|C API Reference]]
