#!/usr/bin/env python3
"""Measure the hardware black band on the felt, one number per dump.

The `HW_DUMP=1` build writes `hw_0.raw .. hw_3.raw` (480x272 RGBA) at frames
600/1200/1800/2400. On the blind-select screen the felt fills the owned row
(x 108..476, y 0..74), so an unpainted framebuffer reads as near-zero luminance
with no chroma there. This prints that share per frame, which is how the
v4108 band (41-45 %) was separated from a clean frame (0 %).

It does not assume which build or draw path a frame came from — label the
frames yourself when you compare two captures (see
docs/background-felt-plasma-trials.md, "The hardware-only black band").

Usage: hw_band_check.py <dir-with-hw_*.raw> [...more dirs]
Exit 0 when every frame is under 10 %, 1 when any frame has the band, 2 when a
frame is missing or the wrong size.
"""
import glob
import os
import sys

import numpy as np

X0, X1, Y0, Y1 = 108, 477, 0, 75  # owned row + the shadow above it
BAND_LIMIT = 0.10


def band_black(path):
    a = np.fromfile(path, dtype=np.uint8)
    if a.size != 480 * 272 * 4:
        raise ValueError(f"{path}: {a.size} bytes, expected 522240 (480x272 RGBA)")
    rgb = a.reshape(272, 480, 4)[:, :, :3].astype(np.int32)
    tile = rgb[Y0:Y1, X0:X1]
    lum = tile.mean(axis=2)
    chroma = tile.max(axis=2) - tile.min(axis=2)
    # Black = the framebuffer showing through: near-zero luminance, no colour.
    # A dark *green* (felt under a translucent panel) has chroma.
    return float(((lum < 10) & (chroma < 6)).mean())


def main():
    dirs = sys.argv[1:] or ["."]
    rc = 0
    for d in dirs:
        paths = sorted(glob.glob(os.path.join(d, "hw_*.raw")))
        if not paths:
            print(f"{d}: no hw_*.raw")
            rc = max(rc, 2)
            continue
        for p in paths:
            try:
                f = band_black(p)
            except ValueError as e:
                print(e)
                rc = max(rc, 2)
                continue
            mark = "BAND" if f >= BAND_LIMIT else "ok  "
            print(f"{mark} {os.path.basename(p):8s} black in the owned row: {f * 100:5.1f} %  ({d})")
            if f >= BAND_LIMIT:
                rc = max(rc, 1)
    return rc


if __name__ == "__main__":
    sys.exit(main())
