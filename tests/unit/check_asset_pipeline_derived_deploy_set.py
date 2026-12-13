#!/usr/bin/env python3
"""Control for #2606: a derived texture is in the deploy set the list DECLARES.

`scripts/check-asset-pipeline.py` resolved every deploy-set pattern against the files
on disk, so on a clean public tree — where #2609's exclusion means the game-derived
PNGs are not there yet — `BlindChips.png` and `chips.png` came back as
"src names X but no deploy set ships it". That finding was false: `deploy-assets.sh`
names both, and `make assets-from-game` supplies the bytes (#2616). A gate that fails
on the tree it ships, for the one step a clean clone is *supposed* to run, is the
defect.

The distinction is the deploy set's own: a LITERAL entry is a claim about what ships,
so it is covered whether or not the bytes are here yet, and its absence is either the
derivation (#2616 — expected, and named in a note) or nothing at all (a real defect,
because no rule in this tree produces it). A glob still resolves against disk: nothing
can promise a name a glob was meant to cover without listing it.

What this asserts, against fixture trees that are never the checkout:
  1. every literal present -> no finding;
  2. a derived literal absent (the clean-clone shape) -> no `loads` finding, and the
     note names `make assets-from-game` and the file, so the absence is visible;
  3. a literal absent and NOT in the derivation pin -> a `deploy` finding naming it;
  4. a name `src/` loads that no set names at all -> the original `loads` finding,
     which must still fire or the check has been silenced rather than taught;
  5. a name covered only by a glob resolves from disk, as before.

Run: python3 tests/unit/check_asset_pipeline_derived_deploy_set.py
"""
from __future__ import annotations

import contextlib
import importlib.util
import io
import json
import pathlib
import tempfile

HERE = pathlib.Path(__file__).resolve().parent
REPO = HERE.parent.parent
SCRIPT = REPO / "scripts" / "check-asset-pipeline.py"

DERIVED = "assets/originals/textures/BlindChips.png"
OURS = "assets/originals/editions.png"
GLOBBED = "assets/originals/atlases/Jokers_0_0.png"
UNSHIPPED = "mystery.png"
# The checker's documented test-only loads: a fixture src/ that does not name them
# trips their own staleness rule, which is a different assertion than this control's.
TEST_ONLY = ("8BitDeck.png", "Enhancers.png")

DEPLOY_SCRIPT = """#!/usr/bin/env bash
# fixture deploy script: the SETS block is the whole shipped set
while IFS='|' read -r glob label need; do
    :
done <<'SETS'
assets/originals/atlases/*.png|atlases|required
%s|blind chips (filename load)|required
%s|edition icons (filename load)|required
SETS
""" % (DERIVED, OURS)

fails: list[str] = []


def check(ok: bool, label: str) -> None:
    print(("  PASS: " if ok else "  FAIL: ") + label)
    if not ok:
        fails.append(label)


def build_root(tmp: pathlib.Path, present=(), derived=(DERIVED,), src_names=()) -> pathlib.Path:
    """A fixture tree: the deploy list, the derivation pin, and a src/ that loads names.

    `present` is what is on disk; `derived` is what the pin says the derivation
    writes. A path in `derived` but not `present` is the clean-clone state.
    """
    root = tmp / "root"
    (root / "scripts").mkdir(parents=True)
    (root / "scripts" / "deploy-assets.sh").write_text(DEPLOY_SCRIPT)
    (root / "assets" / "originals").mkdir(parents=True)
    (root / "assets" / "manifest.json").write_text(json.dumps({"textures": []}))
    (root / "Makefile").write_text("FONT_FILES =\n")
    (root / "assets" / "originals" / "expected.sha256").write_text(
        "# fixture pin\n" + "".join(f"{'0' * 64}  {p}\n" for p in derived))
    for rel in present:
        path = root / rel
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(b"png")
    if src_names:
        (root / "src").mkdir()
        body = "".join(f'    graphics_load_image("{name}");\n'
                       for name in (*TEST_ONLY, *src_names))
        (root / "src" / "loads.c").write_text("void f(void) {\n" + body + "}\n")
    return root


def load_module(root: pathlib.Path):
    """Import the checker with ROOT pointed at a fixture tree."""
    spec = importlib.util.spec_from_file_location("check_asset_pipeline_fixture", SCRIPT)
    assert spec and spec.loader
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    mod.ROOT = pathlib.Path(root)
    return mod


def run_loads(root: pathlib.Path) -> tuple[list[tuple[str, str]], str]:
    mod = load_module(root)
    mod.findings.clear()
    out = io.StringIO()
    with contextlib.redirect_stdout(out):
        mod.check_runtime_loads()
    return list(mod.findings), out.getvalue()


def main() -> int:
    if not SCRIPT.exists():
        raise SystemExit(f"checker missing: {SCRIPT}")

    with tempfile.TemporaryDirectory(prefix="chg2606-loads-") as tmp:
        tmpdir = pathlib.Path(tmp)

        # ── 1. the warm tree: every literal is here, nothing to report ────────
        root = build_root(tmpdir / "warm", present=(DERIVED, OURS, GLOBBED),
                          src_names=("BlindChips.png", "editions.png", "Jokers_0_0.png"))
        findings, note = run_loads(root)
        check(findings == [], f"every deploy-set literal present -> no finding (got {findings})")
        check("game-derived" not in note,
              "nothing is reported as awaiting the derivation when every file is here")

        # ── 2. the clean-clone shape: the derived literal is absent, src loads it ──
        root = build_root(tmpdir / "clean", present=(OURS, GLOBBED),
                          src_names=("BlindChips.png", "editions.png", "Jokers_0_0.png"))
        findings, note = run_loads(root)
        check(findings == [],
              "a derived literal the set declares is NOT 'shipped by no deploy set' "
              f"(got {findings})")
        check("`make assets-from-game`" in note,
              "the note names the step that supplies the bytes")
        check("BlindChips.png" in note,
              "the note names the file that is waiting on the derivation")

        # ── 3. a literal absent and not derivable: the set names what nothing makes ──
        root = build_root(tmpdir / "unproduced", present=(GLOBBED,),
                          derived=(DERIVED,),
                          src_names=("BlindChips.png",))
        findings, _ = run_loads(root)
        deploy = [(c, m) for c, m in findings if c == "deploy"]
        check(len(deploy) == 1 and OURS in deploy[0][1],
              f"a set literal no rule produces is a deploy finding (got {findings})")
        check(not [c for c, _ in findings if c == "loads"],
              "the derived literal beside it is still not a `loads` finding")

        # ── 4. the original claim still bites: src loads a name no set names ──
        root = build_root(tmpdir / "unsent", present=(DERIVED, OURS, GLOBBED),
                          src_names=("BlindChips.png", UNSHIPPED))
        findings, _ = run_loads(root)
        loads = [m for c, m in findings if c == "loads"]
        check(len(loads) == 1 and UNSHIPPED in loads[0],
              f"a name no set ships is still a finding (got {findings})")

        # ── 5. a glob still resolves from disk ────────────────────────────────
        root = build_root(tmpdir / "glob", present=(DERIVED, OURS, GLOBBED),
                          src_names=("Jokers_0_0.png",))
        findings, _ = run_loads(root)
        check(findings == [],
              f"a name a glob matches on disk is covered (got {findings})")

    print()
    if fails:
        print(f"check-asset-pipeline-derived-deploy-set: {len(fails)} FAILED")
        for f in fails:
            print("   - " + f)
        return 1
    print("check-asset-pipeline-derived-deploy-set: all checks passed")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
