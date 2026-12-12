#include "swizzle.h"

// ============================================================================
//  swizzle.c — PSP GE texture swizzle (GH #1331)
//
//  Moved verbatim out of graphics.c: the bodies below were byte-identical and
//  had no PSP or project dependencies, so hosting them in their own TU lets
//  tests/unit/test_swizzle_parity.c link the exact code the game runs and
//  compare it against the Python copies in tools/.
//
//  `width` is in BYTES — 16-bit callers pass pw * 2 (there is a matching pair
//  of Python implementations, one per tool, and nothing pinned them together
//  before the parity test).
// ============================================================================

/* gcc-only knob: clang has no -Wmaybe-uninitialized and warns about the
 * unknown group. The original graphics.c pragma had the same problem. */
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wmaybe-uninitialized"
#endif
void swizzle_fast(uint8_t *out, const uint8_t *in, unsigned int width, unsigned int height) {
    unsigned int blockx, blocky;
    unsigned int j;

    unsigned int width_blocks = (width / 16);
    unsigned int height_blocks = (height / 8);

    unsigned int src_pitch = (width - 16) / 4;
    unsigned int src_row = width * 8;

    const uint8_t *ysrc = in;
    uint32_t *dst = (uint32_t *)out;

    for (blocky = 0; blocky < height_blocks; ++blocky) {
        const uint8_t *xsrc = ysrc;
        for (blockx = 0; blockx < width_blocks; ++blockx) {
            const uint32_t *src = (uint32_t *)xsrc;
            for (j = 0; j < 8; ++j) {
                *(dst++) = *(src++);
                *(dst++) = *(src++);
                *(dst++) = *(src++);
                *(dst++) = *(src++);
                src += src_pitch;
            }
            xsrc += 16;
        }
        ysrc += src_row;
    }
}
#if defined(__GNUC__) && !defined(__clang__)
#pragma GCC diagnostic pop
#endif

// ponytail: 16-bit variant — all 16-bit textures use 8-pixel blocks matching
// swizzle_fast() (the archive pipeline).  swizzle_fast_16bit() is kept for
// callers that specifically request the function; it now matches swizzle_fast().
void swizzle_fast_16bit(uint8_t *out, const uint8_t *in, unsigned int width, unsigned int height) {
    unsigned int blockx, blocky;
    unsigned int j;

    unsigned int width_blocks = (width / 16);
    unsigned int height_blocks = (height / 8);

    unsigned int src_pitch = (width - 16) / 4;
    unsigned int src_row = width * 8;

    const uint8_t *ysrc = in;
    uint32_t *dst = (uint32_t *)out;

    for (blocky = 0; blocky < height_blocks; ++blocky) {
        const uint8_t *xsrc = ysrc;
        for (blockx = 0; blockx < width_blocks; ++blockx) {
            const uint32_t *src = (uint32_t *)xsrc;
            for (j = 0; j < 8; ++j) {
                *(dst++) = *(src++);
                *(dst++) = *(src++);
                *(dst++) = *(src++);
                *(dst++) = *(src++);
                src += src_pitch;
            }
            xsrc += 16;
        }
        ysrc += src_row;
    }
}
