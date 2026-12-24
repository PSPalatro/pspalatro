/*
 * texture_stats.c — live texture accounting (GH #1329). See texture_stats.h.
 *
 * Host-linkable on purpose: no GE, stb, or HAL calls. tests/unit links this TU
 * and drives the same arithmetic the game runs.
 */
#include "global.h" /* struct Texture, g_textures, MAX_TEXTURES, GU_PSM_* */
#include "texture_stats.h"

#include <stdlib.h>

int g_texture_count = 0;
int g_texture_heap_bytes = 0;
int g_texture_static_bytes = 0;

int texture_stats_slot_bytes(int width, int height, int format) {
    // 4444 is the only 16-bit format any loader produces; everything else is a
    // 32-bit 8888 slot. GU_PSM_5551 is deliberately not tested here: src/types.h
    // numbers formats project-locally (4444=0, 8888=1) while the real GU header
    // numbers them differently, so the same test would mean different formats on
    // host and PSP.
    int bpp = (format == GU_PSM_4444) ? 2 : 4;
    return width * height * bpp;
}

void texture_stats_slot_add(int width, int height, int format, bool heap_owned) {
    int bytes = texture_stats_slot_bytes(width, height, format);
    if (heap_owned)
        g_texture_heap_bytes += bytes;
    else
        g_texture_static_bytes += bytes;
}

void texture_stats_slot_remove(int width, int height, int format, bool heap_owned) {
    int bytes = texture_stats_slot_bytes(width, height, format);
    if (heap_owned)
        g_texture_heap_bytes -= bytes;
    else
        g_texture_static_bytes -= bytes;
}

int texture_stats_live_slots(void) {
    int live = 0;
    for (int i = 0; i < MAX_TEXTURES; i++) {
        if (g_textures[i].in_use)
            live++;
    }
    return live;
}

void texture_slot_release(struct Texture *texture) {
    if (texture->data != NULL) {
        /* ponytail: carray slots (owns_data=false) point into ELF .rodata — do
         * not free. They still have to be uncharged, or the .rodata figure
         * grows forever and can never be used as a budget. */
        if (texture->owns_data) {
            texture_stats_slot_remove(texture->width, texture->height, texture->format, true);
            free(texture->data);
        } else {
            texture_stats_slot_remove(texture->width, texture->height, texture->format, false);
        }
    }
    if (texture->in_use)
        g_texture_count--;
    texture->in_use = false;
    texture->owns_data = false;
    texture->data = NULL;
    texture->width = 0;
    texture->height = 0;
    texture->format = 0;
    texture->corner_r = 0;
    texture->slice_px = 0;
}
