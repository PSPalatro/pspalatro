#!/usr/bin/env python3
"""Python reference for tests/unit/test_quant_parity.c — GH #1326.

Prints two hex lines for the gradient fixture below, one 4-hex-digit value per
pixel, in index order:

    1. rgba_bytes_to_abgr4444_dithered(...) -> the runtime's dithered path
    2. rgba_to_abgr4444(...)                -> the runtime's exact (plain) path

The C test generates the *same* fixture (gen_fixture() in
test_quant_parity.c — the two are a pair, change them together), passes it
through the shipped src/quant.c and requires both lines to match byte for byte.

Line 1 goes through the image-level entry point rather than the per-pixel one
(#1641), because that is what both bakers call and it is where the
neighbourhood walk lives: a reference that only drove the per-pixel rule could
agree with C pixel-for-pixel while the bakers passed their neighbours
differently (or not at all).

It also asserts the structural half of the fix: both bakers must import the
shared module and must not define a quantiser of their own. That is what stops
a future edit from quietly re-forking the build path (which is how #1326
happened: build_textures.py had its own plain >> 4 alongside the shared
dither). Exit 1 on any structural violation, so the C test fails too.

Usage: python3 tests/unit/quant_ref.py <repo-root>
"""

import ast
import sys
from pathlib import Path

FIXTURE_W, FIXTURE_H = 64, 32

BAKERS = ("tools/build_textures.py", "tools/convert_assets.py")
# The one name each baker imports from the shared module (#1641: the whole-buffer
# entry point, so the flat-fill neighbourhood walk is not re-implemented twice).
QUANT_IMPORTS = {"rgba_bytes_to_abgr4444_dithered"}
QUANT_NAMES = {
    "rgba_to_abgr4444",
    "rgba_to_abgr4444_dithered",
    "rgba_bytes_to_abgr4444_dithered",
    "dither_channel",
    "_dither_channel",
    "abgr_word",
    "_abgr_word",
    "BAYER_4X4",
    "_BAYER_4X4",
}


def structural_check(root: Path) -> None:
    """Both bakers import texture_quant and define no quantiser of their own."""
    problems = []
    for rel in BAKERS:
        path = root / rel
        if not path.exists():
            problems.append(f"{rel}: missing")
            continue
        src = path.read_text()
        tree = ast.parse(src)
        imported = {a.name for n in ast.walk(tree) if isinstance(n, ast.ImportFrom)
                    for a in n.names if n.module == "texture_quant"}
        if imported != QUANT_IMPORTS:
            problems.append(f"{rel}: imports {sorted(imported) or 'nothing'} from texture_quant, "
                            f"want {sorted(QUANT_IMPORTS)}")
        for n in ast.walk(tree):
            if isinstance(n, (ast.FunctionDef, ast.AsyncFunctionDef)) and n.name in QUANT_NAMES:
                problems.append(f"{rel}:{n.lineno}: defines its own {n.name}() — import it from texture_quant instead")
    if problems:
        print("FAIL: quantisation re-forked (#1326 regressed):", file=sys.stderr)
        for p in problems:
            print(f"  {p}", file=sys.stderr)
        sys.exit(1)


def gen_fixture(w: int = FIXTURE_W, h: int = FIXTURE_H):
    """Deterministic RGBA fixture: gradients for the dither, exact-4444 pixels
    for the fast path, a flat non-4444 patch for the #1641 flat-fill rule, and
    the 0/255 extremes for the clamps.

    Mirrored by gen_fixture() in tests/unit/test_quant_parity.c."""
    for idx in range(w * h):
        x, y = idx % w, idx // w
        if idx == 0:
            yield 0, 0, 0, 0
        elif idx == 1:
            yield 255, 255, 255, 255
        elif 8 <= x < 24 and 8 <= y < 24:
            # #1641: a flat patch of #17191b (sidebar spec §2) — the palette
            # colour that used to come out as a 4x4 Bayer lattice. Its boundary
            # texels have gradient neighbours and still dither; the interior
            # must be the exact level at every Bayer phase.
            yield 0x17, 0x19, 0x1B, 255
        elif idx % 16 == 3:
            # every 16th pixel is already 4444-representable: k * 17, k = 0..15
            k = (idx // 16) % 16 * 17
            yield k, k, k, k
        else:
            r = x * 255 // (w - 1)
            g = y * 255 // (h - 1)
            b = (x + y) * 255 // (w + h - 2)
            # alpha stays opaque on the ramps so the picture is readable, but a
            # diagonal band varies it: alpha is dithered too.
            a = (x * 4) % 256 if idx % 7 == 5 else 255
            yield r, g, b, a


def main() -> int:
    root = Path(sys.argv[1] if len(sys.argv) > 1 else ".").resolve()
    sys.path.insert(0, str(root / "tools"))
    from texture_quant import rgba_bytes_to_abgr4444_dithered, rgba_to_abgr4444  # noqa: E402

    structural_check(root)

    rgba = bytes(channel for px in gen_fixture() for channel in px)
    dithered = rgba_bytes_to_abgr4444_dithered(rgba, FIXTURE_W, FIXTURE_H)
    plain = [rgba_to_abgr4444(rgba[4 * i], rgba[4 * i + 1], rgba[4 * i + 2], rgba[4 * i + 3])
             for i in range(FIXTURE_W * FIXTURE_H)]

    print("".join(f"{v:04x}" for v in dithered))
    print("".join(f"{v:04x}" for v in plain))
    return 0


if __name__ == "__main__":
    sys.exit(main())
