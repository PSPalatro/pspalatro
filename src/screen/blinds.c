// Blind select screen — tree build, data update, draw
// Unity-built: included from main.c, all types from global.h

// g_boss_desc extern is in game_util_api.h (included via global.h)

#include "global.h"
#include "debug_log.h" // #2817: blinds_step probe
#include "ui/sidebar.h"
#include "ui/panel.h"       // #2550: 60/61 are always-regions of the panel
#include "ui/panel_rects.h" // #2553: the blind row is 47/55/56/57
#include "ui/ui_ids.h"
#include <math.h>
#include <stdio.h>

// Root nickname: ui_screen.c owns the node; this file only reads/updates it.
#include "ui/ui_screen.h"

// Static buffers for blind data labels (reused each frame)
static char g_rew_buf[3][32];
static char g_chip_buf[3][48];

// #841: flip+scale reveal — blind cards stagger in on screen entry. The tick
// resets in ui_build_blind_select (the tree is rebuilt on every re-entry).
#define BLIND_REVEAL_STAGGER 8 // REF: #2281 blind reveal stagger (blinds screen)
#define BLIND_REVEAL_FRAMES 24 // REF: #2281 blind reveal frames (blinds screen)
static int g_blind_reveal_tick = 0;

static float blind_reveal_progress(int card_idx) {
    int t = g_blind_reveal_tick - card_idx * BLIND_REVEAL_STAGGER;
    if (t <= 0)
        return 0.0f;
    float p = (float)t / BLIND_REVEAL_FRAMES;
    return p >= 1.0f ? 1.0f : ease_out_cubic(p);
}

// ─── Helpers (from ui_blind_select.c) ───────────────────────────────────

static void fmt_with_commas(char *buf, int buf_size, int val) {
    char tmp[32];
    snprintf(tmp, sizeof(tmp), "%d", val);
    int len = strlen(tmp);
    int com = (len - 1) / 3;
    int pos = 0;
    for (int i = 0; i < len; i++) {
        if (com > 0 && (len - i) % 3 == 0 && i > 0) {
            if (pos < buf_size - 1)
                buf[pos++] = ',';
            com--;
        }
        if (pos < buf_size - 1)
            buf[pos++] = tmp[i];
    }
    buf[pos] = '\0';
}

static int blind_chip_target(int blind_idx) {
    double base = game_get_ante_base_score();
    double mult;
    if (blind_idx == GAME_BLIND_BOSS && g_game_state.boss.current_boss >= 0)
        mult = game_util_get_boss_mult(g_game_state.boss.current_boss);
    else
        mult = 1.0 + (double)blind_idx * 0.5;
    return (int)(base * mult);
}

static int blind_reward(int blind_idx) {
    switch (blind_idx) {
    case GAME_BLIND_SMALL:
        return 3;
    case GAME_BLIND_LARGE:
        return 4;
    case GAME_BLIND_BOSS:
        return game_util_get_boss_reward(g_game_state.boss.current_boss);
    default:
        return 0;
    }
}

// ─── Tree node creation helpers ──────────────────────────────────────────

// #2750: the reference's colour arithmetic (misc_functions.lua:700, :878).
// Colours here are 0xRRGGBB — the reference's own form — and converted at the
// draw call with graphics_make_color().
static uint32_t blind_mix(uint32_t c1, uint32_t c2, float p1) {
    int r = (int)(((c1 >> 16) & 0xFF) * p1 + ((c2 >> 16) & 0xFF) * (1.0f - p1));
    int g = (int)(((c1 >> 8) & 0xFF) * p1 + ((c2 >> 8) & 0xFF) * (1.0f - p1));
    int b = (int)((c1 & 0xFF) * p1 + (c2 & 0xFF) * (1.0f - p1));
    return ((uint32_t)r << 16) | ((uint32_t)g << 8) | (uint32_t)b;
}

// get_blind_main_colour() (misc_functions.lua:387): Small is BLUE mixed 60%
// with BLACK, Big the same from ORANGE, a boss is its own `boss_colour`. The
// values land on #1679B4 / #AE7C1B / #B95C96 (The Goad), which is why the
// port's teal and forest greens were wrong — they were not mixes at all.
#define BLIND_COLOUR_BLUE 0x009DFFu   // REF: #2750 G.C.BLUE
#define BLIND_COLOUR_ORANGE 0xFDA200u // REF: #2750 G.C.ORANGE
#define BLIND_COLOUR_BLACK 0x374244u  // REF: #2750 G.C.BLACK
// #2817: the BlindChips atlas row for each boss, from the reference's
// `G.P_BLINDS[k].pos.y` (game.lua:269-299). The port's BOSS_TYPE_* order is its
// own, so this cannot be "row = type + 2": The Wall is row 9, The Flint row 24,
// The Ox row 2. The five showdown bosses have no reference entry; they take
// Crimson Heart's cell, the same fallback their colours use.
static const uint8_t boss_atlas_row[BOSS_TYPE_COUNT] = {
    9,                  // The Wall
    24,                 // The Flint
    20,                 // The Needle
    14,                 // The Water
    8,                  // The Manacle
    12,                 // The Psychic
    29,                 // Violet Vessel
    4,                  // The Club
    13,                 // The Goad
    21,                 // The Head
    6,                  // The Window
    19,                 // The Plant
    16,                 // The Pillar
    7,                  // The Hook
    22,                 // The Tooth
    11,                 // The Arm
    2,                  // The Ox
    15,                 // The Serpent
    17,                 // The Eye
    18,                 // The Mouth
    26,                 // Cerulean Bell
    25,                 // Crimson Heart
    27,                 // Amber Acorn
    28,                 // Verdant Leaf
    3,                  // The House
    23,                 // The Mark
    10,                 // The Wheel
    5,                  // The Fish
    25, 25, 25, 25, 25, // showdown: Ultra Wall, Black Hole, The Eclipse, The Abyss, The Gauntlet
};

uint32_t blind_main_colour(int blind_idx) { // #2817: asserted by test_blinds_draw
    if (blind_idx == GAME_BLIND_SMALL)
        return blind_mix(BLIND_COLOUR_BLUE, BLIND_COLOUR_BLACK, 0.6f);
    if (blind_idx == GAME_BLIND_LARGE)
        return blind_mix(BLIND_COLOUR_ORANGE, BLIND_COLOUR_BLACK, 0.6f);
    return game_util_get_boss_colour(g_game_state.boss.current_boss);
}

// A 0xRRGGBB colour in the draw layer's packed form (AABBGGRR). blind_main_colour()
// speaks 0xRRGGBB, like the reference's Lua; every COLOR_* constant is already
// packed, because RGBA_TO_PSP packs it. The two conventions are one call apart, so
// this conversion exists instead of hoping a caller remembered which it held.
static uint32_t blind_rgb(uint32_t rgb) {
    return graphics_make_color((int)((rgb >> 16) & 0xFF), (int)((rgb >> 8) & 0xFF), (int)(rgb & 0xFF), 255);
}

// A PACKED colour, dimmed by `shade` and faded by `alpha`. The dim is a scale
// toward black rather than an alpha blend, so a child surface keeps its contrast
// against the panel it sits on: "not this one" must not turn the card block and
// the panel into the same grey.
//
// #2817: this takes PACKED colours, which is what every surface here passes. It
// used to take 0xRRGGBB, which was right while the card's fills were derived from
// the blind colour (also 0xRRGGBB) — and wrong the moment the fills became COLOR_*
// constants. Reading the high byte as red then made the greys come out correct
// (a packed grey is its own swap) and the blind's border come out swapped, so the
// blue blind drew an orange outline. The host test missed it because it compared
// the packed value to the unpacked constant; the PPSSPP capture did not.
static uint32_t blind_tint(uint32_t c, float shade, float alpha) {
    int r = (int)((c & 0xFF) * shade);
    int g = (int)(((c >> 8) & 0xFF) * shade);
    int b = (int)(((c >> 16) & 0xFF) * shade);
    return graphics_color_with_alpha(graphics_make_color(r, g, b, 255), alpha);
}

// Create a label node with common blind-card styling
static struct UINode *card_label(const char *text, uint32_t color, float size) {
    (void)size; // ponytail: all FONT_ROLE_TINY uses 1.0f for uniform 6px height
    struct UINode *n = ui_create(UI_LABEL);
    if (!n)
        return NULL; // #1252: pool exhaustion
    ui_text_set(n, text);
    n->text_color = color;
    n->text_size = 1.0f;
    n->halign = UI_ALIGN_CENTER;
    n->min_h = 10;
    n->expand_w = true;
    n->no_fill = true;
    return n;
}

// Create a button node with standard sizing
static struct UINode *card_button(const char *text, uint32_t color, int h) {
    struct UINode *n = ui_create(UI_BUTTON);
    if (!n)
        return NULL; // #1252: pool exhaustion
    ui_text_set(n, text);
    n->text_color = COLOR_WHITE;
    n->text_size = 1.0f;
    n->min_w = 90;
    n->min_h = h;
    n->halign = UI_ALIGN_CENTER;
    n->color = color;
    n->focusable = true;
    n->font_id = g_font_slots[FONT_ROLE_BODY];
    return n;
}

// #1332: declare where a card child sits inside its ZSTACK card. The engine
// places the node from these fields (see the UI_ZSTACK branch in ui_layout), and
// the draw's reveal/zoom transform re-derives the position from the same fields
// every frame, so a slot is declared once and never patched.
static void card_slot(struct UINode *n, float x, float y, float w, float h) {
    if (!n)
        return;
    n->off_x = x;
    n->off_y = y;
    n->min_w = w;
    n->min_h = h;
    n->expand_w = false;
    n->expand_h = false;
    n->halign = UI_ALIGN_START;
    n->valign = UI_ALIGN_START;
}

// ─── #2750: the reference's card, as slots in a 97.33x190 panel ───────────
// create_UIBox_blind_choice() (functions/UI_definitions.lua) works in UI units
// against a 105x225 card; these are its rows laid out in the panel's tile:
//
//   state button   Select / Upcoming / Defeated, G.C.ORANGE
//   name banner    darken(blind, .3), outlined in the blind's colour
//   chip art       the blind's BlindChips animation frame
//   effect text    the boss's debuff lines (empty for Small and Big)
//   score box      G.C.BLACK: "Score at least", the chip glyph, the target in
//                  G.C.RED, then "Reward: $N+" in G.C.MONEY
//   actions strip  the awarded tag + Skip Blind, or the boss's Up the Ante lines
//
// The panel itself runs past the screen's bottom edge: radius at the top only,
// no bottom rule, +12 px of height it never gets to show.
#define BLIND_PANEL_EXTEND 12.0f // REF: #2750 panel runs past the screen edge
#define BLIND_BLOCK_H 142.0f     // REF: #2750 card block height
#define BLIND_STATE_X 9.0f       // REF: #2750 state button inset
#define BLIND_STATE_Y 9.0f       // REF: #2750 state button row
#define BLIND_STATE_H 14.0f      // REF: #2750 state button height
#define BLIND_BANNER_Y 31.0f     // #2817: even 8 px rhythm (was 26)
#define BLIND_BANNER_H 15.0f     // REF: #2750 name banner height
#define BLIND_CHIP_Y 54.0f       // #2817: even 8 px rhythm (was 45)
#define BLIND_CHIP_SIZE 34.0f    // #2817: trimmed 36 -> 34 to buy the score box its height
#define BLIND_DESC0_Y 84.0f      // REF: #2750 effect line 1
#define BLIND_DESC1_Y 93.0f      // REF: #2750 effect line 2
#define BLIND_SCORE_X 8.0f       // REF: #2750 score box inset
#define BLIND_SCORE_Y 96.0f      // #2817: even 8 px rhythm (was 103)
#define BLIND_SCORE_H                                                                                                  \
    46.0f                          // #2817: 39 px squashed three rows; the number's row
                                   // ended at 128 and the reward began at 129
#define BLIND_SCORE_LABEL_Y 105.0f // REF: #2750 "Score at least"
#define BLIND_SCORE_NUM_Y 114.0f   // REF: #2750 the target number
#define BLIND_REWARD_Y 130.0f      // #2817: the box's third band (score + 34)
#define BLIND_STRIP_Y 150.0f       // REF: #2750 actions strip row
#define BLIND_STRIP_H 34.0f        // REF: #2750 actions strip height
#define BLIND_TAG_X 9.0f           // REF: #2750 awarded tag icon
#define BLIND_TAG_Y 160.0f         // REF: #2750 awarded tag icon row
#define BLIND_TAG_SIZE 14.0f       // REF: #2750 awarded tag icon size
#define BLIND_SKIP_X 26.0f         // REF: #2750 Skip Blind button
#define BLIND_SKIP_Y 159.0f        // REF: #2750 Skip Blind button row
#define BLIND_SKIP_H 16.0f         // REF: #2750 Skip Blind button height
#define BLIND_GLYPH_SIZE 12.0f     // REF: #2750 stake sprite in the score box
#define BLIND_BOSS_LINE_H 10.0f    // REF: #2750 boss "Up the Ante" line
#define BLIND_BOSS_LINE_Y 154.0f   // REF: #2750 boss "Up the Ante" first line

// #2750 review: type that does not fit is unreadable type. Each row takes the
// LARGEST scale its own string allows in its slot (6 px per glyph at 1.0), with
// a floor so a long boss line does not shrink into a smudge.
static float blind_fit_scale(const char *s, float max_w, float max_scale) {
    int n = s ? (int)strlen(s) : 0;
    if (n <= 0)
        return max_scale;
    float fit = max_w / ((float)n * 6.0f);
    if (fit >= max_scale)
        return max_scale;
    return fit < 0.6f ? 0.6f : fit;
}

// #2751: the blind's state for the screen. `g_game_state.blind_states` owns it;
// if the row is stale (no SELECT on the blind being chosen — a warp that landed
// mid-way, or a run built before the record existed), derive the only sequence
// that can be meant rather than painting three SELECTs.
static uint8_t blind_state_at(int i) {
    const int cur = g_game_state.run.blind;
    const bool row_ok = (cur >= 0 && cur < GAME_BLIND_COUNT) && g_game_state.blind_states[cur] == BLIND_STATE_SELECT;
    const uint8_t recorded = (i >= 0 && i < GAME_BLIND_COUNT) ? g_game_state.blind_states[i] : BLIND_STATE_UPCOMING;
    if (row_ok && recorded <= BLIND_STATE_SKIPPED)
        return recorded;
    return (i == cur) ? BLIND_STATE_SELECT : (i < cur ? BLIND_STATE_DEFEATED : BLIND_STATE_UPCOMING);
}

// Build a single blind card ZSTACK with all sub-elements
// blind_idx: 0=small, 1=big, 2=boss
static void build_blind_card(struct UINode *parent, int blind_idx, float card_w, float card_h) {
    const bool boss = (blind_idx == GAME_BLIND_BOSS);

    // #2750: a ZSTACK of declared slots, always. The baked 100x220 panels that
    // forced the ZSTACK/VBOX fork are gone, and with them the squashed art.
    struct UINode *card = ui_zstack(card_w, card_h);
    if (!card)
        return; // #2719: pool exhausted
    card->no_fill = true;
    card->corner_r = UI_RADIUS_SQUARE;
    card->halign = UI_ALIGN_CENTER;
    card->valign = UI_ALIGN_START;
    ui_set_id(card, UI_ID_BLIND_CARD(blind_idx));

    // 1. the state button — the reference's top row, and the card's only
    //    control. Its fill is G.C.ORANGE and its LABEL is the blind's state.
    struct UINode *state = card_button("SELECT", COLOR_GAME_ORANGE, (int)BLIND_STATE_H);
    if (!state)
        return; // #2719: pool exhausted
    state->text_size = 1.0f;
    state->text_color = COLOR_WHITE;
    ui_set_id(state, UI_ID_BLIND_SELECT(blind_idx));
    card_slot(state, BLIND_STATE_X, BLIND_STATE_Y, card_w - 2.0f * BLIND_STATE_X, BLIND_STATE_H);
    ui_add_child(card, state);

    // 2. name banner — the fill and its 1px outline are drawn in
    //    game_draw_blind_select (a node fill cannot carry an outline); this is
    //    the text that sits on it.
    struct UINode *name = card_label("", COLOR_WHITE, 0.9f);
    if (name) { // #1252: pool exhaustion
        name->min_h = (int)BLIND_BANNER_H;
        name->text_size = 1.0f; // the update fits a long boss name to the banner
        name->shadow_offset = 1;
        name->shadow_color = 0x80000000;
        ui_set_id(name, UI_ID_BLIND_NAME(blind_idx));
        card_slot(name, BLIND_STATE_X, BLIND_BANNER_Y, card_w - 2.0f * BLIND_STATE_X, BLIND_BANNER_H);
        ui_add_child(card, name);
    }

    // 3. chip animation (BlindChips.png, one frame per blind/boss)
    int bf = g_blind_chip_frame_size > 0 ? g_blind_chip_frame_size : 17;
    struct UINode *chip = ui_image(g_tex_handles[TEX_BLIND_CHIPS], g_blind_chips_tex_coords[blind_idx].x,
                                   g_blind_chips_tex_coords[blind_idx].y, bf, bf, BLIND_CHIP_SIZE, BLIND_CHIP_SIZE);
    if (chip) { // #1252: pool exhaustion
        chip->no_fill = true;
        chip->nearest = true; // pixel art at 2x: do not resample it into a blur
        ui_set_id(chip, UI_ID_BLIND_CHIP(blind_idx));
        card_slot(chip, (card_w - BLIND_CHIP_SIZE) * 0.5f, BLIND_CHIP_Y, BLIND_CHIP_SIZE, BLIND_CHIP_SIZE);
        ui_add_child(card, chip);
    }

    // 4. the effect text (the boss's debuff, two lines at most)
    struct UINode *desc0 = card_label("", COLOR_WHITE, 0.9f);
    if (desc0) { // #1252: pool exhaustion
        desc0->text_size = 0.9f;
        ui_set_id(desc0, UI_ID_BLIND_DESC0(blind_idx));
        card_slot(desc0, 6, BLIND_DESC0_Y, card_w - 12, BLIND_BOSS_LINE_H);
        ui_add_child(card, desc0);
    }
    struct UINode *desc1 = card_label("", COLOR_WHITE, 0.9f);
    if (desc1) { // #1252: pool exhaustion
        desc1->text_size = 0.9f;
        ui_set_id(desc1, UI_ID_BLIND_DESC1(blind_idx));
        card_slot(desc1, 6, BLIND_DESC1_Y, card_w - 12, BLIND_BOSS_LINE_H);
        ui_add_child(card, desc1);
    }

    // 5. the score box's three rows (its G.C.BLACK fill is drawn under them)
    struct UINode *score_label = card_label("Score at least", COLOR_TITLE_TEXT, 0.9f);
    if (score_label) { // #1252: pool exhaustion
        score_label->text_size = 0.9f;
        ui_set_id(score_label, UI_ID_BLIND_SCORE_LABEL(blind_idx));
        card_slot(score_label, BLIND_SCORE_X, BLIND_SCORE_LABEL_Y, card_w - 2.0f * BLIND_SCORE_X, 9);
        ui_add_child(card, score_label);
    }

    // The score box's glyph is the STAKE sprite, not the blind's chip — the
    // reference puts `get_stake_sprite(G.GAME.stake, 0.5)` beside the target.
    // Run setup already draws exactly this art from chips.png, so the same
    // index/colour tables are reused rather than a second stake mapping being
    // invented here (the colour table is `g_stake_colors`, the same one the
    // run-setup carousel tints its chips with). Where it sits depends on the number's width, which the
    // update pass knows (it formats the string), so the slot is declared here
    // and its off_x is set per frame.
    const int stake = CLAMP(g_game_state.setup.selected_stake, 0, STAKE_COUNT - 1);
    const int stake_tex = g_stake_chip_tex_index[stake];
    struct UINode *glyph = ui_image(g_tex_handles[TEX_CHIPS], (float)g_chips_tex_coords[stake_tex].x,
                                    (float)g_chips_tex_coords[stake_tex].y, CHIP_TEX_SIZE, CHIP_TEX_SIZE,
                                    BLIND_GLYPH_SIZE, BLIND_GLYPH_SIZE);
    if (glyph) { // #1252: pool exhaustion
        glyph->no_fill = true;
        glyph->nearest = true;
        glyph->color = g_stake_colors[stake];
        ui_set_id(glyph, UI_ID_BLIND_SCORE_GLYPH(blind_idx));
        card_slot(glyph, BLIND_SCORE_X + 2, BLIND_SCORE_NUM_Y + 2, BLIND_GLYPH_SIZE, BLIND_GLYPH_SIZE);
        ui_add_child(card, glyph);
    }

    struct UINode *chips = card_label("", COLOR_GAME_MULT, 1.5f);
    if (chips) { // #1252: pool exhaustion
        chips->text_size = 1.5f;
        chips->min_h = 14;
        ui_set_id(chips, UI_ID_BLIND_CHIPS(blind_idx));
        card_slot(chips, BLIND_SCORE_X, BLIND_SCORE_NUM_Y, card_w - 2.0f * BLIND_SCORE_X, 14);
        ui_add_child(card, chips);
    }

    struct UINode *reward = card_label("", COLOR_GAME_MONEY, 0.9f);
    if (reward) { // #1252: pool exhaustion
        reward->text_size = 0.9f;
        reward->min_h = 9;
        ui_set_id(reward, UI_ID_BLIND_REWARD(blind_idx));
        card_slot(reward, BLIND_SCORE_X, BLIND_REWARD_Y, card_w - 2.0f * BLIND_SCORE_X, 9);
        ui_add_child(card, reward);
    }

    // 6. the actions strip — the tag the skip awards and Skip Blind, or the
    //    boss's Up the Ante lines (the reference's `blind_extras`).
    if (!boss) {
        struct UINode *tag_icon = ui_image(g_tex_handles[TEX_TAGS], 0, 0, 34, 34, BLIND_TAG_SIZE, BLIND_TAG_SIZE);
        if (tag_icon) { // #1252: pool exhaustion
            tag_icon->no_fill = true;
            tag_icon->nearest = true;
            tag_icon->visible = false; // shown per frame once the tag is known
            ui_set_id(tag_icon, UI_ID_BLIND_TAG_ICON(blind_idx));
            card_slot(tag_icon, BLIND_TAG_X, BLIND_TAG_Y, BLIND_TAG_SIZE, BLIND_TAG_SIZE);
            ui_add_child(card, tag_icon);
        }

        // #2817: an action takes an action colour. This used the inactive pair
        // (#666/#888), so the one thing on the card you can press was drawn as the
        // least pressable thing on it.
        struct UINode *skip = card_button("Skip Blind", COLOR_BUTTON_RED, (int)BLIND_SKIP_H);
        if (!skip)
            return; // #2719: pool exhausted
        skip->text_color = COLOR_WHITE;
        skip->text_size = 1.0f;
        ui_set_id(skip, UI_ID_BLIND_SKIP(blind_idx));
        card_slot(skip, BLIND_SKIP_X, BLIND_SKIP_Y, card_w - BLIND_SKIP_X - 9.0f, BLIND_SKIP_H);
        ui_add_child(card, skip);
    } else {
        // The reference's boss extras: "Up the Ante", then the two lines that
        // explain it (G.C.FILTER, then G.C.WHITE).
        for (int t = 0; t < 3; t++) {
            struct UINode *tag_info = card_label("", t == 0 ? COLOR_GAME_FILTER : COLOR_WHITE, 0.85f);
            if (!tag_info) // #1252: pool exhaustion
                continue;
            tag_info->text_size = 0.85f;
            // #2817: centred like every other label on the card
            tag_info->halign = UI_ALIGN_CENTER;
            tag_info->text_halign = UI_ALIGN_CENTER;
            tag_info->min_h = (int)BLIND_BOSS_LINE_H;
            ui_set_id(tag_info, UI_ID_BLIND_TAG_INFO(t));
            card_slot(tag_info, BLIND_STATE_X, BLIND_BOSS_LINE_Y + t * BLIND_BOSS_LINE_H, card_w - 18,
                      BLIND_BOSS_LINE_H);
            ui_add_child(card, tag_info);
        }
    }

    ui_add_child(parent, card);
}

// ─── Tree building ──────────────────────────────────────────────────────

void ui_build_blind_select(void) {
    struct UINode *root = ui_screen_root(UI_SCREEN_BLINDS);
    if (root) {
        ui_destroy(root);
        ui_screen_set_root(UI_SCREEN_BLINDS, NULL);
    }
    ui_build_focus_list(NULL);
    g_blind_reveal_tick = 0; // #841: restart the flip+scale reveal
    // #2553: the next blind is pre-selected on entry — not index 0, which is a
    // passed panel once the run has moved on.
    g_game_state.ui_anim.highlighted_item = g_game_state.run.blind;

    root = ui_hbox(0, 0, 0);
    if (!root)
        return; // #2719: pool exhausted
    ui_screen_set_root(UI_SCREEN_BLINDS, root);
    root->expand_w = true;
    root->expand_h = true;

    // Left sidebar (PLAIN variant, blind badge on). It owns its frame — the
    // documented x=4 origin is inside ui_build_sidebar(), not a host spacer
    // (#2466), and its declared footprint is what leaves the content at x=122.
    {
        ui_build_sidebar(root, SIDEBAR_PHASE_BLIND);
    }

    // #2550: the owned row and the deck column are visible in every phase
    // (panel.md §1), blind select included. The panel owns their rects; the art
    // inside them is direct-drawn.
    ui_panel_build(root, SIDEBAR_PHASE_BLIND);

    // Right content area
    struct UINode *content = ui_vbox(0, 0, 0);
    content->expand_w = true;
    content->expand_h = true;
    content->layer = 2;

    // #84-9: orphaned "SELECT BLIND — Ante X" header removed — ante is
    // shown on the sidebar blind badge; "SELECT" lives on the card pill.

    // #2553: the three panels are region 47's zones (55/56/57), built by the
    // panel with the registry's 1:1:1 rects. The cards are parented INTO them —
    // the re-parenting rule — so the row cannot drift outside the panel and a
    // passed panel keeps its rect instead of collapsing (no reflow between
    // rounds). The content column now holds only the reroll overlay below.
    for (int i = 0; i < 3; i++) {
        struct UINode *zone = ui_find_by_id(root, UI_ID_PANEL_BLIND(i));
        if (zone)
            build_blind_card(zone, i, PANEL_BLIND_W, PANEL_BLIND_H);
    }

    // ── Boss reroll button (Director's Cut voucher) ──
    // #2750: the pill lives in the boss card's actions strip and is DECLARED
    // (ui_set_id), so the per-frame lookups can find it and show it. It used to
    // carry its ids in `userdata` only, so the update pass looked up nothing and
    // the pill never appeared.
    struct UINode *reroll_area = ui_hbox(PANEL_BLIND_W - 8, 18, 4);
    reroll_area->halign = UI_ALIGN_CENTER;
    reroll_area->margin[3] = 0;
    ui_set_id(reroll_area, UI_ID_REROLL_AREA);
    reroll_area->visible = false;
    ui_add_child(content, reroll_area);

    struct UINode *reroll_btn = ui_button("", COLOR_DARK_GREY_2, COLOR_WHITE, 0.6f, 3010);
    reroll_btn->min_w = (int)PANEL_BLIND_W - 8;
    reroll_btn->min_h = 18;
    ui_set_id(reroll_btn, UI_ID_REROLL_BUTTON);
    reroll_btn->visible = true;
    // #2302: not focusable at build — the area starts hidden (layout skips it,
    // so this button would carry 0,0,0,0 geometry into the focus list as an
    // unreachable stop). ui_update_blind_select() owns focusable per frame and
    // enables it exactly when the area is shown, so nothing in the zone-driven
    // production path can observe the difference.
    reroll_btn->focusable = false;
    reroll_btn->text_size = 0.6f; // the pill is the boss panel's width now (#2553)
    reroll_btn->font_id = g_font_slots[FONT_ROLE_BODY];
    ui_add_child(reroll_area, reroll_btn);

    // #1818: the bottom rail's SELECT/SKIP pair is gone. It duplicated the
    // per-card controls the reference has — the card's own pill (1070+i) and its
    // "Skip Blind" link (1080+i) — so the screen drew two SELECTs and two SKIPs
    // for two actions. Measured on tests/integration/golden/blinds_frame_120.png:
    // the card pill and skip link on the Big Blind panel, plus rail buttons at
    // y=226-249 carrying COLOR_PLAY_GREEN and COLOR_SKIP_BUTTON.
    //
    // Removing the nodes is enough for input: game_input_update_blind()
    // (src/input/input_game.c:380-459) is driven entirely by
    // INPUT_FOCUSED_ZONE_BLIND / _BLIND_SKIP / _BLIND_REROLL and never calls
    // ui_navigate() or ui_get_focused(), so the rail's presence in the focus
    // list (src/ui/ui.c:998 admits any focusable node) was never load-bearing.
    //
    // #1819: with the rail gone, the column has 47px of slack for a 224px card
    // row. A single trailing expand_h spacer swallowed all of it, leaving the
    // panels at y0-224 with 47px of empty background beneath — measured on the
    // golden by locating the card's border lines at x247-328, which is the
    // "panels are raised" report.
    //
    // The row belongs at the BOTTOM of the content column, flush with the screen
    // edge, not centred. All the slack therefore goes ABOVE the row: the leading
    // spacer stays expand_h and the trailing one is dropped, so layout_vbox
    // (src/ui/ui.c:259) has a single expanding child to give the 272 - 224 = 48
    // to. The 24px reroll_area is visible=false, so layout skips it entirely.
    //
    // The #1761 constraint that forced the card_area to a fixed 225px height
    // and top alignment — "CENTER put the cards at y~24 and shoved the bottom
    // rail off-canvas" — no longer applies: there is no rail to shove.

    ui_add_child(root, content);

    ui_layout(root, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT);
    ui_panel_place(root); // absolute screen regions, after the flow layout (#2550)

    // #2750: pin the reroll pill inside the boss card's actions strip
    // (146..180 in the card). The row is absolutely placed after the flow
    // layout, so the pill's home is resolved here.
    //
    // The area is built hidden, and ui_layout() returns early on an invisible
    // node — which is how the pill's BUTTON ended up with a 0x0 rect and never
    // drew, even once the update made the area visible. Laying the area out
    // with geometry in hand is what gives the button a rect.
    {
        struct UINode *boss = ui_find_by_id(root, UI_ID_PANEL_BLIND(GAME_BLIND_BOSS));
        struct UINode *area = ui_find_by_id(root, UI_ID_REROLL_AREA);
        if (boss && area) {
            area->visible = true;
            ui_layout(area, boss->x + 4.0f, boss->y + BLIND_STRIP_Y + 8.0f, boss->w - 8.0f, 18.0f);
            area->visible = false;
        }
    }

    ui_sort_layer_walk(root);
    ui_build_focus_list(root);
    ui_screen_publish_ids(UI_SCREEN_BLINDS); // ADR-0004: router-owned lookup table
}

// ─── Data update (called every frame) ────────────────────────────────────

void ui_update_blind_select(void) {
    struct UINode *root = ui_screen_root(UI_SCREEN_BLINDS);
    if (!root)
        return;
    if (g_focused_node) {
        g_focused_node->focused = false;
        g_focused_node = NULL;
    }
    ui_update_sidebar_data(root);

    const int current = g_game_state.run.blind;

    // #2750 review: a per-string scale made the same row a different size on each
    // card, which reads as uneven type rather than fitted type. The name row
    // takes ONE scale across the three cards, and a boss's two effect lines take
    // one scale together.
    float name_scale = 1.0f;
    for (int i = 0; i < 3; i++) {
        const char *nm = (i == GAME_BLIND_BOSS) ? (g_game_state.boss.current_boss >= 0
                                                       ? game_util_get_boss_name(g_game_state.boss.current_boss)
                                                       : "Unknown")
                                                : game_util_get_blind_name(i);
        float sc = blind_fit_scale(nm, PANEL_BLIND_W - 2.0f * BLIND_STATE_X, 1.0f);
        if (sc < name_scale)
            name_scale = sc;
    }

    for (int i = 0; i < 3; i++) {
        // #2751: the word comes from the row's recorded state, not from
        // `i < run.blind` — the run now remembers whether a passed blind was
        // beaten or skipped. A save from before v15 is re-derived at load, so
        // this never has to guess.
        const uint8_t bstate = blind_state_at(i);
        const bool is_settled = (bstate == BLIND_STATE_DEFEATED || bstate == BLIND_STATE_SKIPPED);
        const bool zone_focused = (g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_BLIND &&
                                   g_game_state.ui_anim.highlighted_item == i);
        const uint32_t text = is_settled ? COLOR_TEXT_DIM : COLOR_WHITE;

        struct UINode *card = ui_screen_find_by_id(UI_SCREEN_BLINDS, UI_ID_BLIND_CARD(i));
        if (!card)
            continue;
        card->visible = true;

        // The state button: the reference's `select_blind_button`. G.C.ORANGE
        // with the state as its LABEL; a settled blind takes the disabled
        // colours (UI.BACKGROUND_INACTIVE / TEXT_INACTIVE), never a green/red
        // action colour — the card's state is not the action it offers.
        struct UINode *state = ui_screen_find_by_id(UI_SCREEN_BLINDS, UI_ID_BLIND_SELECT(i));
        if (state) {
            switch (bstate) {
            case BLIND_STATE_SELECT:
                ui_text_set(state, "SELECT");
                break;
            case BLIND_STATE_SKIPPED:
                ui_text_set(state, "SKIPPED");
                break;
            case BLIND_STATE_DEFEATED:
                ui_text_set(state, "DEFEATED");
                break;
            default:
                ui_text_set(state, "UPCOMING");
                break;
            }
            state->text_size = 0.95f; // SELECT / UPCOMING / DEFEATED, one size
            state->color = is_settled ? COLOR_BLIND_SKIP_BG : COLOR_GAME_ORANGE;
            state->text_color = is_settled ? COLOR_BLIND_SKIP_TEXT : COLOR_WHITE;
            // The ring follows the cursor, not the current blind: LEFT/RIGHT can
            // rest on a later card (CROSS then refuses and re-aligns), and a
            // cursor with no visual is worse than a ring on a card that will not
            // start. The LABEL stays the card's state, so "UPCOMING" still says
            // this is not the one you can start.
            state->focused = zone_focused;
        }

        // Name — the banner under it is the blind's own colour (drawn in
        // game_draw_blind_select, which owns the outline a node fill cannot do).
        struct UINode *name = ui_screen_find_by_id(UI_SCREEN_BLINDS, UI_ID_BLIND_NAME(i));
        if (name) {
            name->text_color = text;
            if (i == GAME_BLIND_BOSS) {
                if (g_game_state.boss.current_boss >= 0)
                    ui_text_set(name, game_util_get_boss_name(g_game_state.boss.current_boss));
                else
                    ui_text_set(name, "Unknown");
            } else {
                ui_text_set(name, game_util_get_blind_name(i));
            }
            name->text_size = name_scale;
        }

        // Chip art — the BlindChips frame for this blind, and for a boss its OWN
        // frame. The reference stores the cell per blind (`G.P_BLINDS[k].pos`,
        // game.lua:269-299) and never substitutes a generic skull: The Ox is row 2,
        // The Hook row 7, The Mouth row 18. This used to index rows in the port's
        // enum order, which showed a different boss's icon on every card.
        struct UINode *chip = ui_screen_find_by_id(UI_SCREEN_BLINDS, UI_ID_BLIND_CHIP(i));
        if (chip) {
            chip->visible = true;
            if (i == GAME_BLIND_BOSS && g_game_state.boss.current_boss >= 0 &&
                g_game_state.boss.current_boss < BOSS_TYPE_COUNT) {
                const int row = boss_atlas_row[g_game_state.boss.current_boss];
                chip->uv[1] = roundf((float)row * g_blind_chip_row_step);
            }
        }

        // Effect text — the boss's two debuff lines, empty for Small and Big
        // (the reference's `loc_debuff_lines` are '' for them, `HUD_blind_debuff`
        // collapses the rows).
        struct UINode *desc0 = ui_screen_find_by_id(UI_SCREEN_BLINDS, UI_ID_BLIND_DESC0(i));
        struct UINode *desc1 = ui_screen_find_by_id(UI_SCREEN_BLINDS, UI_ID_BLIND_DESC1(i));
        if (desc0 && desc1) {
            desc0->text_color = text;
            desc1->text_color = text;
            if (i == GAME_BLIND_BOSS && g_game_state.boss.current_boss >= 0) {
                int bt = g_game_state.boss.current_boss;
                ui_text_set(desc0, g_boss_desc[bt][0] ? g_boss_desc[bt][0] : "");
                ui_text_set(desc1, g_boss_desc[bt][1] ? g_boss_desc[bt][1] : "");
            } else {
                ui_text_set(desc0, "");
                ui_text_set(desc1, "");
            }
            {
                float d0 = blind_fit_scale(desc0->text, PANEL_BLIND_W - 12.0f, 0.9f);
                float d1 = blind_fit_scale(desc1->text, PANEL_BLIND_W - 12.0f, 0.9f);
                float ds = d0 < d1 ? d0 : d1; // the pair reads as one block
                desc0->text_size = ds;
                desc1->text_size = ds;
            }
        }

        // Score box: "Score at least", then the chip glyph + the target in
        // G.C.RED, then the reward in G.C.MONEY. The box's fill is drawn under
        // these three rows.
        struct UINode *score_label = ui_screen_find_by_id(UI_SCREEN_BLINDS, UI_ID_BLIND_SCORE_LABEL(i));
        if (score_label) {
            score_label->text_color = is_settled ? COLOR_TEXT_DIM : COLOR_TITLE_TEXT;
            score_label->text_size = 0.8f;
        }

        struct UINode *chips = ui_screen_find_by_id(UI_SCREEN_BLINDS, UI_ID_BLIND_CHIPS(i));
        if (chips) {
            chips->text_color = is_settled ? COLOR_TEXT_DIM : COLOR_GAME_MULT;
            char chips_str[32];
            fmt_with_commas(chips_str, sizeof(chips_str), blind_chip_target(i));
            snprintf(g_chip_buf[i], sizeof(g_chip_buf[i]), "%s", chips_str);
            ui_text_set(chips, g_chip_buf[i]);

            chips->text_size = 1.4f; // the loudest number, one size across the row

            // The stake sprite is left of the number, so it has to know the
            // number's width. The body font advances 6 px per glyph at 1.0.
            struct UINode *glyph = ui_screen_find_by_id(UI_SCREEN_BLINDS, UI_ID_BLIND_SCORE_GLYPH(i));
            if (glyph) {
                float tw = (float)strlen(g_chip_buf[i]) * 6.0f * chips->text_size;
                glyph->off_x = PANEL_BLIND_W * 0.5f - tw * 0.5f - 4.0f - BLIND_GLYPH_SIZE;
                glyph->visible = true;
            }
        }

        struct UINode *reward = ui_screen_find_by_id(UI_SCREEN_BLINDS, UI_ID_BLIND_REWARD(i));
        if (reward) {
            reward->text_color = is_settled ? COLOR_TEXT_DIM : COLOR_GAME_MONEY;
            snprintf(g_rew_buf[i], sizeof(g_rew_buf[i]), "Reward: $%d+", blind_reward(i));
            ui_text_set(reward, g_rew_buf[i]);
            reward->text_size = 0.8f;
        }

        // Actions strip — the tag the skip awards and Skip Blind, or the boss's
        // Up the Ante lines. A settled blind offers neither action.
        struct UINode *action_btn = ui_screen_find_by_id(UI_SCREEN_BLINDS, UI_ID_BLIND_SKIP(i));
        struct UINode *tag_icon = ui_screen_find_by_id(UI_SCREEN_BLINDS, UI_ID_BLIND_TAG_ICON(i));
        const bool offer_skip = (!is_settled && g_settings.show_skip);
        if (action_btn) {
            action_btn->visible = offer_skip;
            action_btn->text_size = 0.9f;
            action_btn->focused =
                (offer_skip && g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_BLIND_SKIP &&
                 current == i);
        }
        if (tag_icon) {
            tag_icon->visible = offer_skip;
            tag_icon->focused =
                (offer_skip && g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_BLIND_TAG &&
                 current == i);
            int tt = g_game_state.tags.blind_tags[i];
            if (tt >= 0 && tt < TAG_TYPE_COUNT) {
                int cell = tag_atlas_cell(tt);
                if (cell >= 0 && cell < TAGS_TEX_COUNT) {
                    tag_icon->uv[0] = (float)g_tags_tex_coords[cell].x;
                    tag_icon->uv[1] = (float)g_tags_tex_coords[cell].y;
                    tag_icon->uv[2] = 34.0f;
                    tag_icon->uv[3] = 34.0f;
                }
            }
        }
        if (i == GAME_BLIND_BOSS) {
            // Shown only when the reroll pill is not in the strip — the pill
            // takes the same row when Director's Cut is owned.
            bool has_pill = (g_game_state.boss.boss_rerolls_remaining > 0 && current == GAME_BLIND_BOSS &&
                             g_game_state.economy.wealth >= 10);
            bool pill_used = (g_game_state.boss.boss_rerolls_remaining <= 0 && current == GAME_BLIND_BOSS);
            for (int t = 0; t < 3; t++) {
                struct UINode *ti = ui_screen_find_by_id(UI_SCREEN_BLINDS, UI_ID_BLIND_TAG_INFO(t));
                if (!ti)
                    continue;
                ti->visible = !(has_pill || pill_used);
                ti->text_color = (t == 0 ? COLOR_GAME_FILTER : COLOR_WHITE);
                if (t == 0)
                    ui_text_set(ti, "Up the Ante");
                else if (t == 1)
                    ui_text_set(ti, "Raise all Blinds");
                else
                    ui_text_set(ti, "Refresh Blinds");
                ti->text_size = 0.8f; // three rows, one size
            }
        }
    }

    // ── Boss reroll button (Director's Cut) ──
    struct UINode *reroll_area = ui_screen_find_by_id(UI_SCREEN_BLINDS, UI_ID_REROLL_AREA);
    struct UINode *reroll_btn = ui_screen_find_by_id(UI_SCREEN_BLINDS, UI_ID_REROLL_BUTTON);
    bool has_reroll = (g_game_state.boss.boss_rerolls_remaining > 0 && g_game_state.run.blind == GAME_BLIND_BOSS &&
                       g_game_state.economy.wealth >= 10);
    bool no_rerolls_left = (g_game_state.boss.boss_rerolls_remaining <= 0 && g_game_state.run.blind == GAME_BLIND_BOSS);

    if (reroll_area) {
        reroll_area->visible = has_reroll || no_rerolls_left;
    }
    if (reroll_btn) {
        if (has_reroll) {
            ui_text_set(reroll_btn, "Reroll Boss ($10)");
            reroll_btn->color = COLOR_SHOP_GREEN;
            reroll_btn->text_color = COLOR_WHITE;
            reroll_btn->focusable = true;
        } else if (no_rerolls_left) {
            ui_text_set(reroll_btn, "Reroll Used");
            reroll_btn->color = COLOR_DARK_GREY_2;
            reroll_btn->text_color = COLOR_TEXT_DIM;
            reroll_btn->focusable = false;
        } else {
            ui_text_set(reroll_btn, "");
            reroll_btn->focusable = false;
        }

        bool is_focused = g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_BLIND_REROLL;
        reroll_btn->focused = is_focused;
    }
}

// ─── Boss skull icon (drawn with primitives) ─────────────────────────
// ─── Draw entry point ────────────────────────────────────────────────────

// #2750: a slot inside a blind card, mapped to the screen through the reveal
// (`z` scale, `zw` horizontal squeeze) and the focus lift (`k`), both about the
// card's centre. The card's children are moved by the same transform in
// game_draw_blind_select, so a fill and the text on it stay together.
struct BlindRect {
    float x, y, w, h;
};

static struct BlindRect blind_slot_rect(const struct UINode *card, float rx, float ry, float rw, float rh, float z,
                                        float zw, float k) {
    struct BlindRect r;
    const float ccx = card->x + card->w * 0.5f;
    const float ccy = card->y + card->h * 0.5f;
    const float zx = z * k * zw;
    const float zy = z * k;
    r.w = rw * zx;
    r.h = rh * zy;
    r.x = ccx + (card->x + rx + rw * 0.5f - ccx) * zx - r.w * 0.5f;
    r.y = ccy + (card->y + ry + rh * 0.5f - ccy) * zy - r.h * 0.5f;
    // Whole pixels: a fractional rect makes a 1 px inset rasterise 0 px on one
    // side and 2 px on the other, which is what uneven edges are made of.
    r.x = (float)(int)(r.x + 0.5f);
    r.y = (float)(int)(r.y + 0.5f);
    r.w = (float)(int)(r.w + 0.5f);
    r.h = (float)(int)(r.h + 0.5f);
    return r;
}

void game_draw_blind_select() {
    DEBUG_PRINTF("DEBUG: game_draw_blind_select() entered\n");

    // ─── Tree mode: update + draw every frame ───
    // #1334: the tree is built by the screen router (ui_screen_route, update
    // phase) — a NULL root here means this screen is not current, never a request
    // to allocate mid-draw. The clocks keep ticking so a frame without a tree
    // cannot freeze the reveal animation.
    g_game_state.ui_anim.menu_ticks++; // frame counter for chip animation
    g_blind_reveal_tick++;             // #841: flip+scale reveal clock
    struct UINode *root = ui_screen_root(UI_SCREEN_BLINDS);
    if (!root)
        return;

    ui_update_blind_select();
    // #2817: the hardware crash moved here once the ceremony completed — it dies
    // on the first blinds frame, before anything reports a stage. These steps name
    // the draw call. Bounded to the first few frames so a steady screen stays quiet.
    static int _probe_frames;
    const bool _probe = _probe_frames < 3;
    if (_probe)
        debug_log_event(DBG_CAT_INIT, DBG_LVL_INFO, "blinds_step", "step_s", "enter", NULL);
    draw_screen_chrome(root);
    if (_probe)
        debug_log_event(DBG_CAT_INIT, DBG_LVL_INFO, "blinds_step", "step_s", "chrome", NULL);

    // ── Boss glow: pulsing red ring behind the boss blind card ──
    if (g_game_state.run.blind == GAME_BLIND_BOSS && g_game_state.boss.current_boss >= 0) {
        struct UINode *boss_card = ui_screen_find_by_id(UI_SCREEN_BLINDS, UI_ID_BLIND_CARD(GAME_BLIND_BOSS));
        if (boss_card && boss_card->visible) {
            float pulse = 0.5f + 0.5f * sinf((float)g_global_frame_ticks * 0.08f);
            uint8_t alpha = (uint8_t)(40 + 60 * pulse);
            // Outer glow ring: 6px padding around card
            graphics_draw_rounded_solid_quad(boss_card->x - 6, boss_card->y - 6, boss_card->w + 12, boss_card->h + 12,
                                             UI_RADIUS_MODAL, graphics_make_color(255, 30, 30, alpha));
            // Inner glow ring: 3px padding
            graphics_draw_rounded_solid_quad(boss_card->x - 3, boss_card->y - 3, boss_card->w + 6, boss_card->h + 6,
                                             UI_RADIUS_BAND, graphics_make_color(255, 80, 80, alpha / 2));
        }
    }

    // Sidebar positions are set by ui_update_sidebar_data() (called at line 574).
    // The cumulative-offset-aware update in sidebar.c converts absolute spec
    // coordinates to parent-relative positions, so nodes render at spec positions.

    // ─── The reference card's surfaces (#2750) ───
    // Drawn under the tree, the way the baked panels were: the card node is
    // no_fill, so the panel, its two children (the card block and the actions
    // strip), the G.C.BLACK score box and the name banner are all fills here.
    // The same transform is applied to the card's children below, so a fill and
    // the text on it cannot part company during the reveal or the focus lift.
    {
        for (int i = 0; i < 3; i++) {
            struct UINode *c = ui_screen_find_by_id(UI_SCREEN_BLINDS, UI_ID_BLIND_CARD(i));
            if (!c || !c->visible)
                continue;

            // #841: the entry flip+scale. `z` scales the card about its centre,
            // `zw` is the horizontal squeeze that makes the flip read edge-on.
            const float p = g_settings.reduced_motion ? 1.0f : blind_reveal_progress(i);
            const float z = 0.55f + 0.45f * p;
            const float zw = 0.3f + 0.7f * p;

            // #2750: while the state button holds focus the card lifts and zooms
            // 5% — the same cue the shop uses (#2748). The surfaces take the
            // scale, and so do the children, so the card moves as one piece.
            const bool focused = g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_BLIND &&
                                 g_game_state.ui_anim.highlighted_item == i;
            const float k = focused ? 1.05f : 1.0f;

            const float ccx = c->x + c->w * 0.5f;
            const float ccy = c->y + c->h * 0.5f;
            for (int ci = 0; ci < c->child_count; ci++) {
                struct UINode *ch = c->children[ci];
                const float zk = z * k;
                const float bx = c->x + ch->off_x + ch->min_w * 0.5f;
                const float by = c->y + ch->off_y + ch->min_h * 0.5f;
                ch->x = ccx + (bx - ccx) * zk - ch->min_w * zk * 0.5f;
                ch->y = ccy + (by - ccy) * zk - ch->min_h * zk * 0.5f;
                ch->anim_scale = zk;
                ch->anim_alpha = p;
            }
            // anim_alpha = p is the fade; the fills fade with it.
            const float alpha = p;
            // Current is full colour, an upcoming blind 75%, a settled one 58%
            // — "this is the one" must survive the dimming, and the review read
            // 60/45 on this screen as "very dark".
            const uint8_t bstate = blind_state_at(i);
            const float shade = (bstate == BLIND_STATE_SELECT)                                      ? 1.0f
                                : (bstate == BLIND_STATE_DEFEATED || bstate == BLIND_STATE_SKIPPED) ? 0.58f
                                                                                                    : 0.75f;

            // #2750 review: the panels read as one dark slab. The panel now
            // carries the blind's own colour (the reference washes a boss's
            // panel with it too), and each container inside it is a step away
            // from that colour WITH an edge, so the card, the score box and the
            // actions strip are visibly separate boxes.
            // #2817 (D1): the card is built from the SIDEBAR's greys, and the
            // blind's colour appears in exactly one place — the panel's border.
            // Every card is then the same object, the three differ by outline, and
            // a boss is a palette swap rather than a second set of derived fills.
            // (The previous fills mixed 55% of the blind toward slate, so all three
            // read as mud: #2B607D / #53492A / #3C364B.)
            const uint32_t blind_col = blind_main_colour(i);
            const uint32_t panel_fill = COLOR_SIDEBAR_BAND_BG; // #272F32
            const uint32_t panel_edge = blind_rgb(blind_col);  // the blind, once
            const uint32_t block_fill = COLOR_SIDEBAR_FILL;    // #313A3D
            const uint32_t strip_fill = COLOR_SIDEBAR_TILE;    // #1F2527

            struct BlindRect panel = blind_slot_rect(c, 0, 0, c->w, c->h + BLIND_PANEL_EXTEND, z, zw, k);
            const float radius = UI_RADIUS_LARGE * z * k;
            // Outline, then the fill inset by its 1 px. The bottom edge is past
            // the screen, so the panel reads as continuous with the frame.
            graphics_draw_rounded_solid_quad_true(panel.x, panel.y, panel.w, panel.h, radius,
                                                  blind_tint(panel_edge, shade, alpha));
            graphics_draw_rounded_solid_quad_true(panel.x + 2, panel.y + 2, panel.w - 4, panel.h - 4, radius - 2,
                                                  blind_tint(panel_fill, shade, alpha));

            // The card block: a lit step off the panel. One fill, no outline — the
            // step plus the panel's own edge is enough, and a third and fourth
            // outline in the same 97 px read as noise.
            struct BlindRect block = blind_slot_rect(c, 4, 4, c->w - 8, BLIND_BLOCK_H, z, zw, k);
            graphics_draw_rounded_solid_quad_true(block.x, block.y, block.w, block.h, UI_RADIUS_MODAL * z * k,
                                                  blind_tint(block_fill, shade, alpha));

            // The actions strip: a darker step, same radius, no outline.
            struct BlindRect strip = blind_slot_rect(c, 4, BLIND_STRIP_Y, c->w - 8, BLIND_STRIP_H, z, zw, k);
            graphics_draw_rounded_solid_quad_true(strip.x, strip.y, strip.w, strip.h, UI_RADIUS_MODAL * z * k,
                                                  blind_tint(strip_fill, shade, alpha));

            // The score's own container — G.C.BLACK with a visible edge.
            struct BlindRect score =
                blind_slot_rect(c, BLIND_SCORE_X, BLIND_SCORE_Y, c->w - 2.0f * BLIND_SCORE_X, BLIND_SCORE_H, z, zw, k);
            graphics_draw_rounded_solid_quad_true(score.x, score.y, score.w, score.h, UI_RADIUS_CONTROL * z * k,
                                                  blind_tint(COLOR_SIDEBAR_FILL, shade, alpha));
            graphics_draw_rounded_solid_quad_true(score.x + 1, score.y + 1, score.w - 2, score.h - 2,
                                                  UI_RADIUS_CHIP * z * k, blind_tint(COLOR_SIDEBAR_TILE, shade, alpha));

            // The name banner: darken(blind, .3) with a 1 px outline in the
            // blind's own colour (Small blue, Big ochre, boss its boss_colour).
            const uint32_t banner = COLOR_SIDEBAR_FILL;      // #313A3D
            const uint32_t banner_rim = COLOR_SIDEBAR_FIELD; // #4A565A
            struct BlindRect band = blind_slot_rect(c, BLIND_STATE_X, BLIND_BANNER_Y, c->w - 2.0f * BLIND_STATE_X,
                                                    BLIND_BANNER_H, z, zw, k);
            graphics_draw_rounded_solid_quad_true(band.x, band.y, band.w, band.h, UI_RADIUS_CHIP * z * k,
                                                  blind_tint(banner_rim, shade, alpha));
            graphics_draw_rounded_solid_quad_true(band.x + 1, band.y + 1, band.w - 2, band.h - 2,
                                                  UI_RADIUS_TINY * z * k, blind_tint(banner, shade, alpha));
        }
    }

    if (_probe)
        debug_log_event(DBG_CAT_INIT, DBG_LVL_INFO, "blinds_step", "step_s", "card_fills", NULL);
    ui_draw(root);
    if (_probe)
        debug_log_event(DBG_CAT_INIT, DBG_LVL_INFO, "blinds_step", "step_s", "ui_draw", NULL);
    ui_draw_focus_pass(root);
    if (_probe)
        debug_log_event(DBG_CAT_INIT, DBG_LVL_INFO, "blinds_step", "step_s", "focus_pass", NULL);

    // #2964: focusing the awarded-tag icon shows its name and explanation.
    if (g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_BLIND_TAG) {
        int cur = g_game_state.run.blind;
        if (cur >= 0 && cur < GAME_BLIND_COUNT && cur != GAME_BLIND_BOSS) {
            struct UINode *tag_icon = ui_screen_find_by_id(UI_SCREEN_BLINDS, UI_ID_BLIND_TAG_ICON(cur));
            int tt = g_game_state.tags.blind_tags[cur];
            if (tag_icon && tag_icon->visible && tt >= 0 && tt < TAG_TYPE_COUNT)
                game_draw_tag_hint_at(tag_icon->x, tag_icon->y, tt);
        }
    }

    // ─── Permanent regions (#2550) ───
    // 60/61 are visible in every phase (panel.md §1), blind select included:
    // the trays are empty because the run has not started, and the deck back
    // rests at 61's foot. Same renderers as the run and the shop, so the
    // regions cannot look different by phase.
    if (_probe)
        debug_log_event(DBG_CAT_INIT, DBG_LVL_INFO, "blinds_step", "step_s", "boss_skull", NULL);
    game_draw_top_jokers();
    game_draw_consumables();
    game_draw_deck();
    if (_probe) {
        debug_log_event(DBG_CAT_INIT, DBG_LVL_INFO, "blinds_step", "step_s", "deck", NULL);
        _probe_frames++;
    }

    // ─── Legacy draws ───
    // PSP-85: removed floating score number boxes (sidebar shows chips/mult/score)
}
