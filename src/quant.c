/*
 * quant.c — THE ABGR4444 quantisation path (GH #1326).
 *
 * Moved verbatim out of src/graphics.c so that tests/unit/test_quant_parity.c
 * can link the shipped code instead of a transcription of it, and so the two
 * Python bakers have exactly one implementation to match
 * (tools/texture_quant.py). See src/quant.h for the rule that keeps the three
 * paths from drifting apart again.
 */
#include "quant.h"

// Bayer 4x4 dithering matrix for ordered dithering before quantization.
// Values 0-15, normalized to [-8, +7] offset range for 4-bit quantization.
static const int bayer4x4[4][4] = {
    { 0, 8, 2, 10},
    {12, 4, 14,  6},
    { 3, 11,  1,  9},
    {15,  7, 13,  5}
};

// ponytail: ordered dithering kills banding on gradients (joker shading, edition foil/holo)
// at zero memory cost. Bayer 4x4 adds ±8 to each channel before >> 4 quantization.
static inline int dither_channel(int ch8, int x, int y) {
    int dithered = ch8 + (bayer4x4[y & 3][x & 3] - 8);
    return (dithered < 0) ? 0 : (dithered > 255) ? 255 : dithered;
}

unsigned short convert_8888_to_4444(unsigned int color_8888) {
    // Extract each 8-bit channel from the 32-bit ABGR colour
    unsigned int a8 = (color_8888 & 0xFF000000) >> 24;
    unsigned int b8 = (color_8888 & 0x00FF0000) >> 16; // Blue byte
    unsigned int g8 = (color_8888 & 0x0000FF00) >> 8;  // Green byte
    unsigned int r8 = (color_8888 & 0x000000FF);       // Red byte

    // Convert each 8-bit channel to a 4-bit channel by taking the most significant 4 bits
    unsigned short a4 = a8 >> 4;
    unsigned short b4 = b8 >> 4;
    unsigned short g4 = g8 >> 4;
    unsigned short r4 = r8 >> 4;

    // Pack into 16-bit ABGR 4-4-4-4: AAAA-BBBB-GGGG-RRRR
    unsigned short color_4444 = (a4 << 12) | (b4 << 8) | (g4 << 4) | r4;

    return color_4444;
}

// Dithered variant — applies ordered dithering before quantization.
// Use for textures with gradients (joker art, edition overlays, card faces).
//
// #1641: dithering is for GRADIENTS. A flat fill has no fraction of a level to
// resolve, and the UI palette (#17191b, #121415, #2c3235, #323a3d — sidebar
// spec §2) is not a multiple of 17, so the Bayer offset moved such a texel
// between two neighbouring 4-bit levels on a 4x4 lattice: every solid UI fill
// rendered as a grid (docs/audit/WIDGETS-1635.md §3 C1, the report #1635 was
// filed for). A texel that does not differ from the neighbours it is quantised
// next to is inside a flat fill — nothing local varies, so there is no
// fraction to reconstruct — and takes the exact conversion.
//
// The test is on the texel's 8-bit VALUE, not on its plain 4-bit level: a
// gradient spends up to 16 texels inside one level, so a level-equality test
// would switch the dither off over exactly the runs it exists to smooth and
// bring the banding back (CHG-1641 measures it on a ramp).
//
// The residual is the boundary: a texel whose neighbour differs — the edge of
// a fill, or a step between two fills — is dithered as before, so a flat fill
// keeps a one-texel dithered fringe where it meets a different colour. That is
// the same dither it carried everywhere before #1641, confined to the texels
// that have a neighbour to compare against; the counts are in
// docs/changes/CHG-1641-flat-fill-dither.md.
unsigned short convert_8888_to_4444_dithered(unsigned int color_8888, int x, int y, unsigned int left,
                                             unsigned int up) {
    if (color_8888 == left && color_8888 == up)
        return convert_8888_to_4444(color_8888);

    // ponytail (#1069): skip the Bayer pass when the pixel is ALREADY 4444-
    // representable — each channel is a multiple of 17 (0x11), i.e. its low
    // nibble equals its high nibble. Dithering an already-exact level shifts it
    // onto a neighbouring one (noise on flat colours) and costs 4
    // dither_channel calls, so such pixels take the plain conversion instead:
    // exact by construction, which is the point. This is NOT "what the dither
    // would converge to" — 49 of the 64 level/x/y combinations would land
    // elsewhere — and tests/unit/test_quant_parity.c asserts both halves
    // (dither active on gradient pixels, fast path exact on these).
    // Big win on flat-color art (stickers/icons ~90% pre-quantized).
    if (((color_8888 & 0x0F0F0F0F) == ((color_8888 >> 4) & 0x0F0F0F0F)))
        return convert_8888_to_4444(color_8888);

    unsigned int a8 = (color_8888 & 0xFF000000) >> 24;
    unsigned int b8 = (color_8888 & 0x00FF0000) >> 16;
    unsigned int g8 = (color_8888 & 0x0000FF00) >> 8;
    unsigned int r8 = (color_8888 & 0x000000FF);

    // Apply Bayer 4x4 dithering before quantization
    unsigned short a4 = dither_channel(a8, x, y) >> 4;
    unsigned short b4 = dither_channel(b8, x, y) >> 4;
    unsigned short g4 = dither_channel(g8, x, y) >> 4;
    unsigned short r4 = dither_channel(r8, x, y) >> 4;

    return (a4 << 12) | (b4 << 8) | (g4 << 4) | r4;
}

// Convert 8888 to 5551 (5-bit color, 1-bit alpha). Same 2 B/px as 4444 but 32 color levels.
// ponytail: 5551 evaluation — better color depth for opaque art, but 1-bit alpha hardens AA edges.
// Decision: keep 4444 for now. 5551 would benefit joker/card art (mostly opaque), but edition
// overlays with translucent regions would lose smooth alpha gradients. Revisit if VRAM pressure
// demands it — would need per-texture format selection (4444 for translucent, 5551 for opaque).
unsigned short convert_8888_to_5551(unsigned int color_8888) {
    unsigned int a8 = (color_8888 & 0xFF000000) >> 24;
    unsigned int b8 = (color_8888 & 0x00FF0000) >> 16;
    unsigned int g8 = (color_8888 & 0x0000FF00) >> 8;
    unsigned int r8 = (color_8888 & 0x000000FF);

    // 5-bit channels: take top 5 bits (>> 3), 1-bit alpha: threshold at 128
    unsigned short a1 = (a8 >= 128) ? 1 : 0;
    unsigned short b5 = b8 >> 3;
    unsigned short g5 = g8 >> 3;
    unsigned short r5 = r8 >> 3;

    // Pack into 16-bit ABGR 1-5-5-5: A-BBBBB-GGGGG-RRRRR
    return (a1 << 15) | (b5 << 10) | (g5 << 5) | r5;
}
