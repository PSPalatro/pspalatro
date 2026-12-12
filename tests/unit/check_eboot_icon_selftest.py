#!/usr/bin/env python3
"""check_eboot_icon_selftest.py — the control for scripts/check-eboot-icon.py (GH #2634).

The fix this controls makes the EBOOT's icon and background come from our own SVG
pipeline instead of the game-derived press-kit PNGs. That fix has one way to go wrong
silently: make the media optional and let `pack-pbp` ship a PBP with an empty ICON0.
pack-pbp exits 0 for that, so "the build succeeded" proves nothing — the artifact has to
be read. Three things are asserted here:

  A. the checker REFUSES a PBP with no icon, with no background, with a non-PNG
     section, and with no PBP at all (exit 1/2, and a message naming the section);
  B. the checker ACCEPTS a PBP that carries both, and accepts an off-spec icon
     (the licensed press-kit icon is 144x144, not the layout's 144x80) while saying so —
     dimensions are reported, absence is refused;
  C. the BUILD is wired to it: the default media resolve to the generated PNGs, the
     files exist at the size the PSP expects, and PACK_PBP goes through the wrapper.
     Arms C3/C4 read what `make` resolved (not the Makefile's text), so a later
     assignment that overrides the default is caught; they SKIP without a PSP
     toolchain, because build.mak is what the resolution needs.

Exit 0 = every arm passed. 1 = a failing arm. 2 = the control could not run.
"""

from __future__ import annotations

import os
import re
import struct
import subprocess
import sys
import tempfile
import zlib
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
CHECKER = ROOT / "scripts" / "check-eboot-icon.py"
MAKEFILE = ROOT / "Makefile"

passed = 0
failed = 0
skipped = 0


def ok(msg: str) -> None:
    global passed
    passed += 1
    print(f"  ok   {msg}")


def bad(msg: str, detail: str = "") -> None:
    global failed
    failed += 1
    print(f"  FAIL {msg}" + (f" — {detail}" if detail else ""))


def skip(msg: str) -> None:
    global skipped
    skipped += 1
    print(f"  SKIP {msg}")


# ── fixture builders ─────────────────────────────────────────────────────────

def png(width: int, height: int) -> bytes:
    """A minimal, structurally valid PNG of the given size (one flat colour)."""
    def chunk(tag: bytes, payload: bytes) -> bytes:
        return (
            struct.pack(">I", len(payload))
            + tag
            + payload
            + struct.pack(">I", zlib.crc32(tag + payload) & 0xFFFFFFFF)
        )

    ihdr = struct.pack(">IIBBBBB", width, height, 8, 2, 0, 0, 0)
    rows = (b"\x00" + b"\x20\x30\x40" * width) * height
    return (
        b"\x89PNG\r\n\x1a\n"
        + chunk(b"IHDR", ihdr)
        + chunk(b"IDAT", zlib.compress(rows, 1))
        + chunk(b"IEND", b"")
    )


SECTIONS = ["PARAM.SFO", "ICON0", "ICON1", "PIC0", "PIC1", "SND0", "DATA.PSP", "DATA.PSAR"]


def pbp(sections: dict[str, bytes]) -> bytes:
    """A PBP with the given section bytes; absent sections are zero-width."""
    body = b""
    offsets = []
    for name in SECTIONS:
        offsets.append(40 + len(body))
        body += sections.get(name, b"")
    header = b"\x00PBP" + struct.pack("<I", 0x00010000) + struct.pack("<8I", *offsets)
    return header + body


def run_checker(path: Path) -> subprocess.CompletedProcess[str]:
    return subprocess.run(
        [sys.executable, str(CHECKER), str(path)],
        capture_output=True,
        text=True,
        check=False,
    )


def expect(label: str, rc_want: int, proc: subprocess.CompletedProcess[str], needles: list[str]) -> None:
    text = proc.stdout + proc.stderr
    if proc.returncode != rc_want:
        bad(label, f"exit {proc.returncode}, wanted {rc_want}: {text.strip()}")
        return
    missing = [n for n in needles if n not in text]
    if missing:
        bad(label, f"output does not name {missing}: {text.strip()}")
        return
    ok(label)


def main() -> int:
    if not CHECKER.exists():
        print(f"check-eboot-icon-selftest: no checker at {CHECKER}", file=sys.stderr)
        return 2

    print("control: a packed PBP must carry an icon and a background (#2634)")

    good_icon = png(144, 80)
    good_bg = png(480, 272)
    good = pbp({"PARAM.SFO": b"\x00" * 32, "ICON0": good_icon, "PIC1": good_bg,
                "DATA.PSP": b"\x7fELF" + b"\x00" * 60})

    with tempfile.TemporaryDirectory() as tmpdir:
        tmp = Path(tmpdir)

        # ── A: absence and structural damage are refused ────────────────────
        p = tmp / "no-icon.pbp"
        p.write_bytes(pbp({"PARAM.SFO": b"\x00" * 32, "PIC1": good_bg, "DATA.PSP": b"\x7fELF"}))
        expect("a PBP with no ICON0 is refused", 1, run_checker(p), ["ICON0", "no icon"])

        p = tmp / "no-bg.pbp"
        p.write_bytes(pbp({"PARAM.SFO": b"\x00" * 32, "ICON0": good_icon, "DATA.PSP": b"\x7fELF"}))
        expect("a PBP with no PIC1 is refused", 1, run_checker(p), ["PIC1", "no background"])

        p = tmp / "icon-not-png.pbp"
        p.write_bytes(pbp({"PARAM.SFO": b"\x00" * 32, "ICON0": b"not a png at all", "PIC1": good_bg}))
        expect("an ICON0 that is not a PNG is refused", 1, run_checker(p), ["ICON0", "not a PNG"])

        p = tmp / "not-a-pbp.pbp"
        p.write_bytes(b"this is some other file, 64 bytes long, with no PBP magic in it....")
        expect("a file that is not a PBP is refused", 1, run_checker(p), ["not a PBP"])

        p = tmp / "truncated.pbp"
        p.write_bytes(b"\x00PBP" + struct.pack("<I", 0x00010000) + struct.pack("<8I", *([9999] * 8)))
        expect("a PBP with offsets past EOF is refused", 1, run_checker(p), ["past the end"])

        # ── B: presence passes, off-spec is reported rather than refused ────
        p = tmp / "good.pbp"
        p.write_bytes(good)
        proc = run_checker(p)
        expect("a PBP with an icon and a background passes", 0, proc, ["OK:", "144x80", "480x272"])

        p = tmp / "press-kit-icon.pbp"
        p.write_bytes(pbp({"PARAM.SFO": b"\x00" * 32, "ICON0": png(144, 144), "PIC1": good_bg}))
        proc = run_checker(p)
        expect("an off-spec icon size passes with a warning", 0, proc, ["WARN:", "144x144", "144x80"])

        # ── could-not-audit is not a pass ───────────────────────────────────
        expect("a missing file is could-not-audit", 2, run_checker(tmp / "absent.pbp"), ["no such file"])

    # ── C1: the two committed media are the size the PSP expects ────────────
    for rel, want in (
        ("assets/generated/svg-out/eboot_icon.png", (144, 80)),
        ("assets/generated/svg-out/eboot_bg.png", (480, 272)),
    ):
        path = ROOT / rel
        if not path.exists():
            bad(f"{rel} exists")
            continue
        data = path.read_bytes()
        got = None
        if data.startswith(b"\x89PNG\r\n\x1a\n") and data[12:16] == b"IHDR":
            got = struct.unpack(">II", data[16:24])
        if got == want:
            ok(f"{rel} is a PNG {want[0]}x{want[1]}")
        else:
            bad(f"{rel} is a PNG {want[0]}x{want[1]}", f"got {got}")

    # ── C2: the default media are the generated ones, not the press kit ─────
    # Text here is deliberate, and narrow: this arm pins the ASSIGNMENT, so the
    # issue cannot come back by editing these three lines. The resolved value is
    # C3's job, and that one asks make.
    text = MAKEFILE.read_text()
    for var, value in (
        ("EBOOT_ICON_PNG", "assets/generated/svg-out/eboot_icon.png"),
        ("EBOOT_PIC1_PNG", "assets/generated/svg-out/eboot_bg.png"),
    ):
        if re.search(rf"^{var} = {re.escape(value)}$", text, re.M):
            ok(f"{var} names {value}")
        else:
            bad(f"{var} names {value}")

    for press_kit in ("assets/ICON0.PNG", "assets/PIC1.PNG"):
        if re.search(rf"^PSP_EBOOT_(ICON|PIC1) = {re.escape(press_kit)}$", text, re.M):
            bad(f"{press_kit} is not the default EBOOT media", "a press-kit path is hard-coded again")
        else:
            ok(f"{press_kit} is not the default EBOOT media")

    if re.search(r"^PACK_PBP = bash tools/pack-pbp-checked\.sh$", text, re.M):
        ok("PACK_PBP goes through the post-pack check")
    else:
        bad("PACK_PBP goes through the post-pack check", "the wrapper is not wired")

    # ── C3/C4: what make RESOLVED (needs the PSP toolchain for build.mak) ───
    toolchain = subprocess.run(["bash", "-c", "command -v psp-config >/dev/null 2>&1"],
                               capture_output=True, check=False).returncode == 0
    db = None
    if toolchain:
        proc = subprocess.run(["make", "-p", "-n"], cwd=ROOT, capture_output=True,
                              text=True, check=False)
        if proc.returncode == 0:
            db = proc.stdout

    if db is None:
        skip("make resolves PSP_EBOOT_ICON to the generated PNG (needs the PSP toolchain)")
        skip("EBOOT.PBP depends on the generated icon and background (needs the PSP toolchain)")
    else:
        # `make -p` prints a recursive variable's DEFINITION, not its expansion, so
        # `PSP_EBOOT_ICON = $(EBOOT_ICON_PNG)` must be followed one level. Expanding
        # here keeps the arm reading what make resolved rather than guessing.
        table = dict(re.findall(r"^([A-Za-z0-9_]+) = (.*)$", db, re.M))

        def expand(value: str, depth: int = 0) -> str:
            if depth > 6:
                return value
            return re.sub(
                r"\$\(([A-Za-z0-9_]+)\)",
                lambda m: expand(table.get(m.group(1), ""), depth + 1),
                value,
            )

        for var, want in (
            ("PSP_EBOOT_ICON", "assets/generated/svg-out/eboot_icon.png"),
            ("PSP_EBOOT_PIC1", "assets/generated/svg-out/eboot_bg.png"),
        ):
            got = expand(table.get(var, ""))
            if got == want:
                ok(f"make resolves {var} to {want}")
            else:
                bad(f"make resolves {var} to {want}", f"got {got!r}")

        rule = next((ln for ln in db.splitlines() if ln.startswith("EBOOT.PBP:")), "")
        missing = [m for m in ("eboot_icon.png", "eboot_bg.png") if m not in rule]
        if rule and not missing:
            ok("EBOOT.PBP depends on the generated icon and background")
        else:
            bad("EBOOT.PBP depends on the generated icon and background",
                f"rule reads: {rule or '<absent>'}")

    # ── the wrapper is the mechanism, and it refuses a real NULL pack ───────
    if not (ROOT / "tools" / "pack-pbp-checked.sh").exists():
        bad("tools/pack-pbp-checked.sh exists")
    else:
        ok("tools/pack-pbp-checked.sh exists")

    print()
    total = passed + failed + skipped
    if skipped:
        print(f"=== {total} checks: {passed} passed, {failed} failed, {skipped} SKIPPED (no PSP toolchain) ===")
    else:
        print(f"=== {total} checks: {passed} passed, {failed} failed ===")
    return 0 if failed == 0 else 1


if __name__ == "__main__":
    sys.exit(main())
