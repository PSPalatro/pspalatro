#include "global.h"
#include "ui/ui_screens.h"

static int inner_game_draw_offscreen_deck_info_rank_func(const void *a, const void *b) {
    struct Card *card_a = *((struct Card **)a);
    struct Card *card_b = *((struct Card **)b);

    if (card_a == NULL)
        return 1;
    if (card_b == NULL)
        return -1;

    int rank_a = card_is_stone(card_a) ? -1 : card_a->rank;
    int rank_b = card_is_stone(card_b) ? -1 : card_b->rank;

    return rank_b - rank_a;
}

void game_draw_offscreen_deck_info(void) {
    graphics_set_offscreen_render_target();

    graphics_draw_solid_quad(0, 0, DRAW_DECK_INFO_WIDTH, DRAW_DECK_INFO_HEIGHT, RGBA_TO_PSP(74, 86, 90, 255));
    graphics_draw_solid_quad(1, 1, DRAW_DECK_INFO_WIDTH - 2.0f, DRAW_DECK_INFO_HEIGHT - 2.0f,
                             RGBA_TO_PSP(43, 59, 65, 255));

    for (int i = 0; i < 4; i++) {
        g_game_state.deck_info.card_count[i] = 0;
    }

    for (int j = 0; j < CARD_RANK_COUNT; j++) {
        g_game_state.deck_info.rank_count[j] = 0;
        g_game_state.deck_info.effective_rank_count[j] = 0;
    }
    for (int j = 0; j < 4; j++) {
        g_game_state.deck_info.suit_count[j] = 0;
        g_game_state.deck_info.effective_suit_count[j] = 0;
    }

    g_game_state.deck_info.face_count = 0;
    g_game_state.deck_info.effective_face_count = 0;
    g_game_state.deck_info.number_count = 0;
    g_game_state.deck_info.effective_number_count = 0;

    for (int i = 0; i < (g_game_state.deck_info.partial ? g_game_state.current_deck.card_count
                                                        : g_game_state.full_deck.card_count);
         i++) {
        struct Card *card = g_game_state.full_deck.cards[i];
        if (g_game_state.deck_info.partial) {
            card = g_game_state.current_deck.cards[i];
        }

        for (int j = 0; j < CARD_RANK_COUNT; j++) {
            if (card->rank == j) {
                g_game_state.deck_info.rank_count[j]++;
            }

            if (game_util_is_card_rank(card, j)) {
                g_game_state.deck_info.effective_rank_count[j]++;
            }
        }

        for (int j = 0; j < 4; j++) {
            if (card->suit == j) {
                g_game_state.deck_info.suit_count[j]++;
            }

            if (game_util_is_card_suit(card, j)) {
                g_game_state.deck_info.effective_suit_count[j]++;
            }
        }

        if (card->rank == CARD_RANK_JACK || card->rank == CARD_RANK_QUEEN || card->rank == CARD_RANK_KING) {
            g_game_state.deck_info.face_count++;
        } else {
            g_game_state.deck_info.number_count++;
        }

        if (game_util_is_card_face(card)) {
            g_game_state.deck_info.effective_face_count++;
        } else {
            g_game_state.deck_info.effective_number_count++;
        }
    }

    for (int i = 0; i < g_game_state.full_deck.card_count; i++) {
        struct Card *card = g_game_state.full_deck.cards[i];

        // ponytail: deck-info is a view — clamp per-suit count so draw[]
        // (sized DECK_INFO_MAX_SUIT_CARDS) can never overflow. Cards beyond
        // the cap stay in the deck and play normally, just don't render here.
        if (g_game_state.deck_info.card_count[card->suit] >= DECK_INFO_MAX_SUIT_CARDS)
            continue;

        g_game_state.deck_info.cards[card->suit][g_game_state.deck_info.card_count[card->suit]] = card;
        g_game_state.deck_info.card_count[card->suit]++;
    }

    for (int i = 0; i < 4; i++) {
        qsort((void *)(g_game_state.deck_info.cards[i]), g_game_state.deck_info.card_count[i], sizeof(struct Card *),
              inner_game_draw_offscreen_deck_info_rank_func);
    }

    bool in_current_deck = false;

    g_freeze_cards = true;

    for (int i = 0; i < 4; i++) {
        for (int j = 0; j < g_game_state.deck_info.card_count[i]; j++) {
            struct Card *card = g_game_state.deck_info.cards[i][j];
            struct DrawObject *draw = &(g_game_state.deck_info.draw[i][j]);
            game_init_draw_object(draw);
            // #2877 (variant B): each suit row is an overlapping hand; the row's
            // span is centred in the card area so a suit that lost cards to a
            // tarot keeps the same axis, and the four rows are centred in the body.
            draw->x = deck_info_card_x(g_game_state.deck_info.card_count[i], j);
            draw->y = deck_info_row_y(i);
            // the card is drawn at CARD_WIDTH x CARD_HEIGHT, so scale it to fit the
            // slot on BOTH axes — width alone leaves it 1.2 px too tall per row.
            {
                float sw = DRAW_DECK_INFO_CARD_W / (float)CARD_WIDTH;
                float sh = DRAW_DECK_INFO_CARD_H / (float)CARD_HEIGHT;
                draw->scale = sw < sh ? sw : sh;
            }

            game_draw_card(card, draw);

            in_current_deck = false;
            for (int w = 0; w < g_game_state.current_deck.card_count; w++) {
                if (g_game_state.current_deck.cards[w] == card) {
                    in_current_deck = true;
                    break;
                }
            }

            g_game_state.deck_info.in_current_deck[i][j] = in_current_deck;

            if (g_game_state.deck_info.partial && !in_current_deck) {
                graphics_set_texture(g_tex_handles[TEX_ENHANCERS], GRAPHICS_TEXTURE_FILTER_LINEAR);
                graphics_draw_quad(draw->x, draw->y, DRAW_DECK_INFO_CARD_W, DRAW_DECK_INFO_CARD_H,
                                   (float)g_enhancement_tex_coords[CARD_ENHANCEMENT_NONE].x,
                                   (float)g_enhancement_tex_coords[CARD_ENHANCEMENT_NONE].y, (float)TEXTURE_CARD_WIDTH,
                                   (float)TEXTURE_CARD_HEIGHT, RGBA_TO_PSP(255, 255, 255, 192) & COLOR_DARK_GREY);
            }

            draw->x += (SCREEN_WIDTH - DRAW_DECK_INFO_WIDTH) / 2.0f;
            draw->y += (SCREEN_HEIGHT - DRAW_DECK_INFO_HEIGHT) / 2.0f;
        }
    }

    graphics_unset_offscreen_render_target();
}

// void game_draw_deck_draw_cards()
// {
//     float left = (SCREEN_WIDTH - DRAW_DECK_INFO_WIDTH) / 2.0f;
//     float top = (SCREEN_HEIGHT - DRAW_DECK_INFO_HEIGHT) / 2.0f;

//     graphics_draw_solid_quad(left + 0, top + 0, DRAW_DECK_INFO_WIDTH, DRAW_DECK_INFO_HEIGHT, COLOR_DARK_GREY_2);
//     graphics_draw_solid_quad(left + 2, top + 2, DRAW_DECK_INFO_WIDTH - 4.0f, DRAW_DECK_INFO_HEIGHT - 4.0f,
//     COLOR_DARK_GREY);

//     for (int i = 0; i < 4; i++)
//     {
//         for (int j = 0; j < g_game_state.deck_info.card_count[i]; j++)
//         {
//             struct Card *card = g_game_state.deck_info.cards[i][j];
//             struct DrawObject *draw = &(g_game_state.deck_info.draw[i][j]);

//             game_draw_card(card, draw);

//             if (g_game_state.deck_info.partial && !g_game_state.deck_info.in_current_deck[i][j])
//             {
//                 graphics_set_texture(tex_enhancers, GRAPHICS_TEXTURE_FILTER_LINEAR);
//                 graphics_draw_quad(draw->x, draw->y, CARD_WIDTH, CARD_HEIGHT,
//                 g_enhancement_tex_coords[CARD_ENHANCEMENT_NONE].x, g_enhancement_tex_coords[CARD_ENHANCEMENT_NONE].y,
//                 TEXTURE_CARD_WIDTH, TEXTURE_CARD_HEIGHT, RGBA_TO_PSP(255, 255, 255, 192) & COLOR_DARK_GREY);
//             }
//         }
//     }
// }

static int deck_info_suit_asset(int suit) {
    // UI_ASSETS suit icons sit at 4..7 in the swap order the old panel used.
    int asset = suit + 4;
    if (asset == 5)
        asset = 6;
    else if (asset == 6)
        asset = 5;
    return asset;
}

void game_draw_deck_info(void) {
    char str[64];

    ui_create_subpage_draw(NULL);

    float left = (SCREEN_WIDTH - DRAW_DECK_INFO_WIDTH) / 2.0f;
    float top = (SCREEN_HEIGHT - DRAW_DECK_INFO_HEIGHT) / 2.0f;

    // #2550/#2877 (variant B): the deck preview covers the whole screen; the
    // panel holds a header and four overlapping suit rows instead of side stats.
    graphics_draw_solid_quad(0.0f, 0.0f, SCREEN_WIDTH, SCREEN_HEIGHT, COLOR_DARK_GREY_2);
    graphics_draw_solid_quad(2.0f, 2.0f, SCREEN_WIDTH - 4.0f, SCREEN_HEIGHT - 4.0f, COLOR_DARK_GREY);

    graphics_set_texture(-2, 0);
    graphics_draw_quad(left, top, DRAW_DECK_INFO_WIDTH, DRAW_DECK_INFO_HEIGHT, 0, 0, DRAW_DECK_INFO_WIDTH,
                       DRAW_DECK_INFO_HEIGHT, COLOR_WHITE);

    // ── Header: title, mode/status, total, per-suit counts, rule ─────────────
    graphics_draw_text(g_font_slots[FONT_ROLE_LARGE], "DECK", left + 28.0f, top + 5.0f, 1.0f, COLOR_GOLD);
    snprintf(str, sizeof(str), "%s · %s", g_game_state.deck_info.partial ? "Remaining" : "Full",
             g_game_state.deck_info.effective ? "Effective" : "Base");
    graphics_draw_text(g_font_slots[FONT_ROLE_BODY], str, left + 86.0f, top + 9.0f, 0.65f,
                       g_game_state.deck_info.effective ? COLOR_LIGHT_BLUE : COLOR_LIGHT_GREY);
    int total_cards =
        g_game_state.deck_info.partial ? g_game_state.current_deck.card_count : g_game_state.full_deck.card_count;
    snprintf(str, sizeof(str), "%d cards", total_cards);
    graphics_draw_text_center(g_font_slots[FONT_ROLE_BODY], str, left + 385.0f, top + 10.0f, 0.7f, COLOR_WHITE);

    graphics_set_texture(g_tex_handles[TEX_UI_ASSETS], GRAPHICS_TEXTURE_FILTER_NEAREST);
    for (int i = 0; i < 4; i++) {
        float cx = left + 28.0f + (float)i * 96.0f;
        int asset = deck_info_suit_asset(i);
        graphics_draw_quad(cx, top + 28.0f, 12.0f, 12.0f, g_ui_assets_tex_coords[asset].x,
                           g_ui_assets_tex_coords[asset].y, 18.0f, 18.0f, COLOR_WHITE);
        int count = g_game_state.deck_info.effective ? g_game_state.deck_info.effective_suit_count[i]
                                                     : g_game_state.deck_info.suit_count[i];
        snprintf(str, sizeof(str), "%d", count);
        graphics_draw_text(g_font_slots[FONT_ROLE_BODY], str, cx + 15.0f, top + 27.0f, 0.65f,
                           g_game_state.deck_info.effective ? COLOR_LIGHT_BLUE : COLOR_WHITE);
    }
    graphics_set_no_texture();
    graphics_draw_solid_quad(left + 28.0f, top + 52.0f, 384.0f, 1.0f, RGBA_TO_PSP(60, 74, 79, 255));

    // Suit icons in the left gutter of each overlapping row.
    graphics_set_texture(g_tex_handles[TEX_UI_ASSETS], GRAPHICS_TEXTURE_FILTER_NEAREST);
    for (int i = 0; i < DECK_INFO_ROW_COUNT; i++) {
        int asset = deck_info_suit_asset(i);
        graphics_draw_quad(left + deck_info_label_x(), top + deck_info_row_y(i) + (DECK_INFO_CARD_H - 12.0f) * 0.5f,
                           12.0f, 12.0f, g_ui_assets_tex_coords[asset].x, g_ui_assets_tex_coords[asset].y, 18.0f, 18.0f,
                           COLOR_WHITE);
    }
    graphics_set_no_texture();

    // Footer: focused card name (or controls hint) + Close button out of the grid.
    if (g_game_state.deck_info.current_card_x >= 0 && g_game_state.deck_info.current_card_y >= 0 &&
        g_game_state.deck_info.current_card_x < DECK_INFO_MAX_SUIT_CARDS) {
        char cardname[64];
        game_set_card_name(&g_game_state.deck_info.current_card, cardname, sizeof(cardname));
        snprintf(str, sizeof(str), "Selected: %s", cardname);
    } else {
        snprintf(str, sizeof(str), "L/R view · D-pad select · O close");
    }
    graphics_draw_text(g_font_slots[FONT_ROLE_BODY], str, left + 28.0f, top + 236.0f, 0.6f, COLOR_LIGHT_GREY);

    float close_x = left + 362.0f;
    float close_y = top + 231.0f;
    if (g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_DECK_INFO_CLOSE)
        graphics_draw_solid_quad(close_x - 2.0f, close_y - 2.0f, 54.0f, 19.0f, COLOR_WHITE);
    graphics_draw_solid_quad(close_x, close_y, 50.0f, 15.0f, COLOR_RED_BUTTON);
    graphics_draw_text_center(g_font_slots[FONT_ROLE_BODY], "Close", close_x + 25.0f, close_y + 5.0f, 0.65f,
                              COLOR_WHITE);

    if (g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_DECK_INFO_CARD) {
        g_freeze_cards = true;
        game_draw_card(&g_game_state.deck_info.current_card, NULL);
        if (g_game_state.deck_info.partial &&
            !g_game_state.deck_info
                 .in_current_deck[g_game_state.deck_info.current_card_y][g_game_state.deck_info.current_card_x]) {
            graphics_set_texture(g_tex_handles[TEX_ENHANCERS], GRAPHICS_TEXTURE_FILTER_LINEAR);
            graphics_draw_quad(g_game_state.deck_info.current_card.draw.x, g_game_state.deck_info.current_card.draw.y,
                               DRAW_DECK_INFO_CARD_W, DRAW_DECK_INFO_CARD_H,
                               (float)g_enhancement_tex_coords[CARD_ENHANCEMENT_NONE].x,
                               (float)g_enhancement_tex_coords[CARD_ENHANCEMENT_NONE].y, (float)TEXTURE_CARD_WIDTH,
                               (float)TEXTURE_CARD_HEIGHT, RGBA_TO_PSP(255, 255, 255, 192) & COLOR_DARK_GREY);
        }
        {
            struct DrawObject *d = &(g_game_state.deck_info.current_card.draw);
            graphics_draw_rect_outline(d->x - 3.0f, d->y - 3.0f, DRAW_DECK_INFO_CARD_W + 6.0f,
                                       DRAW_DECK_INFO_CARD_H + 6.0f, 2.0f, COLOR_WHITE);
        }
        {
            struct Card *card = &g_game_state.deck_info.current_card;
            int line_count = 1;
            if (card->extra_chips > 0)
                line_count++;
            if (card->enhancement != CARD_ENHANCEMENT_NONE && card->enhancement != CARD_ENHANCEMENT_STONE)
                line_count++;
            if (card->edition != CARD_EDITION_BASE)
                line_count++;
            float ch_left = card->draw.x - CARD_HINT_WIDTH / 2.0f + DRAW_DECK_INFO_CARD_W / 2.0f;
            if (ch_left > SCREEN_WIDTH - CARD_HINT_WIDTH)
                ch_left = SCREEN_WIDTH - CARD_HINT_WIDTH;
            float ch_height = CARD_HINT_MIN_HEIGHT + 8.0f * line_count;
            float ch_top = card->draw.y - ch_height - 4.0f;
            if (ch_top < 2.0f)
                ch_top = card->draw.y + DRAW_DECK_INFO_CARD_H + 4.0f;
            if (ch_top + ch_height > SCREEN_HEIGHT - 2.0f)
                ch_top = card->draw.y - ch_height - 4.0f;
            if (ch_top < 2.0f)
                ch_top = 2.0f;
            {
                int rr = g_tex_handles[TEX_ROUNDED_RECT_WHITE];
                if (rr >= 0) {
                    graphics_draw_9slice(rr, ch_left, ch_top, CARD_HINT_WIDTH, ch_height, UI_RADIUS_CONTROL,
                                         RGBA_TO_PSP(40, 32, 32, 255));
                    graphics_draw_rect_outline(ch_left + 1.0f, ch_top + 1.0f, CARD_HINT_WIDTH - 2.0f, ch_height - 2.0f,
                                               1.0f, RGBA_TO_PSP(255, 255, 255, 80));
                } else {
                    graphics_set_no_texture();
                    graphics_draw_quad(ch_left, ch_top, CARD_HINT_WIDTH, ch_height, 0, 0, 0, 0,
                                       RGBA_TO_PSP(40, 32, 32, 255));
                }
                graphics_set_no_texture();
            }
            char hstr[64];
            game_set_card_name(card, hstr, sizeof(hstr));
            graphics_draw_text_center(g_font_slots[FONT_ROLE_BODY], hstr, ch_left + CARD_HINT_WIDTH / 2.0f,
                                      ch_top + 10.0f, 1.0f, COLOR_WHITE);
            snprintf(hstr, sizeof(hstr), "#3+%d#- chips", game_util_get_card_original_chips(card));
            float text_y = ch_top + 14.0f + 12.0f;
            graphics_draw_text_formatted_center(g_font_slots[FONT_ROLE_BODY], hstr, NULL,
                                                ch_left + CARD_HINT_WIDTH / 2.0f, text_y, 1.0f, COLOR_WHITE);
            text_y += 8.0f;
            if (card->extra_chips > 0) {
                snprintf(hstr, sizeof(hstr), "#3+%d#- extra chips", card->extra_chips);
                graphics_draw_text_formatted_center(g_font_slots[FONT_ROLE_BODY], hstr, NULL,
                                                    ch_left + CARD_HINT_WIDTH / 2.0f, text_y, 1.0f, COLOR_WHITE);
                text_y += 8.0f;
            }
            if (card->enhancement != CARD_ENHANCEMENT_NONE && card->enhancement != CARD_ENHANCEMENT_STONE) {
                graphics_draw_text_formatted_center(g_font_slots[FONT_ROLE_BODY], g_enhancement_hint[card->enhancement],
                                                    NULL, ch_left + CARD_HINT_WIDTH / 2.0f, text_y, 1.0f, COLOR_WHITE);
                text_y += 8.0f;
            }
            if (card->edition != CARD_EDITION_BASE) {
                graphics_draw_text_formatted_center(g_font_slots[FONT_ROLE_BODY], g_edition_hint[card->edition], NULL,
                                                    ch_left + CARD_HINT_WIDTH / 2.0f, text_y, 1.0f, COLOR_WHITE);
            }
        }
    }
}
