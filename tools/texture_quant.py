#!/usr/bin/env python3
"""The ONE ABGR4444 quantisation implementation for the texture tools (GH #1326).

Mirrors src/quant.c, the path the PSP actually runs, including the #1069
already-quantised fast path and the #1641 flat-fill test. Both bakers import
this module — build_textures.py (build path: its output is compiled into the
EBOOT) and convert_assets.py (legacy hand-baker) — so the two can no longer
emit different pixels for the same art, which is what #1326 was filed for.

The triples that must agree are pinned by tests/unit/test_quant_parity.c:
    src/quant.c  ==  this module  ==  both bakers' call sites

Before #1326 build_textures.py quantised with a plain >> 4 while
convert_assets.py and the runtime applied Bayer 4x4 dithering, and
build_textures.py's own docstring called the two outputs "byte-identical".

Coordinate convention (same as the runtime): x, y are coordinates in the
power-of-two padded image, which for real pixels equal the source pixel
coordinates — pow2 padding only ever extends the right/bottom edges.

Neighbour convention (#1641), also the runtime's: the texels to the left of and
above this one in the region being quantised, as packed ABGR8888 words; `None`
means "outside the region" and counts as no difference, which is how the
runtime's loader passes a texel standing in for a missing neighbour.
"""

from typing import Optional

BAYER_4X4 = (
    ( 0,  8,  2, 10),
    (12,  4, 14,  6),
    ( 3, 11,  1,  9),
    (15,  7, 13,  5),
)


def dither_channel(ch: int, x: int, y: int) -> int:
    """Bayer 4x4 ordered dithering for one 8-bit channel.

    Mirrors dither_channel() in src/quant.c: add the matrix offset in
    [-8, +7] and clamp, before the >> 4 quantization.
    """
    dithered = ch + (BAYER_4X4[y & 3][x & 3] - 8)
    return max(0, min(255, dithered))


def _abgr_word(r: int, g: int, b: int, a: int) -> int:
    """Pack RGBA bytes into the ABGR 8888 word the quantiser compares.

    Only used for the flat-fill test, which asks whether two texels are the
    same colour; the packing is injective, so the comparison is the same one
    src/quant.c makes on its 32-bit pixels.
    """
    return (a << 24) | (b << 16) | (g << 8) | r


def is_already_4444(r: int, g: int, b: int, a: int) -> bool:
    """True when every 8-bit channel is already 4444-representable.

    Mirrors the fast-path test in convert_8888_to_4444_dithered(): every
    channel is a multiple of 17 (0x11), so its low nibble equals its high
    nibble. The C test is the same bit test on the packed ABGR word; this is
    that word, byte-for-byte.
    """
    word = _abgr_word(r, g, b, a)
    return (word & 0x0F0F0F0F) == ((word >> 4) & 0x0F0F0F0F)


def rgba_to_abgr4444(r: int, g: int, b: int, a: int) -> int:
    """RGBA 8-bit -> ABGR4444, no dithering.

    Mirrors convert_8888_to_4444() in src/quant.c.
    """
    return ((a >> 4) << 12) | ((b >> 4) << 8) | ((g >> 4) << 4) | (r >> 4)


def rgba_to_abgr4444_dithered(r: int, g: int, b: int, a: int, x: int, y: int,
                              left: Optional[int] = None, up: Optional[int] = None) -> int:
    """RGBA 8-bit -> ABGR4444 with Bayer 4x4 ordered dithering at (x, y).

    Mirrors convert_8888_to_4444_dithered() in src/quant.c, both guards
    included:

    - a texel that does not differ from the neighbours it is quantised next to
      is inside a flat fill and is converted exactly. Dithering it would
      alternate between two neighbouring levels across the 4x4 lattice, which
      is the grid every solid UI fill carried before #1641. `left` / `up` are
      the neighbours' packed ABGR8888 words; None means "outside the region"
      and counts as no difference.
    - an already-4444 pixel is converted exactly too, so flat colour art whose
      channels are multiples of 17 is byte-identical with and without the
      dither pass.

    A texel whose neighbour differs is dithered as before, gradients included.
    """
    if left is None:
        left = _abgr_word(r, g, b, a)
    if up is None:
        up = _abgr_word(r, g, b, a)
    if _abgr_word(r, g, b, a) == left == up:
        return rgba_to_abgr4444(r, g, b, a)

    if is_already_4444(r, g, b, a):
        return rgba_to_abgr4444(r, g, b, a)

    a4 = dither_channel(a, x, y) >> 4
    b4 = dither_channel(b, x, y) >> 4
    g4 = dither_channel(g, x, y) >> 4
    r4 = dither_channel(r, x, y) >> 4
    return (a4 << 12) | (b4 << 8) | (g4 << 4) | r4


def rgba_bytes_to_abgr4444_dithered(raw, w: int, h: int):
    """Quantise a whole RGBA byte buffer (R,G,B,A order, row-major, w*h pixels).

    The image-level entry point both bakers call, so the neighbourhood walk
    lives in exactly one place per language — this, and the loader loop in
    src/graphics.c. Returns a list of ABGR4444 values in image order.
    """
    out = []
    for y in range(h):
        for x in range(w):
            i = 4 * (y * w + x)
            left = None
            up = None
            if x > 0:
                left = _abgr_word(raw[i - 4], raw[i - 3], raw[i - 2], raw[i - 1])
            if y > 0:
                j = i - 4 * w
                up = _abgr_word(raw[j], raw[j + 1], raw[j + 2], raw[j + 3])
            out.append(rgba_to_abgr4444_dithered(raw[i], raw[i + 1], raw[i + 2], raw[i + 3], x, y,
                                                 left, up))
    return out
