#!/usr/bin/env python3
"""derive_assets.py -- produce the game-derived asset set from your own game.love.

GH #2616. The build needs 20 files that are Balatro art, and until this script there
was no step that produced them: `tools/split_atlases.py` could regenerate the 16
atlas tiles but nothing called it, and four textures (`BlindChips.png`, `chips.png`,
`ShopSignAnimation.png`, `localthunk-logo-512.png`) had no producer at all. Run

    make assets-from-game

from a clean checkout with a licensed `game.love` in place, and the whole derived set
is written to `assets/originals/`.

WHAT IS DERIVED, AND WHAT IS NOT
  16 atlas tiles        assets/originals/atlases/*.png      split from the four 1x atlas
                                                             sheets by tools/split_atlases.py
  4 textures            assets/originals/textures/*.png and
                        assets/originals/localthunk-logo-512.png

`editions.png`, `shop_bg_pattern.png` and `shop_inner_234x150.png` are *ours*: they are
written by `tools/generate_ui_assets.py` (and drift-checked by
`make check-ui-asset-drift`), so they are deliberately not produced here.

The archive is read, not unpacked into the tree: the needed `resources/textures/1x/`
entries are extracted into a temporary directory for the run. Nothing is written
outside `--out` (default `assets/originals/`), so `--check-expected` cannot dirty a
checkout.

Usage:
  python3 tools/derive_assets.py                     # derive into assets/originals/
  python3 tools/derive_assets.py --out /tmp/derived  # derive elsewhere
  python3 tools/derive_assets.py --write-expected    # re-pin assets/originals/expected.sha256
  python3 tools/derive_assets.py --check-expected    # re-derive and compare (read-only)
  python3 tools/derive_assets.py --list              # print the derived file list

  --archive defaults to $LOVE_ARCHIVE, else `Balatro V0.11/game.love`.

Exit codes: 0 ok, 1 the derivation no longer matches expected.sha256 / the committed
art, 2 cannot run (no archive, not a zip, missing member, Pillow absent), 3 usage.
"""

from __future__ import annotations

import argparse
import hashlib
import io
import os
import shutil
import sys
import tempfile
import zipfile
from pathlib import Path

from PIL import Image

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(Path(__file__).resolve().parent))

from split_atlases import split_all, tile_names  # noqa: E402  (needs the path above)
DEFAULT_ARCHIVE = ROOT / "Balatro V0.11" / "game.love"
DEFAULT_OUT = ROOT / "assets" / "originals"
OUT_REL = "assets/originals"
EXPECTED_REL = OUT_REL + "/expected.sha256"

# The game's 1x texture tree. `resources/textures/1x/` is what this build of Balatro
# ships; a retail copy with a 2x tree as well still carries 1x, and the atlas cell
# map in tools/split_atlases.py is defined against these sheets.
TEX_DIR = "resources/textures/1x/"

ATLAS_SHEETS = ("Jokers.png", "Tarots.png", "boosters.png", "Vouchers.png")

# name in the archive -> (path under --out, resample filter or None)
# The resample rules are not aesthetic choices: they are the ones that reproduce the
# committed art byte-for-byte (measured -- see CHG-2616 and
# `make check-assets-reproducible`). BlindChips is nearest-neighbour; the LocalThunk
# logo is the CHG-1751 LANCZOS downscale (the 1390px source fails to decode at boot).
TEXTURES = (
    ("ShopSignAnimation.png", "textures/ShopSignAnimation.png", None),
    ("chips.png", "textures/chips.png", None),
    ("BlindChips.png", "textures/BlindChips.png", "nearest"),
    ("localthunk-logo.png", "textures/localthunk-logo-512.png", "lanczos"),
)

MAX_DIM = 512


class CannotRun(Exception):
    """No archive / unreadable archive / missing member -- exit 2, not a mismatch."""


def sha256(path: Path) -> str:
    return hashlib.sha256(path.read_bytes()).hexdigest()


def resolve_archive(arg: str | None) -> Path:
    if arg:
        return Path(arg).expanduser()
    env = os.environ.get("LOVE_ARCHIVE")
    if env:
        return Path(env).expanduser()
    return DEFAULT_ARCHIVE


def read_entries(archive: Path) -> dict[str, bytes]:
    """The archive members this script needs, keyed by basename."""
    if not archive.is_file():
        raise CannotRun(
            f"no Balatro archive at '{archive}'\n"
            "  Place your own licensed copy there (it is gitignored), or point the step at it:\n"
            "    make assets-from-game LOVE_ARCHIVE=/path/to/game.love"
        )
    try:
        with zipfile.ZipFile(archive) as zf:
            names = set(zf.namelist())
            wanted = {}
            for name in ATLAS_SHEETS + tuple(t[0] for t in TEXTURES):
                member = TEX_DIR + name
                if member not in names:
                    wanted[name] = None
                    continue
                wanted[name] = zf.read(member)
    except (zipfile.BadZipFile, OSError) as exc:
        raise CannotRun(f"cannot read '{archive}' as a .love archive: {exc}") from exc

    missing = sorted(n for n, data in wanted.items() if data is None)
    if missing:
        raise CannotRun(
            f"'{archive}' does not carry {TEX_DIR}<"
            + ", ".join(missing)
            + ">\n  This is not a Balatro archive of the shape the port was built against"
              " (V0.11, 1x texture tree)."
        )
    return wanted


def fit_512(size: tuple[int, int]) -> tuple[int, int]:
    """Scale so the longer side is 512, preserving aspect (floor, as committed)."""
    w, h = size
    if max(w, h) <= MAX_DIM:
        return w, h
    scale = MAX_DIM / max(w, h)
    return max(1, int(w * scale)), max(1, int(h * scale))


def render(entries: dict[str, bytes], staged: Path) -> list[str]:
    """Write the whole derived set under `staged`; return its paths relative to it."""
    sheet_dir = staged / "_sheets"
    sheet_dir.mkdir(parents=True)
    for name in ATLAS_SHEETS:
        (sheet_dir / name).write_bytes(entries[name])

    tile_dir = staged / "atlases"
    written = split_all(str(sheet_dir), str(tile_dir), verbose=False)
    if len(written) != 16:
        raise CannotRun(
            f"split_atlases produced {len(written)} tiles, expected 16 -- the atlas sheets"
            " in this archive do not match the cell map"
        )
    rels = [f"atlases/{n}" for n in written]

    for name, rel, filt in TEXTURES:
        rels.append(rel)
        im = Image.open(io.BytesIO(entries[name])).convert("RGBA")
        target = fit_512(im.size)
        if target != im.size:
            resample = {
                "nearest": Image.Resampling.NEAREST,
                "lanczos": Image.Resampling.LANCZOS,
            }[filt]
            im = im.resize(target, resample)
        dst = staged / rel
        dst.parent.mkdir(parents=True, exist_ok=True)
        # Default save settings, deliberately: they are what the committed files were
        # written with, so the bytes match. See CHG-2616.
        im.save(dst)

    return sorted(rels)


def merge(staged: Path, out: Path, rels: list[str], quiet: bool) -> dict[str, int]:
    counts = {"created": 0, "updated": 0, "unchanged": 0}
    for rel in rels:
        src = staged / rel
        dst = out / rel
        if dst.is_file() and dst.read_bytes() == src.read_bytes():
            counts["unchanged"] += 1
            if not quiet:
                print(f"  unchanged  {rel}")
            continue
        existed = dst.exists()
        dst.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(src, dst)
        key = "updated" if existed else "created"
        counts[key] += 1
        if not quiet:
            print(f"  {key:9s}  {rel}")
    return counts


def derive(archive: Path, out: Path, quiet: bool = False) -> tuple[list[str], dict[str, int]]:
    entries = read_entries(archive)
    with tempfile.TemporaryDirectory(prefix="pspalatro-derived-") as tmp:
        staged = Path(tmp)
        rels = render(entries, staged)
        counts = merge(staged, out, rels, quiet)
    return rels, counts


def display(path: Path) -> str:
    try:
        return str(path.relative_to(ROOT))
    except ValueError:
        return str(path)


def read_expected(path: Path) -> dict[str, str]:
    expected = {}
    for line in path.read_text().splitlines():
        line = line.strip()
        if not line or line.startswith("#"):
            continue
        digest, _, rel = line.partition("  ")
        if not digest or not rel:
            raise CannotRun(f"malformed line in {path}: {line!r}")
        prefix = OUT_REL + "/"
        if not rel.startswith(prefix):
            raise CannotRun(f"line in {path} names a file outside {OUT_REL}/: {rel!r}")
        expected[rel[len(prefix):]] = digest
    return expected


def write_expected(archive: Path, expected_path: Path) -> int:
    entries = read_entries(archive)
    with tempfile.TemporaryDirectory(prefix="pspalatro-derived-") as tmp:
        staged = Path(tmp)
        rels = render(entries, staged)
        lines = [
            "# Game-derived assets (GH #2616): one sha256 per file that `make assets-from-game`",
            "# produces from your own Balatro archive. The hashes are ours; the art is not.",
            "# Verify with `make check-assets-reproducible`. Regenerate this file with",
            "# `python3 tools/derive_assets.py --write-expected` when the derivation changes.",
        ]
        for rel in rels:
            lines.append(f"{sha256(staged / rel)}  {OUT_REL}/{rel}")
        expected_path.write_text("\n".join(lines) + "\n")
    print(f"wrote {display(expected_path)} ({len(rels)} files)")
    return 0


def check_expected(archive: Path, expected_path: Path, out: Path) -> int:
    if not expected_path.is_file():
        raise CannotRun(f"no {expected_path} -- run `python3 tools/derive_assets.py --write-expected`")
    expected = read_expected(expected_path)

    with tempfile.TemporaryDirectory(prefix="pspalatro-derived-") as tmp:
        staged = Path(tmp)
        rels = render(read_entries(archive), staged)

        hash_ok = hash_bad = 0
        for rel in rels:
            digest = sha256(staged / rel)
            pinned = expected.get(rel)
            if pinned == digest:
                hash_ok += 1
            else:
                hash_bad += 1
                print(f"  MISMATCH  {rel}\n            pinned  {pinned or '(absent)'}\n            derived {digest}")
        extra = sorted(set(expected) - set(rels))
        for rel in extra:
            print(f"  MISSING   {rel} -- pinned in expected.sha256, not produced by the derivation")

        committed_ok = committed_bad = committed_absent = 0
        for rel in rels:
            disk = out / rel
            if not disk.is_file():
                committed_absent += 1
            elif disk.read_bytes() == (staged / rel).read_bytes():
                committed_ok += 1
            else:
                committed_bad += 1
                print(f"  DRIFT     {display(out / rel)} -- committed art differs from the derivation")

    print(f"derived {len(rels)} files from {archive}")
    print(f"  expected.sha256 : {hash_ok}/{len(rels)} sha256 match"
          + (f", {len(extra)} pinned entries not produced" if extra else ""))
    if committed_absent == len(rels):
        print(f"  committed art   : none present under {display(out)} (0/{len(rels)} to compare)")
    else:
        print(f"  committed art   : {committed_ok}/{len(rels)} byte-identical"
              + (f" ({committed_absent} absent)" if committed_absent else ""))
    bad = hash_bad + len(extra) + committed_bad
    if bad:
        print(
            f"FAIL: {bad} finding(s). If the derivation was changed on purpose, re-pin it with\n"
            "      python3 tools/derive_assets.py --write-expected and commit the new\n"
            "      expected.sha256 together with any pixel change.",
            file=sys.stderr,
        )
        return 1
    print("PASS: the derivation reproduces expected.sha256 and the committed art")
    return 0


def main(argv=None) -> int:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--archive", help="path to your game.love (default: $LOVE_ARCHIVE, else "
                                      "'Balatro V0.11/game.love')")
    ap.add_argument("--out", default=str(DEFAULT_OUT),
                    help="where to write the derived set (default: assets/originals)")
    mode = ap.add_mutually_exclusive_group()
    mode.add_argument("--write-expected", action="store_true",
                      help=f"re-derive and re-pin {EXPECTED_REL}")
    mode.add_argument("--check-expected", action="store_true",
                      help="re-derive into a temp dir and compare against expected.sha256")
    mode.add_argument("--list", action="store_true", help="print the derived file list")
    ap.add_argument("--expected", default=str(ROOT / EXPECTED_REL),
                    help=f"path to the pin file (default: {EXPECTED_REL})")
    args = ap.parse_args(argv)

    sys.path.insert(0, str(ROOT / "tools"))
    archive = resolve_archive(args.archive)

    try:
        if args.list:
            # The list is structural: no archive needed to name what the step produces.
            rels = sorted([f"atlases/{n}" for n in tile_names()] + [t[1] for t in TEXTURES])
            for rel in rels:
                print(rel)
            return 0
        if args.write_expected:
            return write_expected(archive, Path(args.expected))
        if args.check_expected:
            return check_expected(archive, Path(args.expected), Path(args.out))

        print(f"deriving {archive} -> {args.out}")
        rels, counts = derive(archive, Path(args.out))
        print(f"  {len(rels)} files: {counts['created']} created, "
              f"{counts['updated']} updated, {counts['unchanged']} unchanged")
        expected_path = Path(args.expected)
        # Only the default destination is pinned. Deriving elsewhere (a temp dir, a
        # test) must not be judged against this repo's committed art.
        pinned_out = Path(args.out).resolve() == (ROOT / OUT_REL).resolve()
        if pinned_out and expected_path.is_file():
            expected = read_expected(expected_path)
            staged_hashes = {rel: sha256(Path(args.out) / rel) for rel in rels}
            bad = [rel for rel, digest in staged_hashes.items() if expected.get(rel) != digest]
            if bad:
                print(f"WARNING: {len(bad)}/{len(rels)} derived files do not match "
                      f"{EXPECTED_REL}:", file=sys.stderr)
                for rel in bad:
                    print(f"  {rel}", file=sys.stderr)
                print("  If this is a deliberate change, re-pin with --write-expected.",
                      file=sys.stderr)
                return 1
            print(f"  {len(rels)}/{len(rels)} match {EXPECTED_REL}")
        return 0
    except CannotRun as exc:
        print(f"derive_assets: {exc}", file=sys.stderr)
        return 2
    except ImportError as exc:
        print(f"derive_assets: {exc} -- install the asset requirements (pip install -r requirements.txt)",
              file=sys.stderr)
        return 2


if __name__ == "__main__":
    sys.exit(main())
