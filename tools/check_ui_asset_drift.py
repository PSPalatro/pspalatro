#!/usr/bin/env python3
"""check_ui_asset_drift.py — does the UI generator still produce what is committed?

GH #1428, the follow-up CHG-1328 left open.

`tools/generate_ui_assets.py` writes 20 PNGs (16 into `assets/generated/ui/`,
4 into `assets/originals/`) and 18 of them are `assets/manifest.json` sources,
so those committed pixels *are* build inputs. Two gaps let them drift:

  * the Makefile rule for `$(UI_GEN_OUT)` carried the generator itself as a
    prerequisite, so a newer `.py` rewrote all 20 tracked files as a side
    effect of any target that depended on them (`tex_manifest.c`,
    `deploy-assets`, `check-textures`) — a build that mutates its own sources;
  * nothing compared the committed PNGs against what the generator produces.
    `scripts/check-asset-pipeline.py` asks only that each declared output
    *exists*; `build_textures.py --verify` compares the *carrays* in
    `build/generated/`, which are regenerated from whatever the PNGs hold, so
    the comparison is true by construction.

**Bytes cannot be compared.** CHG-1328 measured it and left it recorded: the
committed PNGs do not reproduce byte-for-byte under the current Pillow while the
pixels are identical — the difference is encoder/IDAT only (zlib version, filter
strategy, `compress_level`), and no `Image.save()` setting reproduces them
(`compress_level` 0-9 x `optimize` {False,True}, swept over **all 20
outputs**: 0 of 20 reproduce). A byte gate would fail for everyone who is not using
the exact Pillow that produced the files, which is a check reporting the wrong
thing; a gate on the name/existence only reports nothing at all. So this
compares *decoded pixels* — mode, dimensions, and the RGBA byte stream — which
is invariant across encoders and changes exactly when the art changes.

The comparison itself is selfchecked before it is trusted (`--no-selfcheck` to
skip): the fixture asserts that two encodings of one image are equal (the
#1428 shape — byte-different, pixel-identical), that a one-pixel edit is
reported, and that a dimension change is reported. A checker that cannot fail
is the defect this whole area keeps producing.

Exit codes: 0 clean, 1 drift findings, 2 environment error (no Pillow, generator
cannot run, wrong repo root), 3 the selfcheck failed — the comparison is not
trusted and no verdict about the assets is given.
"""

import argparse
import hashlib
import json
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
GENERATOR = "tools/generate_ui_assets.py"
UI_ROOT = "assets/generated/ui"
ORIG_ROOT = "assets/originals"

DRIFT = "PIXELS"
SIZE = "SIZE"
MISSING = "MISSING"
NOT_PRODUCED = "NOT-PRODUCED"
OK = "OK"


# ── pixel identity ───────────────────────────────────────────────────────────


def _pil():
    """Pillow, or a loud EnvironmentError — pixels cannot be compared without it."""
    try:
        from PIL import Image
    except ImportError as exc:  # pragma: no cover - environment dependent
        raise EnvironmentError(
            f"Pillow is not importable ({exc}) — the UI generator needs it, and this check "
            "cannot compare pixels without it"
        ) from exc
    return Image


def pixel_identity(path):
    """(mode, size, sha256 of the raw RGBA pixel bytes) for a PNG."""
    from PIL import Image

    with Image.open(path) as im:
        im = im.convert("RGBA")
        return im.mode, im.size, hashlib.sha256(im.tobytes()).hexdigest()


def compare_pair(committed, produced):
    """Compare two PNGs by decoded pixels.

    Returns (verdict, detail). Byte identity is reported in `detail` when the
    pixels match, because "same pixels, different encoder" is the expected,
    documented state (#1328) and not a finding.
    """
    committed, produced = Path(committed), Path(produced)
    if not committed.exists():
        return MISSING, "committed file is absent"
    if not produced.exists():
        return NOT_PRODUCED, "the generator did not produce this path"
    try:
        c_mode, c_size, c_hash = pixel_identity(committed)
        p_mode, p_size, p_hash = pixel_identity(produced)
    except Exception as exc:  # a PNG that cannot be decoded must not look like a pass
        return DRIFT, f"cannot decode: {type(exc).__name__}: {exc}"
    if c_size != p_size:
        return SIZE, f"committed {c_size[0]}x{c_size[1]} ({c_mode}), regenerated {p_size[0]}x{p_size[1]} ({p_mode})"
    if c_hash != p_hash:
        return DRIFT, f"pixels differ at {c_size[0]}x{c_size[1]}"
    note = ""
    if committed.read_bytes() != produced.read_bytes():
        note = f" (byte-different, pixel-identical: {committed.stat().st_size}B vs {produced.stat().st_size}B — encoder, not art)"
    return OK, note


# ── the generator's view of the world ────────────────────────────────────────


def run_generator(outdir, orig_outdir):
    return subprocess.run(
        [sys.executable, GENERATOR, "--outdir", str(outdir), "--orig-outdir", str(orig_outdir)],
        cwd=ROOT, capture_output=True, text=True,
    )


def declared_outputs():
    out = subprocess.run(
        [sys.executable, GENERATOR, "--list-outputs"], cwd=ROOT, capture_output=True, text=True,
    )
    if out.returncode != 0:
        raise EnvironmentError(
            f"{GENERATOR} --list-outputs failed (rc={out.returncode}): {out.stderr.strip()[:300]}"
        )
    return [line.strip() for line in out.stdout.splitlines() if line.strip()]


def regenerate_into(tmpdir, outputs):
    """Regenerate every output into `tmpdir`, which mirrors the repo layout, so an
    output declared as `assets/generated/ui/<x>.png` lands at
    `<tmpdir>/assets/generated/ui/<x>.png` and nothing touches the working tree.

    The tree's directories have to exist first: not every generator calls
    ensure_dir(), they rely on the committed layout being there.
    """
    tmpdir = Path(tmpdir)
    for rel in outputs:
        (tmpdir / rel).parent.mkdir(parents=True, exist_ok=True)
    (tmpdir / UI_ROOT).mkdir(parents=True, exist_ok=True)
    (tmpdir / ORIG_ROOT).mkdir(parents=True, exist_ok=True)
    result = run_generator(tmpdir / UI_ROOT, tmpdir / ORIG_ROOT)
    if result.returncode != 0:
        raise EnvironmentError(
            f"{GENERATOR} failed (rc={result.returncode}) writing into a temp dir:\n"
            f"{(result.stderr or result.stdout).strip()[:600]}"
        )
    return tmpdir


# ── selfcheck ────────────────────────────────────────────────────────────────


def selfcheck():
    """Prove the comparator can report both verdicts the gate depends on."""
    Image = _pil()
    tmp = Path(tempfile.mkdtemp(prefix="ui-drift-selfcheck-"))
    try:
        base = Image.new("RGBA", (16, 16), (10, 20, 30, 255))
        for x in range(16):
            base.putpixel((x, x), (200, 100, 50, 255))
        # Same pixels, different encoder settings — the #1428 shape.
        a, b = tmp / "a.png", tmp / "b.png"
        base.save(a, format="PNG", compress_level=0)
        base.save(b, format="PNG", compress_level=9, optimize=True)
        if a.read_bytes() == b.read_bytes():
            return "fixture did not produce byte-different files — the selfcheck proves nothing"
        verdict, detail = compare_pair(a, b)
        if verdict != OK:
            return f"byte-different/pixel-identical pair reported {verdict} ({detail}) — the check is byte-based"
        if "byte-different" not in detail:
            return "the expected encoder note was not reported for the byte-different pair"

        # One pixel changed.
        edited = base.copy()
        edited.putpixel((3, 3), (255, 255, 255, 255))
        c = tmp / "c.png"
        edited.save(c, format="PNG", compress_level=0)
        verdict, _ = compare_pair(a, c)
        if verdict != DRIFT:
            return f"a one-pixel edit reported {verdict}, expected {DRIFT}"

        # Dimensions changed.
        resized = tmp / "d.png"
        base.resize((16, 32)).save(resized, format="PNG")
        verdict, _ = compare_pair(a, resized)
        if verdict != SIZE:
            return f"a 16x16 vs 16x32 pair reported {verdict}, expected {SIZE}"

        # Absent files.
        if compare_pair(tmp / "nope.png", a)[0] != MISSING:
            return f"an absent committed file did not report {MISSING}"
        if compare_pair(a, tmp / "nope2.png")[0] != NOT_PRODUCED:
            return f"an unproduced path did not report {NOT_PRODUCED}"
        return None
    finally:
        shutil.rmtree(tmp, ignore_errors=True)


# ── main ─────────────────────────────────────────────────────────────────────


def print_notes(notes):
    """One indented prose line per note (the human-facing form of `notes`)."""
    for note in notes:
        print(f"  · {note}")


def main():
    parser = argparse.ArgumentParser(
        description="Compare the committed UI PNGs against the generator's output (GH #1428)"
    )
    parser.add_argument("--json", action="store_true", help="emit one JSON result on stdout (prose moves into it)")
    parser.add_argument("--no-selfcheck", action="store_true", help="skip the comparator selfcheck (not recommended)")
    parser.add_argument("--selfcheck", action="store_true", help="run only the comparator selfcheck")
    args = parser.parse_args()

    if not (ROOT / "assets/manifest.json").exists():
        print(f"check_ui_asset_drift: {ROOT} does not look like the repo root", file=sys.stderr)
        return 2

    try:
        _pil()
    except EnvironmentError as exc:
        print(f"❌ FAIL: {exc}", file=sys.stderr)
        return 2

    selfcheck_note = None
    notes = []  # prose about clean outputs: stdout for a human, a JSON field for --json

    if not args.no_selfcheck or args.selfcheck:
        problem = selfcheck()
        if problem:
            print(f"❌ FAIL: comparator selfcheck — {problem}", file=sys.stderr)
            print("   No verdict about assets/generated/ui is given: the comparison itself is not trusted.", file=sys.stderr)
            return 3
        selfcheck_note = "comparator selfcheck: byte-different/pixel-identical → OK, one-pixel edit → PIXELS, resize → SIZE"

    if args.selfcheck:
        if args.json:
            print(json.dumps({"ok": True, "selfcheck": "passed", "note": selfcheck_note}, indent=2))
        else:
            print_notes([selfcheck_note])
            print("✅ Comparator selfcheck passed")
        return 0

    try:
        outputs = declared_outputs()
    except EnvironmentError as exc:
        print(f"❌ FAIL: {exc}", file=sys.stderr)
        return 2
    if not outputs:
        print(f"❌ FAIL: {GENERATOR} --list-outputs printed nothing — there is nothing to compare", file=sys.stderr)
        return 2

    tmp = Path(tempfile.mkdtemp(prefix="ui-drift-"))
    findings = []
    clean = 0
    try:
        try:
            regenerate_into(tmp, outputs)
        except EnvironmentError as exc:
            print(f"❌ FAIL: {exc}", file=sys.stderr)
            return 2
        for rel in outputs:
            verdict, detail = compare_pair(ROOT / rel, tmp / rel)
            if verdict == OK:
                clean += 1
                if detail:
                    notes.append(f"{rel}{detail}")
            else:
                findings.append((verdict, rel, detail))
    finally:
        shutil.rmtree(tmp, ignore_errors=True)

    # --json must be one machine-readable document on stdout and nothing else.
    # The prose a human wants (which files were byte-different, and why that is
    # fine) goes into a field instead of interleaving with the JSON.
    if args.json:
        print(json.dumps({
            "ok": not findings,
            "generator": GENERATOR,
            "compared": clean,
            "findings": [{"verdict": v, "path": p, "detail": d} for v, p, d in findings],
            "selfcheck": selfcheck_note,
            "encoder_only": notes,
        }, indent=2))
        return 1 if findings else 0

    print_notes([selfcheck_note] if selfcheck_note else [])
    print_notes(notes)

    if findings:
        print(f"\n❌ FAIL: {len(findings)} UI asset(s) differ from what {GENERATOR} produces")
        for verdict, rel, detail in findings:
            print(f"   [{verdict}] {rel} — {detail}")
        print("\n   The committed PNGs are build inputs (assets/manifest.json sources): fix the generator,")
        print("   or run `make regen-ui-assets` and commit the pixels that changed.")
        return 1

    print(f"\n✅ UI assets: all {clean} generated PNGs match {GENERATOR} (compared by pixel)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
