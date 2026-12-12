#!/usr/bin/env python3
"""check-asset-pipeline.py — assert the asset pipeline's claims about itself.

Written for GH #1328. The 2026-09-10 audit found three ways a texture reaches
the game and none of them wired to the others:

  * assets/generated/svg/*.svg  -> tools/svg2psp.sh -> assets/generated/svg-out/*.png
    (loaded by *filename* from the asset root at runtime)
  * tools/generate_ui_assets.py -> assets/generated/ui/**, assets/originals/*.png
    (baked into carrays through assets/manifest.json)
  * assets/manifest.json        -> tools/build_textures.py -> build/generated/tex_manifest.c

Nothing failed when a step was missing. The committed PNGs were the de-facto
source of truth, `make deploy-assets` copied with `cp ... || true`, and the
manifest rule only ever saw the PNGs that already existed, so a texture could
stop being produced and still deploy "successfully". This checker is the part
that says no. It enforces, in order:

  1. every SVG source has an output, or is a documented, reasoned exception
  2. the UI generator is in the build graph and every output it declares exists
  3. every manifest source file exists on disk — except the game-derived ones,
     whose absence is a state of the tree rather than a defect in it. A missing
     game-derived src is DEFERRED (#2606): this check cannot see the pixels the
     derivation would write, so it cannot judge the entry, and it says so with
     `make assets-from-game` named. It is not a skip (exit is non-zero) and not a
     finding (the tree is correct as published). A missing source that is NOT
     game-derived is still a finding.
  4. every texture the C code loads by name is in the set `make deploy-assets`
     ships (or is a documented test-only load). "Ships" is the set LIST's claim,
     not a directory listing: a literal entry whose file is game-derived is
     covered — `make assets-from-game` supplies the bytes (#2616) — while a
     literal entry absent and not derivable is its own finding, because nothing
     in this tree produces it. Resolving the set only against files on disk
     reported both derived textures as "shipped by no deploy set" on a clean
     public tree, which is false: the set names them, the derivation supplies
     them.
  5. the deploy path still fails loudly — no `cp ... || true` regression, and no
     second, silent copy list in the Makefile
  6. the UI generator's output is compared against the committed PNGs by pixel,
     that comparison is reachable from the gate and the deploy path, and no
     target on the build path rewrites those PNGs (#1428)

Each exception list is checked in both directions: an entry that no longer
corresponds to anything real is itself a failure, so the lists cannot rot.

Exit codes: 0 all clear, 1 findings, 2 usage/environment error, 3 nothing found
but at least one guarantee could not be judged here (the game-derived art is
absent). 3 is NOT a pass: #2606 has the reasoning, and
`scripts/check-verify-assets.sh` maps it to the target's could-not-audit.
"""

import argparse
import json
import os
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent

# ── documented exceptions ────────────────────────────────────────────────────
# SVG sources whose conversion output nothing consumes. They are still built
# (a fresh checkout has no committed PNG for them, so the SVG rules are what
# CI's PSP Build job exercises — see CHG-1374), but the runtime texture that
# carries the same name ships from the generator instead. Wiring the SVG in or
# deleting it is an open decision; until it is made, the exception is named
# here, named in the document of record (`DOC` below), and checked in both
# directions.
SUPERSEDED_SVGS = {
    "sidebar_bg": {
        "reason": "same name ships as a manifest carray from the generator; the committed svg-out collides on deploy name with the ui/sidebar carray source and loses on glob order — the runtime loads it as a carray (TEX_GEN_SIDEBAR), not from the deployed svg-out file",
        "ships_from": "assets/generated/ui/sidebar/sidebar_bg.png",
    },
}

# Textures the C code loads by name only in a CARD_VISUAL_TEST build. They are
# not part of the shipped set, so they are not expected in the deploy list.
TEST_ONLY_LOADS = {
    "8BitDeck.png": "loaded only under -DCARD_VISUAL_TEST (src/main.c)",
    "Enhancers.png": "loaded only under -DCARD_VISUAL_TEST (src/main.c)",
}

# The document of record is the live canonical pipeline page. It used to be
# docs/texture_pipeline.md, which is a *superseded* duplicate of
# docs/archive/texture_pipeline.md (both marked so, both pointing readers at
# docs/ASSETS.md) and was deleted as docs bloat by 2ee3f2ac; three other pages
# already name docs/ASSETS.md as canonical. Pointing this checker at the page
# that replaced it is what keeps the assertion true instead of resurrecting a
# retired path — the guarantee is "the doc of record states these", not "this
# particular filename exists" (#1723).
DOC = "docs/ASSETS.md"
DEPLOY_SCRIPT = "scripts/deploy-assets.sh"
GENERATOR = "tools/generate_ui_assets.py"

# What `make assets-from-game` produces, read from the pin that states it. A path
# prefix would be a second, weaker copy of that set: `assets/originals/` also
# holds art `make generate-assets` writes (editions.png, shop_bg_pattern.png,
# shop_inner_234x150.png) and is not the derivation's output. Kept in step by
# #2616: the pin is what `check-assets-reproducible` compares against.
DERIVED_PIN = "assets/originals/expected.sha256"

# The archive the derivation reads, when LOVE_ARCHIVE does not name one. This
# mirrors tools/derive_assets.py's DEFAULT_ARCHIVE and the Makefile's
# LOVE_ARCHIVE variable (both `Balatro V0.11/game.love`); the finding prints it
# so a reader can tell whether they already have one (#2635).
DEFAULT_ARCHIVE = "Balatro V0.11/game.love"

findings = []
deferred = []


def fail(check, msg):
    findings.append((check, msg))


def defer(check, msg):
    """A guarantee that cannot be judged on this tree — never a pass, never a finding.

    Printed where it is decided, not only in the summary: on a tree that also has
    a finding, the exit code carries the finding and the remedy for the absence
    would otherwise vanish (#2635's intent, kept under #2606's classification).
    """
    deferred.append((check, msg))
    print(f"  DEFERRED [{check}] {msg}")


def note(msg):
    print(f"  {msg}")


def check_svg_parity():
    src_dir = ROOT / "assets/generated/svg"
    out_dir = ROOT / "assets/generated/svg-out"
    sources = sorted(p.stem for p in src_dir.glob("*.svg"))
    if not sources:
        fail("svg", f"no SVG sources under {src_dir.relative_to(ROOT)}")
        return
    built = 0
    for stem in sources:
        output = out_dir / f"{stem}.png"
        if output.exists():
            built += 1
            continue
        exc = SUPERSEDED_SVGS.get(stem)
        if exc is None:
            fail("svg", f"{stem}.svg has no output and is not a documented exception")
        elif not (ROOT / exc["ships_from"]).exists():
            fail("svg", f"{stem}.svg's exception names {exc['ships_from']}, which does not exist")
    # ...and an exception for a source that no longer exists is stale.
    for stem in sorted(SUPERSEDED_SVGS):
        if not (src_dir / f"{stem}.svg").exists():
            fail("svg", f"exception for {stem} is stale — no such SVG source")
    note(f"SVG sources: {len(sources)} ({built} with a committed output, {len(SUPERSEDED_SVGS)} documented)")


def check_generator_outputs():
    import subprocess

    try:
        out = subprocess.run(
            [sys.executable, GENERATOR, "--list-outputs"],
            cwd=ROOT, capture_output=True, text=True, check=True,
        ).stdout
    except subprocess.CalledProcessError as exc:
        fail("generator", f"{GENERATOR} --list-outputs failed: {exc.stderr.strip()[:200]}")
        return
    outputs = [line.strip() for line in out.splitlines() if line.strip()]
    if not outputs:
        fail("generator", f"{GENERATOR} --list-outputs printed nothing — make would build nothing")
        return
    missing = [p for p in outputs if not (ROOT / p).exists()]
    for path in missing:
        fail("generator", f"declared output {path} does not exist (run `make generate-assets`)")
    makefile = (ROOT / "Makefile").read_text()
    if "$(UI_GEN_OUT):" not in makefile:
        fail("generator", "Makefile has no rule for $(UI_GEN_OUT) — the generator is not in the build graph")
    note(f"generator declares {len(outputs)} outputs, all present, wired in the Makefile")


def derived_sources():
    """The manifest sources `make assets-from-game` writes, from its pin file.

    Read rather than assumed from a path prefix, so the finding cannot name the
    derivation for art it does not produce (or stay silent about art it does).
    """
    try:
        text = (ROOT / DERIVED_PIN).read_text()
    except OSError:
        return set()
    return {
        line.split("  ", 1)[1]
        for line in text.splitlines()
        if line and not line.startswith("#") and "  " in line
    }


def archive_location():
    """(path to test, path to print) for the archive the derivation would read."""
    raw = os.environ.get("LOVE_ARCHIVE") or DEFAULT_ARCHIVE
    expanded = os.path.expanduser(raw)
    path = expanded if os.path.isabs(expanded) else str(ROOT / expanded)
    return path, expanded


def derivation_step():
    """The remedy `make assets-from-game` itself prints, in one line.

    Wording is taken from scripts/check-derived-assets.sh (what the Makefile's
    missing-file rules print) and tools/derive_assets.py: the step, plus the
    LOVE_ARCHIVE spelling when no archive is in place (#2635).
    """
    path, shown = archive_location()
    if os.path.isfile(path):
        return "run `make assets-from-game`"
    return (
        "run `make assets-from-game` "
        f"(no game copy at '{shown}'; if yours is elsewhere: "
        "`make assets-from-game LOVE_ARCHIVE=/path/to/game.love`)"
    )


def check_manifest_sources():
    manifest_path = ROOT / "assets/manifest.json"
    try:
        manifest = json.loads(manifest_path.read_text())
    except (OSError, json.JSONDecodeError) as exc:
        fail("manifest", f"cannot read {manifest_path.relative_to(ROOT)}: {exc}")
        return
    entries = manifest.get("textures", [])
    missing = [e["src"] for e in entries if not (ROOT / e["src"]).exists()]

    # The absence is reported either way; the CLASS depends on what it is. A
    # missing game-derived src is a missing game copy — #2616 made the derivation
    # the expected first move on a fresh tree, and #2606 settled that this check
    # then cannot judge the entry (it never sees the pixels), so it defers and
    # names the step. A missing src that is not game-derived is a finding: nothing
    # in this tree produces it.
    derived = derived_sources()
    game = [p for p in missing if p in derived]
    rest = [p for p in missing if p not in derived]

    if len(game) == 1:
        defer("manifest", f"manifest source {game[0]} does not exist — it is game-derived; "
                          f"{derivation_step()}")
    elif game:
        # An export has ~19 of these at once; 19 near-identical lines bury the
        # one actionable sentence, so state the count and the step once.
        scope = "all game-derived" if not rest else "game-derived"
        defer("manifest", f"manifest sources: {len(game)} of {len(entries)} entries are missing "
                          f"and are {scope}; {derivation_step()}")
    for path in rest:
        fail("manifest", f"manifest source {path} does not exist")
    note(f"manifest sources: {len(entries)} entries, {len(missing)} missing")


def ship_set():
    """The PNG names `make deploy-assets` ships, plus what its set list promises.

    Returns (names, derived_pending, unproduced):

      names           every PNG name the deploy set covers. Two halves, because the
                      set is a DECLARATION before it is a directory listing:
                        * a glob is resolved against this tree (what a deploy would
                          copy now);
                        * a literal path is taken from the list as written, whether
                          or not its file is here. That is the whole point: on a
                          clean public tree the derived textures are absent, and the
                          set list naming them is the claim that they ship — the
                          bytes arrive with `make assets-from-game` (#2616).
      derived_pending literals absent because the derivation has not run: game-derived
                      per the same pin #2635 reads. Not a defect.
      unproduced      literals absent and NOT game-derived. Nothing in this tree
                      produces them, so the deploy would fail on a required set —
                      a defect of the set list, reported rather than assumed away.

    The distinction between the last two is read from `assets/originals/expected.sha256`,
    not from an `assets/originals/` prefix (which also holds art the generator writes).
    """
    names = set()
    script = (ROOT / DEPLOY_SCRIPT).read_text()
    block = re.search(r"<<'SETS'\n(.*?)^SETS$", script, re.S | re.M)
    if not block:
        fail("deploy", f"cannot find the SETS block in {DEPLOY_SCRIPT}")
        return names, [], []
    patterns = [line.split("|")[0] for line in block.group(1).splitlines() if line.strip()]
    # Fonts ship through FONT_FILES (a $(wildcard) of .fnt + .png), not the deploy script.
    makefile = (ROOT / "Makefile").read_text()
    font_line = re.search(r"^FONT_FILES\s*=\s*(.*)$", makefile, re.M)
    if font_line:
        patterns += re.findall(r"assets/[\w./*-]+\.png", font_line.group(1))

    derived = derived_sources()
    derived_pending, unproduced = [], []
    for pattern in patterns:
        if set(pattern) & set("*?["):
            for path in sorted(ROOT.glob(pattern)):
                names.add(path.name)
            continue
        names.add(Path(pattern).name)
        if (ROOT / pattern).exists():
            continue
        (derived_pending if pattern in derived else unproduced).append(pattern)
    return names, derived_pending, unproduced


def check_runtime_loads():
    names, derived_pending, unproduced = ship_set()
    if not names:
        fail("loads", "the deploy set resolved to zero PNGs — nothing would ship")
        return
    try:
        referenced = _grep_src_png_names()
    except OSError as exc:
        fail("loads", f"cannot read src/: {exc}")
        return
    unknown = sorted(n for n in referenced if n not in names and n not in TEST_ONLY_LOADS)
    for name in unknown:
        fail("loads", f"src names {name} but no deploy set ships it")
    # The other direction: a set entry that no rule produces. Only its ABSENCE is a
    # finding — the derivation is the documented way for a derived entry to be absent.
    for path in unproduced:
        fail("deploy", f"the deploy set names {path}, which is not in this tree and is not "
                       "game-derived — nothing here produces it, so a deploy would refuse the set")
    for name in sorted(TEST_ONLY_LOADS):
        if name not in referenced:
            fail("loads", f"test-only exception {name} is stale — src no longer names it")
    note(f"PNG names referenced in src/: {len(referenced)} checked against {len(names)} shipped names")
    if derived_pending:
        named = ", ".join(Path(p).name for p in derived_pending)
        note(f"{len(derived_pending)} deploy-set name(s) are game-derived and absent here — "
             f"`make assets-from-game` supplies them ({named})")


def _grep_src_png_names():
    """Every "*.png" literal in src/, comments stripped.

    Deliberately not limited to loader call sites: the font files are named in a
    table (FONT_ROLES in src/graphics.c), and a name that no longer ships should
    fail wherever it is written down.
    """
    found = set()
    for path in sorted((ROOT / "src").rglob("*.[ch]")):
        text = re.sub(r"//[^\n]*", "", path.read_text(errors="ignore"))
        found.update(re.findall(r'"([A-Za-z0-9_]+\.png)"', text))
    return found


def check_deploy_loudness():
    script_path = ROOT / DEPLOY_SCRIPT
    if not script_path.exists():
        fail("deploy", f"{DEPLOY_SCRIPT} is missing")
        return
    script = script_path.read_text()
    for lineno, line in enumerate(script.splitlines(), 1):
        stripped = line.strip()
        if stripped.startswith("#"):
            continue
        if re.search(r"\bcp\b.*\|\|\s*true", stripped):
            fail("deploy", f"{DEPLOY_SCRIPT}:{lineno} copies with `|| true` — a missing asset deploys silently")
    if "required" not in script:
        fail("deploy", f"{DEPLOY_SCRIPT} has no required set — every set could match nothing")
    makefile = (ROOT / "Makefile").read_text()
    deploy_target = re.search(r"^deploy-assets:.*?(?=\n\S|\Z)", makefile, re.S | re.M)
    if not deploy_target or DEPLOY_SCRIPT not in deploy_target.group(0):
        fail("deploy", f"the deploy-assets target does not call {DEPLOY_SCRIPT}")
    for lineno, line in enumerate(makefile.splitlines(), 1):
        if re.match(r"\s*cp assets/", line):
            fail("deploy", f"Makefile:{lineno} copies assets/ directly again — the ship set must live in {DEPLOY_SCRIPT}")
    note("deploy path: no `|| true`, one copy list, reachable from the Makefile")


def check_docs():
    doc = ROOT / DOC
    if not doc.exists():
        fail("docs", f"{DOC} is missing — the pipeline has no document of record")
        return
    text = doc.read_text()
    undocumented = [stem for stem in SUPERSEDED_SVGS if stem not in text]
    for stem in undocumented:
        fail("docs", f"{DOC} does not mention the {stem} exception")
    note(f"{DOC}: {len(SUPERSEDED_SVGS) - len(undocumented)}/{len(SUPERSEDED_SVGS)} exceptions documented")


def check_drift_reporting():
    """#1428: the generator's output must be *reportable* against the committed
    tree, and getting it there must not rewrite that tree.

    Two independent failures made the drift invisible: the Makefile made a newer
    generator rewrite all 20 tracked PNGs as a side effect of every target that
    depended on them, and nothing compared the committed pixels against what the
    generator produces — check_generator_outputs above asks only that the paths
    exist, and check-textures compares carrays that were generated *from* those
    same PNGs, which is true by construction. Both halves are asserted here,
    plus the reachability of the check that now reports it (an unreachable
    checker is the same defect wearing a different hat).
    """
    makefile = (ROOT / "Makefile").read_text()
    rule = re.search(r"^\$\(UI_GEN_OUT\):[^\n]*", makefile, re.M)
    if not rule:
        fail("drift", "the Makefile has no $(UI_GEN_OUT) rule — see the generator check above")
    elif GENERATOR in rule.group(0):
        fail("drift", f"Makefile $(UI_GEN_OUT) lists {GENERATOR} as a prerequisite — a newer "
                      "generator then rewrites 20 tracked PNGs as a build side effect (#1428)")
    if not re.search(r"^regen-ui-assets:", makefile, re.M):
        fail("drift", "the Makefile has no regen-ui-assets target — the one deliberate path that "
                      "may rewrite the committed PNGs is gone")

    checker = "tools/check_ui_asset_drift.py"
    if not (ROOT / checker).exists():
        fail("drift", f"{checker} is missing — nothing compares the committed UI PNGs with what "
                      "the generator produces")
        return
    textures = re.search(r"^check-textures:.*?(?=\n\S|\Z)", makefile, re.S | re.M)
    body = textures.group(0) if textures else ""
    # #2606: the recipe may delegate to a script (`bash scripts/check-textures.sh`),
    # because the two halves of this check have different preconditions and the
    # split needs an exit code to carry it. Follow one level: a check that is one
    # edge further away is still reachable, but it must actually be there.
    for script in re.findall(r"bash (scripts/[\w.-]+\.sh)", body):
        path = ROOT / script
        if path.exists():
            body += "\n" + path.read_text()
    if checker not in body:
        fail("drift", f"check-textures does not run {checker} — scripts/pre-merge-check.sh step 0d "
                      "gates check-textures, so pixel drift would merge unreported")
    deploy = re.search(r"^deploy-assets:.*", makefile, re.M)
    if not deploy or "check-ui-asset-drift" not in deploy.group(0):
        fail("drift", "deploy-assets does not depend on check-ui-asset-drift — placeholder art the "
                      "generator can no longer produce could still be shipped")
    if "check_ui_asset_drift" not in (ROOT / DOC).read_text():
        fail("drift", f"{DOC} does not mention {checker}")
    note("drift: no generator prerequisite on the build path, pixels compared, check gated and deployed")


CHECKS = (
    ("svg", check_svg_parity),
    ("generator", check_generator_outputs),
    ("manifest", check_manifest_sources),
    ("loads", check_runtime_loads),
    ("deploy", check_deploy_loudness),
    ("drift", check_drift_reporting),
    ("docs", check_docs),
)


def main():
    parser = argparse.ArgumentParser(description="Assert the asset pipeline's guarantees (GH #1328)")
    parser.add_argument("--json", action="store_true", help="emit findings as JSON")
    args = parser.parse_args()

    if not (ROOT / "assets/manifest.json").exists():
        print(f"check-asset-pipeline: {ROOT} does not look like the repo root", file=sys.stderr)
        return 2

    for name, fn in CHECKS:
        print(f"[{name}]")
        try:
            fn()
        except Exception as exc:  # a checker that crashes must not look like a pass
            fail(name, f"check raised {type(exc).__name__}: {exc}")

    if args.json:
        print(json.dumps({
            "findings": [{"check": c, "message": m} for c, m in findings],
            "deferred": [{"check": c, "message": m} for c, m in deferred],
        }, indent=2))

    if findings:
        print(f"\n❌ FAIL: {len(findings)} asset-pipeline finding(s)")
        for check, msg in findings:
            print(f"   [{check}] {msg}")
        print(f"\n   The pipeline's guarantees are in {DOC}; make them true or fix the doc.")
        return 1
    if deferred:
        # #2606. The tree is correct as published; this check simply cannot see
        # the pixels the derivation would write. (Each line was printed when it
        # was decided, so it survives a run that also has a finding.) Exit 3 is
        # could-not-audit: the caller must not read it as clearance, and must not
        # read it as a defect.
        print(f"\n⚠️  DEFERRED: {len(deferred)} guarantee(s) could not be judged on this tree")
        print("   Nothing was found, and nothing is claimed about the DEFERRED lines above:")
        print("   the game-derived art is absent, and this check reads what the derivation")
        print("   writes. That is a state of the tree, not a defect in it.")
        print("   Exit 3 = could-not-audit. Run `make assets-from-game`, then re-run.")
        return 3
    print("\n✅ Asset pipeline: SVG sources, generator, manifest, deploy set and generator output agree")
    return 0


if __name__ == "__main__":
    sys.exit(main())
