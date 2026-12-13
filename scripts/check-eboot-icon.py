#!/usr/bin/env python3
"""check-eboot-icon.py — a packed PBP must carry an icon and a background (GH #2634).

WHY THIS EXISTS
The EBOOT's icon and background were hard-coded to the game-derived press-kit PNGs
(`assets/ICON0.PNG`, `assets/PIC1.PNG`) until #2634. Those are excluded from the public
tree (#2609), so `make EBOOT.PBP` asserted its way to failure with
`No rule to make target 'assets/ICON0.PNG'` — a build target naming a file the tree
does not carry (#1858's failure, re-created one directory over).

The tempting fix on the other side is worse: point PSP_EBOOT_ICON at NULL (build.mak's
"unset" value) and let `pack-pbp` ship a PBP with no icon. That exits 0, prints nothing
alarming, and produces a product with a blank XMB tile. Silence is this repository's
established failure mode, so the artifact is inspected rather than trusted: a PBP that
comes out of `pack-pbp` with an empty ICON0 is a build failure.

WHAT IT READS
The PBP container, from the bytes (PSPSDK's `PACK_PBP` format):

    offset 0   magic  \\0PBP           (00 50 42 50)
    offset 4   version
    offset 8   8 x uint32 LE section offsets, measured from the start of the file:
               PARAM.SFO, ICON0, ICON1, PIC0, PIC1, SND0, DATA.PSP, DATA.PSAR
    offset 40  section data; each section runs to the next section's offset

A section's size is the next offset minus its own, so an absent section is a zero-width
run (two equal offsets) — exactly what `pack-pbp ... NULL ...` writes. That is what the
icon arm refuses.

DIMENSIONS ARE REPORTED, AND OFF-SPEC IS A WARNING
Sony's layout sizes are ICON0 144x80 and PIC1 480x272. The check prints the real size
and warns when it differs rather than failing: the maintainer's licensed press-kit icon
is 144x144 and predates this issue, and a local `make PSP_EBOOT_ICON=...` build of it
must still pack. Absence — the silent failure — is the hard failure.

EXIT (the three-outcome contract in scripts/lib/verdict.sh)
    0  ok               icon and background are present PNGs
    1  findings         the PBP is structurally readable but carries no icon/background,
                        or the section is not a PNG
    2  could-not-audit  no file, or the file cannot be read/parsed — nothing was judged

USAGE
    python3 scripts/check-eboot-icon.py EBOOT.PBP
"""

from __future__ import annotations

import struct
import sys
from pathlib import Path

PBP_MAGIC = b"\x00PBP"
PNG_MAGIC = b"\x89PNG\r\n\x1a\n"

# Section names in header order; the value is the index into the 8-offset table.
SECTIONS = [
    ("PARAM.SFO", 0),
    ("ICON0", 1),
    ("ICON1", 2),
    ("PIC0", 3),
    ("PIC1", 4),
    ("SND0", 5),
    ("DATA.PSP", 6),
    ("DATA.PSAR", 7),
]

# What the PSP's XMB expects. Reported, never required — see the module docstring.
SPEC_DIMS = {"ICON0": (144, 80), "PIC1": (480, 272)}


def png_dimensions(data: bytes) -> tuple[int, int] | None:
    """(width, height) from a PNG's IHDR, or None when the bytes are not a PNG."""
    if not data.startswith(PNG_MAGIC) or len(data) < 24:
        return None
    if data[12:16] != b"IHDR":
        return None
    width, height = struct.unpack(">II", data[16:24])
    return width, height


def describe(name: str, data: bytes) -> tuple[str, str | None]:
    """One report line, plus a warning sentence when the section is off-spec."""
    dims = png_dimensions(data)
    if dims is None:
        return f"{name:<10} {len(data):>8} bytes  (not a PNG)", None
    width, height = dims
    line = f"{name:<10} {len(data):>8} bytes  PNG {width}x{height}"
    want = SPEC_DIMS.get(name)
    if want and (width, height) != want:
        return line, (
            f"WARN: {name} is {width}x{height}; the PSP layout size is {want[0]}x{want[1]} "
            f"(packed anyway — absence, not size, is the failure this check refuses)"
        )
    return line, None


def main(argv: list[str]) -> int:
    path = Path(argv[1]) if len(argv) > 1 else Path("EBOOT.PBP")
    if not path.exists():
        print(f"check-eboot-icon: no such file: {path}", file=sys.stderr)
        return 2
    try:
        blob = path.read_bytes()
    except OSError as exc:
        print(f"check-eboot-icon: cannot read {path}: {exc}", file=sys.stderr)
        return 2
    if len(blob) < 40 or blob[:4] != PBP_MAGIC:
        print(f"FAILED: {path} is not a PBP (bad magic) — nothing about its media was judged")
        return 1

    offsets = struct.unpack("<8I", blob[8:40])
    if any(o > len(blob) for o in offsets):
        print(f"FAILED: {path} has a section offset past the end of the file — it is truncated")
        return 1

    # A section runs from its own offset to the next section's; DATA.PSAR runs to EOF.
    bounds = list(offsets) + [len(blob)]
    sections = {name: blob[bounds[i]:bounds[i + 1]] for name, i in SECTIONS}

    print(f"PBP: {path} ({len(blob)} bytes)")
    failures: list[str] = []
    warnings: list[str] = []
    for name, _ in SECTIONS:
        line, warn = describe(name, sections[name])
        if name in ("ICON0", "PIC1"):
            print(f"  {line}")
        if warn:
            warnings.append(warn)

    if not sections["ICON0"]:
        failures.append(
            "ICON0 is empty: this EBOOT carries no icon at all. pack-pbp was given "
            "NULL (or an empty file) for PSP_EBOOT_ICON."
        )
    elif png_dimensions(sections["ICON0"]) is None:
        failures.append("ICON0 is present but is not a PNG — the XMB cannot draw it.")

    if not sections["PIC1"]:
        failures.append(
            "PIC1 is empty: this EBOOT carries no background. pack-pbp was given "
            "NULL (or an empty file) for PSP_EBOOT_PIC1."
        )
    elif png_dimensions(sections["PIC1"]) is None:
        failures.append("PIC1 is present but is not a PNG — the XMB cannot draw it.")

    for warn in warnings:
        print(f"  {warn}")

    if failures:
        for failure in failures:
            print(f"FAILED: {failure}")
        return 1

    print("OK: icon and background are present and decodable")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
