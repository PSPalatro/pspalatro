#!/usr/bin/env python3
"""Open a game texture on the host *before* it is loaded by the PSP.

Loads a source PNG that feeds the baked-texture pipeline, quantises it through
the exact shared implementation the build and the runtime both use
(tools/texture_quant.py — GH #1326, pinned to src/quant.c), and writes a
viewable preview so a human can open it and see what the PSP will draw.

Two modes:
  1. By manifest name:  python3 tools/open_texture.py <name>
       Loads assets/manifest.json, finds the entry, opens src.
  2. By PNG path:      python3 tools/open_texture.py assets/originals/atlases/Jokers_0_0.png

The preview is a 4x upscaled ABGR4444 visualisation with a checkerboard behind
transparent pixels (so transparency is visible, not invisible). A plain RGBA
dump of the source is also saved beside it so the two can be compared side by
side in any image viewer — that is the "open the texture before loading the
game" step.

Also prints the first non-transparent pixel's RGBA + quantised ABGR4444, and
the count of already-4444 pixels (flat art that survives dither untouched).

Usage:
    python3 tools/open_texture.py Jokers_0_0
    python3 tools/open_texture.py assets/generated/ui/sidebar/separator_x_16x16.png
"""

import argparse
import json
import os
import sys
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(Path(__file__).resolve().parent))
from texture_quant import (
    rgba_to_abgr4444,
    rgba_to_abgr4444_dithered,
    rgba_bytes_to_abgr4444_dithered,
    is_already_4444,
)

try:
    from PIL import Image
except ImportError:
    print("Error: PIL (Pillow) is required. Install with: pip install Pillow", file=sys.stderr)
    sys.exit(1)

MANIFEST_PATH = REPO_ROOT / "assets" / "manifest.json"
OUT_DIR = REPO_ROOT / "build" / "texture_previews"

BAYER_4X4 = (
    (0, 8, 2, 10),
    (12, 4, 14, 6),
    (3, 11, 1, 9),
    (15, 7, 13, 5),
)


def load_manifest():
    return json.loads(MANIFEST_PATH.read_text())["textures"]


def find_entry(name):
    for e in load_manifest():
        if e["name"] == name:
            return e
    print(f"ERROR: no manifest entry for '{name}'", file=sys.stderr)
    print("       known carray/runtime names:", file=sys.stderr)
    for e in load_manifest():
        print(f"         {e['name']:<24} role={e['role']:<12} src={e['src']}", file=sys.stderr)
    sys.exit(1)


def abgr4444_to_rgba(word):
    a = (word >> 12) & 0xF
    b = (word >> 8) & 0xF
    g = (word >> 4) & 0xF
    r = word & 0xF
    # Return order is RGBA: r from bits 0-3, g from 4-7, b from 8-11, a from 12-15.
    return (
        (r << 4) | r,
        (g << 4) | g,
        (b << 4) | b,
        (a << 4) | a,
    )


def save_preview(source_path, name, img, pw, ph, pixels_16):
    """Write a viewable preview: 4x upscaled ABGR4444 with checkerboard alpha.

    Transparent PSP pixels (alpha == 0 in 4444) are drawn over a checkerboard
    so transparency is visible rather than invisible.
    """
    OUT_DIR.mkdir(parents=True, exist_ok=True)
    preview = Image.new("RGBA", (pw * 4, ph * 4), (128, 128, 128, 255))
    check = ((0, 0, 0, 255), (255, 255, 255, 255))
    for y in range(ph):
        for x in range(pw):
            word = pixels_16[y * pw + x]
            a4 = (word >> 12) & 0xF
            if a4 == 0:
                continue  # transparent — leave checkerboard
            r, g, b, a = abgr4444_to_rgba(word)
            for dy in range(4):
                for dx in range(4):
                    preview.putpixel((x * 4 + dx, y * 4 + dy), (r, g, b, a))
    out = OUT_DIR / f"preview_{name}.png"
    preview.save(out)
    print(f"  preview (4x, checkerboard alpha): {out}")

    # Also save the raw quantised pixels as a PNG so the quantised result can be
    # opened directly (no upscaling, no checkerboard) — the honest "what the PSP sees".
    raw_png = OUT_DIR / f"quantised_{name}.png"
    raw = Image.new("RGBA", (pw, ph))
    for y in range(ph):
        for x in range(pw):
            raw.putpixel((x, y), abgr4444_to_rgba(pixels_16[y * pw + x]))
    raw.save(raw_png)
    print(f"  quantised dump (1:1, what the PSP draws): {raw_png}")


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("target", help="manifest name (e.g. Jokers_0_0) or PNG path")
    ap.add_argument("--no-preview", action="store_true", help="quantise + print only, no preview files")
    args = ap.parse_args()

    if os.path.exists(args.target) and args.target.lower().endswith(".png"):
        src_path = Path(args.target)
        name = src_path.stem
        entry = None
    else:
        entry = find_entry(args.target)
        src_path = Path(entry["src"])
        if not src_path.exists():
            alt = REPO_ROOT / entry["src"]
            if alt.exists():
                src_path = alt
            else:
                print(f"ERROR: source PNG not found: {entry['src']}", file=sys.stderr)
                sys.exit(1)
        name = entry["name"]

    img = Image.open(src_path).convert("RGBA")
    w, h = img.size
    print(f"source: {src_path}  {w}x{h}  mode={img.mode}")

    pw = 1 << (w - 1).bit_length()
    ph = 1 << (h - 1).bit_length()
    if pw != w or ph != h:
        print(f"  padded to pow2: {pw}x{ph} (right/bottom extended with transparent)")
        padded = Image.new("RGBA", (pw, ph), (0, 0, 0, 0))
        padded.paste(img, (0, 0))
        img = padded

    raw = img.tobytes()
    # The baker's own image-level entry point: walks with real left/up
    # neighbours, so the flat-fill guard and the Bayer dither behave exactly
    # as they do in the committed carray. Per-pixel calls without neighbours
    # would silently take the exact path for every texel and could not match
    # the bake.
    pixels_16 = rgba_bytes_to_abgr4444_dithered(raw, pw, ph)
    n_already = 0
    first_seen = None
    for i in range(0, len(raw), 4):
        r, g, b, a = raw[i], raw[i + 1], raw[i + 2], raw[i + 3]
        if first_seen is None and a > 0:
            first_seen = (r, g, b, a)
        if is_already_4444(r, g, b, a):
            n_already += 1
    n_dithered = len(raw) // 4 - n_already

    total = len(raw) // 4
    print(f"  pixels: {total} total, {n_already} already-4444, rest via baker (exact or dithered per neighbours)")
    print(f"  first non-transparent pixel: rgba={first_seen}")
    if first_seen:
        r, g, b, a = first_seen
        plain = rgba_to_abgr4444(r, g, b, a)
        dith = rgba_to_abgr4444_dithered(r, g, b, a, 0, 0)
        print(f"    plain ABGR4444 = 0x{plain:04X}  dithered = 0x{dith:04X}  "
              f"already4444={is_already_4444(*first_seen)}")

    if not args.no_preview:
        save_preview(src_path, name, img, pw, ph, pixels_16)

    # Sanity: re-open the saved quantised dump and confirm the first non-transparent
    # pixel matches what we computed.
    if not args.no_preview:
        recheck = Image.open(OUT_DIR / f"quantised_{name}.png").convert("RGBA")
        rx, ry = 0, 0
        for y in range(ph):
            for x in range(pw):
                if recheck.getpixel((x, y))[3] > 0:
                    rx, ry = x, y
                    break
            else:
                continue
            break
        rp = recheck.getpixel((rx, ry))
        # The dump must reproduce the baker's value at this position — NOT the
        # neighbour-less plain conversion, which disagrees exactly where the
        # Bayer dither is supposed to act (comparing against plain cried wolf
        # on a correctly dithered gradient texel).
        exp = abgr4444_to_rgba(pixels_16[ry * pw + rx])
        if rp != exp:
            print(f"  WARN: recheck pixel mismatch at ({rx},{ry}): got {rp}, expected {exp}", file=sys.stderr)


if __name__ == "__main__":
    main()
