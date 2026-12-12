#!/usr/bin/env python3
"""Reference implementation dump for tests/unit/test_swizzle_parity.c (GH #1331).

Prints two lines of hex — the swizzle output of tools/build_textures.py and of
tools/convert_assets.py — for the deterministic pixel buffer produced by
gen_pixels(). The C test recomputes it with src/swizzle.c and compares.

    python3 swizzle_ref.py <repo_root> <width_px> <height_px>

The modules are imported normally; if a module's third-party imports are not
installed (PIL, for instance), only its `swizzle` function is executed from the
source text, so the test still pins the committed implementation rather than
skipping.
"""

import ast
import importlib.util
import os
import sys


def load_swizzle(path, name):
    try:
        spec = importlib.util.spec_from_file_location(name, path)
        if spec is None or spec.loader is None:
            raise ImportError(path)
        module = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(module)
        return module.swizzle
    except ImportError:
        # Third-party deps absent: execute just the swizzle definition.
        source = open(path, encoding="utf-8").read()
        tree = ast.parse(source)
        fn = next(n for n in tree.body if isinstance(n, ast.FunctionDef) and n.name == "swizzle")
        ns = {}
        exec(compile(ast.Module(body=[fn], type_ignores=[]), path, "exec"), ns)
        return ns["swizzle"]


def gen_pixels(n):
    """Mirrors gen_pixels() in test_swizzle_parity.c — do not change alone."""
    x = 1
    out = []
    for _ in range(n):
        x = (x * 1103515245 + 12345) & 0xFFFFFFFF
        out.append((x >> 8) & 0xFFFF)
    return out


def to_le_bytes(pixels):
    raw = bytearray()
    for v in pixels:
        raw += (v & 0xFFFF).to_bytes(2, "little")
    return bytes(raw)


def main():
    root, w, h = sys.argv[1], int(sys.argv[2]), int(sys.argv[3])
    px = gen_pixels(w * h)
    for tool in ("build_textures.py", "convert_assets.py"):
        fn = load_swizzle(os.path.join(root, "tools", tool), tool.replace(".py", ""))
        print(to_le_bytes(fn(px, w, h)).hex())
    return 0


if __name__ == "__main__":
    sys.exit(main())
