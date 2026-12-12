#include "global.h"
#include "ui/ui_screens.h"

static int inner_game_draw_offscreen_deck_info_rank_func(const void *a, const void *b)
{
    struct Card *card_a = *((struct Card **)a);
    struct Card *card_b = *((struct Card **)b);

    if (card_a == NULL) return 1;
    if (card_b == NULL) return -1;

    int rank_a = card_is_stone(card_a) ? -1 : card_a->rank;
    int rank_b = card_is_stone(card_b) ? -1 : card_b->rank;

    return rank_b - rank_a;
}

void game_draw_offscreen_deck_info(void) {
    graphics_set_offscreen_render_target();

    graphics_draw_solid_quad(0, 0, DRAW_DECK_INFO_WIDTH, DRAW_DECK_INFO_HEIGHT, COLOR_DARK_GREY_2);
    graphics_draw_solid_quad(2, 2, DRAW_DECK_INFO_WIDTH - 4.0f, DRAW_DECK_INFO_HEIGHT - 4.0f, COLOR_DARK_GREY);

    for (int i = 0; i < 4; i++)
    {
        g_game_state.deck_info.card_count[i] = 0;
    }

    for (int j = 0; j < CARD_RANK_COUNT; j++) { g_game_state.deck_info.rank_count[j] = 0; g_game_state.deck_info.effective_rank_count[j] = 0; }
    for (int j = 0; j < 4; j++) { g_game_state.deck_info.suit_count[j] = 0; g_game_state.deck_info.effective_suit_count[j] = 0; }

    g_game_state.deck_info.face_count = 0;
    g_game_state.deck_info.effective_face_count = 0;
    g_game_state.deck_info.number_count = 0;
    g_game_state.deck_info.effective_number_count = 0;

    for (int i = 0; i < (g_game_state.deck_info.partial ? g_game_state.current_deck.card_count : g_game_state.full_deck.card_count); i++)
    {
        struct Card *card = g_game_state.full_deck.cards[i];
        if (g_game_state.deck_info.partial)
        {
            card = g_game_state.current_deck.cards[i];
        }

        for (int j = 0; j < CARD_RANK_COUNT; j++)
        {
            if (card->rank == j)
            {
                g_game_state.deck_info.rank_count[j]++;
            }

            if (game_util_is_card_rank(card, j))
            {
                g_game_state.deck_info.effective_rank_count[j]++;
            }
        }

        for (int j = 0; j < 4; j++)
        {
            if (card->suit == j)
            {
                g_game_state.deck_info.suit_count[j]++;
            }

            if (game_util_is_card_suit(card, j))
            {
                g_game_state.deck_info.effective_suit_count[j]++;
            }
        }

        if (card->rank == CARD_RANK_JACK || card->rank == CARD_RANK_QUEEN || card->rank == CARD_RANK_KING)
        {
            g_game_state.deck_info.face_count++;
        }
        else
        {
            g_game_state.deck_info.number_count++;
        }

        if (game_util_is_card_face(card))
        {
            g_game_state.deck_info.effective_face_count++;
        }
        else
        {
            g_game_state.deck_info.effective_number_count++;
        }
    }

    for (int i = 0; i < g_game_state.full_deck.card_count; i++)
    {
        struct Card *card = g_game_state.full_deck.cards[i];

        // ponytail: deck-info is a view — clamp per-suit count so draw[]
        // (sized DECK_INFO_MAX_SUIT_CARDS) can never overflow. Cards beyond
        // the cap stay in the deck and play normally, just don't render here.
        if (g_game_state.deck_info.card_count[card->suit] >= DECK_INFO_MAX_SUIT_CARDS)
            continue;

        g_game_state.deck_info.cards[card->suit][g_game_state.deck_info.card_count[card->suit]] = card;
        g_game_state.deck_info.card_count[card->suit]++;
    }

    for (int i = 0; i < 4; i++)
    {
        qsort((void*)(g_game_state.deck_info.cards[i]), g_game_state.deck_info.card_count[i], sizeof(struct Card *), inner_game_draw_offscreen_deck_info_rank_func);
    }

    bool in_current_deck = false;

    g_freeze_cards = true;

    for (int i = 0; i < 4; i++)
    {
        for (int j = 0; j < g_game_state.deck_info.card_count[i]; j++)
        {
            struct Card *card = g_game_state.deck_info.cards[i][j];
            struct DrawObject *draw = &(g_game_state.deck_info.draw[i][j]);
            game_init_draw_object(draw);
            // #2877: the row group (suit glyph + cards) is centred, so a suit that
            // lost cards to a tarot keeps the same axis instead of going ragged,
            // and the block of four rows is centred in the body.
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
            for(int w = 0; w < g_game_state.current_deck.card_count; w++)
            {
                if (g_game_state.current_deck.cards[w] == card)
                {
                    in_current_deck = true;
                    break;
                }
            }

            g_game_state.deck_info.in_current_deck[i][j] = in_current_deck;

            if (g_game_state.deck_info.partial && !in_current_deck)
            {
                graphics_set_texture(g_tex_handles[TEX_ENHANCERS], GRAPHICS_TEXTURE_FILTER_LINEAR);
                graphics_draw_quad(draw->x, draw->y, DRAW_DECK_INFO_CARD_W, DRAW_DECK_INFO_CARD_H, (float)g_enhancement_tex_coords[CARD_ENHANCEMENT_NONE].x, (float)g_enhancement_tex_coords[CARD_ENHANCEMENT_NONE].y, (float)TEXTURE_CARD_WIDTH, (float)TEXTURE_CARD_HEIGHT, RGBA_TO_PSP(255, 255, 255, 192) & COLOR_DARK_GREY);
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
//     graphics_draw_solid_quad(left + 2, top + 2, DRAW_DECK_INFO_WIDTH - 4.0f, DRAW_DECK_INFO_HEIGHT - 4.0f, COLOR_DARK_GREY);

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
//                 graphics_draw_quad(draw->x, draw->y, CARD_WIDTH, CARD_HEIGHT, g_enhancement_tex_coords[CARD_ENHANCEMENT_NONE].x, g_enhancement_tex_coords[CARD_ENHANCEMENT_NONE].y, TEXTURE_CARD_WIDTH, TEXTURE_CARD_HEIGHT, RGBA_TO_PSP(255, 255, 255, 192) & COLOR_DARK_GREY);
//             }
//         }
//     }
// }

void game_draw_deck_info(void) {
    char str[16];

    ui_create_subpage_draw(NULL);

    float left = (SCREEN_WIDTH - DRAW_DECK_INFO_WIDTH) / 2.0f;
    float top = (SCREEN_HEIGHT - DRAW_DECK_INFO_HEIGHT) / 2.0f;

    // #2550: deck info is the one overlay that covers the SIDEBAR, not just the
    // panel (panel.md §1 — "the only screen that does so, and that is a
    // decision"). The backdrop is therefore the whole screen. The content keeps
    // its 320×200 card grid: the offscreen card target is that size, and
    // stretching it (or re-laying every page out for 480×272) would reflow the
    // deck to buy coverage this already gives.
    graphics_draw_solid_quad(0.0f, 0.0f, SCREEN_WIDTH, SCREEN_HEIGHT, COLOR_DARK_GREY_2);
    graphics_draw_solid_quad(2.0f, 2.0f, SCREEN_WIDTH - 4.0f, SCREEN_HEIGHT - 4.0f, COLOR_DARK_GREY);

    graphics_set_texture(-2, 0);
    graphics_draw_quad(left, top, DRAW_DECK_INFO_WIDTH, DRAW_DECK_INFO_HEIGHT, 0, 0, DRAW_DECK_INFO_WIDTH, DRAW_DECK_INFO_HEIGHT, COLOR_WHITE);

    graphics_draw_solid_quad(left + 4.0f, top + 6.0f, 70.0f, 14.0f, COLOR_DARK_GREY_2);
    if (g_game_state.deck_info.partial)
    {
        graphics_draw_text_center(g_font_slots[FONT_ROLE_BODY], "Remaining", left + 30.0f, top + 7.0f + 6.0f, 1.0f, COLOR_WHITE);
    }
    else
    {
        graphics_draw_text_center(g_font_slots[FONT_ROLE_BODY], "Full", left + 30.0f, top + 7.0f + 6.0f, 1.0f, COLOR_WHITE);
    }
    graphics_draw_textured_quad_f(g_tex_handles[TEX_GAMEPAD_UI], left + 4.0f + 52.0f, top + 5.0f, 18.0f, 18.0f, (float)g_gamepad_ui_text_coords[GAMEPAD_UI_LEFT_TRIGGER].x, (float)g_gamepad_ui_text_coords[GAMEPAD_UI_LEFT_TRIGGER].y, 32.0f, 32.0f, COLOR_WHITE, GRAPHICS_TEXTURE_FILTER_LINEAR);

    graphics_draw_solid_quad(left + 4.0f, top + 4.0f + 20.0f, 70.0f, 14.0f, COLOR_DARK_GREY_2);
    if (g_game_state.deck_info.effective)
    {
        graphics_draw_text_center(g_font_slots[FONT_ROLE_BODY], "Effective", left + 30.0f, top + 20.0f + 4.0f + 7.0f, 1.0f, COLOR_LIGHT_BLUE);
    }
    else
    {
        graphics_draw_text_center(g_font_slots[FONT_ROLE_BODY], "Base", left + 30.0f, top + 20.0f + 4.0f + 7.0f, 1.0f, COLOR_WHITE);
    }
    graphics_draw_textured_quad_f(g_tex_handles[TEX_GAMEPAD_UI], left + 4.0f + 52.0f, top + 5.0f + 18.0f, 18.0f, 18.0f, (float)g_gamepad_ui_text_coords[GAMEPAD_UI_RIGHT_TRIGGER].x, (float)g_gamepad_ui_text_coords[GAMEPAD_UI_RIGHT_TRIGGER].y, 32.0f, 32.0f, COLOR_WHITE, GRAPHICS_TEXTURE_FILTER_LINEAR);

    float suit_left = 46.0f;
    float suit_top = 44.0f;

    int c = 0;
    for (int i = CARD_RANK_COUNT - 1; i >= 0; i--, c++)
    {
        graphics_draw_solid_quad(left + suit_left - 7.0f, top + suit_top - 6.0f + c * 12.0f, 14.0f, 12.0f, COLOR_DARK_GREY_2);
        graphics_draw_text_center(g_font_slots[FONT_ROLE_BODY], g_short_rank_name[i], left + suit_left, top + suit_top + c * 12.0f, 1.0f, COLOR_LIGHT_GREY);
        if (g_game_state.deck_info.effective)
        {
            snprintf(str, sizeof(str), "%d", g_game_state.deck_info.effective_rank_count[i]);
        }
        else
        {
            snprintf(str, sizeof(str), "%d", g_game_state.deck_info.rank_count[i]);
        }        
        graphics_draw_text_center(g_font_slots[FONT_ROLE_BODY], str, left + suit_left + 18.0f, top + suit_top + c * 12.0f, 1.0f, g_game_state.deck_info.effective ? COLOR_LIGHT_BLUE : COLOR_WHITE);
    }

    float other_left = 160.0f;
    float other_top = 40.0f;

    for (int i = 0; i < UI_ASSETS_COUNT - 2; i++)
    {
        graphics_draw_solid_quad(left + other_left - 2.0f, top + other_top - 2.0f + i * 22.0f, 18.0f, 18.0f, COLOR_LIGHT_GREY_2);
        graphics_set_texture(g_tex_handles[TEX_UI_ASSETS], GRAPHICS_TEXTURE_FILTER_NEAREST);

        int asset = i+2;
        if (asset == 5) { asset = 6; }
        else if (asset == 6) { asset = 5; }
        graphics_draw_quad(left + other_left, top + other_top + i * 22.0f, 14, 14, g_ui_assets_tex_coords[asset].x, g_ui_assets_tex_coords[asset].y, 18, 18, COLOR_WHITE);
        if (g_game_state.deck_info.effective)
        {
            if (i == 0) { snprintf(str, sizeof(str), "%d", g_game_state.deck_info.effective_face_count); }
            else if (i == 1) { snprintf(str, sizeof(str), "%d", g_game_state.deck_info.effective_number_count); }
            else { snprintf(str, sizeof(str), "%d", g_game_state.deck_info.effective_suit_count[i - 2]); }
        }
        else
        {
            if (i == 0) { snprintf(str, sizeof(str), "%d", g_game_state.deck_info.face_count); }
            else if (i == 1) { snprintf(str, sizeof(str), "%d", g_game_state.deck_info.number_count); }
            else { snprintf(str, sizeof(str), "%d", g_game_state.deck_info.suit_count[i - 2]); }
        }
        graphics_draw_text_center(g_font_slots[FONT_ROLE_BODY], str, left + other_left + 26.0f, top + other_top + i * 22.0f + 7.0f, 1.0f, g_game_state.deck_info.effective ? COLOR_LIGHT_BLUE : COLOR_WHITE);
    }

    if (g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_DECK_INFO_CARD)
    {
        g_freeze_cards = true;
        game_draw_card(&g_game_state.deck_info.current_card, NULL);
        if (g_game_state.deck_info.partial && !g_game_state.deck_info.in_current_deck[g_game_state.deck_info.current_card_y][g_game_state.deck_info.current_card_x])
        {
            graphics_set_texture(g_tex_handles[TEX_ENHANCERS], GRAPHICS_TEXTURE_FILTER_LINEAR);
            graphics_draw_quad(g_game_state.deck_info.current_card.draw.x, g_game_state.deck_info.current_card.draw.y, DRAW_DECK_INFO_CARD_W, DRAW_DECK_INFO_CARD_H, (float)g_enhancement_tex_coords[CARD_ENHANCEMENT_NONE].x, (float)g_enhancement_tex_coords[CARD_ENHANCEMENT_NONE].y, (float)TEXTURE_CARD_WIDTH, (float)TEXTURE_CARD_HEIGHT, RGBA_TO_PSP(255, 255, 255, 192) & COLOR_DARK_GREY);
        }
        {
            struct DrawObject *d = &(g_game_state.deck_info.current_card.draw);
            graphics_draw_rect_outline(d->x - 3.0f, d->y - 3.0f, DRAW_DECK_INFO_CARD_W + 6.0f, DRAW_DECK_INFO_CARD_H + 6.0f, 2.0f, COLOR_WHITE);
        }
        {
            struct Card *card = &g_game_state.deck_info.current_card;
            int line_count = 1;
            if (card->extra_chips > 0) line_count++;
            if (card->enhancement != CARD_ENHANCEMENT_NONE && card->enhancement != CARD_ENHANCEMENT_STONE) line_count++;
            if (card->edition != CARD_EDITION_BASE) line_count++;
            float ch_left = card->draw.x - CARD_HINT_WIDTH / 2.0f + DRAW_DECK_INFO_CARD_W / 2.0f;
            if (ch_left > SCREEN_WIDTH - CARD_HINT_WIDTH) ch_left = SCREEN_WIDTH - CARD_HINT_WIDTH;
            float ch_height = CARD_HINT_MIN_HEIGHT + 8.0f * line_count;
            float ch_top = card->draw.y - ch_height - 4.0f;
            if (ch_top < 0.0f) ch_top = card->draw.y + DRAW_DECK_INFO_CARD_H + 4.0f;
            {
                int rr = g_tex_handles[TEX_ROUNDED_RECT_WHITE];
                if (rr >= 0) {
                    graphics_draw_9slice(rr, ch_left, ch_top, CARD_HINT_WIDTH, ch_height, 4, RGBA_TO_PSP(40, 32, 32, 255));
                    graphics_draw_rect_outline(ch_left + 1.0f, ch_top + 1.0f, CARD_HINT_WIDTH - 2.0f, ch_height - 2.0f, 1.0f, RGBA_TO_PSP(255, 255, 255, 80));
                } else {
                    graphics_set_no_texture();
                    graphics_draw_quad(ch_left, ch_top, CARD_HINT_WIDTH, ch_height, 0, 0, 0, 0, RGBA_TO_PSP(40, 32, 32, 255));
                }
                graphics_set_no_texture();
            }
            char hstr[64];
            game_set_card_name(card, hstr, sizeof(hstr));
            graphics_draw_text_center(g_font_slots[FONT_ROLE_BODY], hstr, ch_left + CARD_HINT_WIDTH / 2.0f, ch_top + 10.0f, 1.0f, COLOR_WHITE);
            snprintf(hstr, sizeof(hstr), "#3+%d#- chips", game_util_get_card_original_chips(card));
            float text_y = ch_top + 14.0f + 12.0f;
            graphics_draw_text_formatted_center(g_font_slots[FONT_ROLE_BODY], hstr, NULL, ch_left + CARD_HINT_WIDTH / 2.0f, text_y, 1.0f, COLOR_WHITE);
            text_y += 8.0f;
            if (card->extra_chips > 0) { snprintf(hstr, sizeof(hstr), "#3+%d#- extra chips", card->extra_chips); graphics_draw_text_formatted_center(g_font_slots[FONT_ROLE_BODY], hstr, NULL, ch_left + CARD_HINT_WIDTH / 2.0f, text_y, 1.0f, COLOR_WHITE); text_y += 8.0f; }
            if (card->enhancement != CARD_ENHANCEMENT_NONE && card->enhancement != CARD_ENHANCEMENT_STONE) { graphics_draw_text_formatted_center(g_font_slots[FONT_ROLE_BODY], g_enhancement_hint[card->enhancement], NULL, ch_left + CARD_HINT_WIDTH / 2.0f, text_y, 1.0f, COLOR_WHITE); text_y += 8.0f; }
            if (card->edition != CARD_EDITION_BASE) { graphics_draw_text_formatted_center(g_font_slots[FONT_ROLE_BODY], g_edition_hint[card->edition], NULL, ch_left + CARD_HINT_WIDTH / 2.0f, text_y, 1.0f, COLOR_WHITE); }
        }
    }

    if (g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_DECK_INFO_CLOSE)
    {
        graphics_draw_solid_quad((SCREEN_WIDTH - 50.0f) / 2.0f - 2.0f, 180.0f - 2.0f, 50.0f + 4.0f, 15.0f + 4.0f, COLOR_WHITE);
    }
    graphics_draw_solid_quad((SCREEN_WIDTH - 50.0f) / 2.0f, 180.0f, 50.0f, 15.0f, COLOR_RED_BUTTON);
    graphics_draw_text_center(g_font_slots[FONT_ROLE_BODY], "Close", (SCREEN_WIDTH) / 2.0f, 187.0f, 1.0f, COLOR_WHITE);
}
