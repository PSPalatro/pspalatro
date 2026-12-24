// Sidebar component — unified sidebar builder + update walk + overlays + sign
// Unity-built: included from main.c, all types from global.h
// Must be included AFTER ui/ui.c so all UINode helpers are visible.
#include "global.h"
#include "ui/sidebar.h"
#include "ui/ui_ids.h"
#include "generated/tex_geometry.h"
#include "ui/ui_screen.h" // ADR-0004: scene lookups resolve through the router seam
#include "log.h"
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <math.h>

// #1520: ui/ui.c defines UI_UI_C_INCLUDED after its contents. This file calls the node
// helpers it defines, so in the unity build it must be included after it — src/main.c does,
// and the order used to be a comment here that nothing checked. Now it is a build error.
// Host tests list both files as ordinary TUs, where the Makefile owns the order, so the
// guard does not apply to them.
//
// #1589: neither does the per-file dev/profile build (DEV_PERFILE_TU, set by the Makefile's
// DEV_CFLAGS for `make dev`/`make profile`). There every src file is its own translation
// unit, so it cannot see ui.c's file-statics at all — `psp-nm -u` on a standalone compile
// lists only the public UI API declared in ui.h, and an unheaded helper would fail to
// compile there rather than slip through. The exemption therefore cannot hide an
// unpublished dependency: the per-file build enforces the stricter form of exactly what
// this guard protects, and it is the build no include-order marker can ever satisfy.
#if !defined(HOST_TEST) && !defined(DEV_PERFILE_TU)
#ifndef UI_UI_C_INCLUDED
#error "ui/sidebar.c must be included after ui/ui.c (see src/main.c) — its node helpers come from there"
#endif
#endif

// ─── Global ──────────────────────────────────────────────────
SidebarSign g_active_sidebar_sign = {0};

// ─── Value formatting and measured fit (#2812) ──────────────────────────────
// The reference has ONE formatter for these counters: number_format()
// (functions/misc_functions.lua:983). It groups thousands with commas, keeps a
// fraction below 100 ("4.50", "12.5", and 123.5 rounds to "124"), and switches
// to x.xxxeN at 1e11. Both HUD setters route through it
// (`chip_UI_set`, :1835; `hand_mult_UI_set`, :1861), so the panel's "%g" and
// "%.0f" were the odd ones out: 1,234,567 printed as "1.23457e+06" and a 4.5
// multiplier printed as "5".
static const char *sidebar_format_number(double v, char *dst, size_t cap) {
    if (v != v) { // NaN — a value that never counted yet
        snprintf(dst, cap, "0");
        return dst;
    }
    if (v >= 1e11) {
        // The reference rounds with %.4g first, then derives the exponent from
        // that rounded value, so 1.23456e11 reads "1.235e11" rather than
        // "1.234e11" (misc_functions.lua:986-989).
        char rounded[32];
        snprintf(rounded, sizeof(rounded), "%.4g", v);
        double x = strtod(rounded, NULL);
        int e = (int)floor(log10(x));
        snprintf(dst, cap, "%.3fe%d", x / pow(10.0, e), e);
        return dst;
    }
    double av = fabs(v);
    int decimals = (av != floor(av)) ? (av >= 100.0 ? 0 : av >= 10.0 ? 1 : 2) : 0;
    char raw[64];
    snprintf(raw, sizeof(raw), "%.*f", decimals, v);
    // Group the integer digits in threes, leaving a leading sign alone.
    char out[80];
    size_t o = 0;
    const char *p = raw;
    if (*p == '-' && o + 1 < sizeof(out))
        out[o++] = *p++;
    size_t digits = 0;
    while (p[digits] >= '0' && p[digits] <= '9')
        digits++;
    for (size_t i = 0; i < digits && o + 2 < sizeof(out); i++) {
        if (i > 0 && (digits - i) % 3 == 0)
            out[o++] = ',';
        out[o++] = p[i];
    }
    for (const char *q = p + digits; *q && o + 1 < sizeof(out); q++)
        out[o++] = *q;
    out[o] = '\0';
    snprintf(dst, cap, "%s", out);
    return dst;
}

// D1: the blind container's fill follows get_blind_main_colour()
// (functions/misc_functions.lua:387): Small = blue x0.6, Big = orange x0.6,
// a boss = its own boss_colour. `step` darkens the same hue for the nesting:
// 0 = name button, 1 = body, 2 = icon/text panel.
static void sidebar_blind_shade(int step, uint32_t *out) {
    int r, g, b;
    if (g_game_state.run.blind == GAME_BLIND_BOSS && g_game_state.boss.current_boss >= 0) {
        uint32_t c = g_boss_colours[g_game_state.boss.current_boss];
        r = (int)((c >> 16) & 0xFF);
        g = (int)((c >> 8) & 0xFF);
        b = (int)(c & 0xFF);
    } else if (g_game_state.run.blind == GAME_BLIND_LARGE) {
        r = 152; // #FDA200 x0.6
        g = 97;
        b = 0;
    } else {
        r = 0; // #009DFF x0.6
        g = 94;
        b = 153;
    }
    float f = (step <= 0) ? 1.0f : (step == 1) ? 0.80f : 0.62f;
    *out = RGBA_TO_PSP((int)(r * f), (int)(g * f), (int)(b * f), 255);
}

// #2812: fit a label to the box it actually paints in. The thresholds this
// replaces ("len > 5", "len > 6") were derived for the old 6x11 font at 5
// px/digit; the values now draw in FONT_ROLE_LARGE (font_22px, 10 px/digit),
// so a 5-digit score overflowed its 44 px capsule and a 4-digit chip total its
// 37 px pill. Measure with the same advance the renderer uses and step down.
#define SIDEBAR_TEXT_FLOOR 0.35f
static void sidebar_fit_label(struct UINode *n) {
    if (!n || n->type != UI_LABEL || !n->text || !n->text[0] || n->w <= 0.0f)
        return;
    float size = n->text_size > 0.0f ? n->text_size : 1.0f;
    float box = n->w - 1.0f; // one hair of breathing room beside the art
    while (size > SIDEBAR_TEXT_FLOOR && graphics_get_text_advance(n->font_id, n->text, size) > box)
        size -= 0.05f;
    n->text_size = size;
}

// ─── Blind target score (spec §3 in-game header) ─────────────
// Duplicate of blinds.c's static blind_chip_target() — the original is
// file-scoped there; the sidebar needs the same value for the in-game
// "Score at least N" header line. Keep in sync with blinds.c.
static double sidebar_blind_target_score(void) {
    double base = game_get_ante_base_score();
    double mult;
    if (g_game_state.run.blind == GAME_BLIND_BOSS && g_game_state.boss.current_boss >= 0)
        mult = game_util_get_effective_boss_mult(g_game_state.boss.current_boss);
    else
        mult = 1.0 + (double)g_game_state.run.blind * 0.5;
    return base * mult;
}

// ─── Score-row chip glyph: the run's stake (spec §2 zone 2, #1642) ──────────
// The glyph on the round-score row is the *stake* sprite, not a blind chip: the
// reference builds that row in `contents.dollars_chips`
// (UI_definitions.lua:1357-1370) and draws `get_stake_sprite(G.GAME.stake or 1, 0.5)`
// beside the value, which is
// `Sprite(..., G.ASSET_ATLAS["chips"], G.P_CENTER_POOLS.Stake[_stake].pos)`
// (misc_functions.lua:1819-1822) — cell `stake` of chips.png, loaded here as
// TEX_CHIPS (draw_core.c). The reference passes no tint, so the drawn colour is
// the stake's own, and the cells are already coloured. That is why the spec's
// "8x8 white chip glyph" is white: the White Stake's cell is white.
static int sidebar_stake_chip_tex_index(void) {
    int stake = g_game_state.setup.selected_stake;
    return g_stake_chip_tex_index[CLAMP(stake, 0, STAKE_COUNT - 1)];
}
// ═══════════════════════════════════════════════════════════════
//  In-game header — the reference's HUD_blind box (#1666 follow-up)
// ═══════════════════════════════════════════════════════════════
// The reference's in-game sidebar header is `create_UIBox_HUD_blind()`
// (functions/UI_definitions.lua:1200-1235), a UIBox bonded to the sidebar's
// `row_blind` row (UI_definitions.lua:1395 — `{id = 'row_blind', minw = 1,
// minh = 3.75}`, an EMPTY row the HUD reserves; game.lua:2390-2392). In the
// reference's own order it holds:
//
//   1. a name row (`minh = 0.7`) — `HUD_blind_name`, a DynaText with
//      `rotate = true, float = true`, showing `G.GAME.blind.loc_name`;
//   2. a black objectives box (`minh = 2.74`) holding the blind's debuff lines
//      (`loc_debuff_lines[1..2]`), then `{n=G.UIT.O, config={object =
//      G.GAME.blind, draw_layer = 1}}` (:1222) — the blind object itself, whose
//      draw is `G.GAME.blind.children.animatedSprite` (blind.lua:17,
//      BlindChips.png cell `G.P_BLINDS[<blind>].pos`), sized by
//      `G.GAME.blind:change_dim(1.5, 1.5)` (:1203) — beside a column carrying
//      "Score at least", the target score in red and the reward line.
//
// Zone 1 was a two-line compression of that: the name (ud 3) and a merged
// "Score at least N" (ud 4). #1666 deleted the port's unreachable badge draw
// path and recorded, with this box in hand, that the port has no node for the
// badge; this draws the box, so the badge and the kick that targets it (#1548)
// have one.
//
// ── The compression, and which parts of it are deliberate ──
// At the port's own mapping of that atlas (its blind-select card draws the same
// sprite at 1.4 units in a 34px slot — `card_slot(chip, 33, 60, 34, 34)`,
// src/screen/blinds.c:225-234) the reference's 0.7 + 2.74 units are ~17 + ~67px
// of box against zone 1's 50px. The header therefore grows into the empty band
// above zone 2 (the box is y 8..78; zone 2's panel starts at y 80) and the
// sprite keeps the 34px its own art dictates — 1.5 units of the reference,
// 1.4 units of this port's card. The three text rows the reference splits
// ("Score at least" / the target / the reward) stay split, stacked to the right
// of the sprite as they are there; the debuff lines sit above both, and for a
// non-boss blind they do not exist at all (`HUD_blind_debuff`,
// button_callbacks.lua:138-158, collapses the row when the line is empty — and
// `loc_debuff_lines` are `''` for every blind without a description), so the
// sprite row is vertically centred instead of bottom-aligned.
//
// Not drawn: the name row's coloured band (`G.C.DYN_UI.MAIN`, the blind's main
// colour — `get_blind_main_colour()`, misc_functions.lua:387-397: Small Blind
// is `mix_colours(G.C.BLUE, G.C.BLACK, 0.6)`, Big Blind the same from orange,
// a boss the boss's own `.boss_colour`). The port has no per-blind colour table
// — its blind-select cards paint all three with one panel colour
// (COLOR_DARK_PANEL2) — so a band colour would be invented here. The name keeps
// the white text row it had, inside the box the reference's root box is.
//
// The box is the reference's root box (`minw = 4.5`, `colour = G.C.BLACK`) with
// the objectives box's near-black inside it. #2528 replaced those two hand-placed
// fills with the band's own elements (2, 23, 5 in s_sidebar_elements[]), so the
// only derivation left here is the slot entry: a fraction of the band's height.

// The objectives box's reward line. The reference draws
// `DynaText(G.GAME.current_round.dollars_to_be_earned)` after
// `localize('ph_blind_reward')` — "Reward: " + what this blind pays. The port's
// mapping of that value is `blind_reward()` (src/screen/blinds.c:64-76), used
// by the blind-select cards (`"Reward: $%d"`, :556-560) and by the cashout
// switch (events_actions.c:425-437). Duplicated for the same reason
// sidebar_blind_target_score() is: the original is file-scoped. Keep in sync.
static int sidebar_blind_reward(void) {
    switch (g_game_state.run.blind) {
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

// `HUD_blind_reward` (button_callbacks.lua:171-184) swaps that line for
// `localize('k_no_reward')` when `G.GAME.modifiers.no_blind_reward[type]`
// holds. The port models the modifier for the small blind only — Red Stake and
// up, game_state.c:429-432 — which is the same condition the cashout's blind
// money reads (events_actions.c:428-432).
static bool sidebar_blind_reward_suppressed(void) {
    return g_game_state.run.blind == GAME_BLIND_SMALL && g_game_state.modifiers.no_blind_reward_small;
}

// The objectives box's debuff lines, from the reference's
// `G.GAME.blind.loc_debuff_lines[1..2]` (blind.lua:67-68 — the blind's
// `raw_descriptions`, so the boss blinds' debuff text and nothing for the rest).
// The port's equivalent text is the boss description table its blind-select
// cards print (g_boss_desc, src/util_boss.c:49, read at
// src/screen/blinds.c:542-543). NULL means "this line does not exist", which is
// what collapses the row — the same thing an empty string does in the
// reference (button_callbacks.lua:143).
static const char *sidebar_blind_debuff_line(int line) {
    int bt = g_game_state.boss.current_boss;
    if (g_game_state.run.blind != GAME_BLIND_BOSS || bt < 0 || bt >= BOSS_TYPE_COUNT)
        return NULL;
    const char *s = g_boss_desc[bt][line];
    return (s && s[0]) ? s : NULL;
}

// ─── The next blind (band 20's shop occupant — §6.2) ────────────────────────
// "In the shop, 20 holds the next-blind preview and 2 becomes the shop sign."
// `run.blind` still names the blind just BEATEN for the whole shop: the advance
// lives in game_go_to_next_blind(), which the shop's exit calls, not its entry
// (events_actions.c:730 goes to the shop straight from END_ROUND). So the blind
// the player is about to face is the next index, wrapping to the small blind of
// the following ante — which is exactly what the preview has to say.
static int sidebar_next_blind(void) {
    int b = g_game_state.run.blind + 1;
    return (b > GAME_BLIND_BOSS) ? GAME_BLIND_SMALL : b;
}

static int sidebar_next_blind_ante(void) {
    return (g_game_state.run.blind + 1 > GAME_BLIND_BOSS) ? g_game_state.run.ante + 1 : g_game_state.run.ante;
}

// The base for a given ante. game_get_ante_base_score() answers only for
// run.ante, so the wrap case reads the scaling profile directly — including
// Plasma Deck's ×2, which that function applies for the live ante (blind.lua:107)
// and which a preview of ante N+1 must apply too.
static double sidebar_ante_base_score(int ante) {
    if (ante == g_game_state.run.ante)
        return game_get_ante_base_score();
    double base = game_get_ante_score_for_scaling(g_game_state.run.ante_score_scaling, ante);
    return g_game_state.modifiers.plasma_active ? base * 2.0 : base;
}

// Same arithmetic as blind_chip_target() in src/screen/blinds.c, for the blind
// that comes next: base × (1 + 0.5·blind), with the boss's own multiplier.
static double sidebar_next_blind_target_score(void) {
    int blind = sidebar_next_blind();
    double mult;
    if (blind == GAME_BLIND_BOSS && g_game_state.boss.current_boss >= 0)
        mult = game_util_get_boss_mult(g_game_state.boss.current_boss);
    else
        mult = 1.0 + (double)blind * 0.5;
    return sidebar_ante_base_score(sidebar_next_blind_ante()) * mult;
}

// ─── Background Overlay Table (SHOP variant) ────────────────
// Node IDs match ui_set_id() values set by ui_build_sidebar().
// Order: full sidebar bg FIRST (drawn behind), then individual panels on top.
// ponytail: filled with Balatro tile PNGs from g_shop_tex[] (TEX_BTN_RUN etc).
// Drawn at node size — 4x-scaled PNGs (score_value_box, block_chips, block_mult,
// separator) are down-sampled by GPU. 1x PNGs (btn_*, tile_*) draw at native size.
static const SidebarBgElement g_sidebar_bg[] = {
    // The panel's own art. The UV is the geometry record, never a literal, so a
    // bake at a new width cannot disagree with the quad that samples it (#2514).
    {509, SIDEBAR_TEX_BG, (float)TEX_GEOM_SIDEBAR_BG_W, (float)TEX_GEOM_SIDEBAR_BG_H},
    {502, 9, 36.0f, 43.0f},  // Run Info btn     -> btn_run_info_36x43.png
    {503, 10, 36.0f, 43.0f}, // Options btn      -> btn_options_36x43.png
    {504, 4, 62.0f, 17.0f},  // Score value box  -> score_value_box_62x17.png (single tile UV)
    {505, 6, 52.0f, 31.0f},  // Chips block      -> block_chips_52x31.png   (single tile UV)
    {506, 7, 52.0f, 31.0f},  // Mult block       -> block_mult_52x31.png    (single tile UV)
    {507, 8, 6.0f, 30.0f},   // × pillar         -> separator_x_16x16.png    (fill in the component path)
    {520, 11, 42.0f, 28.0f}, // Hands tile       -> tile_hands_42x28.png
    {521, 12, 42.0f, 28.0f}, // Discards tile    -> tile_discards_42x28.png
    {523, 13, 42.0f, 28.0f}, // Ante tile        -> tile_ante_42x28.png
    {524, 14, 42.0f, 28.0f}, // Round tile       -> tile_round_42x28.png
    {522, 15, 85.0f, 28.0f}, // Wallet tile      -> tile_wallet_85x28.png
};
#define SIDEBAR_BG_COUNT (sizeof(g_sidebar_bg) / sizeof(g_sidebar_bg[0]))

// ─── Bands (spec §6.1) ────────────────────────────────────────────────────
// Four bands, fixed in every phase: the panel distributes its leftover height as
// equal gaps rather than stretching a band, so choosing a blind does not shift the
// panel (decision 2, 21 Oct). 77 + 20 + 58 + 92 = 247 inside 272 - 8 - 8 = 256
// leaves 9 over three gaps — 3 each, a remainder and not a gap on the 8/4/2/1
// scale (§6.1). They are baked into sidebar_bg.png, because "fixed in every
// phase" is exactly what makes them chrome.
static const SidebarBand s_sidebar_bands[] = {
    {SIDEBAR_BAND_BLIND, {8.0f, 8.0f, 92.0f, 77.0f}},  // 3 blind body — 3.44 units
    {SIDEBAR_BAND_SCORE, {8.0f, 88.0f, 92.0f, 20.0f}}, // 19 score — 0.90 units
    {SIDEBAR_BAND_HAND, {8.0f, 111.0f, 92.0f, 58.0f}}, // 20 hand — 2.60 units
    {SIDEBAR_BAND_FOOT, {8.0f, 172.0f, 92.0f, 92.0f}}, // 21 foot — 4.10 units
};

int sidebar_band_rect(int id, SidebarRect *out) {
    if (!out)
        return 0;
    for (size_t i = 0; i < sizeof(s_sidebar_bands) / sizeof(s_sidebar_bands[0]); i++) {
        if (s_sidebar_bands[i].id == id) {
            *out = s_sidebar_bands[i].r;
            return 1;
        }
    }
    return 0;
}

// One band's height, for the callers that need the number rather than the rect.
// The slot entry animates a fraction of the blind band's height, and it reads it
// here instead of restating 77 — a second copy of a table value is a number
// nothing compares, which is what the review of #2557 found.
static float sidebar_band_height(int id) {
    SidebarRect r;
    return sidebar_band_rect(id, &r) ? r.h : 0.0f;
}

// ─── Element table (spec §6.2) ────────────────────────────────────────────
// ONE declaration of every element's rect, sized by its band container. Each row
// stores x/y as an inset from its band's origin and w/h inside that band; the
// accessors below resolve the pair against sidebar_band_rect() to the absolute
// screen rect the builder, the update walk and sidebar_overflow() use. No row
// bakes an absolute screen coordinate, so a band and its occupants move together.
// A number in this table is the design's element number (the comment), so a
// reader can put it beside the wireframe without translating.
//
// The clusters are the point: band 3 is a name strip over a sprite row, band 20 is
// a hand name over one chips × mult row, and band 21 is the buttons BESIDE the
// 2:1:2 counter grid (hands · discards / money / ante · round) rather than four
// more full-width rows. Ten linear rows is what this replaces.
static const SidebarElement s_sidebar_elements[] = {
    // ── Band 3: blind container (D1) — name button, body, icon, text panel ──
    {SIDEBAR_UD_NAME_STRIP, -1, SIDEBAR_BAND_BLIND, {2.0f, 2.0f, 88.0f, 15.0f}},   // 2  centred name button
    {27, -1, SIDEBAR_BAND_BLIND, {5.0f, 21.0f, 84.0f, 6.0f}},                      //    debuff line 1 (boss)
    {28, -1, SIDEBAR_BAND_BLIND, {5.0f, 27.0f, 84.0f, 6.0f}},                      //    debuff line 2 (boss)
    {SIDEBAR_UD_INFO_BOX, -1, SIDEBAR_BAND_BLIND, {2.0f, 19.0f, 88.0f, 56.0f}},    // 5  body
    {SIDEBAR_UD_SPRITE_ROW, -1, SIDEBAR_BAND_BLIND, {5.0f, 35.0f, 24.0f, 24.0f}},  // 23 icon field
    {SIDEBAR_UD_BADGE, -1, SIDEBAR_BAND_BLIND, {5.0f, 35.0f, 24.0f, 24.0f}},       // 4  blind badge
    {-1, SIDEBAR_OV_BLIND_TEXT, SIDEBAR_BAND_BLIND, {32.0f, 23.0f, 54.0f, 48.0f}}, //    text panel
    {25, -1, SIDEBAR_BAND_BLIND, {32.0f, 29.0f, 54.0f, 6.0f}},                     //    "Score at least"
    {4, -1, SIDEBAR_BAND_BLIND, {32.0f, 36.0f, 54.0f, 13.0f}},                     //    target score
    {26, -1, SIDEBAR_BAND_BLIND, {32.0f, 54.0f, 54.0f, 9.0f}},                     //    reward line
    {3, -1, SIDEBAR_BAND_BLIND, {2.0f, 2.0f, 88.0f, 15.0f}},                       //    blind name (in the button)
    // ── Band 19: score ──
    {SIDEBAR_UD_SCORE_LABELS, -1, SIDEBAR_BAND_SCORE, {2.0f, 3.0f, 30.0f, 6.0f}},    // "ROUND"
    {SIDEBAR_UD_SCORE_LABELS_2, -1, SIDEBAR_BAND_SCORE, {2.0f, 10.0f, 30.0f, 6.0f}}, // "SCORE"
    {2, -1, SIDEBAR_BAND_SCORE, {36.0f, 6.0f, 8.0f, 8.0f}},                          // stake glyph
    {5, -1, SIDEBAR_BAND_SCORE, {46.0f, 2.0f, 44.0f, 16.0f}},                        // score value
    {-1, SIDEBAR_OV_SCORE_PILL, SIDEBAR_BAND_SCORE, {34.0f, 1.0f, 56.0f, 18.0f}},    // score capsule
    // ── Band 20: hand ──
    {6, -1, SIDEBAR_BAND_HAND, {4.0f, 7.0f, 84.0f, 10.0f}},                       // hand name + level
    {7, -1, SIDEBAR_BAND_HAND, {4.0f, 24.0f, 39.0f, 24.0f}},                      // chips value
    {8, -1, SIDEBAR_BAND_HAND, {49.0f, 24.0f, 39.0f, 24.0f}},                     // mult value
    {SIDEBAR_UD_X, -1, SIDEBAR_BAND_HAND, {43.0f, 30.0f, 6.0f, 12.0f}},           // × between them
    {-1, SIDEBAR_OV_CHIPS_PILL, SIDEBAR_BAND_HAND, {4.0f, 21.0f, 39.0f, 30.0f}},  // chips block
    {-1, SIDEBAR_OV_MULT_PILL, SIDEBAR_BAND_HAND, {49.0f, 21.0f, 39.0f, 30.0f}},  // mult block
    {-1, SIDEBAR_OV_HAND_PILLAR, SIDEBAR_BAND_HAND, {43.0f, 21.0f, 6.0f, 30.0f}}, // the × pillar
    // ── Band 21: foot — buttons, then the 2:1:2 grid ──
    {-1, 2, SIDEBAR_BAND_FOOT, {2.0f, 2.0f, 32.0f, 43.0f}},                         // 11 Run Info
    {-1, 3, SIDEBAR_BAND_FOOT, {2.0f, 47.0f, 32.0f, 43.0f}},                        // 12 Options
    {18, -1, SIDEBAR_BAND_FOOT, {2.0f, 14.0f, 32.0f, 9.0f}},                        //    "Run"
    {19, -1, SIDEBAR_BAND_FOOT, {2.0f, 24.0f, 32.0f, 9.0f}},                        //    "Info"
    {20, -1, SIDEBAR_BAND_FOOT, {2.0f, 64.0f, 32.0f, 10.0f}},                       //    "Options"
    {-1, SIDEBAR_OV_HANDS_TILE, SIDEBAR_BAND_FOOT, {36.0f, 2.0f, 26.0f, 28.0f}},    // 13 hands
    {-1, SIDEBAR_OV_DISCARDS_TILE, SIDEBAR_BAND_FOOT, {64.0f, 2.0f, 26.0f, 28.0f}}, // 14 discards
    {-1, SIDEBAR_OV_WALLET_TILE, SIDEBAR_BAND_FOOT, {36.0f, 32.0f, 54.0f, 28.0f}},  // 15 money (2:1:2)
    {-1, SIDEBAR_OV_ANTE_TILE, SIDEBAR_BAND_FOOT, {36.0f, 62.0f, 26.0f, 28.0f}},    // 16 ante
    {-1, SIDEBAR_OV_ROUND_TILE, SIDEBAR_BAND_FOOT, {64.0f, 62.0f, 26.0f, 28.0f}},   // 17 round
    {-1, 26, SIDEBAR_BAND_FOOT, {38.0f, 4.0f, 22.0f, 24.0f}},                       // 26 hands field
    {-1, 27, SIDEBAR_BAND_FOOT, {66.0f, 4.0f, 22.0f, 24.0f}},                       // 27 discards field
    {-1, 28, SIDEBAR_BAND_FOOT, {38.0f, 34.0f, 50.0f, 24.0f}},                      // 28 money field
    {-1, 29, SIDEBAR_BAND_FOOT, {38.0f, 64.0f, 22.0f, 24.0f}},                      // 29 ante field
    {-1, 30, SIDEBAR_BAND_FOOT, {66.0f, 64.0f, 22.0f, 24.0f}},                      // 30 round field
    {9, -1, SIDEBAR_BAND_FOOT, {38.0f, 8.0f, 22.0f, 16.0f}},                        //    hands value
    {10, -1, SIDEBAR_BAND_FOOT, {66.0f, 8.0f, 22.0f, 16.0f}},                       //    discards value
    {11, -1, SIDEBAR_BAND_FOOT, {38.0f, 38.0f, 50.0f, 16.0f}},                      //    money value
    {12, -1, SIDEBAR_BAND_FOOT, {38.0f, 68.0f, 22.0f, 16.0f}},                      //    ante value
    {13, -1, SIDEBAR_BAND_FOOT, {66.0f, 68.0f, 22.0f, 16.0f}},                      //    round value
    // ── Band 20, shop occupant: the next-blind preview (§6.2) ──
    // "In the shop, 20 holds the next-blind preview and 2 becomes the shop sign."
    // The rows sit on the hand cluster's two rows (name over value), so the band
    // reads the same either way and the phase only chooses the occupant.
    {SIDEBAR_UD_SHOP_NEXT_BLIND, -1, SIDEBAR_BAND_HAND, {2.0f, 4.0f, 88.0f, 14.0f}},  // 8  next blind name
    {SIDEBAR_UD_SHOP_NEXT_SCORE, -1, SIDEBAR_BAND_HAND, {2.0f, 32.0f, 88.0f, 20.0f}}, // 9  next blind target
    // ── Band 3, shop occupant: the sign and its subtitle (§6.2: "2 becomes the shop sign") ──
    {-1, SIDEBAR_OV_SHOP_SIGN, SIDEBAR_BAND_BLIND, {4.0f, 4.0f, 84.0f, 44.0f}},      // 2  shop sign
    {SIDEBAR_UD_SHOP_SUBTITLE, -1, SIDEBAR_BAND_BLIND, {4.0f, 50.0f, 84.0f, 11.0f}}, //    "Improve your run!"
};

// Turn one band-local table row into the absolute element rect callers consume.
// The band is the container: its fixed rect owns the origin, the row owns the
// inset and size inside it.
static int sidebar_resolve_element(const SidebarElement *row, SidebarElement *out) {
    SidebarRect band;
    if (!row || !out || !sidebar_band_rect(row->band, &band))
        return 0;
    *out = *row;
    out->r.x += band.x;
    out->r.y += band.y;
    return 1;
}

int sidebar_element(int userdata, int overlay, SidebarElement *out) {
    if (!out)
        return 0;
    for (size_t i = 0; i < sizeof(s_sidebar_elements) / sizeof(s_sidebar_elements[0]); i++) {
        if (s_sidebar_elements[i].userdata == userdata && s_sidebar_elements[i].overlay == overlay)
            return sidebar_resolve_element(&s_sidebar_elements[i], out);
    }
    return 0;
}

int sidebar_element_count(void) {
    return (int)(sizeof(s_sidebar_elements) / sizeof(s_sidebar_elements[0]));
}

int sidebar_element_at(int index, SidebarElement *out) {
    if (!out || index < 0 || index >= sidebar_element_count())
        return 0;
    return sidebar_resolve_element(&s_sidebar_elements[index], out);
}

// ═══════════════════════════════════════════════════════════════
//  Draw Functions
// ═══════════════════════════════════════════════════════════════
// The panel's textures, as the chrome entry point hands them over
// (draw_screen_chrome(), src/draw_gameplay.c). They live in that module's lazy
// array; this module only paints from them. The pointer is bound by the one call
// every host already makes, so the art's pixels stay in draw_gameplay's texture
// ownership and the sidebar keeps the paint.
static int *s_art_tex = NULL;
static int s_art_tex_count = 0;
// D1: the rail's border takes the active blind's colour (get_blind_main_colour).
// The update walk owns it; the paint hook draws it.
static uint32_t s_rail_border = 0;

void ui_sidebar_bind_chrome_textures(int *tex, int tex_count) {
    s_art_tex = tex;
    s_art_tex_count = tex_count;
}

// Draw the widget overlay textures (score box, chips/mult blocks, tiles,
// buttons, separator — the teal-framed panels that make the sidebar legible)
// on top of the sidebar background. Single source of truth for the overlay
// draws, shared by the baked path (skip_bg=true — the baked quad already
// covers the full bg element) and the fallback path (skip_bg=false).
//
// The nodes are found in the sidebar's OWN subtree (#2467), not through the
// screen router: the paint hook is handed its panel and nothing else, and the
// overlay spacers are that panel's children, so the panel is the narrower and
// always-correct scope. It also keeps the module paintable outside a routed
// screen, which is the seam its own tests use.
// ─── The painted rect (#2470) ────────────────────────────────────────────────
// `anim_off_x/y` is per node and ui_draw() honours it for a node's own fill, but
// this module paints its art, its overlays and its sign through raw quads that
// read n->x/n->y directly. So the entry offset used to be written on the panel
// root — which is `no_fill` — and moved nothing: the field changed, the pixels
// did not. Every painter below goes through these two helpers instead, so "the
// offset was assigned" and "the panel moved" are the same statement.
float ui_sidebar_painted_x(const struct UINode *n) {
    return n ? n->x + n->anim_off_x : 0.0f;
}
float ui_sidebar_painted_y(const struct UINode *n) {
    return n ? n->y + n->anim_off_y : 0.0f;
}

// ─── Overflow (#2528) ───────────────────────────────────────────────────────
// The defect this ticket fixes is "the panel does not fit", so the check is part
// of the module rather than a test-only convenience: it walks the built tree and
// judges what would be PAINTED — the painted rect (position plus the entry
// animation's offset), not the assigned field. #2470 and #2515 both found checks
// that asserted a field while the screen disagreed.
int sidebar_rect_inside(SidebarRect a, SidebarRect b) {
    const float eps = 0.01f;
    return a.x >= b.x - eps && a.y >= b.y - eps && a.x + a.w <= b.x + b.w + eps && a.y + a.h <= b.y + b.h + eps;
}

// What ui_draw() would put pixels on the screen for this node. A container paints
// nothing of its own (its fill is `no_fill`), an empty label paints nothing, and a
// transparent spacer is a lookup handle — none of those are elements.
static int sidebar_node_paints(const struct UINode *n) {
    if (!n || !n->visible)
        return 0;
    if (n->type == UI_LABEL)
        return n->text && n->text[0] != '\0';
    if (n->type == UI_BUTTON)
        return 1;
    if (n->type == UI_IMAGE)
        return n->texture >= 0 || !n->no_fill;
    return 0; // containers, spacers, and the panel's own paint hook
}

int sidebar_overflow(const struct UINode *panel, SidebarOverflow *out) {
    if (!panel)
        return 0;
    // The panel's own offset is the entry animation's; a band is a static rect, so
    // it moves with the panel while the panel is in flight. Judging an element
    // against the un-moved band would report the whole panel as overflowing on
    // every transition — the animation is supposed to leave the panel's resting
    // rect, and the panel's art moves with it.
    float ddx = ui_sidebar_painted_x(panel) - panel->x;
    float ddy = ui_sidebar_painted_y(panel) - panel->y;
    SidebarRect panel_rect = {ui_sidebar_painted_x(panel), ui_sidebar_painted_y(panel), panel->w, panel->h};

    const struct UINode *stk[64];
    int sp = 0;
    for (int i = panel->child_count - 1; i >= 0; i--)
        if (panel->children[i])
            stk[sp++] = panel->children[i];
    while (sp > 0) {
        const struct UINode *n = stk[--sp];
        if (sidebar_node_paints(n)) {
            SidebarRect drawn = {ui_sidebar_painted_x(n), ui_sidebar_painted_y(n), n->w, n->h};
            // Which band owns it? Its key says so. A node the table does not know
            // is still held to the panel — an untabled widget is the one that
            // drifts, and it has no smaller bound to justify.
            SidebarRect bound = panel_rect;
            SidebarElement el;
            int known = (n->userdata >= 0 && sidebar_element(n->userdata, -1, &el)) ||
                        sidebar_element(-1, n->id - UI_ID_SIDEBAR_START, &el);
            if (known) {
                SidebarRect b;
                if (sidebar_band_rect(el.band, &b)) {
                    b.x += ddx;
                    b.y += ddy;
                    bound = b;
                }
            }
            if (!sidebar_rect_inside(drawn, bound)) {
                if (out) {
                    out->userdata = n->userdata;
                    out->overlay = (n->id >= UI_ID_SIDEBAR_START) ? n->id - UI_ID_SIDEBAR_START : -1;
                    out->drawn = drawn;
                    out->bound = bound;
                }
                return 1;
            }
        }
        for (int i = n->child_count - 1; i >= 0; i--)
            if (n->children[i] && sp < 64)
                stk[sp++] = n->children[i];
    }
    return 0;
}

static void draw_sidebar_widget_overlays(struct UINode *panel, int *tex, int tex_count, bool skip_bg) {
    for (int i = skip_bg ? 1 : 0; i < SIDEBAR_BG_COUNT; i++) {
        struct UINode *n = ui_find_by_id(panel, g_sidebar_bg[i].node_id);
        if (!n || !n->visible)
            continue;
        int ti = (tex == NULL) ? -1 : g_sidebar_bg[i].tex_idx;
        if (ti >= 0 && ti < tex_count && tex[ti] >= 0) {
            // Texture available — draw it
            graphics_set_texture(tex[ti], GRAPHICS_TEXTURE_FILTER_NEAREST);
            graphics_draw_quad(ui_sidebar_painted_x(n), ui_sidebar_painted_y(n), n->w, n->h, 0, 0,
                               g_sidebar_bg[i].tex_w, g_sidebar_bg[i].tex_h, 0xFFFFFFFFu);
            continue;
        }
        // E3d: a flat fill is the whole container — no border, no 9-slice frame.
        uint32_t color = (n->color != 0) ? n->color : COLOR_SIDEBAR_FILL;
        graphics_draw_rounded_solid_quad_true(ui_sidebar_painted_x(n), ui_sidebar_painted_y(n), n->w, n->h,
                                              UI_RADIUS_CONTROL, color);
    }
    graphics_set_no_texture();
}

// ─── The paint hook (#2467): the panel's art, at the panel's layer ──────────
// ui_draw() runs this at the sidebar node's place in the host tree — after the
// node's fill, before its children — so the art and the value labels under it
// are ONE paint layer. A full-screen dim that is a node in that tree therefore
// covers the panel and its numbers together. The art used to be painted by
// draw_screen_chrome() before ui_draw(), which put it on the far side of every
// dim node: the committed goldens measured the split — the same panel pixel read
// bright on shop, ~55% on booster and ~40% on cashout, while the value text
// beside it stayed identical on all three.
//
// The sign is painted here too. It is the top band's occupant, i.e. art inside
// this panel, so leaving it in a pre-tree call would have re-created the same
// split for its pixels. Its one-owner guard (#2311) is unchanged: it is drawn
// once per frame by whoever paints the panel, and draw_sidebar_sign() still
// counts the draws.
// #2515: the last quad the baked art was issued with. Written by the paint hook, read
// by ui_sidebar_art_quad(); nothing else touches it, so the test and the draw cannot
// describe the same frame differently.
static UISidebarArtQuad s_art_quad;
static int s_art_quad_valid;

int ui_sidebar_art_quad(UISidebarArtQuad *out) {
    if (!s_art_quad_valid || !out)
        return 0;
    *out = s_art_quad;
    return 1;
}

static void sidebar_paint_art(struct UINode *panel) {
    if (!panel)
        return;
    int *tex = s_art_tex;
    int tex_count = s_art_tex_count;
#ifndef SIDEBAR_BAKED
    // #2737 prototype slice: draw the panel and its elements from the component
    // library instead of the baked PNGs. The element node colours are already
    // §6.3, and draw_sidebar_widget_overlays() already has a procedural 9-slice
    // fallback — passing a NULL texture table reaches it. A/B against the baked
    // path on the same screen before this becomes the default.
    s_art_quad_valid = 0; // no baked quad is issued by this path
    float px = ui_sidebar_painted_x(panel), py = ui_sidebar_painted_y(panel);
    uint32_t fill = panel->color ? panel->color : COLOR_SIDEBAR_FILL;
    // D1 rail: a flat full-height column. It runs off the top and bottom of the
    // screen; only the right rule and a faint left hairline are visible.
    graphics_draw_solid_quad(px, py, panel->w, panel->h, fill);
    uint32_t border = s_rail_border ? s_rail_border : COLOR_SIDEBAR_FRAME;
    graphics_draw_solid_quad(px + panel->w - 1.0f, py, 1.0f, panel->h, border);
    graphics_draw_solid_quad(px, py, 1.0f, panel->h, border);
    // The four §6.1 bands — chrome that keeps its rect in every phase. The foot
    // stays open (G1): its buttons and tiles are the containers, so a band fill
    // there would be a fourth box around boxes.
    for (size_t i = 0; i < sizeof(s_sidebar_bands) / sizeof(s_sidebar_bands[0]); i++) {
        const SidebarBand *b = &s_sidebar_bands[i];
        if (b->id == SIDEBAR_BAND_FOOT)
            continue;
        graphics_draw_rounded_solid_quad_true(b->r.x, b->r.y, b->r.w, b->r.h, UI_RADIUS_BAND, COLOR_SIDEBAR_BAND_BG);
    }
    draw_sidebar_widget_overlays(panel, NULL, 0, true);
#else
    // ── Pre-baked full sidebar texture (all game phases) ──
    // The baked texture covers the static bg in a single blit; the widget
    // overlays are drawn on top of it.
    if (g_tex_handles[TEX_GEN_SIDEBAR] >= 0 &&
        (g_game_state.stage_state.stage == GAME_STAGE_INGAME || g_game_state.stage_state.stage == GAME_STAGE_BLINDS ||
         g_game_state.stage_state.stage == GAME_STAGE_SHOP)) {
        graphics_set_texture(g_tex_handles[TEX_GEN_SIDEBAR], GRAPHICS_TEXTURE_FILTER_LINEAR);
        // #2515: record exactly what is issued, so a host test can compare it with the
        // geometry record instead of with a constant that happens to be right today.
        s_art_quad.x = ui_sidebar_painted_x(panel);
        s_art_quad.y = ui_sidebar_painted_y(panel);
        s_art_quad.w = panel->w;
        s_art_quad.h = panel->h;
        s_art_quad.uv_w = (float)TEX_GEOM_SIDEBAR_BG_W;
        s_art_quad.uv_h = (float)TEX_GEOM_SIDEBAR_BG_H;
        s_art_quad_valid = 1;
        // #2514: the UV is the record's authored size, not a literal. It said 126 while
        // the node said 118 — a 0.937 downscale on every frame, and a second copy of the
        // number that nothing compared.
        graphics_draw_quad(ui_sidebar_painted_x(panel), ui_sidebar_painted_y(panel), panel->w, panel->h, 0.0f, 0.0f,
                           (float)TEX_GEOM_SIDEBAR_BG_W, (float)TEX_GEOM_SIDEBAR_BG_H, 0xFFFFFFFFu);
        graphics_set_no_texture();
        draw_sidebar_widget_overlays(panel, tex, tex_count, true);
    } else {
        // ── Fallback: individual overlay textures or procedural draws ──
        draw_sidebar_widget_overlays(panel, tex, tex_count, false);
    }
#endif
    draw_sidebar_sign(&g_active_sidebar_sign, tex, tex_count);
}

// ─── One-owner guard (#2311) ──────────────────────────────────────────────
// The panel's paint hook (#2467) is the ONE owner of the sign: it is the only
// caller of draw_sidebar_sign() in the game, and ui_draw() reaches it once per
// frame per sidebar. Before #2467 the sign had a second caller in the overlay
// path, so the marquee was blitted twice and — because the animation clock below
// is a per-call static — ticked at 2x the authored rate. The last frame drawn is
// stamped so a second draw in one frame is both observable
// (sidebar_sign_draws_this_frame) and warned about.
static int s_sign_last_frame = -1;
static int s_sign_draws_this_frame = 0;

int sidebar_sign_draws_this_frame(void) {
    return s_sign_draws_this_frame;
}

void draw_sidebar_sign(const SidebarSign *sign, int *tex_array, int tex_count) {
    if (!sign || sign->kind == SIGN_KIND_NONE)
        return;
    if (!sign->host || !sign->host->visible)
        return;
    if (sign->spec.tex_idx < 0 || sign->spec.tex_idx >= tex_count)
        return;
    int tex_handle = tex_array[sign->spec.tex_idx];
    if (tex_handle < 0)
        return;
    if (g_global_frame_ticks == s_sign_last_frame) {
        s_sign_draws_this_frame++;
        if (s_sign_draws_this_frame == 2)
            LOG_WARN("sidebar sign drawn twice in frame %d — one owner per chrome pixel (#2311)", g_global_frame_ticks);
    } else {
        s_sign_last_frame = g_global_frame_ticks;
        s_sign_draws_this_frame = 1;
    }
    // Animation
    static int tick = 0;
    static int frame = 0;
    if (++tick >= sign->spec.ticks_per_frame) {
        tick = 0;
        frame = (frame + 1) % (sign->spec.frames > 0 ? sign->spec.frames : 1);
    }
    float dw = sign->spec.draw_w > 0 ? (float)sign->spec.draw_w : sign->host->w;
    float dh = sign->spec.draw_h > 0 ? (float)sign->spec.draw_h : sign->host->h;
    graphics_set_texture(tex_handle, GRAPHICS_TEXTURE_FILTER_NEAREST);
    graphics_draw_quad(ui_sidebar_painted_x(sign->host), ui_sidebar_painted_y(sign->host), dw, dh,
                       (float)(frame * sign->spec.frame_w), 0.0f, (float)sign->spec.frame_w, (float)sign->spec.frame_h,
                       0xFFFFFFFFu);
}
// ═══════════════════════════════════════════════════════════════
//  Counter pulses (#1537, per-letter effects)
// ═══════════════════════════════════════════════════════════════
// The reference pulses a counter's text when the value it displays changes
// (functions/common_events.lua:548-556): `handname.config.object:pulse(0.2)` when the
// hand name changes, and `hand_text_area.chip_total…:pulse(0.5)` whenever the chip
// total updates. #1543 landed those triggers with a text_size pulse of the whole
// label — the port's approximation, from before the effect existed.
//
// The reference's pulse is per LETTER (engine/text.lua:216-225): a triangular
// wavefront crosses the string at `speed` letters/sec, each glyph growing about its
// own centre and tipping with it. That is `TEXT_EFFECT_PULSE` now, so these triggers
// arm the effect instead of scaling the node (src/text_effect.h). Nothing counts
// down: the wave is a function of its launch second and k, so an arm is a
// timestamp — and a node whose value never changes never arms at all.
#define SIDEBAR_PULSE_AMOUNT_HANDNAME 0.2f // reference: pulse(0.2)
#define SIDEBAR_PULSE_AMOUNT_CHIPS 0.5f    // reference: pulse(0.5)
#define SIDEBAR_PULSE_AMOUNT_MULT 0.3f     // between hand-name and chips

// Change-detection mirrors of the last armed value, one per pulsed metric.
// Static storage needs a compile-time size, and the seam deliberately exposes
// the bound only as a runtime call (ui_text_capacity(), #2422) so it can move
// with the storage — so a mirror names the storage constant directly. This is
// the one place a caller still names it, and it is not text assignment: the
// arm happens before ui_text_set(), which owns the bound for the node.
static char s_pulse_handname_last[UI_NODE_TEXT_LEN];
static char s_pulse_chips_last[UI_NODE_TEXT_LEN];
static char s_pulse_mult_last[UI_NODE_TEXT_LEN];

// Arm one wavefront: the reference's pulse() stamps `start = REAL` and fixes the
// speed/width (engine/text.lua:247-255). The first observation only records — a
// screen must not pulse itself into existence on the frame its tree is built.
static void sidebar_pulse_arm(struct UINode *n, const char *text, char *last, float amount) {
    if (!text || !n)
        return;
    if (last[0] != '\0' && strcmp(last, text) != 0) {
        n->text_pulse_start_sec = (double)g_real_time_sec;
        n->text_pulse_amount = amount;
    }
    strncpy(last, text, ui_text_capacity() - 1);
    last[ui_text_capacity() - 1] = '\0';
}

// ═══════════════════════════════════════════════════════════════
//  Blind chip juice — the pre-play boss warning's sprite feedback (#1548)
// ═══════════════════════════════════════════════════════════════
// The reference juices the blind sprite at the moment the warning box is
// created — once per transition into the warned state, not per frame:
// `juice_up(0.05, 0.02)` (game.lua:2516, alongside the text and chips1). That
// sprite is the blind's own — `G.GAME.blind.children.animatedSprite`
// (blind.lua:17), placed at 1.5x1.5 units in the black objectives box of
// `create_UIBox_HUD_blind()` (functions/UI_definitions.lua:1200-1235), a box
// bonded to the sidebar's empty `row_blind` row.
//
// #1666 removed the sidebar's unreachable badge draw path
// (`draw_blind_chip_badge()`, which looked up id 525 — no builder created it)
// and recorded that the port had no node for the sprite at all. That gap is
// closed above: the header box's badge (ud 24) IS
// `G.GAME.blind.children.animatedSprite` in the reference's own box, so the kick
// now rides the sprite the reference names rather than a neighbour of it. Until
// then it rode the score row's chip glyph (ud 2, the stake sprite since #1642),
// which was the nearest drawn sidebar sprite — an approximation recorded, not a
// mapping. Nothing writes ud 2's anim_scale any more.
//
// It is a UINode rather than a DrawObject, so it cannot ride event_add_juice();
// the kick is that same §5.1 curve (juice_math.c) applied to the node's
// anim_scale, which the leaf draw multiplies the node's rect by (ui_draw_leaf,
// ui.c:712-716 — the badge's quad is drawn at rect x anim_scale).
//
// The trigger is game_util_boss_warning_epoch() — the counter util_boss.c bumps
// on the transition that already sets the text, plays chips1 and logs
// active_i=1. Reading it here is not a second notion of entering: this file
// never derives an edge from ..._active().
//
// Magnitude, measured rather than assumed: the reference's 0.05 amplitude peaks
// at 1.05x, which on this node's 34px sprite is +1.7px of drawn size against
// juice_scale_mod(0.05, t)'s maximum (it was +0.4px on the 8x8 stake glyph this
// kick used to ride). The reference's second input, the 0.02 rad tilt, has no
// draw path at this site: UI leaves draw as axis-aligned rects (ui.c draws the
// quad; only cards use the rotated path), so this kick is scale only. Both
// halves are ticks of the same 0.4 s juice curve the port uses everywhere else.
#define SIDEBAR_BLIND_CHIP_JUICE_AMOUNT 0.05f // reference: juice_up(0.05, 0.02)

static int s_blind_chip_epoch;                            // warning entries consumed so far
static float s_blind_chip_kick_t0 = -JUICE_DURATION_SECS; // no kick in flight

// The chip's scale for this frame: one kick per entry into the warned state,
// identity (1.0) at rest. The first observation only records — epoch 0 is "the
// warning has never fired", which is the state every screen boots in, and a
// screen must not juice itself into existence (the rule sidebar_pulse_feed
// above applies to its text).
static float sidebar_blind_chip_scale(int warning_epoch) {
    if (warning_epoch != s_blind_chip_epoch) {
        s_blind_chip_epoch = warning_epoch;
        if (warning_epoch > 0)
            s_blind_chip_kick_t0 = g_real_time_sec;
    }
    // Reduced motion: no kick — moveable.lua:251 makes juice_up a no-op, the
    // same gate event_add_juice applies to every other juice in this port.
    if (g_settings.reduced_motion)
        return 1.0f;
    float t = g_real_time_sec - s_blind_chip_kick_t0;
    if (t < 0.0f || t >= JUICE_DURATION_SECS)
        return 1.0f;
    return 1.0f + juice_scale_mod(SIDEBAR_BLIND_CHIP_JUICE_AMOUNT, t);
}

// ─── Count-up tweens (#1621) ───────────────────────────────────────────────
// The one place the "glide a displayed value toward its true value" logic lives.
// #1591 wrote it inline for the sidebar money; the cashout TOTAL needed the same
// thing against a different float, so it is a helper now instead of a second copy.
void ui_tween_to(TweenF *t, float *display, float target, float duration) {
    if (!t || !display)
        return;
    // Already showing the target: nothing to animate. Drop any stale track rather
    // than leaving one running, and return WITHOUT starting a new one — otherwise
    // a caller that runs per frame (the cashout panel does) would start a
    // zero-distance tween every time the value happened to already match, which is
    // exactly what a snap leaves behind. Caught by test_tween_snap_sets_and_clears.
    if (*display == target) {
        anim_stop(t->track);
        t->track = -1;
        t->target = target;
        return;
    }
    // Already heading there. This is the common case for a per-frame caller: a
    // repeated target must not stop and restart the tween on every frame.
    if (t->target == target && anim_is_active(t->track))
        return;
    t->target = target;
    // anim_start() re-reads the float, so a retarget mid-flight resumes from
    // wherever the count-up currently is rather than jumping.
    anim_stop(t->track);
    t->track = anim_to(display, target, duration, EASE_OUT_CUBIC);
}

void ui_tween_snap(TweenF *t, float *display, float target) {
    if (!t || !display)
        return;
    anim_stop(t->track);
    t->track = -1;
    *display = target;
    t->target = target;
}

// ─── Money count-up — the one owner of g_shop_display_wealth's tween ───────
// #1591: shop.c and ingame.c each kept their own `static` track plus last-target
// guard for this one shared float, and the cashout screen kept none — so cashout
// money jumped, while on the other two screens two tracks could both be active on
// the same float and the last one updated won (measured: no backwards jump, but
// the easing that applied was a function of track allocation order rather than of
// the screen that should own it). One track here makes a second track impossible
// by construction instead of something each new screen has to remember not to do.
// g_shop_display_wealth is defined (and snapped) elsewhere on purpose: moving the
// definition would strand test_shop_screen, which links shop.c without sidebar.c.
static TweenF s_money_tween;
void ui_sidebar_money_tween_update(float duration) {
    extern float g_shop_display_wealth;
    ui_tween_to(&s_money_tween, &g_shop_display_wealth, (float)g_game_state.economy.wealth, duration);
}

// ═══════════════════════════════════════════════════════════════
//  Update Walk — Single Source of Truth
// ═══════════════════════════════════════════════════════════════
// ═══════════════════════════════════════════════════════════════
//  Top-band slot (#1924)
// ═══════════════════════════════════════════════════════════════
// The top band is one slot with three mutually exclusive occupants: nothing on
// blind select, the blind widget while a blind is active, the shop sign in the
// shop. #1917 made all three correct; this is the transition between them.
//
// The reference anchors both drawn occupants to `row_blind` and enters each from
// an offset — the blind widget at 10 units with a two-beat reveal of its name and
// reward (blind.lua:113-136), the shop sign at 15 (UI_definitions.lua:667-680).
//
// The trigger is an epoch rather than a stage comparison, and that is the whole
// design. The reference keys its transitions to EVENTS: a hand completing, the
// shop opening. A stage delta here would fire on every render-test warp in
// main.c's presets, so a captured frame would depend on how the harness reached
// the screen instead of on what the screen is. A counter only the real
// transitions bump cannot be moved by a warp, so the golden is stable by
// construction rather than by a test that has to catch the regression. Same
// pattern and same reasoning as game_util_boss_warning_epoch() (util_boss.c),
// which the sidebar already reads for the blind chip's kick.
//
// The port expresses the entry as a single ease of the band's offset rather than
// the reference's three beats. The three beats are: drop the box, hide the name and
// reward for 50 ms, then pop them in at 150 ms. The middle beat is a visibility
// change on two labels, not a movement, and the pop is a scale — both of which the
// port's text_effects already carry (TEXT_EFFECT_POP_IN is what `pop_in(0)` is),
// so the movement is the only part that needs expressing here. What is preserved
// is the thing a player sees: the band arrives from above and settles.

#define SIDEBAR_SLOT_ENTRY_SECS 0.25f // the reference's 0.05 + 0.15 beats
// 1 unit = 10 PSP px (reference TILESIZE 20 at 960x544, halved to 480x272), and
// the port's 126px panel is deliberately wider than the reference's 45px — so the
// offset is expressed against the BAND's own height, not copied from the
// reference's unit count. 0.25 of the 70px header box is ~17px, which reads as a
// drop without leaving the panel.
#define SIDEBAR_SLOT_ENTRY_FRACTION 0.25f

typedef enum { SIDEBAR_SLOT_BLIND = 0, SIDEBAR_SLOT_SHOP } SidebarSlotOccupant;

static int s_slot_epoch;                                 // transitions observed so far; 0 = never fired
static int s_slot_last_seen_epoch;                       // the last epoch an entry was started for
static float s_slot_entry_t0 = -SIDEBAR_SLOT_ENTRY_SECS; // no entry in flight
static SidebarSlotOccupant s_slot_occupant = SIDEBAR_SLOT_BLIND;

void ui_sidebar_slot_bump(void) {
    s_slot_epoch++;
}

int ui_sidebar_slot_epoch(void) {
    return s_slot_epoch;
}

// The band's vertical offset for this frame: 0 at rest, easing to 0 from above
// while an entry is in flight. The first observation of a given epoch only
// records — epoch 0 means "has never fired", which is the state every screen
// boots in, and a screen must not animate itself into existence on the frame its
// tree is built.
static float sidebar_slot_entry_offset(SidebarSlotOccupant occupant) {
    if (occupant != s_slot_occupant) {
        s_slot_occupant = occupant;
        // A change of occupant is the transition, not the epoch. This is the one
        // place a stage-derived value is read, and it is a comparison of which
        // occupant is current — not an edge derived from a stage change, which is
        // what would replay on a warp. Reaching it still requires a prior bump,
        // because the first observation only records.
        if (s_slot_epoch > 0)
            s_slot_entry_t0 = g_real_time_sec;
    } else if (s_slot_epoch > 0 && s_slot_epoch != s_slot_last_seen_epoch) {
        s_slot_last_seen_epoch = s_slot_epoch;
        s_slot_entry_t0 = g_real_time_sec;
    }
    if (s_slot_epoch == 0)
        return 0.0f;
    // Reduced motion: no movement — the same gate as every other juice in the
    // port (sidebar_blind_chip_scale, and event_add_juice behind it).
    if (g_settings.reduced_motion)
        return 0.0f;
    float t = g_real_time_sec - s_slot_entry_t0;
    if (t < 0.0f || t >= SIDEBAR_SLOT_ENTRY_SECS)
        return 0.0f;
    // Ease out, from the full offset down to 0.
    float k = 1.0f - (t / SIDEBAR_SLOT_ENTRY_SECS);
    // The height comes from the band table, not a second 77: the band owns its
    // height, and a copy beside this line is one nothing compares (#2557 review).
    return sidebar_band_height(SIDEBAR_BAND_BLIND) * SIDEBAR_SLOT_ENTRY_FRACTION * k * k;
}

static struct UINode *sidebar_find_userdata(struct UINode *root, int ud) {
    if (!root)
        return NULL;
    struct UINode *stk[64];
    int sp = 0;
    stk[sp++] = root;
    while (sp > 0) {
        struct UINode *n = stk[--sp];
        if (n->userdata == ud)
            return n;
        for (int i = 0; i < n->child_count; i++)
            if (n->children[i] && sp < 64)
                stk[sp++] = n->children[i];
    }
    return NULL;
}

void ui_update_sidebar_data(struct UINode *root) {
    if (!root)
        return;
    // Find sidebar root (id=509) and walk its subtree.
    struct UINode *sb = NULL;
    struct UINode *stk[64];
    int sp = 0;
    stk[sp++] = root;
    while (sp > 0) {
        struct UINode *n = stk[--sp];
        if (n->id == UI_ID_SIDEBAR_SHARED) {
            sb = n;
            break;
        }
        for (int i = 0; i < n->child_count; i++)
            if (n->children[i])
                stk[sp++] = n->children[i];
    }
    if (!sb)
        return;
    // The header box is the reference's `create_UIBox_HUD_blind()` (badge, blind
    // name, "score at least", stake, reward), which shows only when a blind is
    // ACTIVE. The reference gates it on exactly that, not on being in a run:
    //
    //   G.FUNCS.HUD_blind_visible (button_callbacks.lua:125-131)
    //   if G.GAME.blind and (G.GAME.blind.name ~= '' and G.GAME.blind.blind_set)
    //   then visible = true
    //
    // `blind_set` is what makes the difference: blind select has candidates but no
    // active blind, and cashout has already beaten the blind, so both are blank in
    // the original. Gating on stage alone got one of the two right by accident —
    // blind select is GAME_STAGE_BLINDS — and the other wrong.
    //
    // Cashout was the live defect (#1917): it is warped to GAME_STAGE_INGAME +
    // GAME_SUBSTAGE_INGAME_WON (main.c:594, the same pair as ordinary post-hand
    // in-game), so `stage == GAME_STAGE_INGAME` was true there and the header drew
    // over a screen the original leaves blank. The port's nearest equivalent of
    // `blind_set` is "a hand is in play": PICK_HAND is the one in-game substage
    // that is not the cashout panel, which is what ui_cashout_draw() draws from
    // (ingame.c:854-863).
    //
    // This drives layout as well as visibility (the header box has its own
    // geometry, and the blind-select prompt is positioned differently), which is
    // why it stays one flag: a hidden box should not be laid out.
    // The phase says "this is the run"; the sub-stage says "the hand is in
    // play rather than the cash-out panel". The stage literal is gone — the
    // phase owns it (#2468), so a new in-game sub-stage cannot disagree with
    // this line about which screen it is.
    bool in_run = (ui_sidebar_phase() == SIDEBAR_PHASE_INGAME &&
                   g_game_state.stage_state.sub_stage == GAME_SUBSTAGE_INGAME_PICK_HAND);
    // The rail's border is the blind's colour in every phase (blind select and
    // shop included: run.blind names the blind in play or the one just beaten).
    sidebar_blind_shade(0, &s_rail_border);
    // The debuff lines exist only for a boss blind: for every other blind
    // `loc_debuff_lines` are empty and the rows stay empty (button_callbacks.lua:143
    // collapses them). #2528 keeps their rows in place anyway — band 3's elements
    // are fixed in every phase (§6.2 decision 2), so an absent line leaves padding
    // rather than moving the sprite and the text column.
    // Walk sidebar subtree (simple DFS — no cumulative offset tracking needed)
    sp = 0;
    stk[sp++] = sb;
    while (sp > 0) {
        struct UINode *n = stk[--sp];
        for (int i = 0; i < n->child_count; i++)
            if (n->children[i])
                stk[sp++] = n->children[i];
        int ud = n->userdata;
        // ── One table owns every element's rect (#2528) ──
        // The walk used to carry a chain of `if (ud == N)` assignments — ten rows
        // positioned one literal at a time — and the whole chain was gated on the
        // baked texture having loaded, so a missing texture left every label at the
        // stack origin while the fallback path's art landed where it belonged:
        // geometry that depended on which PNG was present. Both are gone. The rect
        // comes from s_sidebar_elements[] in every phase and every load state, and
        // sidebar_overflow() is the check that keeps it inside its band.
        SidebarElement el;
        if (sidebar_element(ud, -1, &el)) {
            n->x = el.r.x;
            n->y = el.r.y;
            n->w = el.r.w;
            n->h = el.r.h;
        }
        // Band 3 is RESERVED and empty on blind select (§6.2 decision 2), and the
        // "Choose your / next Blind" prompt is what occupies it there. It is not a
        // §6.2 element — the band's own content is the blind body — so its two rows
        // are derived from the band rather than given a second table row.
        if (!in_run && (ud == 3 || ud == 4)) {
            SidebarRect band;
            if (sidebar_band_rect(SIDEBAR_BAND_BLIND, &band)) {
                n->x = band.x + 2.0f;
                n->w = band.w - 4.0f;
                n->y = band.y + 16.0f + ((ud == 4) ? 18.0f : 0.0f);
                n->h = 16.0f;
            }
        }
        switch (ud) {
        case 2: // score-row chip glyph — the run's stake sprite (#1642)
            if (g_game_state.stage_state.stage == GAME_STAGE_SHOP) {
                n->visible = false;
                break;
            }
            n->visible = true;
            {
                // The atlas cell is pre-coloured and the reference tints the
                // stake sprite with nothing, so white here is "no tint" — the
                // White Stake's cell (the one the spec records as a white glyph)
                // is white on its own. The per-blind tint this node used to
                // carry belonged to a blind chip the reference draws in the
                // blind row, not on this one.
                //
                // ed677a14 wired this node to TEX_BLIND_CHIPS and kept that
                // per-blind tint (the atlas the widget audit guessed at); the
                // reference it asked to be checked against draws the stake
                // sprite here, from the chips atlas, and the frames' goldens
                // are recorded from this form (#1642).
                int ci = sidebar_stake_chip_tex_index();
                n->color = COLOR_WHITE;
                n->texture = g_tex_handles[TEX_CHIPS];
                n->uv[0] = (float)g_chips_tex_coords[ci].x;
                n->uv[1] = (float)g_chips_tex_coords[ci].y;
                n->uv[2] = (float)CHIP_TEX_SIZE;
                n->uv[3] = (float)CHIP_TEX_SIZE;
                // #1548: this node used to carry the boss warning's kick because no
                // node drew the sprite the reference juices. The box's badge (ud 24)
                // is that sprite now, so the kick moved there — nothing writes this
                // node's anim_scale, and it draws at exactly its own rect.
                break;
            }
        case 3: // Zone 1 name row — blind select: "Choose your" / in-game: blind name
        case 4: // Zone 1 line 2 — blind select: "next Blind" / in-game: the target score
        {
            // Two different things share these two nodes, and only one of them is
            // the in-run header:
            //
            //  - while a blind is active they carry the HUD_blind box's rows (the
            //    badge, name, "score at least", target), and the box is drawn;
            //  - on the blind-select screen they carry the "Choose your / next
            //    Blind" prompt, which is the whole of that screen's header;
            //  - on cashout, where the blind is beaten, the reference shows
            //    neither — the top band is blank. So the prompt is gated on being
            //    on the blind-select screen, not merely on not being in a run
            //    (#1917: cashout is GAME_STAGE_INGAME + GAME_SUBSTAGE_INGAME_WON,
            //    so "not in_run" is true there and the prompt would otherwise
            //    appear over the cashout panel).
            bool blind_select_prompt = (g_game_state.stage_state.stage == GAME_STAGE_BLINDS);
            n->visible = in_run || blind_select_prompt;
            if (ud == 3) {
                n->color = COLOR_WHITE;
                if (in_run) {
                    ui_text_set(n, (g_game_state.run.blind == GAME_BLIND_BOSS && g_game_state.boss.current_boss >= 0)
                                       ? game_util_get_boss_name(g_game_state.boss.current_boss)
                                       : game_util_get_blind_name(g_game_state.run.blind));
                } else {
                    ui_text_set(n, "Choose your");
                }
            } else { // ud == 4 — the number only: the label is its own row (ud 25),
                     // as the reference splits them (ph_blind_score_at_least, :1225,
                     // and `blind.chip_text` in the red row below it, :1230).
                n->color = in_run ? COLOR_SIDEBAR_TARGET_RED : COLOR_WHITE;
                if (in_run) {
                    char target_buf[32];
                    sidebar_format_number(sidebar_blind_target_score(), target_buf, sizeof(target_buf));
                    ui_text_set(n, target_buf);
                } else {
                    ui_text_set(n, "next Blind");
                }
            }
            break;
        }
        // ── The blind body (band 3; hidden on blind select and cashout) ──
        // Three fills and the badge: the name strip (2) and the sprite row (23)
        // carry the blind tint, the info box (5) the band's darker surface. They
        // are element rows like any other, so the table positions them; only
        // their visibility is the phase's.
        case SIDEBAR_UD_NAME_STRIP: // element 2 — the centred name button
            n->visible = in_run;
            if (in_run) {
                uint32_t c;
                sidebar_blind_shade(0, &c);
                n->color = c;
            }
            break;
        case SIDEBAR_UD_SPRITE_ROW: // element 23 — the icon field inside the body
            n->visible = in_run;
            if (in_run) {
                uint32_t c;
                sidebar_blind_shade(2, &c);
                n->color = c;
            }
            break;
        case SIDEBAR_UD_INFO_BOX: // element 5 — the body
            n->visible = in_run;
            if (in_run) {
                uint32_t c;
                sidebar_blind_shade(1, &c);
                n->color = c;
            }
            break;
        case 24: // the badge — the reference's `object = G.GAME.blind`
            n->visible = in_run;
            if (in_run) {
                // The atlas cell is the blind's own (blind.lua:17 —
                // `G.P_BLINDS[<blind>].pos` in BlindChips.png), the same mapping
                // the blind-select cards read, and no tint: the reference passes
                // none, and the cells are pre-coloured.
                int bi = CLAMP(g_game_state.run.blind, 0, 2);
                int bf = g_blind_chip_frame_size > 0 ? g_blind_chip_frame_size : 17;
                n->color = COLOR_WHITE;
                n->texture = g_tex_handles[TEX_BLIND_CHIPS];
                n->uv[0] = (float)g_blind_chips_tex_coords[bi].x;
                n->uv[1] = (float)g_blind_chips_tex_coords[bi].y;
                n->uv[2] = (float)bf;
                n->uv[3] = (float)bf;
                // #1548: the pre-play boss warning's kick targets this sprite
                // (game.lua:2516) — the block at SIDEBAR_BLIND_CHIP_JUICE_AMOUNT
                // below holds the reading, the curve and the reduced-motion gate.
                // Written even at rest (1.0), so a screen that never sees a
                // warning draws exactly what it drew before the kick existed.
                n->anim_scale = sidebar_blind_chip_scale(game_util_boss_warning_epoch());
            }
            break;
        case 25: // "Score at least" (ph_blind_score_at_least) — static text
            n->visible = in_run;
            break;
        case 26: // the reward line — what this blind pays
            n->visible = in_run;
            if (in_run) {
                if (sidebar_blind_reward_suppressed()) {
                    ui_text_set(n, "No Reward"); // k_no_reward (button_callbacks.lua:177)
                } else {
                    static char s_side_reward_buf[24];
                    snprintf(s_side_reward_buf, sizeof(s_side_reward_buf), "Reward: $%d", sidebar_blind_reward());
                    ui_text_set(n, s_side_reward_buf);
                }
            }
            break;
        case 27: // debuff line 1 — G.GAME.blind.loc_debuff_lines[1]
        case 28: // debuff line 2 — loc_debuff_lines[2]
        {
            const char *line = sidebar_blind_debuff_line(ud - 27);
            n->visible = in_run && line != NULL;
            if (line)
                ui_text_set(n, line);
            break;
        }
        case 5: // score value
        {
            // #2812: reference formatting and a measured fit replace the old
            // length threshold (derived for the 6x11 font, wrong for the 22px
            // one). The fit pass after this walk sizes the node.
            char score_buf[32];
            sidebar_format_number(g_game_state.scoring.score, score_buf, sizeof(score_buf));
            n->text_size = 1.0f;
            ui_text_set(n, score_buf);
            break;
        }
        case 6: // hand type label — live hand name + level, above chips/mult
        {
            // #1769: this used to update only during PICK_HAND, so the label
            // went back to the static "Round score" text the moment scoring
            // began — which is exactly when the player wants to know which
            // hand resolved. The hand name is shown whenever a hand is
            // actually resolved, in any sub-stage, so the name and its level
            // stay on screen through the count. The level moves out of the
            // play-area overlay (removed in #1769) and in here with the name,
            // since the two belong together.
            char hand_buf[ui_text_capacity()];
            int ph = g_game_state.scoring.current_poker_hand;
            bool naming = (g_game_state.stage_state.stage == GAME_STAGE_INGAME && ph != GAME_POKER_HAND_NONE &&
                           g_poker_hand_names[ph] != NULL);
            if (naming) {
                snprintf(hand_buf, sizeof(hand_buf), "%s Lv%d %u+%d", g_poker_hand_names[ph],
                         g_game_state.poker_hands.poker_hand_level[ph],
                         g_game_state.poker_hands.poker_hand_base_chips[ph],
                         g_game_state.poker_hands.poker_hand_base_mult[ph]);
                // #2812: the fit pass sizes this against the element table's
                // actual 88px box. The old 116px measurement came from the
                // pre-#2528 layout and let 88-116px labels overflow.
                n->text_size = 1.0f;
                // #1537: the hand name changing is the reference's pulse(0.2) trigger.
                sidebar_pulse_arm(n, hand_buf, s_pulse_handname_last, SIDEBAR_PULSE_AMOUNT_HANDNAME);
                ui_text_set(n, hand_buf);
            } else if (ui_sidebar_phase() == SIDEBAR_PHASE_INGAME &&
                       g_game_state.stage_state.sub_stage == GAME_SUBSTAGE_INGAME_PICK_HAND) {
                // #1844: no hand resolved from the selected cards. The user
                // asked for the hand line to show the hand and nothing else, so
                // this branch used to fall back to "Select cards..." (nothing
                // selected) or "No hand" (selected, but no hand). Both described
                // the selection rather than the hand, and both made the rendered
                // frame depend on selected_cards_count at the dump tick — which
                // is how ingame_frame_120 went stale against a stable build.
                // Draw the label empty instead; the chips/mult pills below still
                // read 0 and remain the scoring readouts.
                //
                // Do NOT arm the pulse on the empty string: #1537 pulses the
                // label when the HAND NAME changes, and there is no name to
                // change here. Arming it anyway stamped a pulse start on the
                // empty label, which then swallowed the real arm when the hand
                // resolved (the sentinel in the pulse test saw no change).
                hand_buf[0] = '\0';
                ui_text_set(n, hand_buf);
            }
            break;
        }
        case 7: // chips value
        {
            char chips_buf[ui_text_capacity()];
            sidebar_format_number(g_game_state.scoring.current_base_chips, chips_buf, sizeof(chips_buf));
            // #1537: any chip-total update is the reference's pulse(0.5) trigger.
            sidebar_pulse_arm(n, chips_buf, s_pulse_chips_last, SIDEBAR_PULSE_AMOUNT_CHIPS);
            n->text_size = 1.0f; // #2812: the fit pass sizes it against the pill
            ui_text_set(n, chips_buf);
            break;
        }
        case 8: // mult value
        {
            char mult_buf[16];
            sidebar_format_number(g_game_state.scoring.current_base_mult, mult_buf, sizeof(mult_buf));
            sidebar_pulse_arm(n, mult_buf, s_pulse_mult_last, SIDEBAR_PULSE_AMOUNT_MULT);
            n->text_size = 1.0f; // #2812: fractional mult keeps its decimal
            ui_text_set(n, mult_buf);
            break;
        }
        case 9: // hands remaining
            n->text_size = 1.0f;
            ui_text_set(n, ui_strpool_fmt("%d", g_game_state.run.total_hands - g_game_state.run.hands_played_in_round));
            break;
        case 10: // discards remaining
            n->text_size = 1.0f;
            ui_text_set(
                n, ui_strpool_fmt("%d", g_game_state.run.total_discards - g_game_state.run.discards_used_in_round));
            break;
        case 11: // money
        {
            extern float g_shop_display_wealth;
            char num_buf[32];
            char cash_buf[40];
            sidebar_format_number((double)g_shop_display_wealth, num_buf, sizeof(num_buf));
            snprintf(cash_buf, sizeof(cash_buf), "$%s", num_buf);
            n->text_size = 1.0f;
            ui_text_set(n, cash_buf);
            break;
        }
        case 12: // ante value
            n->text_size = 1.0f;
            ui_text_set(n, ui_strpool_fmt("%d/8", g_game_state.run.ante));
            break;
        case 13: // round value
            n->text_size = 1.0f;
            ui_text_set(n, ui_strpool_fmt("%d", g_game_state.run.round));
            break;
        // ── Band 20's shop occupant: the next-blind preview (§6.2) ──
        // These two nodes exist only in the shop's tree, so neither case can run
        // against another phase's tree. The name is the blind's own for small and
        // big, and the boss's for a boss — the same mapping the in-game header
        // uses (ud 3), one blind ahead.
        case SIDEBAR_UD_SHOP_NEXT_BLIND: {
            int nb = sidebar_next_blind();
            ui_text_set(n, (nb == GAME_BLIND_BOSS && g_game_state.boss.current_boss >= 0)
                               ? game_util_get_boss_name(g_game_state.boss.current_boss)
                               : game_util_get_blind_name(nb));
            break;
        }
        case SIDEBAR_UD_SHOP_NEXT_SCORE: {
            char target_buf[32];
            sidebar_format_number(sidebar_next_blind_target_score(), target_buf, sizeof(target_buf));
            ui_text_set(n, ui_strpool_fmt("%s to beat", target_buf));
            break;
        }
        // #2528 decision 6: xMult is NOT in the panel. It was considered as an
        // always-visible line and rejected — it is scoring detail that added a row
        // to the hand band without earning it, and the band keeps its 58px so the
        // space is padding rather than a reserved empty line. The label (ud 15) and
        // the hand-level node (ud 14, which never had text) are gone with it.
        // ── Static label cases (no text update) ──
        case 18:
        case 19:
        case 20:
        case 22:
        // #1769: "Round score" (ud 29) is static text written once at build
        // time, like its neighbours. It only needs a case here so the switch
        // is exhaustive and the caption is never overwritten by the walk.
        case 29:
        case SIDEBAR_UD_SCORE_LABELS_2:
        // The shop subtitle (ud 32) is built with its text and never rewritten.
        case SIDEBAR_UD_SHOP_SUBTITLE:
            break;
        }
    }
    // ── Blind container: text panel fill and the boss shift ──
    // The text panel is an overlay keyed by id, so the userdata switch cannot see
    // it; the boss case moves the icon/text column below the two debuff lines
    // while the body and the name button stay put.
    {
        struct UINode *panel = ui_find_by_id(sb, UI_ID_SIDEBAR_START + SIDEBAR_OV_BLIND_TEXT);
        if (panel) {
            panel->visible = in_run;
            if (in_run) {
                uint32_t c;
                sidebar_blind_shade(2, &c);
                panel->color = c;
                bool boss = sidebar_blind_debuff_line(0) != NULL;
                SidebarElement tp = {0};
                sidebar_element(-1, SIDEBAR_OV_BLIND_TEXT, &tp);
                panel->x = tp.r.x;
                panel->w = tp.r.w;
                panel->y = boss ? 45.0f : tp.r.y;
                panel->h = boss ? 34.0f : tp.r.h;
                struct UINode *icon = sidebar_find_userdata(sb, SIDEBAR_UD_SPRITE_ROW);
                struct UINode *badge = sidebar_find_userdata(sb, SIDEBAR_UD_BADGE);
                struct UINode *least = sidebar_find_userdata(sb, 25);
                struct UINode *target = sidebar_find_userdata(sb, 4);
                struct UINode *reward = sidebar_find_userdata(sb, 26);
                if (icon)
                    icon->y = boss ? 47.0f : 43.0f;
                if (badge)
                    badge->y = boss ? 47.0f : 43.0f;
                if (least)
                    least->y = boss ? 48.0f : 37.0f;
                if (target)
                    target->y = boss ? 55.0f : 44.0f;
                if (reward)
                    reward->y = boss ? 68.0f : 62.0f;
            }
        }
    }
    // ── Measured text fit (#2812) ──
    // One pass over every visible label WITH text, after the walk has written all
    // of them: the node's declared width is the element table's (or the blind
    // prompt's) box, and the advance is the renderer's own arithmetic. This is
    // what keeps a 5-digit score, a 4-digit chip total, a comma-grouped number or
    // a boss debuff line inside its art without a per-case length threshold.
    sp = 0;
    stk[sp++] = sb;
    while (sp > 0) {
        struct UINode *n = stk[--sp];
        if (n->visible)
            sidebar_fit_label(n);
        for (int i = n->child_count - 1; i >= 0; i--)
            stk[sp++] = n->children[i];
    }
    // ── Top-band slot entry offset (#1924) ──
    // The reference drops the blind widget in from 10 units (blind.lua:113) and
    // rises the shop sign from 15 (UI_definitions.lua:669), both anchored to
    // `row_blind`. Applied here rather than at build because this walk already
    // owns the geometry of every node in the band, per frame — the occupants are
    // all children of the same sidebar and the container types differ only in
    // parent, not in arrangement.
    //
    // One offset for the whole band, not one per occupant: they are mutually
    // exclusive, so the occupant that is current is the only one drawn, and a
    // per-occupant offset would have nothing to move.
    if (sb) {
        float entry_off = sidebar_slot_entry_offset(in_run ? SIDEBAR_SLOT_BLIND : SIDEBAR_SLOT_SHOP);
        // The offset has to reach every node that paints, not just the root: the
        // root is `no_fill`, so an offset on it moved nothing (#2470). The walk
        // above already visits the subtree, but this is a separate, explicit
        // pass so the rule reads as one statement — the whole panel moves
        // together, or none of it does.
        sp = 0;
        stk[sp++] = sb;
        while (sp > 0) {
            struct UINode *n = stk[--sp];
            n->anim_off_y = entry_off;
            for (int i = n->child_count - 1; i >= 0; i--)
                stk[sp++] = n->children[i];
        }
    }
}
// ─── Absolute declaration → container-relative placement (#2466) ────────────
// A zone table row states the rect the widget DRAWS at, in the documented
// screen frame. A container child states where it sits relative to its parent.
// Those are the same fact in two coordinate systems, and this is the one place
// the translation happens: the frame origin below is the sidebar's own, never a
// host's. Before this, the overlay rows carried a hand-subtracted `absolute - 4`
// (the origin a host spacer happened to establish), so cashout — which laid out
// at x=0 and patched its root afterwards — drew every widget 4px left.
static void sidebar_place_overlay(struct UINode *ov, float abs_x, float abs_y, float w, float h) {
    ov->min_w = w;
    ov->min_h = h;
    ov->off_x = abs_x - (float)SIDEBAR_X;
    ov->off_y = abs_y - (float)SIDEBAR_Y;
}

// ═══════════════════════════════════════════════════════════════
//  Unified Sidebar Builder — Single ZSTACK Path
// ═══════════════════════════════════════════════════════════════
// All text nodes are created unconditionally with userdata. The update function
// positions them each frame. The root's own paint hook draws the panel's art
// (#2467) — from this tree's walk, at this node's layer, not from a host call.
//
// Every variant is a ZSTACK: the widgets are declaratively placed by the zone
// tables, not stacked by flow. The shop used to choose a VBOX so its sign box
// could flex, but that one child inflated the root's layout-computed height past
// 272px and forced a post-layout cap in the host; the sign box is placed
// absolutely now, like every other child, so the root's height is its declared
// one on every host (#2466).
// ─── Phase (#2468) ──────────────────────────────────────────────────────────
//
// The derivation table lives here and nowhere else. A stage/sub-stage pair that
// no row mentions falls to the stage's default phase, so a new sub-stage cannot
// silently produce "no sidebar" — the failure mode this ticket removes.
SidebarPhase ui_sidebar_phase(void) {
    switch (g_game_state.stage_state.stage) {
    case GAME_STAGE_BLINDS:
        return SIDEBAR_PHASE_BLIND;
    case GAME_STAGE_SHOP:
        return SIDEBAR_PHASE_SHOP;
    case GAME_STAGE_INGAME:
        switch (g_game_state.stage_state.sub_stage) {
        case GAME_SUBSTAGE_INGAME_WON:
            return SIDEBAR_PHASE_CASHOUT;
        case GAME_SUBSTAGE_INGAME_WON_END:
        case GAME_SUBSTAGE_INGAME_LOST_END:
            // The end panels draw their own full-screen art; the run HUD is not
            // underneath them (#841).
            return SIDEBAR_PHASE_NONE;
        default:
            // Ordinary play, scoring, and every overlay drawn over it — pause,
            // run info, deck info. The overlay inherits the phase of the stage
            // it sits on, which is what makes the two pause entry paths agree.
            return SIDEBAR_PHASE_INGAME;
        }
    default:
        return SIDEBAR_PHASE_NONE;
    }
}

bool ui_sidebar_present(SidebarPhase phase) {
    return phase != SIDEBAR_PHASE_NONE;
}

// What the phase puts in the top band. The header choice is a property of the
// phase, not something a host passes in: the shop shows its sign, every other
// phase shows the blind box, and only the shop has a subtitle.
static SidebarSign sidebar_sign_for(SidebarPhase phase) {
    SidebarSign sign = {0};
    if (phase == SIDEBAR_PHASE_SHOP) {
        sign.kind = SIGN_KIND_SHOP;
        sign.spec.kind = SIGN_KIND_SHOP;
        sign.spec.tex_idx = SIDEBAR_TEX_SHOP_SIGN;
        sign.spec.frames = 4;
        sign.spec.frame_w = 113;
        sign.spec.frame_h = 57;
        sign.spec.ticks_per_frame = 18;
    }
    return sign;
}

void ui_build_sidebar(struct UINode *parent, SidebarPhase phase) {
    int is_shop = (phase == SIDEBAR_PHASE_SHOP);
    sidebar_blind_shade(0, &s_rail_border);
    // Set active sign from the phase (no caller supplies one any more).
    g_active_sidebar_sign = sidebar_sign_for(phase);
    g_active_sidebar_sign.host = NULL;
    // ═══ Sidebar Root — owns its frame ═══
    // The documented frame is SIDEBAR_X, SIDEBAR_Y, SIDEBAR_W, SIDEBAR_H. A host
    // hands this node a slot; the module states its own origin and extent, so an
    // hbox (which advances by min_w) leaves exactly the frame's footprint, and a
    // zstack (cashout) that offers the whole screen resolves the same rect. The
    // left margin IS the origin: ui_layout() adds it to the slot it is given.
    // min_w is therefore the footprint — origin plus width — not the panel width.
    struct UINode *sb = ui_zstack(SIDEBAR_X + SIDEBAR_W, SIDEBAR_H);
    sb->min_w = SIDEBAR_X + SIDEBAR_W;
    sb->min_h = SIDEBAR_H;
    sb->margin[3] = SIDEBAR_X;
    sb->margin[0] = SIDEBAR_Y;
    sb->no_fill = true;
    sb->color = COLOR_SIDEBAR_FILL;
    sb->layer = 2;
    // #2467: the panel owns its art's paint, at its own layer. ui_draw() runs
    // this at the node's place in the host tree, so a backdrop node before the
    // sidebar dims the panel and its value labels together (see
    // sidebar_paint_art()).
    sb->variant.draw_func = sidebar_paint_art;
    ui_set_id(sb, UI_ID_SIDEBAR_SHARED);
    // ═══ Band 3 — the blind body, or the shop's sign ═══
    // The band's rect is baked into the panel and never moves; what changes is its
    // OCCUPANT (§6.2 decision 2): the blind body while a blind is active, the sign
    // in the shop, nothing on blind select and cashout. Elements 2 and 23 are the
    // reference's tinted rows and element 5 the near-black box inside them.
    if (is_shop) {
        // The sign host (ID 510) and its subtitle, both absolute children of the
        // panel and both placed from the element table. Before this the sign lived
        // in a 118-wide vbox whose own origin was a literal 7 — the second place a
        // rect was assigned.
        SidebarElement se = {0};
        sidebar_element(-1, SIDEBAR_OV_SHOP_SIGN, &se);
        struct UINode *sign_box = ui_spacer(se.r.w, se.r.h);
        ui_set_id(sign_box, UI_ID_SIDEBAR_START + SIDEBAR_OV_SHOP_SIGN); // sign animation host
        sidebar_place_overlay(sign_box, se.r.x, se.r.y, se.r.w, se.r.h);
        ui_add_child(sb, sign_box);
        g_active_sidebar_sign.host = sign_box;
        // Subtitle (spec §3: gold). This whole branch is the shop, so the phase
        // already decided it — no second test of `is_shop`.
        sidebar_element(SIDEBAR_UD_SHOP_SUBTITLE, -1, &se);
        struct UINode *sub = ui_label("Improve your run!", COLOR_SIDEBAR_SIGN_GOLD, 1.0f);
        sub->userdata = SIDEBAR_UD_SHOP_SUBTITLE;
        sub->halign = UI_ALIGN_CENTER;
        sub->off_x = se.r.x - (float)SIDEBAR_X;
        sub->off_y = se.r.y - (float)SIDEBAR_Y;
        ui_add_child(sb, sub);
    } else {
        struct UINode *n;
        // Element 2 — the name strip, tinted by the blind (§6.3).
        SidebarElement se = {0};
        sidebar_element(SIDEBAR_UD_NAME_STRIP, -1, &se);
        n = ui_image(-1, 0, 0, se.r.w, se.r.h, se.r.w, se.r.h);
        n->userdata = SIDEBAR_UD_NAME_STRIP;
        n->color = COLOR_SIDEBAR_BLIND_TINT;
        n->visible = false;
        ui_add_child(sb, n);
        // Element 5 — the body: the blind container's fill. Created before the
        // icon so the icon and the text panel paint on top of it.
        sidebar_element(SIDEBAR_UD_INFO_BOX, -1, &se);
        n = ui_image(-1, 0, 0, se.r.w, se.r.h, se.r.w, se.r.h);
        n->userdata = SIDEBAR_UD_INFO_BOX;
        n->color = COLOR_SIDEBAR_BAND_BG;
        n->visible = false;
        ui_add_child(sb, n);
        // Element 23 — the icon field inside the body.
        sidebar_element(SIDEBAR_UD_SPRITE_ROW, -1, &se);
        n = ui_image(-1, 0, 0, se.r.w, se.r.h, se.r.w, se.r.h);
        n->userdata = SIDEBAR_UD_SPRITE_ROW;
        n->color = COLOR_SIDEBAR_FIELD;
        n->visible = false;
        ui_add_child(sb, n);
        // The text panel inside the body — "Score at least", the target, the reward.
        {
            SidebarElement tp = {0};
            sidebar_element(-1, SIDEBAR_OV_BLIND_TEXT, &tp);
            struct UINode *panel = ui_image(-1, 0, 0, tp.r.w, tp.r.h, tp.r.w, tp.r.h);
            ui_set_id(panel, UI_ID_SIDEBAR_START + SIDEBAR_OV_BLIND_TEXT);
            sidebar_place_overlay(panel, tp.r.x, tp.r.y, tp.r.w, tp.r.h);
            panel->color = COLOR_SIDEBAR_FIELD;
            panel->visible = false;
            ui_add_child(sb, panel);
        }
        // Element 4 — the badge, the reference's `object = G.GAME.blind`: the
        // blind's own sprite. Texture, sub-rect and scale are written per frame by
        // the update walk; no_fill so an unloaded atlas draws nothing rather than a
        // placeholder.
        sidebar_element(SIDEBAR_UD_BADGE, -1, &se);
        struct UINode *badge = ui_image(-1, 0, 0, se.r.w, se.r.h, se.r.w, se.r.h);
        badge->userdata = SIDEBAR_UD_BADGE;
        badge->no_fill = true;
        badge->visible = false;
        ui_add_child(sb, badge);
        // The name row (ud 3) and the target score (ud 4). On blind select these
        // two carry the "Choose your / next Blind" prompt instead, and the walk
        // gives them the band's prompt rows — the band keeps its rect either way.
        struct UINode *h1 = ui_label("", COLOR_WHITE, 0.7f);
        h1->userdata = 3;
        h1->halign = UI_ALIGN_CENTER;
        // §5.8: the reference's HUD_blind_name is rotate=true AND float=true
        // (UI_definitions.lua:1208) — the letters fan and drift.
        h1->text_effects = TEXT_EFFECT_FLOAT | TEXT_EFFECT_ROTATE;
        ui_set_font(h1, FONT_ROLE_LARGE);
        ui_add_child(sb, h1);
        struct UINode *h2 = ui_label("", COLOR_WHITE, 0.7f);
        h2->userdata = 4;
        h2->halign = UI_ALIGN_CENTER;
        ui_set_font(h2, FONT_ROLE_LARGE);
        ui_add_child(sb, h2);
        // "Score at least" (ud 25) and the reward line (ud 26) — the two
        // static/written-once labels of the reference's text column.
        struct UINode *atleast = ui_label("Score at least", COLOR_WHITE, 1.0f);
        atleast->userdata = 25;
        atleast->halign = UI_ALIGN_CENTER;
        ui_set_font(atleast, FONT_ROLE_TINY);
        atleast->visible = false;
        ui_add_child(sb, atleast);
        struct UINode *reward = ui_label("", COLOR_GOLD, 1.0f);
        reward->userdata = 26;
        reward->halign = UI_ALIGN_CENTER;
        ui_set_font(reward, FONT_ROLE_TINY);
        reward->visible = false;
        ui_add_child(sb, reward);
        // The debuff lines (ud 27/28) — `loc_debuff_lines[1..2]`. Created
        // unconditionally and hidden when the line does not exist, which is the
        // state every non-boss blind is in.
        for (int i = 0; i < 2; i++) {
            struct UINode *db = ui_label("", COLOR_WHITE, 1.0f);
            db->userdata = 27 + i;
            ui_set_font(db, FONT_ROLE_TINY);
            db->visible = false;
            ui_add_child(sb, db);
        }
    }

    // ═══ Score Panel ═══
    // Two labels that used to be one node (ud 6), #1769:
    //
    //   * "Round score" — the score capsule's own caption. It belongs in the
    //     score section and stays there: x=4..64, y=84..94, beside the score
    //     value at x=96 (the row the score value and its 62x17 art box
    //     occupy). Nothing about moving the hand name out of this row
    //     required losing this caption.
    //   * the hand name + level — moved to the empty band below the capsule
    //     (y=102..118) by the caller below, which is where it is legible at
    //     full size.
    // Element 6 — the score labels, text only, on two rows. The reference prints
    // "ROUND / SCORE" in a 32px column (sidebar.html's `.labels`), and a single
    // "Round score" line at MED 1.0 is ~60px: it overran the pill and the panel's
    // left edge in the first recording. Two rows are what the drawing actually
    // does, and each fits 30px at 0.85 without measurement.
    struct UINode *sl0 = ui_label("Round", COLOR_SIDEBAR_LABEL, 1.0f);
    sl0->userdata = SIDEBAR_UD_SCORE_LABELS;
    ui_set_font(sl0, FONT_ROLE_TINY);
    ui_add_child(sb, sl0);
    struct UINode *sl0b = ui_label("score", COLOR_SIDEBAR_LABEL, 1.0f);
    sl0b->userdata = SIDEBAR_UD_SCORE_LABELS_2;
    ui_set_font(sl0b, FONT_ROLE_TINY);
    ui_add_child(sb, sl0b);

    // ═══ Band 20 — the hand cluster, or the shop's next-blind preview ═══
    // §6.2: "In the shop, 20 holds the next-blind preview and 2 becomes the shop
    // sign." The phase picks the occupant; the band's rect is the same either way.
    // The hand cluster is not built in the shop at all — there is no hand in play,
    // and an element that is not in the phase's tree cannot be drawn at a stale
    // rect (the failure this file's single-table rule exists to prevent).
    if (!is_shop) {
        // Hand name + level (ud 6) — the live hand, in the band between the score
        // capsule and the chips/mult pills. The update walk writes the hand name
        // into it in every sub-stage, so the name is on screen while the hand
        // scores rather than reverting to a caption that describes nothing at that
        // moment. FONT_ROLE_MED (5x7) is kept: the wider band means the label
        // draws at ~1.0 instead of being shrunk to 0.55 to fit a 60px box.
        struct UINode *sl1 = ui_label("", COLOR_SIDEBAR_LABEL, 1.0f);
        sl1->userdata = 6;
        // §5.8 float — reference :1334 hand_name; the pulse is #1537's trigger
        sl1->text_effects = TEXT_EFFECT_FLOAT | TEXT_EFFECT_PULSE;
        ui_set_font(sl1, FONT_ROLE_MED);
        ui_add_child(sb, sl1);
    }
    // Score-row chip glyph — the run's stake, drawn from the chips.png atlas
    // (ud 2). Texture, sub-rect, tint and position are all written per frame by
    // ui_update_sidebar_data(), which is also where the node is hidden in the
    // shop; nothing here fixes them at build time.
    struct UINode *stake = ui_image(-1, 0, 0, CHIP_TEX_SIZE, CHIP_TEX_SIZE, 8, 8);
    stake->userdata = 2;
    ui_add_child(sb, stake);
    struct UINode *sv = ui_label("0", COLOR_WHITE, 1.0f);
    sv->userdata = 5;
    sv->text_effects = TEXT_EFFECT_FLOAT; // §5.8 float — reference :220 (running score value)
    sv->shadow_offset = 1;
    sv->shadow_color = 0x80000000;
    ui_set_font(sv, FONT_ROLE_LARGE);
    ui_add_child(sb, sv);
    if (is_shop) {
        // The blind the player is about to face: its name on the hand-name row and
        // its target on the value row. Both are table rows like the sign's
        // subtitle, so the geometry is still the table's.
        struct UINode *next_name = ui_label("", COLOR_WHITE, 1.0f);
        next_name->userdata = SIDEBAR_UD_SHOP_NEXT_BLIND;
        ui_set_font(next_name, FONT_ROLE_MED);
        ui_add_child(sb, next_name);
        struct UINode *next_score = ui_label("", COLOR_SIDEBAR_TARGET_RED, 1.0f);
        next_score->userdata = SIDEBAR_UD_SHOP_NEXT_SCORE;
        ui_set_font(next_score, FONT_ROLE_TINY);
        ui_add_child(sb, next_score);
    } else {
        // ═══ Chips & Mult Panel ═══
        // Chips value (centred in blue pill) + mult value (centred in red pill).
        // Accents per spec §6.3: chips #0099FF, mult #FF5555 (the §4 text hexes
        // are superseded — see colors.h).
        struct UINode *cb = ui_label("0", COLOR_SIDEBAR_CHIPS_TEXT, 1.0f);
        cb->userdata = 7;
        // #2817: the pill is FILLED with this same accent (see the overlay switch
        // below), so an accent label was a number drawn in its own background.
        // White plus a shadow is what the stat values under it already do.
        cb->text_color = COLOR_WHITE;
        cb->shadow_offset = 1;
        cb->shadow_color = 0x80000000;
        // §5.8 float — reference :1341 hand_chips (the number the eye reads); the
        // pulse is #1537's trigger, `pulse(0.5)` per letter
        cb->text_effects = TEXT_EFFECT_FLOAT | TEXT_EFFECT_PULSE;
        ui_set_font(cb, FONT_ROLE_LARGE);
        ui_add_child(sb, cb);
        struct UINode *mb = ui_label("0", COLOR_SIDEBAR_MULT_TEXT, 1.0f);
        mb->userdata = 8;
        mb->text_color = COLOR_WHITE; // #2817: legible on the accent pill
        mb->shadow_offset = 1;
        mb->shadow_color = 0x80000000;
        // §5.8 float — reference :1350 hand_mult; the pulse (0.3) is the port's,
        // for the third counter the sidebar shows
        mb->text_effects = TEXT_EFFECT_FLOAT | TEXT_EFFECT_PULSE;
        ui_set_font(mb, FONT_ROLE_LARGE);
        ui_add_child(sb, mb);
        // X separator glyph in the pillar between the pills (spec §2 Zone 3)
        struct UINode *xsep = ui_label("X", COLOR_WHITE, 1.0f);
        xsep->userdata = SIDEBAR_UD_X;
        ui_set_font(xsep, FONT_ROLE_TINY);
        ui_add_child(sb, xsep);
    }
    // ═══ Lower Panel — Buttons + Stat Tiles ═══
    // Button labels
    struct UINode *r1 = ui_label("Run", COLOR_WHITE, 1.0f);
    r1->userdata = 18;
    ui_set_font(r1, FONT_ROLE_TINY);
    ui_add_child(sb, r1);
    struct UINode *r2 = ui_label("Info", COLOR_WHITE, 1.0f);
    r2->userdata = 19;
    ui_set_font(r2, FONT_ROLE_TINY);
    ui_add_child(sb, r2);
    struct UINode *o1 = ui_label("Options", COLOR_WHITE, 1.0f);
    o1->userdata = 20;
    ui_set_font(o1, FONT_ROLE_TINY);
    ui_add_child(sb, o1);
    // Elements 26-30 — the value fields: the lighter surface each tile writes its
    // number on (§6.2 "2 px inset in their parent"). They are built BEFORE the
    // values on purpose: children paint in insertion order, and a field added after
    // its label covers it — the first recording showed exactly that, the counters
    // invisible behind their own fields.
    {
        static const int field_ids[] = {26, 27, 28, 29, 30};
        for (size_t i = 0; i < sizeof(field_ids) / sizeof(field_ids[0]); i++) {
            SidebarElement el = {0};
            sidebar_element(-1, field_ids[i], &el);
            struct UINode *f = ui_image(-1, 0, 0, el.r.w, el.r.h, el.r.w, el.r.h);
            f->color = COLOR_SIDEBAR_FIELD;
            sidebar_place_overlay(f, el.r.x, el.r.y, el.r.w, el.r.h);
            ui_set_id(f, UI_ID_SIDEBAR_START + field_ids[i]);
            ui_add_child(sb, f);
        }
    }
    // Stat values
    struct UINode *h_val = ui_label("4", COLOR_GAME_CHIPS, 1.0f);
    h_val->text_color = COLOR_WHITE;
    h_val->userdata = 9;
    h_val->shadow_offset = 1;
    h_val->shadow_color = 0x80000000;
    ui_set_font(h_val, FONT_ROLE_LARGE);
    ui_add_child(sb, h_val);
    struct UINode *d_val = ui_label("3", COLOR_GAME_MULT, 1.0f);
    d_val->text_color = COLOR_WHITE;
    d_val->userdata = 10;
    d_val->shadow_offset = 1;
    d_val->shadow_color = 0x80000000;
    ui_set_font(d_val, FONT_ROLE_LARGE);
    ui_add_child(sb, d_val);
    struct UINode *w_val = ui_label("$4", COLOR_SIDEBAR_MONEY_TEXT, 1.0f);
    w_val->userdata = 11;
    w_val->text_effects = TEXT_EFFECT_BUMP; // §5.8 bump — reference :1300 dollar_text_UI
    w_val->shadow_offset = 1;
    w_val->shadow_color = 0x80000000;
    ui_set_font(w_val, FONT_ROLE_LARGE);
    ui_add_child(sb, w_val);
    struct UINode *a_val =
        ui_label("1/8", COLOR_SIDEBAR_MONEY_TEXT, 1.0f); // §6.3: ante numerator shares the money accent
    a_val->userdata = 12;
    a_val->shadow_offset = 1;
    a_val->shadow_color = 0x80000000;
    ui_set_font(a_val, FONT_ROLE_LARGE);
    ui_add_child(sb, a_val);
    struct UINode *r_val = ui_label("1", COLOR_GAME_GOLD, 1.0f);
    r_val->userdata = 13;
    r_val->shadow_offset = 1;
    r_val->shadow_color = 0x80000000;
    ui_set_font(r_val, FONT_ROLE_LARGE);
    ui_add_child(sb, r_val);
    // ═══ Overlay nodes ═══
    // Two kinds, both placed from the element table: the ART spacers the panel's
    // paint hook finds by ID (sidebar_paint_art → draw_sidebar_widget_overlays),
    // and the value FIELDS, the lighter inner surface each tile writes its number
    // on (§6.2 "2 px inset in their parent"). The spacers are lookups, not
    // elements — no_fill, because the hook paints their pixels.
    {
        static const int art_ids[] = {
            SIDEBAR_OV_SCORE_PILL,
            SIDEBAR_OV_CHIPS_PILL,
            SIDEBAR_OV_MULT_PILL,
            SIDEBAR_OV_HAND_PILLAR,
            2,
            3,
            SIDEBAR_OV_HANDS_TILE,
            SIDEBAR_OV_DISCARDS_TILE,
            SIDEBAR_OV_WALLET_TILE,
            SIDEBAR_OV_ANTE_TILE,
            SIDEBAR_OV_ROUND_TILE,
        };
        for (size_t i = 0; i < sizeof(art_ids) / sizeof(art_ids[0]); i++) {
            // Band 20's art belongs to the hand cluster, so it is not in the
            // shop's tree either — the preview has no pills, and a leftover spacer
            // would paint a chips/mult block under the next-blind target.
            if (is_shop && (art_ids[i] == SIDEBAR_OV_CHIPS_PILL || art_ids[i] == SIDEBAR_OV_MULT_PILL ||
                            art_ids[i] == SIDEBAR_OV_HAND_PILLAR))
                continue;
            SidebarElement el = {0};
            sidebar_element(-1, art_ids[i], &el); // miss impossible: static table; the test locks every key
            struct UINode *ov = ui_spacer(el.r.w, el.r.h);
            sidebar_place_overlay(ov, el.r.x, el.r.y, el.r.w, el.r.h);
            ov->no_fill = true;
            // D1: the component path paints each overlay with the node's colour.
            switch (art_ids[i]) {
            case 2:
                ov->color = COLOR_BUTTON_RED; // Run Info
                break;
            case 3:
                ov->color = COLOR_BUTTON_ORANGE; // Options
                break;
            case SIDEBAR_OV_CHIPS_PILL:
                ov->color = COLOR_SIDEBAR_CHIPS_TEXT;
                break;
            case SIDEBAR_OV_MULT_PILL:
                ov->color = COLOR_SIDEBAR_MULT_TEXT;
                break;
            case SIDEBAR_OV_SCORE_PILL:
                // Transparent: the round-score value and stake sit on the band.
                ov->color = COLOR_SIDEBAR_BAND_BG;
                break;
            default:
                ov->color = COLOR_SIDEBAR_TILE; // stat tiles
                break;
            }
            ui_set_id(ov, UI_ID_SIDEBAR_START + art_ids[i]);
            ui_add_child(sb, ov);
        }
    }
    // ═══ Add to parent ═══
    ui_add_child(parent, sb);
}
