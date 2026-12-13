#!/usr/bin/env python3
"""export_public_tree_selftest.py — can the export tool still refuse anything? (GH #2613)

WHY THIS EXISTS
`tools/export_public_tree.py` reads #2609's rule table out of the guard's own source and
decides what leaves the tree. Every failure mode it has is silent and in the dangerous
direction:

  * the `classify()` parse stops matching, so nothing is refused and the export reports a
    clean tree carrying the whole art set;
  * the parse widens, so `assets/originals/editions.png` — ours, drift-pinned — is removed
    and the export looks stricter than it is;
  * a path under `assets/` that no rule names passes as if it had been classified;
  * `git archive` gives back a tree with a `.git` in it, or the tool writes into the repo
    instead of its output directory.

A tool that reports comfort is worse than no tool, so each arm below is a *negative*: it
builds a tree where one thing is wrong and asserts the run says so. The fixture guard is a
two-rule stand-in, not a copy of the real table — the real table is read from the guard at
the requested ref, and this test asserts the parser against whatever table it is handed.

USAGE
    python3 tests/unit/export_public_tree_selftest.py      # exit 0 all arms pass

Exit codes: 0 every arm passed, 1 at least one arm failed, 2 the fixture could not be built.
"""

from __future__ import annotations

import os
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

REPO = Path(__file__).resolve().parents[2]
TOOL = REPO / "tools/export_public_tree.py"
GUARD = "scripts/check-no-game-assets.sh"

# A guard shaped exactly like the real one: a classify() with a comment, two arms, one
# commented-out arm, and the two canaries #2609 pins. If the real guard's shape changes,
# this fixture will drift — which is why one arm below also runs the tool against the real
# guard when the repo has it.
FIXTURE_GUARD = """#!/usr/bin/env bash
# fixture guard for the export tool's control
classify() {
  local p
  p="$(printf '%s' "${1:-}" | tr '[:upper:]' '[:lower:]')"
  case "$p" in
    assets/originals/atlases/*)
      printf 'DERIVED|/assets/originals/atlases/\\n' ;;
    assets/pic1.png|assets/icon0.png)
      printf 'DERIVED|/assets/{PIC1,ICON0}.png\\n' ;;
    docs/images/*.png)
      printf 'DERIVED|/docs/images/*.png\\n' ;;
    # DEFERRED to #2617 — do not uncomment without that decision.
    #
    # tests/integration/golden/*.png)
    #   printf 'GENERATED|/tests/integration/golden/*.png\\n' ;;
  esac
}
CANARY_DERIVED="$(classify 'assets/originals/atlases/Jokers_0_0.png')"
CANARY_OURS="$(classify 'assets/originals/editions.png')"
"""

FILES = {
    "scripts/check-no-game-assets.sh": FIXTURE_GUARD,
    "assets/originals/atlases/Jokers_0_0.png": "art",
    "assets/originals/editions.png": "ours",
    "assets/originals/expected.sha256":
        "# names the derived set on purpose\n"
        "0000  assets/originals/atlases/Jokers_0_0.png\n",
    "assets/PIC1.PNG": "press kit",
    "assets/manifest.json": '{"textures": [{"name": "a", "src": "assets/originals/atlases/Jokers_0_0.png"}]}',
    "assets/mystery.png": "nobody classified this",
    "docs/images/ingame.png": "screenshot",
    "docs/intro.md": "![shot](../docs/images/ingame.png)\n",
    "docs/mentions.md": "the tile is assets/originals/atlases/Jokers_0_0.png\n",
    "docs/changes/CHG-1-old.md": "moved assets/PIC1.PNG here\n",
    "tests/integration/golden/menu_frame_120.png": "frame",
    "tests/integration/golden/README.md": "harness notes\n",
    "README.md": "# demo\n\n![shot](docs/images/ingame.png)\n",
}

passed = 0
failed = 0


def ok(msg: str) -> None:
    global passed
    passed += 1
    print(f"  ok   {msg}")


def bad(msg: str) -> None:
    global failed
    failed += 1
    print(f"  FAIL {msg}")


def check(cond: bool, msg: str) -> None:
    ok(msg) if cond else bad(msg)


def build_fixture(root: Path) -> None:
    for rel, body in FILES.items():
        path = root / rel
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(body, encoding="utf-8")
    subprocess.run(["git", "-C", str(root), "init", "-q"], check=True, capture_output=True)
    commit(root, "fixture")


def commit(root: Path, message: str) -> None:
    env = {**os.environ, "GIT_AUTHOR_NAME": "t", "GIT_AUTHOR_EMAIL": "t@t",
           "GIT_COMMITTER_NAME": "t", "GIT_COMMITTER_EMAIL": "t@t"}
    for args in (["add", "-A"], ["commit", "-qm", message, "--allow-empty"]):
        subprocess.run(["git", "-C", str(root), *args], check=True, env=env,
                       capture_output=True)


def run(root: Path, *args: str) -> tuple[int, str]:
    cp = subprocess.run([sys.executable, str(TOOL), *args], cwd=root,
                        capture_output=True, text=True)
    return cp.returncode, cp.stdout + cp.stderr


def main() -> int:
    tmp = Path(tempfile.mkdtemp(prefix="export-selftest-"))
    root = tmp / "repo"
    root.mkdir()
    try:
        build_fixture(root)
        out = tmp / "out"

        print("arm 1 — the refusals, the keepers, and the path nobody classified")
        code, text = run(root, "HEAD", str(out))
        check(code == 1, "exit 1 when a guarded path is unclassified")
        check(not (out / "assets/originals/atlases/Jokers_0_0.png").exists(),
              "the atlas tile is refused by the sourced rule")
        check(not (out / "assets/PIC1.PNG").exists(),
              "the press-kit image is refused (case-insensitive, as the guard matches)")
        check(not (out / "docs/images/ingame.png").exists(),
              "the screenshot is refused")
        check((out / "assets/originals/editions.png").is_file(),
              "ours survives — the false-positive direction")
        check((out / "assets/originals/expected.sha256").is_file(),
              "#2616's derivation proof survives")
        check("assets/mystery.png" in text and "FINDINGS" in text,
              "an unknown path under assets/ is reported as a finding")
        check(not (out / "docs/images").exists(),
              "the emptied docs/images/ is pruned rather than shipped empty")

        print("arm 2 — the history, and the embeds that now point at nothing")
        check(not (out / ".git").exists(), "no .git in the export")
        check("README.md:3: docs/images/ingame.png" in text,
              "a live markdown embed of a removed file is a BROKEN LINK")
        check("docs/mentions.md" in text, "a live page naming a removed path is reported")
        check("docs/changes/CHG-1-old.md" in text,
              "a change record naming a removed path is reported as historical, not broken")

        print("arm 3 — #2617: the frames are dropped by default; --keep-goldens is the opt-in")
        check(not (out / "tests/integration/golden/menu_frame_120.png").exists(),
              "the frame is dropped with no flag — the public shape is the default")
        check("menu_frame_120.png" in text and "DROPPED" in text,
              "the summary says the frames were dropped, and names the decision")
        check((out / "tests/integration/golden/README.md").is_file(),
              "the harness notes survive the default drop (the record leaves, the harness does not)")
        code2, text2 = run(root, "HEAD", str(out), "--keep-goldens", "--force")
        check((out / "tests/integration/golden/menu_frame_120.png").is_file(),
              "--keep-goldens keeps the frame for a private tree")
        check("menu_frame_120.png" in text2 and "kept by --keep-goldens" in text2,
              "a kept frame is counted in the summary, not silently passed")
        check("GENERATED" in text2 or "rule=" in text2,
              "the kept frame still carries the rule it was judged by")
        code2b, text2b = run(root, "HEAD", str(out), "--drop-goldens", "--force")
        check(not (out / "tests/integration/golden/menu_frame_120.png").exists()
              and "--drop-goldens is kept as a no-op" in text2b,
              "--drop-goldens still runs, as a no-op that says so (older scripts keep working)")

        print("arm 4 — a rule table it cannot source is could-not-audit, and writes nothing")
        fresh = tmp / "out-nothing"
        code3, text3 = run(root, "HEAD", str(fresh), "--rules-path", "scripts/nope.sh")
        check(code3 == 2, "exit 2 when the guard is not at the ref")
        check(not fresh.exists() or not any(fresh.iterdir()),
              "nothing was written — the tool failed before it extracted")

        print("arm 5 — a table that matches nothing is caught by the canary")
        guard = root / GUARD
        lines = guard.read_text(encoding="utf-8").splitlines()
        kept = [ln for ln in lines
                if "atlases/*)" not in ln and "DERIVED|/assets/originals/atlases/" not in ln]
        guard.write_text("\n".join(kept) + "\n", encoding="utf-8")
        commit(root, "broken table")
        code4, text4 = run(root, "HEAD", str(tmp / "out-broken"), "--force")
        check(code4 == 2, "exit 2 when the canary path stops being refused")
        check("canary" in text4, "the reason names the canary, not a generic failure")
        guard.write_text(FIXTURE_GUARD, encoding="utf-8")
        commit(root, "restore the table")

        print("arm 6 — it refuses to write over a checkout")
        code5, _ = run(root, "HEAD", str(root), "--force")
        check(code5 == 2, "exit 2 when the output directory is the repo itself")

        print("arm 7 — the default drop refuses to invent an arm")
        lines = guard.read_text(encoding="utf-8").splitlines()
        stripped = [ln for ln in lines if "tests/integration/golden" not in ln]
        guard.write_text("\n".join(stripped) + "\n", encoding="utf-8")
        commit(root, "no deferred arm")
        code6, text6 = run(root, "HEAD", str(tmp / "out-noarm"))
        check(code6 == 2, "exit 2 rather than guessing a glob for #2617's group")
        check("goldens arm" in text6, "the reason names the missing arm and the ticket")
        code6b, text6b = run(root, "HEAD", str(tmp / "out-noarm-kept"), "--keep-goldens")
        check(code6b == 1 and "menu_frame_120.png" in text6b,
              "--keep-goldens without an arm leaves the frame, and it is a finding (exit 1)")
        guard.write_text(FIXTURE_GUARD, encoding="utf-8")
        commit(root, "restore the fixture guard")

        print("arm 8 — the real guard parses, when this checkout has one")
        real = REPO / GUARD
        if real.is_file():
            code7, text7 = run(REPO, "--list-rules", "--rules-ref", "HEAD")
            check(code7 == 0 and "DERIVED" in text7,
                  "the shipped guard's table parses and carries a DERIVED rule")
            check("editions.png -> left alone" in text7,
                  "the shipped guard's canary still leaves ours alone")
        else:
            print("  skip the guard is not on this ref (pre-#2609 tree)")

        return 1 if failed else 0
    finally:
        if os.environ.get("KEEP_SELFTEST"):
            print(f"fixture kept at {tmp}")
        else:
            shutil.rmtree(tmp, ignore_errors=True)


if __name__ == "__main__":
    print("control: export_public_tree refuses what it should (#2613)")
    rc = main()
    print(f"\n{passed} passed, {failed} failed")
    sys.exit(rc)
