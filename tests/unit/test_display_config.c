/* test_display_config.c — the GE display geometry, pinned on the host (#2675).
 *
 * graphics.c cannot be linked on the host (all of its drawing is PSP GU state),
 * so the display setup used to be device-observed only. display_config.h owns
 * the arithmetic and this suite judges it without a framebuffer: buffer layout,
 * stride, viewport centre, projection offset and the visible rectangle. */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include "global.h"
#include "display_config.h"

static void test_default_display_geometry(void) {
    struct DisplayConfig c = display_config_default();

    assert(c.screen_width == 480);
    assert(c.screen_height == 272);
    assert(c.buffer_width == 512);
    assert(c.buffer_height == 272);
    assert(c.stride == 512);
    assert(c.stride_bytes == 512 * 4);
    assert(c.frame_bytes == 512 * 272 * 4);
    assert(c.pixel_format == GU_PSM_8888);

    /* Three packed frame buffers in the EDRAM aperture. */
    assert(c.frame_buffer_0 == 0);
    assert(c.frame_buffer_1 == (uintptr_t)c.frame_bytes);
    assert(c.frame_buffer_2 == (uintptr_t)(2 * c.frame_bytes));
    assert(c.frame_buffer_2 - c.frame_buffer_1 == (uintptr_t)c.frame_bytes);
    assert(c.frame_buffer_2 + (uintptr_t)c.frame_bytes <= 2u * 1024u * 1024u);

    /* Visible rectangle centred on the PSP GE's 2048 centre. */
    assert(c.offset_x == 2048 - 480 / 2);
    assert(c.offset_y == 2048 - 272 / 2);
    assert(c.viewport_cx == 2048 && c.viewport_cy == 2048);
    assert(c.scissor_x == 0 && c.scissor_y == 0);
    assert(c.scissor_w == 480 && c.scissor_h == 272);
    assert(c.ortho_left == 0 && c.ortho_right == 480);
    assert(c.ortho_top == 272 && c.ortho_bottom == 0);

    printf("PASS: default display layout, stride, viewport and offsets\n");
}

static void test_geometry_is_computed_from_arguments(void) {
    struct DisplayConfig c = display_config_make(320, 240, 384, 240);

    assert(c.screen_width == 320 && c.screen_height == 240);
    assert(c.stride == 384);
    assert(c.stride_bytes == 384 * 4);
    assert(c.frame_bytes == 384 * 240 * 4);
    assert(c.frame_buffer_1 == (uintptr_t)(384 * 240 * 4));
    assert(c.frame_buffer_2 == (uintptr_t)(2 * 384 * 240 * 4));
    assert(c.offset_x == 2048 - 320 / 2);
    assert(c.offset_y == 2048 - 240 / 2);
    assert(c.scissor_w == 320 && c.scissor_h == 240);
    assert(c.ortho_right == 320 && c.ortho_top == 240);

    /* The default is the named screen's instance, not a second table. */
    struct DisplayConfig d = display_config_default();
    assert(d.stride == BUFFER_WIDTH);
    assert(d.frame_bytes == BUFFER_WIDTH * BUFFER_HEIGHT * 4);
    printf("PASS: display geometry computes from its arguments\n");
}

static void test_buffers_do_not_alias(void) {
    struct DisplayConfig c = display_config_default();
    assert(c.frame_buffer_1 >= c.frame_buffer_0 + (uintptr_t)c.frame_bytes);
    assert(c.frame_buffer_2 >= c.frame_buffer_1 + (uintptr_t)c.frame_bytes);
    printf("PASS: draw, display and offscreen buffers do not alias\n");
}

int main(void) {
    printf("=== test_display_config ===\n");
    test_default_display_geometry();
    test_geometry_is_computed_from_arguments();
    test_buffers_do_not_alias();
    printf("OK: display config\n");
    return 0;
}
