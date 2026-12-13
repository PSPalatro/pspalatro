#!/usr/bin/env python3
"""Control for GH #2616: the game-derived asset step and its failure behaviour.

The change has three claims that can each be false in a way nothing else catches:

  1. `make assets-from-game` produces the whole derived set (20 files) from a
     user's own archive -- and does it deterministically, so `expected.sha256`
     is a pin and not a description.
  2. a missing derived file names the step that produces it, rather than
     failing as "No rule to make target" or a silent deploy.
  3. with no game copy the reproducibility check SKIPS (exit 0) and says nothing
     was judged -- and the gaps are wired into the targets the issue names.

It runs against a SYNTHETIC archive built here (flat colours at the real texture
dimensions), so it needs no licensed copy and never touches `assets/originals/`:
every derivation goes to a TemporaryDirectory.

Run: python3 tests/unit/check_asset_derivation_selftest.py
"""
from __future__ import annotations

import json
import os
import pathlib
import subprocess
import sys
import tempfile
import zipfile

HERE = pathlib.Path(__file__).resolve().parent
REPO = HERE.parent.parent
TOOL = REPO / "tools" / "derive_assets.py"

fails: list[str] = []


def check(ok: bool, label: str) -> None:
    print(("  PASS: " if ok else "  FAIL: ") + label)
    if not ok:
        fails.append(label)


def run(args, **kw):
    return subprocess.run(args, cwd=kw.pop("cwd", REPO), capture_output=True, text=True, **kw)


def make_sheet(path: pathlib.Path, size, colour):
    from PIL import Image, ImageDraw

    im = Image.new("RGBA", size, colour)
    d = ImageDraw.Draw(im)
    w, h = size
    # Cell-scale marks, so a wrongly cropped tile is not a uniform rectangle.
    for x in range(0, w, 71):
        for y in range(0, h, 95):
            d.rectangle([x, y, x + 34, y + 46], fill=((x * 3) % 256, (y * 5) % 256, 200, 255))
    im.save(path)


def build_archive(dest: pathlib.Path) -> pathlib.Path:
    """A synthetic .love with the real 1x texture dimensions."""
    import io

    tex = {
        "Jokers.png": ((710, 1520), (40, 40, 40, 255)),
        "Tarots.png": ((710, 570), (60, 30, 30, 255)),
        "boosters.png": ((284, 855), (30, 60, 30, 255)),
        "Vouchers.png": ((639, 380), (30, 30, 60, 255)),
        "BlindChips.png": ((714, 1054), (90, 20, 20, 255)),
        "chips.png": ((145, 58), (200, 180, 40, 255)),
        "ShopSignAnimation.png": ((452, 57), (10, 90, 90, 255)),
        "localthunk-logo.png": ((1390, 560), (220, 220, 220, 255)),
    }
    with tempfile.TemporaryDirectory() as tmp:
        buf = io.BytesIO()
        with zipfile.ZipFile(buf, "w") as zf:
            for name, (size, colour) in tex.items():
                p = pathlib.Path(tmp) / name
                make_sheet(p, size, colour)
                zf.write(p, arcname="resources/textures/1x/" + name)
    archive = dest / "game.love"
    archive.write_bytes(buf.getvalue())
    return archive


def main() -> int:
    try:
        import PIL  # noqa: F401
    except ImportError:
        print("  SKIP: Pillow is not installed — the derivation cannot be exercised here")
        return 0

    pin = REPO / "assets" / "originals" / "expected.sha256"
    pinned = [line.split("  ", 1)[1] for line in pin.read_text().splitlines()
              if line and not line.startswith("#")]
    check(len(pinned) == 20, f"expected.sha256 pins 20 files (found {len(pinned)})")

    listed = run([sys.executable, str(TOOL), "--list"])
    listed_paths = [f"assets/originals/{p}" for p in listed.stdout.split()]
    check(listed.returncode == 0 and listed_paths == sorted(pinned),
          "--list names exactly the pinned set (no archive needed)")

    with tempfile.TemporaryDirectory(prefix="pspalatro-2616-") as tmp:
        tmpdir = pathlib.Path(tmp)
        archive = build_archive(tmpdir)
        out = tmpdir / "derived"
        expected = tmpdir / "expected.sha256"

        r = run([sys.executable, str(TOOL), "--archive", str(archive), "--out", str(out)])
        produced = sorted(p.relative_to(out).as_posix() for p in out.rglob("*.png"))
        check(r.returncode == 0 and len(produced) == 20,
              f"synthetic archive derives 20 files (rc {r.returncode}, {len(produced)} files)")
        from PIL import Image
        check(Image.open(out / "textures/BlindChips.png").size == (346, 512),
              "BlindChips resampled to 346x512")
        check(Image.open(out / "textures/localthunk-logo-512.png").size == (512, 206),
              "LocalThunk logo downscaled to 512x206")

        r = run([sys.executable, str(TOOL), "--archive", str(archive), "--out", str(out)])
        check(r.returncode == 0 and "20 unchanged" in r.stdout,
              "a second run is a no-op (deterministic bytes, clean tree)")

        r = run([sys.executable, str(TOOL), "--archive", str(archive), "--out", str(out),
                 "--write-expected", "--expected", str(expected)])
        check(r.returncode == 0 and len(expected.read_text().splitlines()) == 24,
              "write-expected emits 4 comments + 20 hashes")

        r = run([sys.executable, str(TOOL), "--archive", str(archive), "--out", str(out),
                 "--check-expected", "--expected", str(expected)])
        check(r.returncode == 0 and "20/20 sha256 match" in r.stdout
              and "20/20 byte-identical" in r.stdout,
              "check-expected passes on the derivation and its committed copy")

        good = expected.read_text()
        lines = good.splitlines()
        i = next(k for k, line in enumerate(lines) if not line.startswith("#"))
        digest, rest = lines[i].split("  ", 1)
        lines[i] = ("0" * 64) + "  " + rest
        expected.write_text("\n".join(lines) + "\n")
        r = run([sys.executable, str(TOOL), "--archive", str(archive), "--out", str(out),
                 "--check-expected", "--expected", str(expected)])
        check(r.returncode == 1 and "MISMATCH" in r.stdout,
              "a tampered expected.sha256 is a mismatch (rc 1, not a pass)")
        expected.write_text(good)

        from PIL import Image as _Image
        (_Image.new("RGBA", (8, 8), (255, 0, 255, 255))
         .save(out / "textures/chips.png"))
        r = run([sys.executable, str(TOOL), "--archive", str(archive), "--out", str(out),
                 "--check-expected", "--expected", str(expected)])
        check(r.returncode == 1 and "DRIFT" in r.stdout,
              "committed art that differs from the derivation is DRIFT (rc 1)")

        # 2. no archive -> a pointer, not a mystery.
        r = run([sys.executable, str(TOOL), "--archive", str(tmpdir / "absent.love"),
                 "--out", str(tmpdir / "absent-out")])
        check(r.returncode == 2 and "make assets-from-game" in r.stderr,
              "no archive: exit 2 and names make assets-from-game")

        # 3. the guard script, on a fake root.
        root = tmpdir / "fakeroot"
        (root / "assets" / "originals").mkdir(parents=True)
        (root / "assets" / "originals" / "present.png").write_bytes(b"x")
        (root / "assets" / "originals" / "expected.sha256").write_text(
            "0" * 64 + "  assets/originals/present.png\n"
            + "0" * 64 + "  assets/originals/absent.png\n")
        r = run(["bash", str(REPO / "scripts" / "check-derived-assets.sh"), "--root", str(root)])
        check(r.returncode == 1 and "make assets-from-game" in r.stderr
              and "1 of 2 derived file(s) absent" in r.stderr,
              "check-derived-assets: reports the absent file and the step (rc 1)")

        (root / "assets" / "originals" / "absent.png").write_bytes(b"y")
        r = run(["bash", str(REPO / "scripts" / "check-derived-assets.sh"),
                 "--root", str(root), "--quiet"])
        check(r.returncode == 0 and r.stdout == "",
              "check-derived-assets: silent pass when the set is complete")

    # 4. no game copy -> a loud skip, exit 0.
    r = run(["bash", str(REPO / "scripts" / "check-assets-reproducible.sh")],
            env={**os.environ, "LOVE_ARCHIVE": "/nonexistent/game.love"})
    check(r.returncode == 0 and r.stdout.startswith("SKIP:")
          and "Nothing was judged" in r.stdout and "/nonexistent/game.love" in r.stdout,
          "no game copy: check-assets-reproducible SKIPs loudly with exit 0")

    # 5. the gaps are wired into the targets the issue names.
    #
    # `verify-assets` composes scripts/check-verify-assets.sh since #2606 (a
    # prerequisite list cannot carry the three states), so the reproducibility
    # wiring is one edge further out and is followed here rather than dropped.
    mk_lines = (REPO / "Makefile").read_text().splitlines()
    for target, need in (
        ("assets-from-game:", "tools/derive_assets.py"),
        ("deploy-assets:", "check-derived-assets"),
        ("generate-assets:", "check-derived-assets"),
        ("verify-assets:", "scripts/check-verify-assets.sh"),
        ("assets/originals/atlases/%.png:", "check-derived-assets.sh --missing"),
    ):
        i = next((k for k, l in enumerate(mk_lines) if l.startswith(target)), None)
        # The rule may name its prerequisite on the next line (a following recipe).
        text = "" if i is None else mk_lines[i] + " " + " ".join(mk_lines[i + 1:i + 3])
        check(need in text, f"Makefile {target} is wired to {need}")

    driver = (REPO / "scripts" / "check-verify-assets.sh").read_text()
    check("check-assets-reproducible" in driver,
          "verify-assets still runs check-assets-reproducible (via the driver)")

    print()
    if fails:
        print(f"  {len(fails)} check(s) FAILED")
        return 1
    print("  all checks passed")
    return 0


if __name__ == "__main__":
    sys.exit(main())
