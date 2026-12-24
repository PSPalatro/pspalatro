#pragma once

#include <stdint.h>

#include "lazy_tex.h" // struct LazyTex — graphics_reload_lazy_tex() takes one

// ============================================================================
//  Graphics API — textures, fonts, quad drawing, and particles
// ============================================================================

// #918: multiply a quad color's alpha byte by `alpha` (0..1) — consumed by the
// item draw paths so EVENT_DISSOLVE fades work (alpha byte is the top byte in
// the ABGR convention used across this codebase).
static inline uint32_t graphics_color_with_alpha(uint32_t color, float alpha) {
    if (alpha <= 0.0f)
        return color & 0x00FFFFFFu;
    if (alpha >= 1.0f)
        return color;
    uint32_t a = (uint32_t)((float)((color >> 24) & 0xFF) * alpha);
    if (a > 0xFFu)
        a = 0xFFu;
    return (color & 0x00FFFFFFu) | (a << 24);
}

void graphics_init();
#ifdef FRAMEBUFFER_DUMP
void *graphics_get_draw_buffer(void);
#endif
int graphics_load_big_font();
struct Image graphics_load_image_from_archive(const char *filename);
struct Image graphics_load_image(const char *filename);
void graphics_destroy_image(struct Image *image);
int graphics_load_texture_from_image(struct Image *loaded_image, int start_x, int start_y);

// #2688: palettised (GU_PSM_T8) background textures: a quarter of the bytes of
// the same texture at 8888, which is what lets the felt and the splash coexist.
int graphics_load_texture_t8(const char *path);

int graphics_load_texture_from_image_16bit(struct Image *loaded_image, int start_x, int start_y);
int graphics_load_texture_from_archive(const char *filename, int start_x, int start_y);
int graphics_load_texture_from_archive_16bit(const char *filename, int start_x, int start_y);
int graphics_load_texture_scaled_from_archive(const char *filename, int max_dim, int *out_w, int *out_h);
int graphics_load_texture(const char *filename, int start_x, int start_y);
int graphics_load_texture_from_carray(const char *name, int pw, int ph, const uint16_t *data);
int graphics_load_texture_from_png_file(const char *filepath);
// Manifest-driven dispatcher: resolve a load_key (assets/manifest.json `name`
// or `load_key`) to a texture handle. Order: generated carray table (no copy)
// → filesystem PNG {key}.png → archive PNG {key}.png. Returns -1 if none found.
int graphics_load_texture_by_key(const char *load_key);
void graphics_destroy_texture(int texture);

// Hot-reload for runtime PNGs (deployed beside EBOOT, not carray-baked).
// For plain int handle slots — the eagerly-loaded arrays (g_tex_handles[TEX_*],
// g_shop_tex[], g_shop_bg_tex[]). Lazily-loaded struct LazyTex slots use
// graphics_reload_lazy_tex() instead; this path cannot see their memo.
// png_name: deployed filename, e.g. "BlindChips.png" — resolved through the
//           normal graphics_load_image path (working dir + ASSET_ROOT fallback).
// handle_ptr: pointer to the handle variable to refresh.
//   <= -1 → skip with success (nothing was ever loaded, or the load failed)
//      0+ → destroy the old texture (if owns_data) + reload in place, write the
//           new slot back through handle_ptr; on failure, restore the old handle.
// Reloads as 16-bit ABGR4444 — the format this generic path loads.
// Returns 0 on success, -1 on failure (handle_ptr restored to its prior value).
// Cararray-baked textures (manifest role "carray", .rodata) are NOT touched by
// this path — they require a rebuild + redeploy + PPSSPP restart.
int graphics_reload_runtime_png(const char *png_name, int *handle_ptr);

// Refresh a lazily-loaded texture (struct LazyTex, #1330): free the slot the memo
// holds — otherwise resetting the memo leaks its swizzled buffer — then forget
// the attempt, so the module's own loader re-reads the redeployed PNG on its next
// use. Going through that loader is the point: it is the only code that knows the
// slot's real format (editions.png is rgba, not the 16-bit ABGR4444 the generic
// path forces) and its ASSET_ROOT fallback. A slot whose previous load failed is
// retried here — the button press means "re-read the file". Returns nothing; the
// reload lands on the next lazy_tex_get() for this slot.
void graphics_reload_lazy_tex(struct LazyTex *lt);

void graphics_reload_all_runtime_pngs(void);

void graphics_begin_draw();
void graphics_end_draw();
#ifdef FRAMEBUFFER_DUMP
void *graphics_get_draw_buffer(void); // last completed frame (for dump captures)
#endif
void graphics_clear(uint32_t color);
void graphics_set_no_texture();
int graphics_create_vignette_texture(int size);
int graphics_create_background_tile_texture(void);
int graphics_create_panel_border_texture(void);
int graphics_create_rounded_rect_texture(int corner_r);
int graphics_create_rounded_rect_white_texture(int corner_r);
int graphics_create_button_bevel_texture(void);
void graphics_set_texture(int texture, int filter);
void graphics_set_raw_4444(const void *data, int w, int h, int filter);
uint32_t graphics_make_color(int r, int g, int b, int a);
void graphics_draw_rounded_solid_quad(float x, float y, float w, float h, float r, uint32_t color);
// #2746: the one above draws square corners (the radius only moves its seams).
// This one fills each corner with a quarter circle, so `r` is what the eye sees.
void graphics_draw_rounded_solid_quad_true(float x, float y, float w, float h, float r, uint32_t color);
void graphics_draw_rotated_solid_quad(float x, float y, float w, float h, float angle, uint32_t color);
void graphics_draw_rotated_quad(float x, float y, float w, float h, int16_t u, int16_t v, int16_t uw, int16_t vh,
                                uint32_t color, float angle);
void graphics_draw_quad(float x, float y, float w, float h, float u, float v, float uw, float vh, uint32_t color);
void graphics_draw_solid_quad(float x, float y, float w, float h, uint32_t color);
// #2520: radius is the destination corner radius in pixels; the texture's
// baked corner art (rounded_rect textures, corner_r > 0) is scaled to it.
// UI_RADIUS_SQUARE (0) selects a fixed square slice (panel-border texture).
void graphics_draw_9slice(int tex, float x, float y, float w, float h, float radius, uint32_t color);
void graphics_draw_textured_quad(int tex, float x, float y, float w, float h, int16_t u, int16_t v, int16_t uw,
                                 int16_t vh, uint32_t color, float rotation, int filter);
void graphics_draw_textured_quad_f(int tex, float x, float y, float w, float h, float u, float v, float uw, float vh,
                                   uint32_t color, int filter);
void graphics_draw_textured_grid(int texture, int filter, int cols, int rows, const void *verts);
void graphics_draw_textured_strip(int texture, int filter, int count, const void *verts);
void graphics_draw_rect_outline(float x, float y, float w, float h, float thickness, uint32_t color);
void graphics_draw_text_center(int font, const char *text, float x, float y, float size, uint32_t color);
void graphics_draw_text(int font, const char *text, float x, float y, float size, uint32_t color);
/* Opt-in only until #1480 perf and #1479 sequence review. See text_effect.h for
 * explicit Lua scale/seconds/tile-to-pixel units. NULL/flags=0 preserves layout.
 * Outline uses the same timestamp/transform as its base; no extra batch flushes.
 */
#include "text_effect.h"
void graphics_draw_text_effects(int font, const char *text, float x, float y, float size, uint32_t color,
                                const struct TextEffects *effects);
void graphics_draw_text_center_effects(int font, const char *text, float x, float y, float size, uint32_t color,
                                       const struct TextEffects *effects);
void graphics_draw_text_with_shadow_effects(int font, const char *text, float x, float y, float size, uint32_t color,
                                            uint32_t shadow_color, const struct TextEffects *effects);
void graphics_draw_text_formatted_center(int font, const char *text, void *item, float x, float y, float size,
                                         uint32_t color);
void graphics_draw_text_formatted(int font, const char *text, void *item, float x, float y, float size, uint32_t color);
void graphics_draw_text_with_shadow(int font, const char *text, float x, float y, float size, uint32_t color,
                                    uint32_t shadow_color);
void graphics_draw_text_center_with_shadow(int font, const char *text, float x, float y, float size, uint32_t color,
                                           uint32_t shadow_color);
void graphics_draw_text_formatted_with_shadow(int font, const char *text, void *item, float x, float y, float size,
                                              uint32_t color, uint32_t shadow_color);
void graphics_draw_text_formatted_center_with_shadow(int font, const char *text, void *item, float x, float y,
                                                     float size, uint32_t color, uint32_t shadow_color);
void graphics_clear_loading_text(uint32_t clear_color);
void graphics_show_loading_text(int font_tex, const char *text, float x, float y, float size, uint32_t text_color,
                                bool clear, uint32_t clear_color);
// #1350: marks game_draw()'s frame so the loading-text helpers above cannot paint a
// nested frame from inside it (a nested begin_draw + sceGuSwapBuffers deadlocks the
// vblank wait). Loaders may still *log* a miss; they just must not render.
void graphics_set_game_frame_active(bool active);
void graphics_set_offscreen_render_target();
void graphics_unset_offscreen_render_target();
void graphics_flush_quads();

// ─── Texture Manager ───────────────────────────────────────────────────────
// Lazy-load a texture by name from resources/textures/1x/{name}.png.
// Caches the handle; subsequent calls return instantly.
// Returns -1 if loading fails (graceful fallback).
// ─── Text Measurement ──────────────────────────────────────────────────────
// Measure the pixel width of a string at given size.
float graphics_get_text_advance(int font, const char *text, float size);
// Measure the pixel height of a font line at given size.
float graphics_get_text_height(int font, float size);

// ─── Scissor Stack ─────────────────────────────────────────────────────────
// Push a rectangular clipping region. Intersects with the current scissor
// rect (if any). Must be popped before the next sibling or end of container.
#define SCISSOR_STACK_MAX 32
// Returns false when the stack is full: the caller must NOT pop in that case.
bool graphics_push_scissor(float x, float y, float w, float h);
void graphics_pop_scissor(void);
// Clears the stack (and the hardware scissor) at the start of a frame.
void graphics_reset_scissor(void);
// Current stack depth, so a container can pop back to where it entered.
int graphics_scissor_depth(void);

// ─── Particle System ─────────────────────────────────────────────────────

void particles_spawn_chip(float x, float y, uint32_t color);
void particles_spawn_text(float x, float y, const char *label, uint32_t color);
void particles_spawn_chip_burst(float x, float y, int count, uint32_t color);
void particles_spawn_text_burst(float x, float y, int count, const char *label, uint32_t color);
// #918: chip burst with a random colour per particle from a palette.
void particles_spawn_chip_palette_burst(float x, float y, int count, const uint32_t *colors, int color_count);
// #921: params-aware chip spawn — per-particle speed range, size scale and
// decay (life lost per frame). Defaults when the plain spawn is used:
// speed 1.5-4.0 px/frame, size 1.0, decay 0.025-0.05. All randomness from the
// cosmetic RNG stream (deterministic, never advances gameplay RNG).
void particles_spawn_chip_ex(float x, float y, uint32_t color, float speed_min, float speed_max, float size_scale,
                             float decay);
void particles_spawn_chip_palette_burst_ex(float x, float y, int count, const uint32_t *colors, int color_count,
                                           float speed_min, float speed_max, float size_scale, float decay);
// #921: active particle count (host tests: pool-bound assertions).
int particles_active_count(void);
void particles_update_and_render(void);
// #996: reference envelope (particles.lua:117-122) — triangle grow-in/fade-out,
// peak 1.0 at half-life, 0 at spawn/death; and the per-frame velocity decay
// factor (particles.lua:141, 0.07·dt at 60 fps). Pure math, host-tested.
float particles_envelope(float life);
float particles_velocity_decay_factor(void);
void particles_reset(void);

extern volatile int g_global_frame_ticks;
extern bool g_freeze_cards;
extern int font_small;
extern int font_big;

// ─── Texture Registry (replaces individual tex_*/g_*_texture globals) ────
enum TextureID {
    TEX_ENHANCERS = 0,
    TEX_CHIPS,
    TEX_UI_ASSETS,
    // TEX_TAROTS/VOUCHERS/JOKERS/BOOSTERS removed: these were monolithic atlas
    // textures replaced by the carray tile system (g_joker_tiles[], etc.).
    // Use game_item_tile() instead of g_tex_handles[TEX_*] for all item art.
    TEX_SHOP_SIGN,

    TEX_GAMEPAD_UI,
    TEX_BALATRO,
    TEX_BLIND_CHIPS,
    TEX_ICONS,
    TEX_LOCALTHUNK_LOGO,
    TEX_PLAYSTACK_LOGO,
    TEX_BACKGROUND,
    TEX_BG_VIGNETTE,
    TEX_TAGS,
    TEX_STICKERS,

    TEX_8BIT_DECK_LOW,
    TEX_8BIT_DECK_HIGH,

    TEX_ROUNDED_RECT,
    TEX_BUTTON_BEVEL,
    TEX_ROUNDED_RECT_WHITE,

    // Pre-generated textures (from assets/svg/ via tools/svg2psp.sh)
    TEX_GEN_MISSING, // Universal fallback (magenta/black checkerboard)
    TEX_GEN_SIDEBAR, // pre-baked sidebar bg (all phases; size from TEX_GEOM_SIDEBAR_BG_W/H)
    // #2750: the three baked blind panels (100x220) are gone. The blind card is
    // drawn from its own slots in src/screen/blinds.c, so nothing was left to
    // stretch into the 97.33x190 tile.
    TEX_GEN_SOCIAL_X,         // 16×16 X/Twitter icon
    TEX_GEN_LANG_GLOBE,       // 16×16 language globe icon
    TEX_GEN_B_BUTTON,         // 16×16 red circle B-button icon
    TEX_GEN_RARITY_COMMON,    // 18×18 rarity badge circle (common, #836)
    TEX_GEN_RARITY_UNCOMMON,  // 18×18 rarity badge circle (uncommon, #836)
    TEX_GEN_RARITY_RARE,      // 18×18 rarity badge circle (rare, #836)
    TEX_GEN_RARITY_LEGENDARY, // 18×18 rarity badge circle (legendary, #836)
    TEX_GEN_CRT_OVERLAY,      // 480×272 scanline overlay (lazy, #836)
    TEX_FELT_PAINT,           // 512×256 baked gameplay felt, seamless in x (#2688)
    TEX_FELT_BOSS,            // #2817: same felt, boss colour scheme (bg_tune's BOSS_TUNE)
    TEX_FELT_PACK,            // #2817: same felt, pack colour scheme (hue-rotated to red)
    TEX_SPLASH_POLAR,         // 512×128 polar splash backdrop, u = angle (#2688)

    TEX_COUNT
};

extern int g_tex_handles[TEX_COUNT];

// ── Overlay standard constants ──
#define OVERLAY_LAYER_BACKDROP 10
#define OVERLAY_LAYER_MODAL 11
#define OVERLAY_LAYER_CONTENT 12
#define OVERLAY_BACKDROP_COLOR 0x88000000 // dark, ~53% opacity
