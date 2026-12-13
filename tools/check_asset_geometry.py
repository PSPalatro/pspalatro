#!/usr/bin/env python3
"""check_asset_geometry.py — the manifest's authored size must equal the PNG's.

WHY THIS EXISTS (#2513)
Every visual object is re-described as literal numbers at each hop, and nothing compared
the descriptions. Colour has one owner, a traceability page and a quantisation rule;
geometry had none, so `sidebar_bg` was baked at 126, drawn into a 118-wide node and
sampled with a 126-texel UV while every gate stayed green (#2512).

The manifest already lists all 37 textures with their provenance. This adds the missing
half — the size — and makes it a fact rather than a comment: a disagreement between what
the manifest says an object is and what the file actually is, is a finding.

Usage:
    python3 tools/check_asset_geometry.py [--manifest PATH] [--root DIR]

Exit codes:
    0  every entry carries w/h and both agree with the PNG
    1  at least one entry disagrees, is missing, or has no size — each reported
    2  the manifest could not be read

The numbers are printed in full on both sides: a check that says "size mismatch" makes
the reader open two files to learn what happened.
"""
from __future__ import annotations

import argparse
import json
import sys
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parent.parent


def png_size(path: Path):
    """The PNG's pixel size, without a dependency on a decoder being importable lazily.

    PIL is already a build dependency of tools/build_textures.py, so using it here keeps
    one decoder rather than adding a second, subtly different one.
    """
    from PIL import Image

    with Image.open(path) as img:
        return img.size


def main(argv=None) -> int:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--manifest", default=str(REPO_ROOT / "assets" / "manifest.json"))
    ap.add_argument("--root", default=str(REPO_ROOT), help="base for relative src paths")
    args = ap.parse_args(argv)

    manifest_path = Path(args.manifest)
    root = Path(args.root)

    try:
        data = json.loads(manifest_path.read_text())
    except (OSError, json.JSONDecodeError) as exc:
        print(f"ERROR: cannot read {manifest_path}: {exc}", file=sys.stderr)
        return 2

    entries = data.get("textures", [])
    if not entries:
        print(f"ERROR: {manifest_path} has no textures[] entries", file=sys.stderr)
        return 2

    problems = []
    for entry in entries:
        name = entry.get("name", "<unnamed>")
        src = entry.get("src")
        if not src:
            problems.append(f"{name}: no src — nothing to compare against")
            continue
        if "w" not in entry or "h" not in entry:
            problems.append(
                f"{name}: no authored size — the record carries no geometry "
                f"(add \"w\" and \"h\" equal to the PNG's pixels)"
            )
            continue
        path = Path(src)
        if not path.is_absolute():
            path = root / path
        try:
            actual_w, actual_h = png_size(path)
        except OSError as exc:
            problems.append(f"{name}: cannot read {src}: {exc}")
            continue
        if (entry["w"], entry["h"]) != (actual_w, actual_h):
            problems.append(
                f"{name}: manifest says {entry['w']}x{entry['h']}, "
                f"{src} is {actual_w}x{actual_h}"
            )

    if problems:
        for p in problems:
            print(f"  ❌ {p}")
        print(f"\n{len(problems)} geometry problem(s) in {manifest_path}", file=sys.stderr)
        return 1

    print(f"asset geometry: {len(entries)} entries, every authored size matches its PNG")
    return 0


if __name__ == "__main__":
    sys.exit(main())
