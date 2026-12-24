/* #2964: tag hint popup (src/draw_hints.c) — the in-game/collection explanation
 * surface. Drives the real game_draw_tag_hint_at() over the real tag metadata
 * and records the text/panel calls instead of rasterising. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "global.h"

static int g_text_calls;
static char g_texts[16][96];
static int g_panel_calls;
static float g_panel_x, g_panel_y, g_panel_w, g_panel_h;

void graphics_draw_text_center(int font, const char *text, float x, float y, float size, uint32_t color) {
    (void)font;
    (void)x;
    (void)y;
    (void)size;
    (void)color;
    if (g_text_calls < 16) {
        snprintf(g_texts[g_text_calls], sizeof(g_texts[0]), "%s", text ? text : "");
        g_text_calls++;
    }
}

void graphics_draw_9slice(int tex, float x, float y, float w, float h, float radius, uint32_t color) {
    (void)tex;
    (void)radius;
    (void)color;
    g_panel_calls++;
    g_panel_x = x;
    g_panel_y = y;
    g_panel_w = w;
    g_panel_h = h;
}

static void reset_recording(void) {
    g_text_calls = 0;
    g_panel_calls = 0;
    g_panel_x = g_panel_y = g_panel_w = g_panel_h = 0.0f;
    memset(g_texts, 0, sizeof(g_texts));
}

static void join_body(char *out, size_t cap) {
    out[0] = '\0';
    for (int i = 1; i < g_text_calls; i++) {
        if (out[0])
            strncat(out, " ", cap - strlen(out) - 1);
        strncat(out, g_texts[i], cap - strlen(out) - 1);
    }
}

int main(void) {
    printf("test_tag_hint (#2964)\n");

    /* Skip Tag: the icon was previously mistaken for Ethereal; the popup must
     * name the real tag and explain the payout. */
    reset_recording();
    game_draw_tag_hint_at(400.0f, 200.0f, TAG_TYPE_SKIP);
    assert(g_text_calls >= 2);
    assert(strcmp(g_texts[0], "Skip Tag") == 0);
    char body[256];
    join_body(body, sizeof(body));
    assert(strstr(body, "$5") != NULL);
    assert(strstr(body, "skipped Blind") != NULL);
    assert(g_panel_calls == 1);
    assert(g_panel_w == 146.0f);
    assert(g_panel_x >= SIDEBAR_X + SIDEBAR_W);
    assert(g_panel_x + g_panel_w <= SCREEN_WIDTH);
    for (int i = 1; i < g_text_calls; i++)
        assert(strlen(g_texts[i]) <= 36);
    printf("  PASS: Skip Tag popup names/explains the tag and wraps the body\n");

    reset_recording();
    game_draw_tag_hint_at(130.0f, 10.0f, TAG_TYPE_ETHEREAL);
    assert(g_text_calls >= 2);
    assert(strcmp(g_texts[0], "Ethereal Tag") == 0);
    join_body(body, sizeof(body));
    assert(strstr(body, "Spectral Pack") != NULL);
    assert(g_panel_x >= SIDEBAR_X + SIDEBAR_W);
    assert(g_panel_y >= 0.0f && g_panel_y + g_panel_h <= SCREEN_HEIGHT);
    printf("  PASS: Ethereal Tag popup explains the Spectral Pack and stays on screen\n");

    reset_recording();
    game_draw_tag_hint_at(100.0f, 100.0f, -1);
    assert(g_text_calls == 0 && g_panel_calls == 0);
    printf("  PASS: invalid tag draws nothing\n");

    printf("OK: tag hint tests passed\n");
    return 0;
}
