/* test_sidebar_bake.c — #1005 sidebar-black-render discriminator.
 *
 * The issue claims the sidebar_bg carray is corrupt: manifest 128x512 vs
 * content 126x272, "draw UV lands in black padded region". This test proves
 * or refutes that on host, no emulator needed:
 *
 *   (a) manifest dims match the array size (128*512 entries);
 *   (b) unswizzling the carray (inverse of tools/build_textures.py swizzle)
 *       puts non-zero content in the ENTIRE draw region UV(0,0,126,272) —
 *       0x0000 = transparent black = the reported symptom;
 *   (c) padding outside the draw region is all-zero (content sits top-left,
 *       so the draw at (0,0) samples content, not padding);
 *   (d) the draw region has real color variation (baked buttons/widgets).
 */
#include <stdio.h>
#include <assert.h>
#include <string.h>
#include <stdint.h>

/* Pulls in tex_sidebar_bg_data[65536] (ABGR4444, pre-swizzled 128x512).
 * PSP-47 (#1072): carrays are generated at build time into build/host-gen/generated/
 * (not committed); tests/unit/Makefile generates them with
 * tools/build_textures.py --headers-only (#2623). */
#include "../../build/host-gen/generated/tex_sidebar_bg.c"
/* #2514: the draw region is the record's authored size, not a literal. This test used
 * to hard-code 126 and passed while the texture was 126; the number is now read from
 * the same header the draw reads, so the test cannot disagree with the panel. */
#include "../../build/host-gen/generated/tex_geometry.h"

#define BG_W TEX_GEOM_SIDEBAR_BG_W
#define BG_H TEX_GEOM_SIDEBAR_BG_H
#define BG_PAD_W 128 /* the carray is padded to a power of two */

/* Inverse of tools/build_textures.py swizzle(): 16-bit 8x8 blocks */
static void unswizzle_16(const uint16_t *in, uint16_t *out, int pw, int ph)
{
    int dst = 0;
    for (int blocky = 0; blocky < ph / 8; blocky++)
        for (int blockx = 0; blockx < pw / 8; blockx++)
            for (int j = 0; j < 8; j++) {
                int src = (blocky * 8 + j) * pw + blockx * 8;
                memcpy(out + src, in + dst, 8 * sizeof(uint16_t));
                dst += 8;
            }
}

int main(void)
{
    /* (a) manifest dims (tex_manifest.c:69) must match the array size */
    assert(sizeof(tex_sidebar_bg_data) / sizeof(tex_sidebar_bg_data[0]) == 128 * 512);

    uint16_t lin[128 * 512];
    unswizzle_16(tex_sidebar_bg_data, lin, 128, 512);

    /* (b) draw region UV(0,0,BG_W,BG_H) — sidebar.c — must be ALL non-zero */
    int draw_zeros = 0;
    for (int y = 0; y < BG_H; y++)
        for (int x = 0; x < BG_W; x++)
            if (lin[y * BG_PAD_W + x] == 0x0000)
                draw_zeros++;
    assert(draw_zeros == 0);

    /* (c) padding outside the draw region must be all-zero (top-left content) */
    int pad_nonzero = 0;
    for (int y = 0; y < BG_H; y++)
        for (int x = BG_W; x < BG_PAD_W; x++)
            if (lin[y * BG_PAD_W + x] != 0x0000)
                pad_nonzero++;
    for (int y = BG_H; y < 512; y++)
        for (int x = 0; x < 128; x++)
            if (lin[y * 128 + x] != 0x0000)
                pad_nonzero++;
    assert(pad_nonzero == 0);

    /* (d) draw region must have real variation (baked buttons/widgets) */
    static unsigned char seen[65536];
    int distinct = 0;
    for (int y = 0; y < 272; y++)
        for (int x = 0; x < 126; x++) {
            uint16_t v = lin[y * 128 + x];
            if (!seen[v]) {
                seen[v] = 1;
                distinct++;
            }
        }
    assert(distinct > 16);
    printf("OK: sidebar_bg draw region: %d distinct colors, 0 transparent-black, padding all-zero\n",
           distinct);
    return 0;
}
