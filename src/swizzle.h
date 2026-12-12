#pragma once

#include <stdint.h>

// ============================================================================
//  swizzle.h — PSP GE texture swizzle (GH #1331)
//
//  Moved out of graphics.c so the host-side unit tests can link the exact
//  code the game runs and pin it against the Python implementations in
//  tools/build_textures.py and tools/convert_assets.py
//  (tests/unit/test_swizzle_parity.c).
//
//  `width` is in BYTES for both entry points — 16-bit callers pass pw * 2.
//  Block layout: 16 bytes wide x 8 rows, i.e. 8 16-bit pixels per row.
// ============================================================================

void swizzle_fast(uint8_t *out, const uint8_t *in, unsigned int width, unsigned int height);
void swizzle_fast_16bit(uint8_t *out, const uint8_t *in, unsigned int width, unsigned int height);
