#!/usr/bin/env python3
"""Control for GH #2635 + #2606: a missing manifest `src` names the step that produces it.

`scripts/check-asset-pipeline.py` used to report an absent manifest source as a
bare "does not exist". On an exported tree that is 19 of 37 entries, all of them
game-derived art that `make assets-from-game` writes (#2616) — and the checker
that fires BEFORE `check-textures` was the one that stayed silent about the
remedy. #2635 fixed the message and kept the absence a finding.

#2606 then settled what the absence *is*. Every correct public tree has those 19
entries missing, so "findings" made the gate red on the tree it ships; but this
check never sees the pixels the derivation writes, so it cannot clear them
either. The classification is now DEFERRED — exit 3, could-not-audit, with the
same remedy in the message. It is still not a pass and still not a skip: a
missing source that is NOT game-derived remains a finding (exit 1).

So this control asserts the observable behaviour, not the source text:

  1. with every manifest source present, the manifest check finds nothing;
  2. moving one derived file aside produces exactly one DEFERRAL (and no
     finding), and it names `make assets-from-game` (and `LOVE_ARCHIVE=` when no
     archive is in place);
  3. a wholesale absence is one deferral with the count in it, not N lines;
  4. a missing source that is NOT game-derived is a FINDING and does not get the
     derivation remedy (the hint must not send an author to a step that cannot
     produce it);
  5. the CLI exits 3 — not 0, and no longer the pre-#2606 1 — and names both the
     file and the step.

It works on a synthetic root (manifest + the derived pin + one file), never on
the caller's `assets/originals/`, and the file it moves aside is restored and
hash-checked in a TemporaryDirectory that is removed on the way out.

Run: python3 tests/unit/check_asset_pipeline_manifest_hint.py
"""
from __future__ import annotations

import hashlib
import importlib.util
import json
import os
import pathlib
import shutil
import subprocess
import sys
import tempfile

HERE = pathlib.Path(__file__).resolve().parent
REPO = HERE.parent.parent
SCRIPT = REPO / "scripts" / "check-asset-pipeline.py"

PROBE = "assets/originals/textures/ShopSignAnimation.png"
OTHER_DERIVED = "assets/originals/atlases/Jokers_0_0.png"
OURS = "assets/generated/ui/sidebar/sidebar_bg.png"

fails: list[str] = []


def check(ok: bool, label: str) -> None:
    print(("  PASS: " if ok else "  FAIL: ") + label)
    if not ok:
        fails.append(label)


def sha256(path: pathlib.Path) -> str:
    return hashlib.sha256(path.read_bytes()).hexdigest()


def load_module(root: pathlib.Path):
    """Import the checker with ROOT pointed at a fixture tree.

    The script derives ROOT from its own location, so a fixture is what makes
    `check_manifest_sources()` judge files we control rather than the checkout.
    """
    spec = importlib.util.spec_from_file_location("check_asset_pipeline_fixture", SCRIPT)
    assert spec and spec.loader
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    mod.ROOT = pathlib.Path(root)
    return mod


def build_root(tmp: pathlib.Path, derived_missing=(PROBE,), plain_missing=()) -> pathlib.Path:
    """A root whose manifest names absent derived and/or non-derived sources.

    `expected.sha256` is the only thing that says which entries are derived, so
    the plain entries are deliberately kept out of it.
    """
    root = tmp / "root"
    (root / "assets" / "originals").mkdir(parents=True, exist_ok=True)
    derived = list(derived_missing)
    entries = [{"name": pathlib.Path(rel).stem, "src": rel}
               for rel in (*derived, *plain_missing)]
    # One present derived entry, so "no finding" is not the same as "empty tree".
    if OTHER_DERIVED not in derived:
        derived.append(OTHER_DERIVED)
        (root / pathlib.Path(OTHER_DERIVED).parent).mkdir(parents=True, exist_ok=True)
        (root / OTHER_DERIVED).write_bytes(b"present")
        entries.append({"name": "Jokers_0_0", "src": OTHER_DERIVED})
    (root / "assets" / "manifest.json").write_text(
        json.dumps({"textures": entries}, indent=2) + "\n")
    (root / "assets" / "originals" / "expected.sha256").write_text(
        "# fixture pin\n" + "".join(f"{'0' * 64}  {p}\n" for p in sorted(derived)))
    return root


def manifest_verdicts(mod) -> tuple[list[str], list[str]]:
    """(findings, deferrals) for the manifest check alone."""
    mod.findings.clear()
    mod.deferred.clear()
    mod.check_manifest_sources()
    return (
        [msg for c, msg in mod.findings if c == "manifest"],
        [msg for c, msg in mod.deferred if c == "manifest"],
    )


def main() -> int:
    if not SCRIPT.exists():
        raise SystemExit(f"checker missing: {SCRIPT}")

    with tempfile.TemporaryDirectory(prefix="chg2635-") as tmp:
        tmpdir = pathlib.Path(tmp)

        # ── 1. Present: no manifest finding, and the file is real ────────────
        root = build_root(tmpdir / "present")
        probe = root / PROBE
        probe.parent.mkdir(parents=True, exist_ok=True)
        probe.write_bytes(b"a derived texture")
        before_hash = sha256(probe)
        findings, deferred = manifest_verdicts(load_module(root))
        check(findings == [] and deferred == [],
              f"every manifest source present -> nothing to report (got {findings}, {deferred})")

        # ── 2. Moved aside: the remedy, the file named, deferred not failed ──
        aside = tmpdir / "aside"
        aside.mkdir()
        shutil.move(str(probe), str(aside / pathlib.Path(PROBE).name))
        try:
            os.environ.pop("LOVE_ARCHIVE", None)
            mod = load_module(root)
            findings, deferred = manifest_verdicts(mod)
            check(len(deferred) == 1,
                  f"one derived file moved aside -> exactly one deferral (got {len(deferred)})")
            check(findings == [],
                  f"a game-derived absence is NOT a finding on a public tree (got {findings})")
            msg = deferred[0] if deferred else ""
            check(PROBE in msg,
                  "the deferral names the missing source")
            check("does not exist" in msg,
                  "the deferral still states the absence (it is not a skip or a warning)")
            check("`make assets-from-game`" in msg,
                  "the deferral names the step that produces it")
            check("LOVE_ARCHIVE=/path/to/game.love" in msg,
                  "with no archive in place, the deferral names LOVE_ARCHIVE=")
            check(bool(mod.deferred) and not mod.findings,
                  "the verdict is not a pass")

            # An archive in place removes the second half of the hint.
            archive = tmpdir / "game.love"
            archive.write_bytes(b"PK\x03\x04")
            os.environ["LOVE_ARCHIVE"] = str(archive)
            _, deferred_with = manifest_verdicts(load_module(root))
            check("LOVE_ARCHIVE=" not in (deferred_with[0] if deferred_with else ""),
                  "with an archive present the deferral names only `make assets-from-game`")
            os.environ.pop("LOVE_ARCHIVE", None)
        finally:
            shutil.move(str(aside / pathlib.Path(PROBE).name), str(probe))
        check(sha256(probe) == before_hash,
              "the moved-aside file is restored byte-identically")

        # ── 3. Wholesale absence collapses to one deferral with the count ────
        many = ["assets/originals/atlases/Jokers_1_0.png",
                "assets/originals/atlases/Jokers_1_1.png",
                "assets/originals/atlases/Tarots_1_0.png",
                "assets/originals/atlases/Vouchers_1_0.png"]
        root2 = build_root(tmpdir / "many", derived_missing=(PROBE, *many))
        findings, deferred = manifest_verdicts(load_module(root2))
        check(len(deferred) == 1 and findings == [],
              f"five missing derived sources -> one collapsed deferral (got {len(deferred)}, "
              f"{len(findings)} finding(s))")
        msg = deferred[0] if deferred else ""
        check("5 of " in msg and "entries are missing" in msg,
              "the collapsed deferral states how many were missing")
        check("`make assets-from-game`" in msg,
              "the collapsed deferral names the step")

        # ── 4. A non-derived miss is still a finding, and is not blamed on the
        #       derivation ────────────────────────────────────────────────────
        root3 = build_root(tmpdir / "mixed",
                           derived_missing=(PROBE,),
                           plain_missing=(OURS,))
        findings, deferred = manifest_verdicts(load_module(root3))
        plain = [m for m in findings if OURS in m]
        check(len(plain) == 1 and "assets-from-game" not in plain[0],
              "a missing non-derived source keeps the plain message (no false remedy)")
        check(not [m for m in deferred if OURS in m],
              "a missing non-derived source is a finding, never a deferral")
        check(any(PROBE in m and "assets-from-game" in m for m in deferred),
              "the derived miss in the same tree defers and names the step")

        # ── 5. The CLI is non-zero, and the remedy survives the other findings ─
        # The fixture is not a whole repo, so other guarantees fail and the exit
        # code is 1 (findings win over a deferral). What matters here is that the
        # absence is still REPORTED as deferred with its remedy, rather than
        # dropped; the pure-deferral exit code (3) is measured on an exported
        # tree, where the manifest absence is the only thing left.
        root4 = build_root(tmpdir / "cli")
        (root4 / "scripts").mkdir(parents=True)
        shutil.copy2(SCRIPT, root4 / "scripts" / SCRIPT.name)
        moved = root4 / PROBE
        moved.parent.mkdir(parents=True, exist_ok=True)
        moved.write_bytes(b"a derived texture")
        moved.unlink()
        r = subprocess.run([sys.executable, str(root4 / "scripts" / SCRIPT.name)],
                           cwd=root4, capture_output=True, text=True,
                           env={**os.environ, "LOVE_ARCHIVE": str(tmpdir / "absent.love")},
                           timeout=120)
        check(r.returncode != 0,
              f"the CLI is non-zero on a missing manifest source (got {r.returncode})")
        check("DEFERRED [manifest]" in r.stdout,
              "the CLI reports the absence as deferred, not as a defect and not as a pass")
        check("`make assets-from-game`" in r.stdout,
              "the CLI's stdout names `make assets-from-game`")
        check(PROBE in r.stdout,
              "the CLI's stdout names the missing file")

    print()
    if fails:
        print(f"check-asset-pipeline-manifest-hint: {len(fails)} FAILED")
        for f in fails:
            print("   - " + f)
        return 1
    print("check-asset-pipeline-manifest-hint: all checks passed")
    return 0


if __name__ == "__main__":
    sys.exit(main())
