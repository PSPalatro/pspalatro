#!/usr/bin/env python3
"""Split Balatro atlas textures into 512x512 PSP-compatible tiles.

The default source is the tree `scripts/unpack_all_love.sh` produces from the user's
own `game.love`; the default destination is the tracked atlas directory. Since GH
#2616 the normal entry point is `make assets-from-game` (`tools/derive_assets.py`),
which extracts the sheets from the archive into a temp dir and calls `split_all()`
with explicit paths -- so this script is both the tool and the cell map.
"""

import argparse
import os
import sys

from PIL import Image

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC = os.path.join(ROOT, 'Balatro V0.11', 'game_unpacked', 'resources', 'textures', '1x')
DST = os.path.join(ROOT, 'assets', 'originals', 'atlases')
TILE_W, TILE_H = 512, 512

ATLASES = [
    {'name': 'Jokers',    'file': 'Jokers.png',    'cells': (10, 16), 'cell': (71, 95)},
    {'name': 'Tarots',    'file': 'Tarots.png',    'cells': (10, 6),  'cell': (71, 95)},
    {'name': 'boosters',  'file': 'boosters.png',  'cells': (4, 9),   'cell': (71, 95)},
    {'name': 'Vouchers',  'file': 'Vouchers.png',  'cells': (9, 4),   'cell': (71, 95)},
]

# One tile filename per atlas cell, in split_all()'s order. Kept beside the cell map
# so a consumer (tools/derive_assets.py --list, the reproducibility check) can name
# the derived files without re-running the splitter.
def tile_names():
    names = []
    for meta in ATLASES:
        cols, rows = meta['cells']
        cx = TILE_W // meta['cell'][0]
        cy = TILE_H // meta['cell'][1]
        tx = (cols + cx - 1) // cx
        ty = (rows + cy - 1) // cy
        for tiy in range(ty):
            for tix in range(tx):
                names.append(f"{meta['name']}_{tix}_{tiy}.png")
    return names


def split_all(src=SRC, dst=DST, verbose=True):
    os.makedirs(dst, exist_ok=True)
    written = []
    for meta in ATLASES:
        src_path = os.path.join(src, meta['file'])
        if not os.path.exists(src_path):
            if verbose:
                print(f"  [SKIP] {src_path}")
            continue
        img = Image.open(src_path).convert('RGBA')
        cols, rows = meta['cells']
        cw, ch = meta['cell']
        cx = TILE_W // cw
        cy = TILE_H // ch
        tx = (cols + cx - 1) // cx
        ty = (rows + cy - 1) // cy
        for tiy in range(ty):
            for tix in range(tx):
                tile = Image.new('RGBA', (TILE_W, TILE_H), (0, 0, 0, 0))
                sc = tix * cx
                sr = tiy * cy
                for r in range(cy):
                    for c in range(cx):
                        cc, rr = sc + c, sr + r
                        if cc >= cols or rr >= rows:
                            continue
                        tile.paste(img.crop((cc * cw, rr * ch, cc * cw + cw, rr * ch + ch)),
                                   (c * cw, r * ch))
                fname = f"{meta['name']}_{tix}_{tiy}.png"
                tile.save(os.path.join(dst, fname))
                written.append(fname)
                if verbose:
                    print(f"  {fname}")
    return written


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument('--src', default=SRC,
                    help="directory holding the 1x atlas sheets (default: the unpacked tree)")
    ap.add_argument('--dst', default=DST,
                    help="directory to write the 512x512 tiles into (default: assets/originals/atlases)")
    args = ap.parse_args(argv)
    if not os.path.isdir(args.src):
        print(f"split_atlases: no atlas source directory at {args.src}\n"
              f"  Unpack your own game.love first, or run `make assets-from-game`.",
              file=sys.stderr)
        return 2
    written = split_all(args.src, args.dst)
    if not written:
        print(f"split_atlases: no atlas sheet found under {args.src}", file=sys.stderr)
        return 2
    return 0


if __name__ == '__main__':
    sys.exit(main())
