// Font readability test — call from game_init_draw() to display all game fonts
// at various sizes. Press START to exit, SELECT to cycle.
// Include in main.c or draw_core.c during development only.

#include "global.h"

void font_test_render(void) {
    static int page = 0;
    static int start_ticks = 0;
    if (start_ticks == 0) start_ticks = g_global_frame_ticks;

    // Cycle pages with SELECT
    if (input_was_button_pressed(INPUT_BUTTON_SELECT)) {
        page = (page + 1) % 4;
        start_ticks = g_global_frame_ticks;
    }
    // Exit on START (return and let the normal game run)
    if (input_was_button_pressed(INPUT_BUTTON_START)) return;

    // Background
    graphics_set_no_texture();
    graphics_draw_solid_quad(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, 0xFF0E1C22);
    graphics_draw_text_center(g_font_slots[FONT_ROLE_TITLE], "FONT TEST", SCREEN_WIDTH/2, 4, 1.0f, COLOR_WHITE);
    graphics_draw_text_center(g_font_slots[FONT_ROLE_BODY], "SELECT=cycle  START=exit", SCREEN_WIDTH/2, 24, 0.7f, 0xFF888888);

    int y = 38, col = 0;
    char buf[64];
    int font_ids[] = {FONT_ROLE_BODY, FONT_ROLE_SMALL, FONT_ROLE_LARGE, FONT_ROLE_TITLE};
    const char *font_names[] = {"BODY (6x11)", "SMALL (6x11)", "LARGE (22px)", "TITLE (33px)"};
    float sizes[] = {0.5f, 0.6f, 0.7f, 0.8f, 0.9f, 1.0f, 1.2f};

    // Page 0: BODY font at all sizes
    // Page 1: SMALL font at all sizes
    // Page 2: LARGE font at all sizes
    // Page 3: TITLE font at all sizes
    int fi = page;

    // Draw header
    snprintf(buf, sizeof(buf), "%s — %s", font_names[fi], g_font_config[fi].fnt_file);
    graphics_draw_text(g_font_slots[FONT_ROLE_BODY], buf, 10, y, 0.8f, 0xFFFFCC00);
    y += 16;

    // Draw each size
    for (int si = 0; si < 7; si++) {
        float sz = sizes[si];
        // Size label
        snprintf(buf, sizeof(buf), "text_size=%.1f (~%dpx):", sz, (int)(sz * (fi >= 2 ? 22 : 6)));
        graphics_draw_text(g_font_slots[FONT_ROLE_BODY], buf, 10, y, 0.6f, 0xFFAAAAAA);
        y += 10;

        // Sample text in this font+size
        snprintf(buf, sizeof(buf), "Hands  Discards  Ante  Round");
        graphics_draw_text(g_font_slots[font_ids[fi]], buf, 12, y, sz, COLOR_WHITE);
        y += (int)(sz * (fi >= 2 ? 22 : 6)) + 4;

        snprintf(buf, sizeof(buf), "$4  1/8  12345  300  xMult: 1.0");
        graphics_draw_text(g_font_slots[font_ids[fi]], buf, 12, y, sz, 0xFF88CCFF);
        y += (int)(sz * (fi >= 2 ? 22 : 6)) + 4;

        // Separator
        graphics_draw_solid_quad(10, y, SCREEN_WIDTH - 20, 1, 0xFF333333);
        y += 6;
        if (y > SCREEN_HEIGHT - 20) break;
    }

    graphics_draw_text_center(g_font_slots[FONT_ROLE_BODY], 
        "Page X/Y — SELECT to cycle, START to exit", SCREEN_WIDTH/2, SCREEN_HEIGHT - 12, 0.6f, 0xFF666666);
}
