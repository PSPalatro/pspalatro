#!/usr/bin/env python3
"""Convert PNG images to pre-swizzled 16-bit ABGR4444 C arrays for PSP.

Usage:
    python3 tools/convert_assets.py assets/generated/ui/*.png --outdir src/generated/
    python3 tools/convert_assets.py sidebar_bg.png --outdir src/generated/
"""

import argparse
import os
import re
import struct
import sys
from pathlib import Path

# GH #1326: the quantiser is shared with the runtime and with the other baker —
# one implementation (tools/texture_quant.py), pinned to src/quant.c by
# tests/unit/test_quant_parity.c. Never define a local quantiser here.
sys.path.insert(0, str(Path(__file__).resolve().parent))
from texture_quant import rgba_bytes_to_abgr4444_dithered  # noqa: E402

try:
    from PIL import Image
except ImportError:
    print("Error: PIL (Pillow) is required. Install with: pip install Pillow", file=sys.stderr)
    sys.exit(1)

# ── Constants ───────────────────────────────────────────────────────
MAX_DIM = 512
MANIFEST_H = """\
// AUTO-GENERATED -- do not edit by hand
#pragma once
#include <stdint.h>

typedef struct {
    const char *name;
    int pw;
    int ph;
    const uint16_t *data;
} CArrayTexture;

extern const CArrayTexture g_carray_textures[];
extern const int g_carray_texture_count;
"""


# ── Helpers ─────────────────────────────────────────────────────────

def next_pow2(v: int) -> int:
    return 1 << (v - 1).bit_length()


def swizzle(pixels_16, pw: int, ph: int):
    """Swizzle 16-bit pixels from row-major to PSP GE block layout.

    Replicates swizzle_fast() from src/graphics.c for 16-bit data.
    Block size: 8 pixels wide x 8 pixels tall (16 bytes x 8 rows per block).
    """
    width_blocks = pw // 8
    height_blocks = ph // 8
    out = [0] * (pw * ph)
    dst = 0
    for blocky in range(height_blocks):
        for blockx in range(width_blocks):
            for j in range(8):
                src = (blocky * 8 + j) * pw + blockx * 8
                out[dst:dst + 8] = pixels_16[src:src + 8]
                dst += 8
    return out


def clean_name(stem: str) -> str:
    return re.sub(r'[^a-zA-Z0-9_]', '_', stem)


# ── Per-file conversion ─────────────────────────────────────────────

def convert_png(png_path: Path, outdir: Path):
    """Process one PNG, write tex_{name}.c.  Returns (name, pw, ph) or None."""
    name = clean_name(png_path.stem)
    out_c = outdir / f"tex_{name}.c"

    img = Image.open(png_path).convert("RGBA")
    w, h = img.size

    if w > MAX_DIM or h > MAX_DIM:
        print(f"WARNING: {png_path.name} is {w}x{h}, max is {MAX_DIM}x{MAX_DIM}. Skipping.",
              file=sys.stderr)
        return None

    # Pad to power-of-2
    pw, ph = next_pow2(w), next_pow2(h)
    if pw != w or ph != h:
        padded = Image.new("RGBA", (pw, ph), (0, 0, 0, 0))
        padded.paste(img, (0, 0))
        img = padded

    # Convert to ABGR4444 with ordered dithering — tools/texture_quant.py, the
    # same implementation the runtime runs (#1326). The whole buffer goes
    # through at once so the #1641 flat-fill test sees each texel's neighbours,
    # exactly as the loader loop in graphics.c does.
    raw = img.tobytes()  # R,G,B,A,R,G,B,A,...
    pixels_16 = rgba_bytes_to_abgr4444_dithered(raw, pw, ph)

    # Swizzle
    swizzled = swizzle(pixels_16, pw, ph)

    # Emit C
    count = pw * ph
    lines = [
        f"// AUTO-GENERATED from {png_path.resolve()}",
        '#include "tex_manifest.h"',
        "",
        f"const uint16_t tex_{name}_data[{count}] __attribute__((aligned(16))) = {{",
    ]
    hex_vals = [f"0x{v:04X}" for v in swizzled]
    for i in range(0, count, 12):
        chunk = hex_vals[i:i + 12]
        lines.append("    " + ", ".join(chunk) + ",")
    lines.append("};")

    outdir.mkdir(parents=True, exist_ok=True)
    out_c.write_text("\n".join(lines) + "\n")
    print(f"  -> {out_c}")

    return name, pw, ph


# ── Manifest files ──────────────────────────────────────────────────

def write_manifest(outdir: Path, textures: list):
    """Write tex_manifest.h (stable) and tex_manifest.c (regenerated)."""
    (outdir / "tex_manifest.h").write_text(MANIFEST_H)

    c_lines = [
        "// AUTO-GENERATED -- do not edit by hand",
        '#include <stddef.h>',
        '#include "tex_manifest.h"',
        "",
    ]
    for name, pw, ph in textures:
        c_lines.append(f'#include "tex_{name}.c"')

    c_lines += [
        "",
        "const CArrayTexture g_carray_textures[] = {",
    ]
    for name, pw, ph in textures:
        c_lines.append(f'    {{ "{name}", {pw}, {ph}, tex_{name}_data }},')
    c_lines += [
        "    { NULL, 0, 0, NULL }",
        "};",
        f"const int g_carray_texture_count = {len(textures)};",
        "",
    ]

    manifest_c = outdir / "tex_manifest.c"
    manifest_c.write_text("\n".join(c_lines) + "\n")
    print(f"  -> {manifest_c}")


# ── Entry point ─────────────────────────────────────────────────────

def main():
    parser = argparse.ArgumentParser(
        description="Convert PNG images to pre-swizzled 16-bit ABGR4444 C arrays for PSP")
    parser.add_argument("pngs", nargs="+", help="PNG files to convert")
    parser.add_argument("--outdir", default="src/generated/",
                        help="Output directory (default: src/generated/)")
    args = parser.parse_args()

    outdir = Path(args.outdir)
    outdir.mkdir(parents=True, exist_ok=True)

    textures = []
    for png in args.pngs:
        p = Path(png)
        if not p.exists():
            print(f"WARNING: {p} not found. Skipping.", file=sys.stderr)
            continue
        result = convert_png(p, outdir)
        if result is not None:
            textures.append(result)

    write_manifest(outdir, textures)
    print(f"Done. {len(textures)} textures processed.")


if __name__ == "__main__":
    main()
