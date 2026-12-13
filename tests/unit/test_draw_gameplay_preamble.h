#ifndef TEST_DRAW_GAMEPLAY_PREAMBLE_H
#define TEST_DRAW_GAMEPLAY_PREAMBLE_H

/* Force-included (-include) into every TU of the test_draw_gameplay target.
 *
 * draw_gameplay.c relies on unity include order (main.c includes global.h
 * before it); separate TU compilation cannot see the types/decls global.h
 * provides (SpringState, MAX_FOCUS_BUTTONS, struct TexCoords, ...), so pull
 * it in first. The tex-coord arrays and game_draw_get_oscillating_position
 * have no header declarations (draw_core.c / card_render_atlas.c define them
 * bare); declare them here like test_texture_mapping.c does. */
#include "global.h"

/* draw_core.c defines these as TU-local #defines; separate TU compilation of
 * draw_gameplay.c cannot see them (unity build gets them via include order). */
#define GAMEPAD_UI_LEFT_TRIGGER 4
#define GAMEPAD_UI_RIGHT_TRIGGER 5
#define GAMEPAD_UI_COUNT 6

extern struct TexCoords g_enhancement_tex_coords[CARD_ENHANCEMENT_COUNT];
extern struct TexCoords g_editions_tex_coords[CARD_EDITION_COUNT];
extern struct TexCoords g_gamepad_ui_text_coords[GAMEPAD_UI_COUNT];
extern struct TexCoords g_deck_tex_coords[15];
extern struct TexCoords g_blind_chips_tex_coords[3];
extern struct TexCoords g_stickers_tex_coords[15];

void game_draw_get_oscillating_position(const struct DrawObject *draw, float *x, float *y);

/* draw_core.c defines this; draw_gameplay.c calls it for drop shadows */
void game_draw_drop_shadow(float x, float y, float w, float h, float depth, uint32_t color);

/* graphics.c functions draw_core.c calls (stubbed in extra_stubs.c / test_stubs.c) */
int graphics_load_bmfont_from_file(const char *fnt_file, const char *tex_file);
int graphics_create_missing_texture(void);

/* card_render_atlas.c reads idle motion's seconds clock (defined in draw_core.c) */
extern float g_real_time_sec;

/* draw_hints.c functions referenced by the g_booster_hint_dispatch table in
 * draw_gameplay.c (weak stubs supplied by test_stubs.c additions). */
void game_draw_card_hint(struct Card *card);
void game_draw_joker_hint(struct Joker *joker);
void game_draw_planet_hint(struct Planet *planet);
void game_draw_tarot_hint(struct Tarot *tarot);
void game_draw_spectral_hint(struct Spectral *spectral);

#endif
