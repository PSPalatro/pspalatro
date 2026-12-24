#pragma once
// display_config.h — the GE display configuration as one pure value (#2675).
//
// graphics_init() used to compute the frame-buffer offsets, stride, viewport and
// projection offset inline among the sceGu* calls, so no host suite could judge
// them and "configured before anything draws" was device-observed only. The
// arithmetic lives here; the PSP shell only applies the returned values.
//
// The PSP GE viewport/offset centre is 2048 (pspgu's 12-bit centre), with the
// visible rectangle centred on it. Data layout:
//   frame_buffer_0  offset 0                (draw)
//   frame_buffer_1  offset frame_bytes      (display)
//   frame_buffer_2  offset 2 * frame_bytes  (offscreen/deck-info target)
//
// Keep the offsets in bytes, not pixels: the frame buffers are void* offsets in
// the EDRAM aperture, and BUFFER_WIDTH is the row stride in pixels.

#include <stdint.h>
#include "types.h"

#define DISPLAY_GE_CENTRE 2048
#define DISPLAY_BYTES_PER_PIXEL 4
#define DISPLAY_PIXEL_FORMAT GU_PSM_8888

struct DisplayConfig {
    int screen_width;
    int screen_height;
    int buffer_width;
    int buffer_height;
    int stride;       // pixels per row passed to sceGuDrawBuffer/DisplayBuffer
    int stride_bytes; // bytes per row
    int frame_bytes;  // bytes in one frame buffer
    int pixel_format;
    uintptr_t frame_buffer_0;
    uintptr_t frame_buffer_1;
    uintptr_t frame_buffer_2;
    int offset_x;    // sceGuOffset x
    int offset_y;    // sceGuOffset y
    int viewport_cx; // sceGuViewport centre x
    int viewport_cy; // sceGuViewport centre y
    int scissor_x;
    int scissor_y;
    int scissor_w;
    int scissor_h;
    int ortho_left;
    int ortho_right;
    int ortho_top;
    int ortho_bottom;
};

static inline struct DisplayConfig display_config_make(int screen_width, int screen_height, int buffer_width,
                                                       int buffer_height) {
    struct DisplayConfig c;
    c.screen_width = screen_width;
    c.screen_height = screen_height;
    c.buffer_width = buffer_width;
    c.buffer_height = buffer_height;
    c.stride = buffer_width;
    c.stride_bytes = buffer_width * DISPLAY_BYTES_PER_PIXEL;
    c.frame_bytes = c.stride_bytes * buffer_height;
    c.pixel_format = DISPLAY_PIXEL_FORMAT;
    c.frame_buffer_0 = 0;
    c.frame_buffer_1 = (uintptr_t)c.frame_bytes;
    c.frame_buffer_2 = (uintptr_t)(2 * c.frame_bytes);
    c.offset_x = DISPLAY_GE_CENTRE - screen_width / 2;
    c.offset_y = DISPLAY_GE_CENTRE - screen_height / 2;
    c.viewport_cx = DISPLAY_GE_CENTRE;
    c.viewport_cy = DISPLAY_GE_CENTRE;
    c.scissor_x = 0;
    c.scissor_y = 0;
    c.scissor_w = screen_width;
    c.scissor_h = screen_height;
    c.ortho_left = 0;
    c.ortho_right = screen_width;
    c.ortho_top = screen_height;
    c.ortho_bottom = 0;
    return c;
}

static inline struct DisplayConfig display_config_default(void) {
    return display_config_make(SCREEN_WIDTH, SCREEN_HEIGHT, BUFFER_WIDTH, BUFFER_HEIGHT);
}
