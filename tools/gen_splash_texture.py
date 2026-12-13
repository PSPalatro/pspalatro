#!/usr/bin/env python3
"""Bake the splash backdrop as a polar tile (#2688).

`splash.fs` swirls about the centre with a radius-dependent angle, so the field
is stored as u = angle, v = radius. The engine then shifts u per vertex with the
shader's own formula, which reproduces the motion exactly; the tile supplies
every pixel of colour.

The smoke's growth with time is frozen at one bake age (see SMOKE_T) — that would
need frames rather than a shift, and does not fit the heap.

Requires numpy (regeneration only; the committed .t8 is what ships).
"""
import argparse
import os

import numpy as np

from gen_felt_texture import write_t8

W, H = 512, 256                 # polar mode: angle across, radius down
SQ = 512                        # square mode: full frame, rotated at draw time
SQ_SCALE = 0.88                 # screen px -> texel, so r=276 stays inside 256
SCREEN_W, SCREEN_H = 480, 272
SCREEN_DIAG = 551.7
R_MAX = 0.5                     # corner radius / screen diagonal
SMOKE_T = 12.0                  # frozen smoke age
K_BAKE = 3.4                    # spiral winding baked into the tile (2.2..4.6 in the shader)

C1 = np.array([0xFE, 0x5F, 0x55], float) / 255.0   # colour_1 = RED
C2 = np.array([0x00, 0x9D, 0xFF], float) / 255.0   # colour_2 = BLUE
SLATE = 0.6 * np.array([79.0 / 255, 99.0 / 255, 103.0 / 255])  # splash.fs BLACK


def smoke(sx, sy, t):
    svx = sx * 30.0
    svy = sy * 30.0
    speed = t * 6.0 + 1033.0
    u2x = svx + svy
    u2y = svx + svy
    for _ in range(5):
        s = np.sin(np.maximum(svx, svy))
        u2x = u2x + s + svx
        u2y = u2y + s + svy
        nx = svx + 0.5 * np.cos(5.1123314 + 0.353 * u2y + speed * 0.131121)
        ny = svy + 0.5 * np.sin(u2x - 0.113 * speed)
        svx, svy = nx, ny
        d = 1.0 * np.cos(svx + svy) - 1.0 * np.sin(svx * 0.711 - svy)
        svx = svx - d
        svy = svy - d

    res = 1.5 + np.sqrt(svx * svx + svy * svy) * 0.12 - 0.17 * min(10.0, t * 1.2 - 4.0)
    res = np.clip(res, -2.0, 2.0)
    res = np.where(res < 0.2, (res - 0.2) * 0.6 + 0.2, res)
    c1p = np.maximum(0.0, 1.0 - 2.0 * np.abs(1.0 - res))
    c2p = np.maximum(0.0, 1.0 - 2.0 * res)
    cb = 1.0 - np.minimum(1.0, c1p + c2p)
    col = (C1[None, None, :] * c1p[:, :, None]
           + C2[None, None, :] * c2p[:, :, None]
           + SLATE[None, None, :] * cb[:, :, None])
    return np.clip(col, 0.0, 1.0)


def prefilter(rgb, w, h, r_max, screen_diag):
    """Blur each angular row by its on-screen minification.

    A tile row at radius r covers 2*pi*r screen px with `w` texels, so a pixel
    spans w/(2*pi*r) texels. Where that exceeds 1 the sampler has no mip level
    and beats -- concentric rings that shimmer as the swirl turns. Prefiltering
    offline is the only place this can be fixed: the GE has no mipmaps here.
    """
    out = rgb.copy()
    x = np.arange(w)
    for row in range(h):
        rn = (row + 0.5) / h * r_max
        r_px = rn * screen_diag
        if r_px < 1e-3:
            sigma = w / 8.0
        else:
            texels_per_px = w / (2.0 * np.pi * r_px)
            sigma = 0.5 * max(texels_per_px, 1.0)
        if sigma < 0.6:
            continue
        k = np.exp(-0.5 * (x / sigma) ** 2)
        k /= k.sum()
        for ch in range(3):
            out[row, :, ch] = np.real(np.fft.ifft(np.fft.fft(rgb[row, :, ch]) * np.fft.fft(k)))
    return np.clip(out, 0.0, 1.0)


def bake_square():
    """Bake the full frame into a square, centred, at SQ_SCALE.

    Rotating this at draw time is affine, so the GE never has to approximate a
    curved mapping -- which is what drew a ring at every mesh ring boundary.
    """
    cx = cy = SQ / 2.0
    ty, tx = np.mgrid[0:SQ, 0:SQ]
    sx = (tx + 0.5 - cx) / SQ_SCALE          # screen px offset from centre
    sy = (ty + 0.5 - cy) / SQ_SCALE
    dx, dy = sx / SCREEN_DIAG, sy / SCREEN_DIAG
    r = np.hypot(dx, dy)
    th = np.arctan2(dy, dx)
    return smoke(r * np.cos(th + K_BAKE * r), r * np.sin(th + K_BAKE * r), SMOKE_T)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--out", default="assets/originals/splash_polar.png")
    ap.add_argument("--square", action="store_true")
    args = ap.parse_args()

    if args.square:
        from PIL import Image
        rgb = bake_square()
        im = Image.fromarray((np.clip(rgb, 0, 1) * 255 + 0.5).astype(np.uint8), "RGB")
        os.makedirs(os.path.dirname(args.out), exist_ok=True)
        im.save(args.out)
        write_t8(im, os.path.splitext(args.out)[0] + ".t8", dither=True)
        print("wrote %s  %dx%d (square, rotate at draw time)" % (args.out, im.width, im.height))
        return

    ang = (np.arange(W) + 0.5) / W * 2.0 * np.pi
    rad = (np.arange(H) + 0.5) / H * R_MAX
    A, R = np.meshgrid(ang, rad)
    # The shader's swirl angle is theta + k*r + c. Baking k*r here leaves the
    # engine shifting u by angle (and a time constant) only -- no radial term in
    # the UV, which is what a mesh cannot interpolate without a step per ring.
    A_wound = A + K_BAKE * R
    rgb = smoke(R * np.cos(A_wound), R * np.sin(A_wound), SMOKE_T)
    rgb = prefilter(rgb, W, H, R_MAX, float(np.hypot(480, 272)))

    from PIL import Image
    im = Image.fromarray((np.clip(rgb, 0, 1) * 255 + 0.5).astype(np.uint8), "RGB")
    os.makedirs(os.path.dirname(args.out), exist_ok=True)
    im.save(args.out)
    write_t8(im, os.path.splitext(args.out)[0] + ".t8", dither=True)
    print("wrote %s  %dx%d  unique %d" % (args.out, im.width, im.height,
                                          len(np.unique(np.asarray(im).reshape(-1, 3), axis=0))))


if __name__ == "__main__":
    main()
