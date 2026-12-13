#!/usr/bin/env python3
"""bg-sweep-report.py — turn BG_TUNE_SWEEP dumps into a contact sheet + metrics.

The sweep (src/main.c, #ifdef BG_TUNE_SWEEP) renders each variant in the table at
three fixed times and writes sweep_<n>.raw (480x272x4, RGBA byte order). This
script reads one time index per variant, writes per-variant PNGs and a labelled
contact sheet, and prints the definition metrics used in
docs/background-definition-trials.md:

  unique  distinct RGB values in the frame
  edge    mean horizontal colour step per sampled pixel
  flat%   share of horizontal neighbour pairs with identical RGB
  chroma  mean max(r,g,b)-min(r,g,b)       (saturation)
  chromax maximum per-pixel chroma
  cx,cy   brightness-weighted centroid      (screen centre 240,136)
  mirror  mean left/right colour difference

Usage:
  python3 scripts/bg-sweep-report.py <runtime-dir> <out-dir> \
      [--names "00 baseline,01 hot,..."] [--stride 3] [--time-index 0]

<runtime-dir> is the deployed PPSSPP dir that received the dumps (the same dir as
EBOOT.PBP). Requires Pillow (PIL); it is a development tool, not part of the build.
Exit: 0 ok · 2 usage/missing frames/PIL.
"""

from __future__ import annotations

import argparse
import os
import sys

W, H = 480, 272

try:
    from PIL import Image, ImageDraw
except ImportError:
    sys.exit("bg-sweep-report: Pillow is required (pip install pillow)")


def metrics(im):
    px = im.load()
    unique = len(im.getcolors(maxcolors=W * H) or [])
    edge = flat = 0
    n = 0
    for y in range(0, H, 4):
        for x in range(0, W - 1, 4):
            a, b = px[x, y], px[x + 1, y]
            d = abs(a[0] - b[0]) + abs(a[1] - b[1]) + abs(a[2] - b[2])
            edge += d
            if d == 0:
                flat += 1
            n += 1

    chroma = chromax = 0.0
    sx = sy = sw = 0.0
    m = 0
    for y in range(0, H, 2):
        for x in range(0, W, 2):
            r, g, b = px[x, y]
            c = max(r, g, b) - min(r, g, b)
            chroma += c
            chromax = max(chromax, c)
            w = (r + g + b) / 3.0
            sx += x * w
            sy += y * w
            sw += w
            m += 1

    mirror = 0
    k = 0
    for y in range(0, H, 4):
        for x in range(0, W // 2, 4):
            a, b = px[x, y], px[W - 1 - x, y]
            mirror += abs(a[0] - b[0]) + abs(a[1] - b[1]) + abs(a[2] - b[2])
            k += 1

    return {
        "unique": unique,
        "edge": edge / (n * 3.0),
        "flat": flat / float(n),
        "chroma": chroma / m,
        "chromax": chromax,
        "cx": sx / sw,
        "cy": sy / sw,
        "mirror": mirror / (k * 3.0),
    }


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("runtime")
    ap.add_argument("out")
    ap.add_argument("--names", default="", help="comma-separated labels; default is variant index")
    ap.add_argument("--stride", type=int, default=3, help="frames per variant (default 3)")
    ap.add_argument("--time-index", type=int, default=0, help="which of the three times (default 0)")
    args = ap.parse_args()

    names = [n.strip() for n in args.names.split(",") if n.strip()]

    found = []
    v = 0
    while True:
        path = os.path.join(args.runtime, "sweep_%02d.raw" % (v * args.stride + args.time_index))
        if not os.path.exists(path):
            break
        found.append((v, path))
        v += 1
    if not found:
        sys.exit("bg-sweep-report: no sweep_*.raw in %s" % args.runtime)

    os.makedirs(args.out, exist_ok=True)
    thumbs = []
    rows = []
    for v, path in found:
        data = open(path, "rb").read()
        if len(data) != W * H * 4:
            sys.exit("%s: %d bytes, expected %d" % (path, len(data), W * H * 4))
        im = Image.frombytes("RGBA", (W, H), data).convert("RGB")
        im.save(os.path.join(args.out, "variant_%02d.png" % v))
        label = names[v] if v < len(names) else "variant %02d" % v
        rows.append((v, label, metrics(im)))
        thumbs.append((im.resize((240, 136)), label))

    sw_, sh, pad, lbl, cols = 240, 136, 8, 16, 3
    rows_n = (len(thumbs) + cols - 1) // cols
    sheet = Image.new("RGB", (cols * (sw_ + pad) + pad, rows_n * (sh + lbl + pad) + pad), (20, 20, 20))
    dr = ImageDraw.Draw(sheet)
    for i, (im, label) in enumerate(thumbs):
        c, r = i % cols, i // cols
        x = pad + c * (sw_ + pad)
        y = pad + r * (sh + lbl + pad)
        sheet.paste(im, (x, y + lbl))
        dr.text((x, y + 2), label, fill=(235, 235, 235))
    sheet.save(os.path.join(args.out, "contact_sheet.png"))

    print("contact: %s/contact_sheet.png" % args.out)
    print("%3s %-26s %7s %6s %6s %6s %6s %7s %6s" %
          ("#", "variant", "unique", "edge", "flat%", "chroma", "chromax", "cx", "mirror"))
    for v, label, m in rows:
        print("%3d %-26s %7d %6.2f %6.1f %6.1f %6d %7.1f %6.2f" %
              (v, label, m["unique"], m["edge"], m["flat"] * 100, m["chroma"], m["chromax"],
               m["cx"], m["mirror"]))
    return 0


if __name__ == "__main__":
    sys.exit(main())
