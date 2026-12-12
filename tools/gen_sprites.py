#!/usr/bin/env python3
"""gen_sprites.py — procedural pixel-art sprite generator for PSPalatro.

Recipe-based: every sprite is a Recipe = {name, default size, draw_fn,
palette dicts, keywords}. Draw fns return an RGBA tuple or None (transparent)
per pixel; palettes provide the colors so "regen with warmer gold" is a
parameter change, not a rewrite.

The 5 original sprites (player_ship/enemy/coin/tile/powerup) render
byte-identical to their committed PNGs when called with their default
"classic" palette — the committed carrays in src/generated/ must stay
byte-identical (tools/build_textures.py --verify enforces this).

All sprites use flat opaque colors (alpha 0 only outside the body): 4444 has
just 16 alpha levels, so semi-transparent fringes render muddy on PSP.

Stdlib only: pixels are computed procedurally and PNGs are encoded with
zlib+struct (no PIL). The self-check decodes each PNG back with plain zlib
inflate and asserts the dimensions match what was written.

Usage:
    python3 tools/gen_sprites.py              # regenerate all + self-check + report
    python3 tools/gen_sprites.py --validate   # exit != 0 if any sprite > 512x512
    python3 tools/gen_sprites.py --selfcheck  # decode+verify existing PNGs only
"""

import argparse
import math
import struct
import sys
import zlib
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
OUTDIR = ROOT / "assets" / "generated" / "recipes"
MAX_DIM = 512  # PSP GE hardware texture limit


# ── PNG encode/decode (pure stdlib) ─────────────────────────────────

def _chunk(tag: bytes, data: bytes) -> bytes:
    return (struct.pack(">I", len(data)) + tag + data
            + struct.pack(">I", zlib.crc32(tag + data) & 0xFFFFFFFF))


def encode_png(w: int, h: int, rgba: bytearray) -> bytes:
    """Encode an 8-bit RGBA PNG (filter 0 per row, no interlace) to bytes."""
    ihdr = struct.pack(">IIBBBBB", w, h, 8, 6, 0, 0, 0)
    raw = b"".join(b"\x00" + bytes(rgba[y * w * 4:(y + 1) * w * 4]) for y in range(h))
    return (b"\x89PNG\r\n\x1a\n" + _chunk(b"IHDR", ihdr)
            + _chunk(b"IDAT", zlib.compress(raw, 9)) + _chunk(b"IEND", b""))


def write_png(path: Path, w: int, h: int, rgba: bytearray) -> None:
    """Write an 8-bit RGBA PNG (filter 0 per row, no interlace)."""
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(encode_png(w, h, rgba))


def decode_png(path: Path) -> tuple:
    """Parse PNG chunks, inflate IDAT, return (w, h).  Asserts sanity."""
    data = path.read_bytes()
    assert data[:8] == b"\x89PNG\r\n\x1a\n", f"{path}: not a PNG"
    w = h = 0
    idat = b""
    pos = 8
    while pos < len(data):
        (ln,) = struct.unpack(">I", data[pos:pos + 4])
        tag = data[pos + 4:pos + 8]
        payload = data[pos + 8:pos + 8 + ln]
        crc = data[pos + 8 + ln:pos + 12 + ln]
        assert crc == struct.pack(">I", zlib.crc32(tag + payload) & 0xFFFFFFFF), \
            f"{path}: bad CRC in {tag!r}"
        if tag == b"IHDR":
            w, h, bd, ct, *_ = struct.unpack(">IIBBBBB", payload)
            assert (bd, ct) == (8, 6), f"{path}: only 8-bit RGBA supported"
        elif tag == b"IDAT":
            idat += payload
        pos += 12 + ln
    raw = zlib.decompress(idat)
    assert len(raw) == h * (w * 4 + 1), f"{path}: raw size {len(raw)} != {h * (w * 4 + 1)}"
    return w, h


# ── Shared geometry helpers ─────────────────────────────────────────

def _in_poly(px, py, pts):
    """Nonzero-winding point-in-polygon — fills star centers & concave polys."""
    wn = 0
    n = len(pts)
    for i in range(n):
        x1, y1 = pts[i]
        x2, y2 = pts[(i + 1) % n]
        if y1 <= py:
            if y2 > py and (x2 - x1) * (py - y1) - (y2 - y1) * (px - x1) > 0:
                wn += 1
        elif y2 <= py and (x2 - x1) * (py - y1) - (y2 - y1) * (px - x1) < 0:
            wn -= 1
    return wn != 0


NEIGHBORS4 = ((1, 0), (-1, 0), (0, 1), (0, -1))


# ── The original 5 (byte-locked via "classic" palettes) ─────────────
# Ported 1:1 from the pre-recipe painters; classic palette colors are the
# exact original constants, so pixel output is unchanged.

def ship(x, y, w, h, c):
    """Player ship 32x32: triangle hull, wings, cockpit, engine flame."""
    if 26 <= y <= 29 and 13 <= x <= 18:            # engine flame (gradient)
        return (255, max(c["flame_g_min"], c["flame_g"] - (y - 26) * 30),
                c["flame_r"], 255)
    if y == 30 and 14 <= x <= 17:
        return c["flame_tip"]
    if y in (24, 25) and 4 <= x <= 27:             # wings
        return c["wing"]
    if 4 <= y <= 24:                               # hull triangle
        half = max(0, (y - 4) * 11 // 21)
        if abs(x - 16) <= half:
            if y <= 6 or abs(x - 16) == half:
                return c["hull_outline"]
            return c["hull"]
    if 12 <= y <= 13 and abs(x - 16) <= 1:         # cockpit
        return c["cockpit"]
    return None


def enemy(x, y, w, h, c):
    """Enemy 32x32: saucer body, dome, red eye, underglow lights."""
    if 14 <= x <= 17 and 14 <= y <= 16:            # eye
        return c["eye"]
    if 15 <= x <= 16 and y == 13:
        return c["eye_top"]
    if y <= 13 and (x - 16) ** 2 / 25.0 + (y - 11) ** 2 / 12.25 <= 1.0:
        return c["dome"]
    if (x - 15.5) ** 2 / 121.0 + (y - 15.0) ** 2 / 49.0 <= 1.0:
        return c["body_up"] if y <= 16 else c["body_dn"]
    if y == 21 and x in (11, 13, 16, 19, 21):      # underglow
        return c["glow"]
    return None


def coin(x, y, w, h, c):
    """Coin 16x16: gold disc, dark rim, top-left highlight."""
    d = ((x - 7.5) ** 2 + (y - 7.5) ** 2) ** 0.5
    if d > 6.5:
        return None
    if d > 5.5:
        return c["rim"]
    if d > 3.0:
        if x < 7.5 and y < 7.5:
            return c["light"]
        return c["body"]
    if d > 1.6:
        return c["inner"]
    return c["center"]


def tile(x, y, w, h, c):
    """Tile 64x64: border, bevel frame, corner studs, center diamond."""
    if x < 2 or y < 2 or x >= 62 or y >= 62:
        return c["border"]
    if x < 4 or y < 4 or x >= 60 or y >= 60:
        return c["bevel_hi"] if (x < 4 or y < 4) else c["bevel_lo"]
    if (5 <= x <= 7 or 56 <= x <= 58) and (5 <= y <= 7 or 56 <= y <= 58):
        return c["stud"]
    m = abs(x - 31.5) + abs(y - 31.5)
    if m <= 9:
        return c["diamond"] if m <= 7 else c["diamond_dk"]
    return c["field"]


def powerup(x, y, w, h, c):
    """Powerup 24x24 (NPOT on purpose): lightning bolt over solid gem body."""
    bx, by = x - 11.5, y - 11.5
    if -1 <= bx <= 1 and 2 <= by <= 18:            # bolt stem
        return c["bolt"] if bx == 0 else c["bolt_light"]
    if 4 <= by <= 7 and -3 <= bx <= -1:
        return c["bolt_light"]                     # zig left
    if 8 <= by <= 11 and 1 <= bx <= 3:
        return c["bolt_light"]                     # zig right
    if 12 <= by <= 15 and -3 <= bx <= -1:
        return c["bolt_light"]                     # zig left
    if 16 <= by <= 18 and -2 <= bx <= -1:
        return c["bolt_light"]                     # bolt tip
    d = ((x - 11.5) ** 2 + (y - 11.5) ** 2) ** 0.5
    if d <= 11:
        if d > 9:
            return c["rim"]
        return c["body"]
    return None


# ── New recipes (palette-driven) ────────────────────────────────────

def heart(x, y, w, h, c):
    """Heart 16x16: two lobes + wedge, 1px outline, top-left highlight."""
    def inside(px, py):
        if (px - 5.3) ** 2 + (py - 5.5) ** 2 <= 3.6 ** 2:
            return True
        if (px - 9.7) ** 2 + (py - 5.5) ** 2 <= 3.6 ** 2:
            return True
        return _in_poly(px, py, [(3.3, 6.8), (11.7, 6.8), (7.5, 13.8)])
    if not inside(x, y):
        return None
    for dx, dy in NEIGHBORS4:
        if not inside(x + dx, y + dy):
            return c["outline"]
    if (x - 4.4) ** 2 + (y - 4.6) ** 2 <= 2.2 ** 2:
        return c["light"]
    return c["body"]


# Gem 24x24 facets (three polygons covering the stone)
GEM_LIGHT = [(12, 2), (5, 8), (12, 10)]
GEM_BODY = [(12, 10), (5, 8), (19, 8)]
GEM_DARK = [(12, 10), (19, 8), (15, 18), (12, 21), (9, 18), (5, 8)]


def gem(x, y, w, h, c):
    """Faceted gem 24x24: crown highlight, body, deep pavilion, 1px rim."""
    def inside(px, py):
        return (_in_poly(px, py, GEM_LIGHT) or _in_poly(px, py, GEM_BODY)
                or _in_poly(px, py, GEM_DARK))
    if not inside(x, y):
        return None
    for dx, dy in NEIGHBORS4:
        if not inside(x + dx, y + dy):
            return c["outline"]
    if _in_poly(x, y, GEM_LIGHT):
        return c["light"]
    if _in_poly(x, y, GEM_BODY):
        return c["body"]
    return c["dark"]


def chip(x, y, w, h, c):
    """Poker chip 32x32: dark outer rim, palette band, light inner ring,
    4-lobe center design. Balatro-style scoring chip, flat opaque colors."""
    cx, cy = 15.5, 15.5
    dx, dy = x - cx, y - cy
    r = (dx * dx + dy * dy) ** 0.5
    if r > 15.0:
        return None
    if r > 13.5:
        return c["rim"]                            # outer rim (dark)
    if r > 10.5:
        return c["band"]                           # main band (palette color)
    if r > 8.0:
        return c["inner"]                          # inner band (lighter)
    if r <= 1.6:
        return c["center"]                         # center dot
    for lx, ly in ((2.6, 0), (-2.6, 0), (0, 2.6), (0, -2.6)):  # 4-lobe design
        if (dx - lx) ** 2 + (dy - ly) ** 2 <= 1.3 ** 2:
            return c["inner"]
    return c["band"]                               # center disc


# ── Spec-driven rendering (v3) ──────────────────────────────────────
# draw_spec() renders a vision-produced STRUCTURE spec (JSON), not a recipe:
# canvas + grid of cells; cell shapes "rounded_rect_frame" (1px hollow
# rounded-rect outline with stepped 3x3 corner cutouts — matches the measured
# block_chips_52x31 frame pattern) and "circle" (concentric rim/band/inner/
# center rings, mirroring the chip recipe proportions).

def hexcolor(s):
    """'#RRGGBB' → (r, g, b, 255)."""
    s = s.strip().lstrip("#")
    assert len(s) == 6, f"bad hex color {s!r}"
    return (int(s[0:2], 16), int(s[2:4], 16), int(s[4:6], 16), 255)


def _cell_frame(dx, dy, w, h, k):
    """True if (dx,dy) is a frame pixel of a rounded-rect frame cell: 1px
    hollow outline, stepped k×k corner cutouts. Pattern verified against
    block_chips_52x31.png (k=3)."""
    # straight edges, inset by the corner cut
    if (dy == 0 or dy == h - 1) and k <= dx <= w - k - 1:
        return True
    if (dx == 0 or dx == w - 1) and k <= dy <= h - k - 1:
        return True
    # corner arcs — the 1px wrap bridging the cuts (TL: (1,1),(2,1),(1,2) @ k=3)
    if 1 <= dx <= k - 1 and dy == 1:                # TL horiz
        return True
    if dx == 1 and 2 <= dy <= k - 1:                # TL vert
        return True
    if w - k <= dx <= w - 2 and dy == 1:            # TR horiz
        return True
    if dx == w - 2 and 2 <= dy <= k - 1:            # TR vert
        return True
    if 1 <= dx <= k - 1 and dy == h - 2:            # BL horiz
        return True
    if dx == 1 and h - k <= dy <= h - 3:            # BL vert
        return True
    if w - k <= dx <= w - 2 and dy == h - 2:        # BR horiz
        return True
    if dx == w - 2 and h - k <= dy <= h - 3:        # BR vert
        return True
    return False


def _frame_cell(dx, dy, w, h, k, fg, interior):
    """Color for pixel (dx,dy) of a rounded_rect_frame cell: fg outline,
    interior (fill color or background) inside the frame, None = transparent
    corner cutout."""
    if _cell_frame(dx, dy, w, h, k):
        return fg
    if (dy == 0 or dy == h - 1) and (dx < k or dx >= w - k):
        return None
    if (dx == 0 or dx == w - 1) and (dy < k or dy >= h - k):
        return None
    return interior


def _circle_cell(dx, dy, w, h, layers, bg):
    """Color for pixel (dx,dy) of a circle cell: rim/band/inner rings + center
    (proportions mirror the chip recipe: 1 / 0.9 / 0.7 / 0.53)."""
    r = min(w, h) / 2.0
    cx, cy = (w - 1) / 2.0, (h - 1) / 2.0
    d = ((dx - cx) ** 2 + (dy - cy) ** 2) ** 0.5
    if d > r:
        return None
    if d > r * 0.9:
        return layers.get("rim", bg)
    if d > r * 0.7:
        return layers.get("band", bg)
    if d > r * 0.53:
        return layers.get("inner", bg)
    return layers.get("center", layers.get("band", bg))


def _center_icon(buf, w, ox, oy, cw, ch, icon):
    """Draw center_icon ({shape: dot|star|star4, color}) at the cell center."""
    color = hexcolor(icon["color"])
    cx, cy = ox + (cw - 1) / 2.0, oy + (ch - 1) / 2.0
    r = min(cw, ch) * 0.2
    def set_px(px, py):
        if 0 <= px < w and 0 <= py < len(buf) // (4 * w):
            i = (py * w + px) * 4
            buf[i:i + 4] = bytes(color)
    shape = icon.get("shape", "dot")
    if shape == "none":
        return
    if shape in ("star", "star4"):
        n = 10 if shape == "star" else 8          # 5-pt star vs 4-pt sparkle
        outer = 1.6 if shape == "star" else 1.0
        inner = 0.7 if shape == "star" else 0.35
        pts = []
        for i in range(n):
            rr = r * outer if i % 2 == 0 else r * inner
            a = math.radians(-90 + i * (360 / n))
            pts.append((cx + rr * math.cos(a), cy + rr * math.sin(a)))
        span = int(r * 2) + 1
        for dy in range(-span, span + 1):
            for dx in range(-span, span + 1):
                if _in_poly(cx + dx, cy + dy, pts):
                    set_px(round(cx) + dx, round(cy) + dy)
    else:  # dot
        for dy in range(-int(r), int(r) + 1):
            for dx in range(-int(r), int(r) + 1):
                if dx * dx + dy * dy <= r * r:
                    set_px(round(cx) + dx, round(cy) + dy)


def _in_corner_cut(dx, dy, w, h, k):
    """True if (dx,dy) is removed by a stepped rounded corner (radius k):
    per corner, the staircase beyond the diagonal (u+v >= k), transparent."""
    for ux, vx in ((dx, dy), (w - 1 - dx, dy), (dx, h - 1 - dy), (w - 1 - dx, h - 1 - dy)):
        if ux < k and vx < k and ux + vx >= k:
            return True
    return False


def _solid_cell(dx, dy, w, h, k, rings, fill):
    """Color for pixel (dx,dy) of a rounded_rect_solid cell: concentric ring
    bands (outside→inside: [(color, thickness_px)…]) then fill, with stepped
    rounded corners (radius k). None = transparent corner cutout."""
    if _in_corner_cut(dx, dy, w, h, k):
        return None
    d = min(dx, w - 1 - dx, dy, h - 1 - dy)
    acc = 0
    for color, t in rings:
        if d < acc + t:
            return color
        acc += t
    return fill


# Measured Balatro chip corner bevel — the 45° light/dark gradient is irregular
# (not a closed form), so the corner rows are encoded as letter templates
# (A=fill, B=#C7D6D9, C=#7C9195, D=#4F6367, E=#445457, W=#FDFDFD). Used when
# the spec's corner_cuts + body match the measured chip (below); other stepped
# specs fall back to the ring-stack model (_stepped_chip_rings).
_CHIP_CUTS = [10, 7, 5, 4, 3, 2, 2, 1, 1, 1, 0]
_CHIP_BODY = (27, 27)
_CHIP_TEMPLATE_TOP = [
    "WCCCCCW", "WWWADDDDDAWWW", "WWAAAAADDDAAAAAWW", "CDAAAAAADDDAAAAAADC",
    "CDDDAAAAAEEEAAAAADDDC", "CDDDDDAABBBBBBBAADDDDDC", "WADDDEBBWWWWWWWBBEDDDAW",
    "WAAADEBWWAAAAAAAWWBEDAAAW", "WAAAABWAAAAAAAAAAAWBAAAAW", "WAAAABWAAAAAAAAAAAWBAAAAW",
    "WAAAABWAAAAAAAAAAAAAWBAAAAW",
]
_CHIP_TEMPLATE_BOTTOM = [
    "BEEEEEB", "BBBBEEEEEBBBB", "EBBBBWCCCCCWBBBBE", "EEBWWWADDDDDAWWWBEE",
    "EECWAAAAADDDAAAAAWCEE", "BECDAAAAAADDDAAAAAADCEB", "BCDDDAAAWWCCCWWAAADDDCB",
    "BWDDDDDWWBBBBBBBWWDDDDDWB", "BWADDDCBBAAAAAAABBCDDDAWB", "WAAADCBAAAAAAAAAAABCDAAAW",
    "BWAAAWBAAAAAAAAAAAAABWAAAWB",
]
_CHIP_TEMPLATE_STRAIGHT = [
    "CDDDEBAAAAAAAAAAAAAAABEDDDC", "CDDDEBAAAAAAAAAAAAAAABEDDDC",
    "CDDDEBWAAAAAAAAAAAAAWBEDDDC", "WAAAWBAAAAAAAAAAAAAAABWAAAW",
    "BWAAAWBAAAAAAAAAAAAABWAAAWB",
]
# 4-bit-representable chip palette (n*17 per channel — survives 4444 exactly):
# A=fill, B=#CDDDDD, C=#779999, D=#557777, E=#445555, W=#FFFFFF.
_CHIP_LETTER_COLORS = {
    "A": None,  # fill (resolved per spec)
    "B": (204, 221, 221, 255), "C": (119, 153, 153, 255),
    "D": (85, 119, 119, 255), "E": (68, 85, 85, 255), "W": (255, 255, 255, 255),
}


def _stepped_chip_templates(dx, dy, cw, ch, cuts, fill):
    """Exact replica path for the measured Balatro chip geometry: corner rows
    painted from the bevel templates, straight rows from templates too."""
    n = len(cuts)
    r = dy
    if r < 0 or r >= ch:
        return None
    if r < n:
        template = _CHIP_TEMPLATE_TOP[r]
        cut = cuts[r]
    elif r < n + len(_CHIP_TEMPLATE_STRAIGHT):
        template = _CHIP_TEMPLATE_STRAIGHT[r - n]
        cut = 0
    else:
        db = ch - 1 - r
        template = _CHIP_TEMPLATE_BOTTOM[db]
        cut = cuts[db]
    start, end = cut, cw - 1 - cut
    ti = dx - start
    if ti < 0 or ti >= len(template):
        return None
    letter = template[ti]
    if letter == "A":
        return fill
    return _CHIP_LETTER_COLORS.get(letter) or fill


def _stepped_chip_rings(dx, dy, cw, ch, cuts, stacks, fill):
    """Generic stepped-corner chip: side ring stacks on the straight spans,
    top/bottom stacks in the corner bands, diagonal-bevel margins. Used for
    stepped specs other than the measured Balatro chip geometry."""
    n = len(cuts)
    r = dy
    if r < 0 or r >= ch:
        return None
    if r < n:
        cut = cuts[r]
    elif r <= ch - 1 - n:
        cut = 0
    else:
        cut = cuts[ch - 1 - r]
    start, end = cut, cw - 1 - cut
    if dx < start or dx > end:
        return None
    dl, dr = dx - start, end - dx
    dt, db = r, ch - 1 - r
    top = stacks.get("top", [])
    left = stacks.get("left", [])
    right = stacks.get("right", [])
    bottom = stacks.get("bottom", [])

    def ring(stack, d):
        acc = 0
        for color, t in stack:
            if d < acc + t:
                return color
            acc += t
        return None

    margin = [1, 4, 7, 8, 9, 8, 8, 9]
    edge_d = [1, 3, 2, 2, 4, 6, 8, 9]
    if dt < len(top):
        m = margin[dt] if dt < len(margin) else margin[-1]
        e = edge_d[dt] if dt < len(edge_d) else edge_d[-1]
        if dl >= m and dr >= m:
            return ring(top, dt) or fill
        if dl < e:
            c = ring(left, dl)
            if c is not None:
                return c if dt > 2 else (253, 253, 253, 255)
        if dr < e:
            c = ring(right, dr)
            if c is not None:
                return c if dt > 2 else (253, 253, 253, 255)
        return fill
    if db < len(bottom):
        m = margin[db] if db < len(margin) else margin[-1]
        e = edge_d[db] if db < len(edge_d) else edge_d[-1]
        if dl >= m and dr >= m:
            return ring(bottom, db) or fill
        if dl < e:
            c = ring(left, dl)
            if c is not None:
                return c
        if dr < e:
            c = ring(right, dr)
            if c is not None:
                return c
        return fill
    c = ring(left, dl)
    if c is not None and dl <= dr:
        return c
    c = ring(right, dr)
    if c is not None:
        return c
    return fill


def _stepped_chip(dx, dy, cw, ch, cuts, stacks, fill):
    """Stepped-corner chip: exact measured-geometry replica for the Balatro
    chip (templates), generic ring-stack model otherwise."""
    if cuts == _CHIP_CUTS and (cw, ch) == _CHIP_BODY:
        return _stepped_chip_templates(dx, dy, cw, ch, cuts, fill)
    return _stepped_chip_rings(dx, dy, cw, ch, cuts, stacks, fill)


def draw_spec(spec):
    """Render a vision/LLM-produced structure spec → (w, h, rgba bytearray).
    spec = {canvas:{w,h}, [grid:], chip:{shape,layers[,center_icon]},
    background}. A spec may carry a grid of cells OR a single top-level shape
    (grid omitted → the shape spans the canvas 1x1). Fails loudly if the grid
    does not fit the canvas."""
    w, h = spec["canvas"]["w"], spec["canvas"]["h"]
    assert w <= MAX_DIM and h <= MAX_DIM, \
        f"spec canvas {w}x{h} exceeds PSP {MAX_DIM}x{MAX_DIM} max"
    grid = spec.get("grid")
    if grid is None:
        grid = {"cols": 1, "rows": 1, "spacing_x_px": w, "spacing_y_px": h,
                "first_chip_origin": {"x": 0, "y": 0}}
    chip = spec["chip"]
    ncols, nrows = grid["cols"], grid["rows"]
    sx, sy = grid["spacing_x_px"], grid["spacing_y_px"]
    ox0, oy0 = grid["first_chip_origin"]["x"], grid["first_chip_origin"]["y"]
    if ox0 + ncols * sx > w or oy0 + nrows * sy > h:
        raise ValueError(f"spec grid {ncols}x{nrows} at pitch {sx}x{sy} from "
                         f"({ox0},{oy0}) overflows canvas {w}x{h}")
    bg_raw = spec["background"]
    if bg_raw in ("none", "transparent"):
        bg = (0, 0, 0, 0)  # fully transparent canvas
    else:
        bg = hexcolor(bg_raw)
    buf = bytearray(w * h * 4)
    for i in range(0, len(buf), 4):
        buf[i:i + 4] = bytes(bg)
    layers = {l["role"]: hexcolor(l["color"]) for l in chip.get("layers", [])}
    shape = chip["shape"]
    cw, ch = sx, sy
    # rounded_rect_solid params: concentric ring bands (outside→inside) + fill
    RING_ORDER = ("rim", "border", "band", "highlight")
    ring_layers = {}
    for l in chip.get("layers", []):
        if l["role"] in RING_ORDER:
            ring_layers[l["role"]] = l
    rings = [(hexcolor(ring_layers[role]["color"]),
              int(ring_layers[role].get("thickness_px", 1)))
             for role in RING_ORDER if role in ring_layers]
    k = int(chip.get("corner_radius_px", 3))
    for l in chip.get("layers", []):
        if l["role"] == "fill":
            k = int(l.get("corner_radius_px", k))
    # stepped-corner chip (corner_cuts + rings_side): measured Balatro chip
    chip_cuts = chip.get("corner_cuts")
    rings_side = chip.get("rings_side")
    if rings_side:
        rings_side = {side: [(hexcolor(l["color"]),
                              int(l.get("thickness_px", 1))) for l in lst]
                      for side, lst in rings_side.items()}
    body = chip.get("body") or spec.get("body") or {}
    box = body.get("size") or body.get("width")
    for r in range(nrows):
        for c in range(ncols):
            ox, oy = ox0 + c * sx, oy0 + r * sy
            bd_w = int(box) if box else cw
            bd_h = int(body.get("height", ch)) if body else ch
            bdx0 = int(body.get("offset_x", 0)) if body else 0
            bdy0 = int(body.get("offset_y", 0)) if body else 0
            for dy in range(ch):
                for dx in range(cw):
                    if shape == "rounded_rect_frame":
                        # interior = fill-role layer when present (else canvas bg)
                        color = _frame_cell(dx, dy, cw, ch, 3,
                                            layers.get("frame", bg),
                                            layers.get("fill", bg))
                    elif shape == "rounded_rect_solid" and chip_cuts and rings_side:
                        color = _stepped_chip(dx - bdx0, dy - bdy0, bd_w, bd_h,
                                              chip_cuts, rings_side,
                                              layers.get("fill", bg))
                    elif shape == "rounded_rect_solid":
                        color = _solid_cell(dx, dy, cw, ch, k, rings,
                                            layers.get("fill", bg))
                    elif shape == "circle":
                        color = _circle_cell(dx, dy, cw, ch, layers, bg)
                    else:
                        raise ValueError(f"unknown spec chip shape {shape!r}")
                    xx, yy = ox + dx, oy + dy
                    if 0 <= xx < w and 0 <= yy < h:
                        i = (yy * w + xx) * 4
                        if color is None:
                            buf[i:i + 4] = bytes((0, 0, 0, 0))  # transparent cut
                        else:
                            buf[i:i + 4] = bytes(color)
            if chip.get("center_icon"):
                _center_icon(buf, w, ox, oy, cw, ch, chip["center_icon"])
    return w, h, buf


# ── Palettes ─────────────────────────────────────────────────────────

def _pal(body, outline, light, dark):
    return {"body": body, "outline": outline, "light": light, "dark": dark}


# Shared 4-role palettes for the new recipes.
PAL_GOLD = _pal((230, 190, 80, 255), (150, 110, 30, 255), (250, 215, 120, 255), (190, 150, 55, 255))
PAL_RED = _pal((220, 80, 80, 255), (120, 30, 30, 255), (245, 140, 140, 255), (160, 45, 45, 255))
PAL_TEAL = _pal((70, 190, 190, 255), (30, 110, 110, 255), (140, 235, 235, 255), (40, 130, 130, 255))
PAL_GREEN = _pal((110, 190, 90, 255), (50, 120, 40, 255), (170, 235, 140, 255), (70, 140, 55, 255))
PAL_PURPLE = _pal((170, 120, 220, 255), (90, 55, 140, 255), (215, 180, 245, 255), (125, 80, 170, 255))
NEW_PALS = {"gold": PAL_GOLD, "red": PAL_RED, "teal": PAL_TEAL,
            "green": PAL_GREEN, "purple": PAL_PURPLE}

# Poker chip roles: rim (dark edge) / band (main color) / inner (lighter ring) / center (dot).
CHIP_PALS = {
    "gold": {"rim": (138, 90, 0, 255), "band": (232, 184, 48, 255),
             "inner": (248, 216, 120, 255), "center": (255, 252, 235, 255)},
    "blue": {"rim": (30, 50, 110, 255), "band": (70, 110, 210, 255),
             "inner": (150, 185, 245, 255), "center": (245, 250, 255, 255)},
    "red": {"rim": (110, 25, 20, 255), "band": (210, 60, 50, 255),
            "inner": (245, 150, 140, 255), "center": (255, 245, 240, 255)},
}


# ── Recipe registry ──────────────────────────────────────────────────

def _lum(c):
    """Perceived luminance of a (r,g,b,a) color (0-255)."""
    return 0.2126 * c[0] + 0.7152 * c[1] + 0.0722 * c[2]


class Recipe:
    __slots__ = ("name", "size", "draw", "palettes", "default_palette",
                 "keywords", "note", "role_order")

    def __init__(self, name, size, draw, palettes, default_palette, keywords, note=""):
        self.name = name
        self.size = size
        self.draw = draw
        self.palettes = palettes
        self.default_palette = default_palette
        self.keywords = keywords
        self.note = note
        # Color roles of the default palette, darkest → lightest. Reference-
        # guided redraws map an extracted color list onto this order (slot 0 =
        # rim/outline … last slot = highlight/center).
        self.role_order = [k for k in self.palettes[self.default_palette]
                           if isinstance(self.palettes[self.default_palette][k], tuple)]
        self.role_order.sort(key=lambda k: _lum(self.palettes[self.default_palette][k]))

    def _list_to_colors(self, colors_list):
        """Map an ordered color list (darkest → lightest) onto the roles by
        luminance rank. Fewer colors than roles: index-interpolate so the dark
        and light extremes always land on outline/rim and highlight/center."""
        roles = self.role_order
        if not roles:
            raise ValueError(f"{self.name}: no color roles to map a palette onto")
        if len(colors_list) == 1:
            return {r: colors_list[0] for r in roles}
        m = len(colors_list)
        n = len(roles)
        return {roles[i]: colors_list[round(i * (m - 1) / (n - 1))]
                for i in range(n)}

    def render(self, size=None, palette=None, **overrides):
        """Render → (w, h, rgba bytearray). palette is a named palette str
        (defaults to self.default_palette) OR an ordered color list
        (darkest → lightest) for reference-guided redraws. overrides can swap
        individual roles."""
        w, h = size or self.size
        assert w <= MAX_DIM and h <= MAX_DIM, \
            f"REFUSING {self.name}: {w}x{h} exceeds PSP {MAX_DIM}x{MAX_DIM} max"
        if isinstance(palette, list):
            colors = self._list_to_colors(palette)
        else:
            pname = palette or self.default_palette
            if pname not in self.palettes:
                raise KeyError(f"{self.name}: no palette {pname!r} "
                               f"(available: {', '.join(sorted(self.palettes))})")
            colors = dict(self.palettes[pname])
        colors.update(overrides)
        buf = bytearray(w * h * 4)
        for y in range(h):
            for x in range(w):
                cc = self.draw(x, y, w, h, colors) or (0, 0, 0, 0)
                i = (y * w + x) * 4
                buf[i:i + 4] = bytes(cc)
        return w, h, buf


SHIP_CLASSIC = {"hull": (95, 145, 225, 255), "hull_outline": (40, 65, 125, 255),
                "wing": (70, 110, 190, 255), "cockpit": (190, 230, 255, 255),
                "flame_tip": (255, 90, 30, 255), "flame_r": 40,
                "flame_g": 150, "flame_g_min": 40}
ENEMY_CLASSIC = {"body_up": (165, 105, 215, 255), "body_dn": (140, 85, 190, 255),
                 "dome": (205, 140, 240, 255), "eye": (255, 50, 50, 255),
                 "eye_top": (230, 40, 40, 255), "glow": (255, 255, 130, 255)}
COIN_CLASSIC = {"body": (230, 190, 80, 255), "light": (250, 215, 120, 255),
                "rim": (150, 110, 30, 255), "inner": (245, 205, 100, 255),
                "center": (190, 150, 55, 255)}
TILE_CLASSIC = {"border": (28, 28, 44, 255), "bevel_hi": (185, 195, 215, 255),
                "bevel_lo": (58, 62, 82, 255), "stud": (150, 160, 190, 255),
                "diamond": (125, 145, 185, 255), "diamond_dk": (70, 80, 110, 255),
                "field": (52, 58, 84, 255)}
POWERUP_CLASSIC = {"body": (255, 240, 150, 255), "bolt": (255, 255, 255, 255),
                   "bolt_light": (255, 240, 150, 255), "rim": (230, 190, 80, 255)}

# Ordered: keyword resolution takes the first recipe whose keyword matches.
RECIPES = {
    "player_ship": Recipe("player_ship", (32, 32), ship, {"classic": SHIP_CLASSIC}, "classic",
                          ["player ship", "player_ship", "spaceship", "starship", "ship",
                           "space", "fighter", "player"],
                          "player ship (32x32)"),
    "enemy": Recipe("enemy", (32, 32), enemy, {"classic": ENEMY_CLASSIC}, "classic",
                    ["enemy", "saucer", "alien", "ufo", "invader"],
                    "enemy saucer (32x32)"),
    "coin": Recipe("coin", (16, 16), coin, {"classic": COIN_CLASSIC}, "classic",
                   ["coin", "money", "cash", "currency", "credits"],
                   "gold coin (16x16)"),
    "tile": Recipe("tile", (64, 64), tile, {"classic": TILE_CLASSIC}, "classic",
                   ["tile", "floor", "plate", "panel"],
                   "floor tile (64x64)"),
    "powerup": Recipe("powerup", (24, 24), powerup, {"classic": POWERUP_CLASSIC}, "classic",
                      ["powerup", "power up", "lightning", "bolt", "zap"],
                      "lightning powerup (24x24 NPOT)"),
    "heart": Recipe("heart", (16, 16), heart, NEW_PALS, "red",
                    ["heart"], "heart (16x16)"),
    "gem": Recipe("gem", (24, 24), gem, NEW_PALS, "teal",
                  ["gem", "jewel", "crystal", "diamond", "emerald", "ruby", "sapphire"],
                  "faceted gem (24x24)"),
    "chip": Recipe("chip", (32, 32), chip, CHIP_PALS, "gold",
                   ["chip", "chips", "poker", "token", "counter"],
                   "poker chip (32x32)"),
}


def is_pow2(v: int) -> bool:
    return v > 0 and (v & (v - 1)) == 0


# ── Entry point ─────────────────────────────────────────────────────

def main():
    ap = argparse.ArgumentParser(description="Procedural pixel-art sprite generator for PSPalatro")
    ap.add_argument("--validate", action="store_true",
                    help="exit non-zero if any sprite violates PSP constraints (>512x512)")
    ap.add_argument("--selfcheck", action="store_true",
                    help="decode+verify existing PNGs in the output dir, then exit")
    args = ap.parse_args()

    if args.selfcheck:
        bad = 0
        for name, r in RECIPES.items():
            p = OUTDIR / f"{name}.png"
            if not p.exists():
                print(f"SELFCHECK FAIL: {p} missing (run generator first)", file=sys.stderr)
                bad += 1
                continue
            dw, dh = decode_png(p)
            w, h = r.size
            if (dw, dh) != (w, h):
                print(f"SELFCHECK FAIL: {name} decoded {dw}x{dh}, expected {w}x{h}",
                      file=sys.stderr)
                bad += 1
            else:
                print(f"  ok {name}: {w}x{h}")
        sys.exit(1 if bad else 0)

    reports = []
    for name, r in RECIPES.items():
        w, h, buf = r.render()          # default palette
        p = OUTDIR / f"{name}.png"
        write_png(p, w, h, buf)
        reports.append((name, w, h, is_pow2(w) and is_pow2(h), p))

    # Self-check: decode each PNG back and assert dimensions match.
    for name, w, h, _, p in reports:
        dw, dh = decode_png(p)
        assert (dw, dh) == (w, h), \
            f"SELFCHECK FAIL: {name} decoded {dw}x{dh}, wrote {w}x{h}"
    print("Self-check: all PNGs decode back to written dimensions. OK")

    print(f"\n{'SPRITE':<14}{'SIZE':<10}{'POW2':<6}{'FORMAT':<8}PALETTES        NOTE")
    for name, w, h, pot, p in reports:
        note = "" if pot else "NPOT — exercises converter pow2-padding path"
        pals = ",".join(RECIPES[name].palettes)
        print(f"{name:<14}{w}x{h:<8}{('yes' if pot else 'no'):<6}{'RGBA':<8}{pals:<15}{note}")

    if args.validate:
        print("\nVALIDATE: all sprites within PSP constraints (<= 512x512). PASS")
    print(f"\nWrote {len(reports)} PNGs to {OUTDIR}")


if __name__ == "__main__":
    main()
