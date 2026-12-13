#!/usr/bin/env python3
"""Bake the gameplay felt texture from Balatro's background shader (#2688).

The reference shader is per-pixel; the PSP has no fragment stage, so the field
is rendered offline once and shipped as a texture that the game scrolls.

Parameters fixed by the design review:
  - the palette fitted to the reference's own green preview
    (`#4e7e64` / `#43c090` / `#509f7a`), contrast 1.3;
  - the polar spiral term removed, so the felt has no centre.

Output is 512x256 because the texture loader rounds every dimension up to a
power of two: a 480x272 image would become 512x512 and cost twice the RAM.

Requires numpy (regeneration only; the committed PNG is the artefact the game
ships).
"""
import argparse
import os
import struct

import numpy as np
from PIL import Image

W, H = 512, 256
LEN = float(np.hypot(W, H))
PIXEL_SIZE = LEN / 700.0
SPIN_EASE = 0.5

COLOUR_1 = (0x4E / 255.0, 0x7E / 255.0, 0x64 / 255.0)
COLOUR_2 = (0x43 / 255.0, 0xC0 / 255.0, 0x90 / 255.0)
COLOUR_3 = (0x50 / 255.0, 0x9F / 255.0, 0x7A / 255.0)
CONTRAST = 1.3
SPIN_AMOUNT = 1.05
SPIRAL = 0.0


def render(c1=None, c2=None, c3=None):
    # #2817: the stops are parameters now. The boss blind and the pack opening
    # want the SAME felt with a different colour scheme, and tinting the green tile
    # at draw time gives mud — the texture is baked from these three, so a second
    # scheme has to be baked from different ones.
    c1 = COLOUR_1 if c1 is None else c1
    c2 = COLOUR_2 if c2 is None else c2
    c3 = COLOUR_3 if c3 is None else c3
    xs = np.arange(W, dtype=np.float64)
    ys = np.arange(H, dtype=np.float64)
    fxx = (np.floor(xs / PIXEL_SIZE) * PIXEL_SIZE - 0.5 * W) / LEN - 0.12
    fyy = (np.floor(ys / PIXEL_SIZE) * PIXEL_SIZE - 0.5 * H) / LEN
    uvx, uvy = np.meshgrid(fxx, fyy)

    uv_len = np.sqrt(uvx * uvx + uvy * uvy)
    speed = 302.2
    angle = (np.arctan2(uvy, uvx) + speed
             - SPIRAL * SPIN_EASE * 20.0 * (SPIN_AMOUNT * uv_len + (1.0 - SPIN_AMOUNT)))
    mid = (np.array([W, H], dtype=np.float64) / LEN) / 2.0
    uvx = (uv_len * np.cos(angle) + mid[0]) - mid[0]
    uvy = (uv_len * np.sin(angle) + mid[1]) - mid[1]

    uvx = uvx * 30.0
    uvy = uvy * 30.0
    uv2x = uvx + uvy
    uv2y = uvx + uvy
    for _ in range(5):
        s = np.sin(np.maximum(uvx, uvy))
        uv2x = uv2x + s + uvx
        uv2y = uv2y + s + uvy
        nx = uvx + 0.5 * np.cos(5.1123314 + 0.353 * uv2y)
        ny = uvy + 0.5 * np.sin(uv2x)
        uvx = nx
        uvy = ny
        d = np.cos(uvx + uvy) - np.sin(uvx * 0.711 - uvy)
        uvx = uvx - d
        uvy = uvy - d

    contrast_mod = 0.25 * CONTRAST + 0.5 * SPIN_AMOUNT + 1.2
    paint_res = np.clip(np.sqrt(uvx * uvx + uvy * uvy) * 0.035 * contrast_mod, 0.0, 2.0)
    c1p = np.maximum(0.0, 1.0 - contrast_mod * np.abs(1.0 - paint_res))
    c2p = np.maximum(0.0, 1.0 - contrast_mod * np.abs(paint_res))
    c3p = 1.0 - np.minimum(1.0, c1p + c2p)

    base = 0.3 / CONTRAST
    rgb = (base * np.array(c1)[None, None, :]
           + (1.0 - base) * (np.array(c1)[None, None, :] * c1p[:, :, None]
                             + np.array(c2)[None, None, :] * c2p[:, :, None]
                             + np.array(c3)[None, None, :] * c3p[:, :, None]))
    rgb = np.clip(rgb, 0.0, 1.0)
    return make_periodic(rgb)


def make_periodic(rgb):
    """Make the tile seamless on both axes.

    The GE offers only GU_REPEAT/GU_CLAMP, and the flow warp can push a sample
    outside the tile on either axis, so both must wrap. A half-size shift under
    a sine mask makes the ends identical by construction: the mask is zero at
    both edges, so each edge reads the same shifted column/row.
    """
    out = rgb
    for axis in (1, 0):
        n = out.shape[axis]
        m = (np.sin(np.pi * np.arange(n) / n) ** 2)
        m = m[None, :, None] if axis == 1 else m[:, None, None]
        out = out * m + np.roll(out, n // 2, axis=axis) * (1.0 - m)
    return out


def detail_rgb(rgb, w=64, h=64):
    """Bright neutral detail tile for the menu (#2688).

    The menu's swirl is a per-vertex colour field, so it has no per-pixel
    structure. This tile supplies that: the same paint pattern, normalised to a
    bright range so that multiplying it into the swirl's colours modulates
    brightness without shifting hue.
    """
    img = Image.fromarray((np.clip(rgb, 0.0, 1.0) * 255.0).astype(np.uint8), "RGB").resize((w, h), Image.LANCZOS)
    l = np.asarray(img, dtype=np.float64).mean(axis=2) / 255.0
    lo, hi = np.percentile(l, 2), np.percentile(l, 98)
    l = np.clip((l - lo) / max(hi - lo, 1e-6), 0.0, 1.0)
    v = 0.72 + 0.28 * l
    out = np.dstack([v, v, v])
    out = out * (0.88 / out.mean())          # mean 0.88 — compensated in the tune
    return np.clip(out, 0.0, 1.0)


def write_t8(img, path, dither=False):
    """Write the palettised form the PSP loads (#2688).

    "T8P1" | u16 w | u16 h | 256 x u32 ABGR8888 | w*h u8 indices.
    A 256-colour table is exact for the felt (248 colours) and near-exact for the
    swirl, and it quarters the bytes the 8888 texture would take.
    """
    # dither=True randomises the palette quantisation steps. Smooth gradients
    # collapse into contour bands at 256 colours, and the GE magnifies those
    # steps into visible rings; ordered noise turns them into grain.
    q = img.convert("RGB").quantize(colors=256, method=Image.MEDIANCUT,
                                    dither=Image.FLOYDSTEINBERG if dither else Image.NONE)
    pal = q.getpalette() or []
    idx = np.asarray(q, dtype=np.uint8)
    h, w = idx.shape
    entries = []
    for i in range(256):
        r, g, b = (pal[3 * i], pal[3 * i + 1], pal[3 * i + 2]) if 3 * i + 2 < len(pal) else (0, 0, 0)
        entries.append((0xFF << 24) | (b << 16) | (g << 8) | r)
    with open(path, "wb") as f:
        f.write(b"T8P1")
        f.write(struct.pack("<HH", w, h))
        f.write(struct.pack("<256I", *entries))
        f.write(idx.tobytes())
    print("wrote %s  %dx%d  %d KB  (%d colours)" % (path, w, h, (1024 + w * h) // 1024,
                                                    len(np.unique(idx))))


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--out", default="assets/originals/felt_paint.png")
    ap.add_argument("--detail", action="store_true", help="write the menu detail tile instead")
    ap.add_argument("--t8", action="store_true", help="also write the palettised .t8 companion")
    ap.add_argument("--c1", default=None, help="shadow stop, hex RRGGBB")
    ap.add_argument("--c2", default=None, help="lit stop, hex RRGGBB")
    ap.add_argument("--c3", default=None, help="mid stop, hex RRGGBB")
    args = ap.parse_args()

    def _hex(v):
        return None if not v else tuple(int(v[i:i + 2], 16) / 255.0 for i in (0, 2, 4))

    rgb = render(_hex(args.c1), _hex(args.c2), _hex(args.c3))
    if args.detail:
        d = detail_rgb(rgb)
        im = Image.fromarray((np.clip(d, 0.0, 1.0) * 255.0 + 0.5).astype(np.uint8), "RGB")
        os.makedirs(os.path.dirname(args.out), exist_ok=True)
        im.save(args.out)
        print("wrote %s  %dx%d  mean %.3f" % (args.out, im.width, im.height, d.mean()))
        return
    rgba = np.dstack([rgb, np.ones((H, W))])
    im = Image.fromarray((np.clip(rgba, 0.0, 1.0) * 255.0 + 0.5).astype(np.uint8), "RGBA")
    os.makedirs(os.path.dirname(args.out), exist_ok=True)
    im.save(args.out)
    if args.t8:
        write_t8(im, os.path.splitext(args.out)[0] + ".t8")
    a = np.asarray(im, dtype=np.float64)[:, :, :3]
    print("wrote %s  %dx%d  mean %.1f  unique %d"
          % (args.out, im.width, im.height, a.mean(), len(np.unique(a.astype(np.uint8).reshape(-1, 3), axis=0))))


if __name__ == "__main__":
    main()
