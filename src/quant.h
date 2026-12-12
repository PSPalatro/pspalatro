/*
 * quant.h — the ONE ABGR4444 quantisation implementation (GH #1326).
 *
 * Three things turn 8-bit RGBA/ABGR art into PSP ABGR4444: the runtime texture
 * load (src/quant.c, called by graphics.c and the archive decoder), the
 * build-path baker (tools/build_textures.py, whose output is compiled into the
 * EBOOT) and the legacy hand-baker (tools/convert_assets.py). They used to
 * disagree — the baker that feeds the device quantised with a plain >> 4 while
 * the other two applied Bayer 4x4 dithering — and build_textures.py's docstring
 * called the two outputs "byte-identical" (#1326).
 *
 * The rule now: this file, tools/texture_quant.py and
 * tests/unit/test_quant_parity.c are pinned together. Both bakers import the
 * Python module, and the test recomputes one gradient fixture through the C code
 * and through the module and requires identical output — so changing one path
 * and not the others fails `make test` instead of silently shipping art the
 * runtime will read as different pixels.
 */
#pragma once

// ABGR 8888 -> ABGR4444, no dithering: the exact path (used by the dither's
// already-quantised fast path and by flat-colour art).
unsigned short convert_8888_to_4444(unsigned int color_8888);

// ABGR 8888 -> ABGR4444 with Bayer 4x4 ordered dithering at (x, y).
//
// The dither is for textures with gradients (joker art, edition overlays, card
// faces): it resolves a fraction of a 4-bit level, which a gradient has and a
// flat fill does not. `left` and `up` are the ABGR 8888 words of the
// neighbouring texels this pixel is quantised next to; pass color_8888 itself
// where a neighbour is outside the region being quantised, so an edge counts
// as "no difference". A texel equal to both neighbours is inside a flat fill
// and takes the exact conversion — dithering it instead alternates between two
// neighbouring levels across the 4x4 lattice, which is the grid on every solid
// UI fill that #1635 reported (#1641).
unsigned short convert_8888_to_4444_dithered(unsigned int color_8888, int x, int y, unsigned int left, unsigned int up);

// ABGR 8888 -> ABGR5551 (5-bit colour, 1-bit alpha), moved here with the rest.
// Not reached by any shipping path today — 4444 is the format everywhere — kept
// beside the 4444 converters rather than left orphaned in graphics.c.
unsigned short convert_8888_to_5551(unsigned int color_8888);
