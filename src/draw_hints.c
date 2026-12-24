#include "global.h"

// #2766: hint bodies are the Atari small font at 1.0 — a 7 px line that is
// crisp because it is never scaled. They used to be the 6x11 body font at a
// fixed 8 px pitch, so an 11 px line overlapped the next by 3 px: the text ran
// into itself, which is what "never very readable" was. The title keeps the
// body font for hierarchy.
#define HINT_BODY_FONT g_font_slots[FONT_ROLE_TINY]
#define HINT_LINE_PITCH 9.0f
#define HINT_TITLE_Y 9.0f
#define HINT_FIRST_LINE_Y 19.0f
#define HINT_HEIGHT(n) (20.0f + HINT_LINE_PITCH * (float)(n))

// #837: dark 9-slice tooltip panel (Balatro style) — replaces the old
// plain white boxes. TEX_ROUNDED_RECT_WHITE is an opaque rounded-rect
// texture tinted dark here; falls back to a solid dark quad.
static void draw_hint_panel(float left, float top, float width, float height) {
    int rr = g_tex_handles[TEX_ROUNDED_RECT_WHITE];
    if (rr >= 0) {
        graphics_draw_9slice(rr, left, top, width, height, UI_RADIUS_CONTROL, RGBA_TO_PSP(40, 32, 32, 255));
        // 1px soft border so the dark panel reads against dark backdrops
        graphics_draw_rect_outline(left + 1.0f, top + 1.0f, width - 2.0f, height - 2.0f, 1.0f,
                                   RGBA_TO_PSP(255, 255, 255, 80));
    } else {
        graphics_set_no_texture();
        graphics_draw_quad(left, top, width, height, 0, 0, 0, 0, RGBA_TO_PSP(40, 32, 32, 255));
    }
    graphics_set_no_texture();
}

// #2784: the card the hint belongs to may be drawn at a booster/zoom scale;
// its rendered height is the base times draw->scale.
static float hint_card_h(const struct DrawObject *draw) {
    float s = draw ? draw->scale : 1.0f;
    if (s <= 0.0f)
        s = 1.0f;
    return CARD_HEIGHT * s;
}

void game_draw_card_hint(struct Card *card) {
    if (card == NULL)
        return;
    int line_count = 1;
    if (card->extra_chips > 0)
        line_count++;
    if (card->enhancement != CARD_ENHANCEMENT_NONE && card->enhancement != CARD_ENHANCEMENT_STONE)
        line_count++;
    if (card->edition != CARD_EDITION_BASE)
        line_count++;

    float left = card->draw.x - CARD_HINT_WIDTH / 2.0f + CARD_WIDTH / 2.0f;
    if (left > SCREEN_WIDTH - CARD_HINT_WIDTH) {
        left = SCREEN_WIDTH - CARD_HINT_WIDTH;
    }
    float height = HINT_HEIGHT(line_count);
    float card_h = hint_card_h(&card->draw);
    float delta = card_h - CARD_HEIGHT;
    float top = card->draw.y - delta / 2.0f - height - 4.0f;
    if (top < 0.0f) {
        top = card->draw.y + CARD_HEIGHT + delta / 2.0f + 4.0f;
    }
    draw_hint_panel(left, top, CARD_HINT_WIDTH, height);

    char str[64];
    game_set_card_name(card, str, sizeof(str));
    graphics_draw_text_center(g_font_slots[FONT_ROLE_BODY], str, left + CARD_HINT_WIDTH / 2.0f, top + 10.0f, 1.0f,
                              COLOR_WHITE);

    snprintf(str, sizeof(str), "#3+%d#- chips", game_util_get_card_original_chips(card));
    float text_y = top + HINT_FIRST_LINE_Y;
    graphics_draw_text_formatted_center(HINT_BODY_FONT, str, NULL, left + CARD_HINT_WIDTH / 2.0f, text_y, 1.0f,
                                        COLOR_WHITE);
    text_y += HINT_LINE_PITCH;

    if (card->extra_chips > 0) {
        snprintf(str, sizeof(str), "#3+%d#- extra chips", card->extra_chips);
        graphics_draw_text_formatted_center(HINT_BODY_FONT, str, NULL, left + CARD_HINT_WIDTH / 2.0f, text_y, 1.0f,
                                            COLOR_WHITE);
        text_y += HINT_LINE_PITCH;
    }

    if (card->enhancement != CARD_ENHANCEMENT_NONE && card->enhancement != CARD_ENHANCEMENT_STONE) {
        graphics_draw_text_formatted_center(HINT_BODY_FONT, g_enhancement_hint[card->enhancement], NULL,
                                            left + CARD_HINT_WIDTH / 2.0f, text_y, 1.0f, COLOR_WHITE);
        text_y += HINT_LINE_PITCH;
    }

    if (card->edition != CARD_EDITION_BASE) {
        graphics_draw_text_formatted_center(HINT_BODY_FONT, g_edition_hint[card->edition], NULL,
                                            left + CARD_HINT_WIDTH / 2.0f, text_y, 1.0f, COLOR_WHITE);
    }
}

// ── Generic hint box draw ────────────────────────────────────────
enum HintSide { HINT_SIDE_BELOW = 0, HINT_SIDE_ABOVE };

typedef struct {
    float top, left;
} HintBox;

static HintBox game_draw_hint(float draw_x, float draw_y, float card_h, const char *title, const char **lines,
                              int count, void *context, bool use_formatted, enum HintSide side, float total_height,
                              float flip_offset, float left_min_x, bool left_clamp_max) {
    float left = draw_x - CARD_HINT_WIDTH / 2.0f + CARD_WIDTH / 2.0f;
    if (left_clamp_max && left > SCREEN_WIDTH - CARD_HINT_WIDTH)
        left = SCREEN_WIDTH - CARD_HINT_WIDTH;
    if (left < left_min_x)
        left = left_min_x;
    // PSP-162: never let the tooltip extend behind the sidebar (122px from left)
    if (left < SIDEBAR_X + SIDEBAR_W)
        left = SIDEBAR_X + SIDEBAR_W;

    // #2784: the card renderer centres a scaled card on draw_y, so the panel
    // must clear the scaled top/bottom, not the 34x46 base.
    float delta = card_h - CARD_HEIGHT;
    float above = draw_y - delta / 2.0f - total_height - 4.0f;
    float below = draw_y + CARD_HEIGHT + delta / 2.0f + 4.0f;
    float top;
    if (side == HINT_SIDE_ABOVE) {
        top = above;
        if (top < 0)
            top = below;
    } else {
        top = below;
        if (top + total_height > SCREEN_HEIGHT)
            top = draw_y - delta / 2.0f - total_height - flip_offset;
    }

    draw_hint_panel(left, top, CARD_HINT_WIDTH, total_height);

    graphics_draw_text_center(g_font_slots[FONT_ROLE_BODY], title, left + CARD_HINT_WIDTH / 2.0f, top + HINT_TITLE_Y,
                              1.0f, COLOR_WHITE);

    for (int i = 0; i < count; i++) {
        float y = top + HINT_FIRST_LINE_Y + (HINT_LINE_PITCH * (float)i);
        if (use_formatted)
            graphics_draw_text_formatted_center(HINT_BODY_FONT, lines[i], context, left + CARD_HINT_WIDTH / 2.0f, y,
                                                1.0f, COLOR_WHITE);
        else
            graphics_draw_text_center(HINT_BODY_FONT, lines[i], left + CARD_HINT_WIDTH / 2.0f, y, 1.0f, COLOR_WHITE);
    }

    return (HintBox){.top = top, .left = left};
}

// ── Joker post-hint extras (edition/eternal/rarity) ──────────────
static void draw_joker_extras(struct Joker *joker, float top, float left, int hint_count) {
    float cy = top + HINT_FIRST_LINE_Y + (HINT_LINE_PITCH * (float)hint_count);
    if (joker->edition != CARD_EDITION_BASE) {
        graphics_draw_text_formatted_center(HINT_BODY_FONT, g_edition_hint[joker->edition], NULL,
                                            left + CARD_HINT_WIDTH / 2.0f, cy, 1.0f, COLOR_WHITE);
        cy += HINT_LINE_PITCH;
    }
    if (joker->eternal) {
        graphics_draw_text_center(HINT_BODY_FONT, "Eternal", left + CARD_HINT_WIDTH / 2.0f, cy, 1.0f, COLOR_WHITE);
        cy += HINT_LINE_PITCH;
    }
    graphics_draw_text_formatted_center(HINT_BODY_FONT, g_rarity_hint[g_joker_types[joker->type].rarity], NULL,
                                        left + CARD_HINT_WIDTH / 2.0f, cy, 1.0f, COLOR_WHITE);
}

// ── Per-type hint wrappers ───────────────────────────────────────

void game_draw_joker_hint(struct Joker *joker) {
    int n = 0;
    for (int i = HINT_JOKER_TYPE_LENGTH - 1; i >= 0; i--)
        if (g_joker_types[joker->type].hint_lines[i][0] != '\0') {
            n = i + 1;
            break;
        }
    float eh = (joker->edition != CARD_EDITION_BASE ? 10.0f : 0.0f);
    HintBox hb = game_draw_hint(joker->draw.x, joker->draw.y, hint_card_h(&joker->draw),
                                g_joker_types[joker->type].name, (const char **)g_joker_types[joker->type].hint_lines,
                                n, (void *)joker, true, HINT_SIDE_BELOW, HINT_HEIGHT(n) + eh, -4.0f, CANVAS_X, true);
    draw_joker_extras(joker, hb.top, hb.left, n);
}

void game_draw_spectral_hint(struct Spectral *spectral) {
    int n = 0;
    for (int i = HINT_SPECTRAL_TYPE_LENGTH - 1; i >= 0; i--)
        if (g_spectral_types[spectral->type].hint_lines[i][0] != '\0') {
            n = i + 1;
            break;
        }
    game_draw_hint(spectral->draw.x, spectral->draw.y, hint_card_h(&spectral->draw),
                   g_spectral_types[spectral->type].name, (const char **)g_spectral_types[spectral->type].hint_lines, n,
                   (void *)spectral, true, HINT_SIDE_BELOW, HINT_HEIGHT(n), -4.0f, 0.0f, true);
}

void game_draw_tarot_hint(struct Tarot *tarot) {
    int n = 0;
    for (int i = HINT_TAROT_TYPE_LENGTH - 1; i >= 0; i--)
        if (g_tarot_types[tarot->type].hint_lines[i][0] != '\0') {
            n = i + 1;
            break;
        }
    game_draw_hint(tarot->draw.x, tarot->draw.y, hint_card_h(&tarot->draw), g_tarot_types[tarot->type].name,
                   (const char **)g_tarot_types[tarot->type].hint_lines, n, (void *)tarot, true, HINT_SIDE_BELOW,
                   HINT_HEIGHT(n), -4.0f, 0.0f, true);
}

void game_draw_planet_hint(struct Planet *planet) {
    struct PlanetType *pt = &g_planet_types[planet->type];
    char buf[4][64];
    const char *pl[4];
    int ci = 0;
    snprintf(buf[ci], sizeof(buf[ci]), "[lvl.%d] Level Up", g_game_state.poker_hands.poker_hand_level[pt->poker_hand]);
    pl[ci] = buf[ci];
    ci++;
    snprintf(buf[ci], sizeof(buf[ci]), "#5%s", g_poker_hand_names[pt->poker_hand]);
    pl[ci] = buf[ci];
    ci++;
    snprintf(buf[ci], sizeof(buf[ci]), "#2+%d#- Mult and", pt->mult);
    pl[ci] = buf[ci];
    ci++;
    snprintf(buf[ci], sizeof(buf[ci]), "#3+%d#- chips", pt->chips);
    pl[ci] = buf[ci];
    ci++;
    game_draw_hint(planet->draw.x, planet->draw.y, hint_card_h(&planet->draw), pt->name, pl, 4, NULL, true,
                   HINT_SIDE_BELOW, HINT_HEIGHT(4), -4.0f, 0.0f, true);
}

void game_draw_booster_hint(struct BoosterPack *booster) {
    struct BoosterPackType *bt = &(g_booster_types[booster->type][booster->size][booster->image]);
    int n = 0;
    for (int i = HINT_BOOSTER_TYPE_LENGTH - 1; i >= 0; i--)
        if (bt->hint_lines[i][0] != '\0') {
            n = i + 1;
            break;
        }
    game_draw_hint(booster->draw.x, booster->draw.y, hint_card_h(&booster->draw), bt->name,
                   (const char **)bt->hint_lines, n, NULL, true, HINT_SIDE_BELOW, HINT_HEIGHT(n), -14.0f, 0.0f, false);
}

void game_draw_voucher_hint(struct Voucher *voucher) {
    struct VoucherType *vt = &g_voucher_types[voucher->type];
    int n = 0;
    for (int i = 0; i < HINT_VOUCHER_TYPE_LENGTH; i++)
        if (vt->hint_lines[i] && strlen(vt->hint_lines[i]) > 0)
            n++;
    game_draw_hint(voucher->draw.x, voucher->draw.y, hint_card_h(&voucher->draw), vt->name, vt->hint_lines, n, NULL,
                   false, HINT_SIDE_ABOVE, HINT_HEIGHT(n) + 10.0f, -4.0f, 0.0f, true);
}

// #2964: tag popup for the focused awarded tag (blind select) or collected tag
// (in-game deck focus). Same dark hint panel as the other tooltips; the
// reference hides this in Tag:generate_UI hover (tag.lua:513-527).
void game_draw_tag_hint_at(float icon_x, float icon_y, int tag_type) {
    if (tag_type < 0 || tag_type >= TAG_TYPE_COUNT)
        return;
    const char *title = tag_get_name(tag_type);
    const char *desc = tag_get_description(tag_type);
    if (!title || !title[0])
        return;

    char wrapped[4][40];
    int n = 0;
    const char *p = desc ? desc : "";
    while (*p && n < 4) {
        while (*p == ' ')
            p++;
        if (!*p)
            break;
        int len = 0;
        int last_space = -1;
        while (p[len] && len < 36) {
            if (p[len] == ' ')
                last_space = len;
            len++;
        }
        if (p[len] && last_space > 0)
            len = last_space;
        int copy = len < 39 ? len : 39;
        memcpy(wrapped[n], p, (size_t)copy);
        wrapped[n][copy] = '\0';
        while (copy > 0 && wrapped[n][copy - 1] == ' ')
            wrapped[n][--copy] = '\0';
        n++;
        p += len;
    }
    const char *lines[4];
    for (int i = 0; i < n; i++)
        lines[i] = wrapped[i];

    float total_h = HINT_HEIGHT(n);
    float left = icon_x + 6.0f;
    if (left + CARD_HINT_WIDTH > SCREEN_WIDTH - 4.0f)
        left = SCREEN_WIDTH - CARD_HINT_WIDTH - 4.0f;
    if (left < SIDEBAR_X + SIDEBAR_W)
        left = SIDEBAR_X + SIDEBAR_W;
    float top = icon_y - total_h - 6.0f;
    if (top < 2.0f)
        top = icon_y + 18.0f;

    draw_hint_panel(left, top, CARD_HINT_WIDTH, total_h);
    graphics_draw_text_center(g_font_slots[FONT_ROLE_BODY], title, left + CARD_HINT_WIDTH / 2.0f, top + HINT_TITLE_Y,
                              1.0f, COLOR_WHITE);
    for (int i = 0; i < n; i++)
        graphics_draw_text_center(HINT_BODY_FONT, lines[i], left + CARD_HINT_WIDTH / 2.0f,
                                  top + HINT_FIRST_LINE_Y + HINT_LINE_PITCH * (float)i, 1.0f, COLOR_WHITE);
}
