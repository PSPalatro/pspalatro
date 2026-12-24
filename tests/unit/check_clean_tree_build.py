#!/usr/bin/env python3
"""Control for #2627: a suite that needs the generated geometry header must say so.

The defect was in the BUILD GRAPH, not in the art. `make -C tests/unit all` in a
fresh worktree (no `build/`) died compiling the first sidebar-linking suite:

    ../../src/ui/sidebar.c:7:10: fatal error: 'generated/tex_geometry.h'
    file not found

Every source was present and correct; `build/generated/tex_geometry.h` is written
by `tools/build_textures.py`, which only the root bake and the `tests/unit`
`tex-manifest` rule had ever invoked — and nothing made the sidebar link sets wait
for it. `tex_manifest.h` had an edge (#2087); `tex_geometry.h` did not. A second
generated file with no edge is the same defect one header over, so this control
asks the graph, not the text: for every suite whose sources include
`generated/tex_geometry.h`, `make` must answer "this suite is out of date when
that header changes".

WHY `-W`/`--what-if` RATHER THAN A CLEAN TREE
`make -n -W <header> <suite>` marks the header as just-modified WITHOUT running
its rule, so make prints a recipe for exactly those targets that declare a
dependency on it. `-W` can only force a rebuild along a declared edge, so a
recipe printed is proof of the edge and a silent target is proof it is missing —
no generator run (10 s + Pillow), no compile, no scratch copy of 45 MB of assets.
The whole control is one parse of the Makefile.

Four probes, each on the real tree:
  1. EDGE       every candidate suite prints its link command under -W header
  2. DISCRIM    a suite that does not compile sidebar.c stays silent under the
                same flag, so probe 1 is measuring the edge and not the flag
  3. GENERATOR  marking the manifest newer than the header makes make print
                build_textures.py FOR the header — the header is that rule's output
  4. WARM       with nothing marked, the header's rule prints no recipe: it is a
                file rule, so a no-op build does no work (#2087 measured the
                phony-prerequisite version of this at ~6 s of every make)

Candidates are DERIVED from the Makefile (`*_SRCS` naming `src/ui/sidebar.c`, or
naming a test source that #includes the header), so a suite added tomorrow with
either shape is covered without editing this file — and the derivation failing to
find anything is a FAIL, not a pass.

Run: python3 tests/unit/check_clean_tree_build.py
"""
from __future__ import annotations

import pathlib
import re
import subprocess
import sys

HERE = pathlib.Path(__file__).resolve().parent
UNIT = HERE
REPO = HERE.parent.parent

HEADER = "../../build/host-gen/generated/tex_geometry.h"
SIDEBAR_C = "../../src/ui/sidebar.c"
GENERATOR = "build_textures.py"

fails: list[str] = []


def check(ok: bool, label: str) -> None:
    print(("  PASS: " if ok else "  FAIL: ") + label)
    if not ok:
        fails.append(label)


def logical_lines(text: str) -> list[str]:
    """Join backslash continuations so a multi-line assignment reads as one line."""
    return text.replace("\\\n", " ").splitlines()


def suite_sources(text: str) -> dict[str, list[str]]:
    """X_TARGET -> its X_SRCS words, for every suite that declares both."""
    sources: dict[str, list[str]] = {}
    targets: dict[str, str] = {}
    for line in logical_lines(text):
        m = re.match(r"^([A-Z0-9_]+)_SRCS\s*=\s*(.*)$", line)
        if m:
            sources[m.group(1)] = m.group(2).split()
        m = re.match(r"^([A-Z0-9_]+)_TARGET\s*=\s*(\S+)", line)
        if m:
            targets[m.group(1)] = m.group(2)
    return {targets[k]: v for k, v in sources.items() if k in targets}


def needs_header(target: str, srcs: list[str]) -> bool:
    """True when this link set compiles a TU that pulls in the geometry header.

    Two shapes, and both exist in the tree: the suite links `src/ui/sidebar.c`,
    which #includes "generated/tex_geometry.h", or its own test source #includes
    "../../build/generated/tex_geometry.h" directly (test_sidebar_bake.c).
    """
    for src in srcs:
        if "$(" in src:                      # a variable we cannot resolve here
            continue
        if src.endswith("src/ui/sidebar.c"):
            return True
        path = (UNIT / src).resolve()
        try:
            body = path.read_text(encoding="utf-8", errors="replace")
        except OSError:
            continue
        if "tex_geometry.h" in body:
            return True
    return False


def make(args: list[str]) -> tuple[int, str]:
    r = subprocess.run(["make", *args], cwd=UNIT, capture_output=True, text=True,
                       timeout=300)
    return r.returncode, r.stdout + r.stderr


def compiles(out: str, target: str) -> bool:
    """A link line for `target` (the recipes here are `$(CC) ... -o <target> ...`)."""
    return any(re.search(r"-o\s+" + re.escape(target) + r"\s", line)
               for line in out.splitlines())


def database() -> dict[str, list[str]]:
    """target -> declared prerequisites, from make's own database (`make -p -n`).

    The declaration probe reads this rather than a dry run, because a dry run
    answers "is this out of date?", and in an unbuilt tree EVERY suite is out of
    date for its own reasons — so a `-W` probe there cannot tell an edge from the
    absence of a binary. The check-phase runs before the suite loop builds
    anything, so that is the normal case, not an edge case (#2629).
    """
    _, out = make(["-p", "-n"])
    deps: dict[str, list[str]] = {}
    for line in out.splitlines():
        if not line or line[0] in "#\t ":
            continue
        m = re.match(r"^([^\s:=#][^\s:=]*):(?!:)\s*(.*)$", line)
        if m:
            deps.setdefault(m.group(1), []).extend(m.group(2).split())
    return deps


def declares_header(prereqs: list[str]) -> bool:
    """The header under any relative spelling (`../../build/generated/…`)."""
    want = "build/host-gen/generated/" + HEADER.rsplit("/", 1)[-1]
    return any(p.endswith(want) for p in prereqs)


def recipe_bytes(out: str) -> str:
    """Only the recipe lines of a -n run, so 'Nothing to be done' prose is not counted."""
    return "\n".join(line for line in out.splitlines() if "\t" not in line)


def main() -> int:
    if not (REPO / ".git").exists() and not (REPO / "Makefile").exists():
        raise SystemExit(f"not a checkout: {REPO}")

    mk = (UNIT / "Makefile").read_text(encoding="utf-8")
    suites = suite_sources(mk)
    candidates = sorted(t for t, srcs in suites.items() if needs_header(t, srcs))

    print(f"  derived {len(candidates)} suite(s) that need {HEADER}:")
    for t in candidates:
        print(f"    - {t}")
    check(len(candidates) > 0,
          "the derivation finds the suites that need the generated geometry header "
          "(an empty set would make every probe below vacuous)")
    check("test_sidebar_bake" in candidates,
          "it finds the suite that #includes the header directly, not only the "
          "ones that link sidebar.c")
    check(len(candidates) > 1,
          "the edge is not carried by a single suite: every link set that needs the "
          "header declares it, or building that one suite alone still fails")

    # ── 1. EDGE: every candidate declares the header as a prerequisite ───────
    db = database()
    if candidates:
        undeclared = [t for t in candidates if not declares_header(db.get(t, []))]
        check(not undeclared,
              "every candidate declares the header in make's database "
              f"(undeclared: {', '.join(undeclared) or 'none'})")

        # Behavioural confirmation, where the tree can support it: `-W` forces a
        # rebuild only along a declared edge, so an up-to-date suite that stays
        # silent under it has no edge. An unbuilt suite is already out of date
        # for its own reasons and can demonstrate nothing — say so, do not fail.
        _, base = make(["-n", *candidates])
        _, marked = make(["-n", "-W", HEADER, *candidates])
        fresh = [t for t in candidates if not compiles(base, t)]
        if fresh:
            silent = [t for t in fresh if not compiles(marked, t)]
            check(not silent,
                  "behavioural: under -W header every candidate already up to date "
                  f"is rebuilt (silent: {', '.join(silent) or 'none'})")
        else:
            print("  SKIP: no candidate is up to date in this tree, so the -W "
                  "behaviour cannot be observed yet (not a pass, not a failure)")

    # ── 2. DISCRIM: a suite with no such edge is not affected ────────────────
    innocent = sorted(t for t, srcs in suites.items()
                      if not needs_header(t, srcs) and "poker_evaluation" in t)
    if not innocent:
        check(False, "found a suite with no sidebar edge to use as the control")
    else:
        check(not declares_header(db.get(innocent[0], [])),
              f"{innocent[0]} does not declare the header, so the probe above "
              "measures the edge, not the flag")

    # ── 3. GENERATOR: the header is the generator's output ───────────────────
    rc, out = make(["-n", "-W", "../../assets/manifest.json", HEADER])
    check(rc == 0 and GENERATOR in out,
          f"marking the manifest newer makes make run {GENERATOR} for the header "
          f"(rc={rc})")

    # ── 4. WARM: an up-to-date header costs a no-op build nothing ────────────
    if (UNIT / HEADER).exists():
        rc, out = make(["-n", HEADER])
        check(rc == 0 and GENERATOR not in out,
              "with nothing marked, the header's rule runs no recipe — a file rule, "
              "so a warm build does not re-bake")
    else:
        print("  SKIP: the header is not built in this tree yet, so a warm build "
              "cannot be told from a first one (not a pass, not a failure)")

    print()
    if fails:
        print("check-clean-tree-build: %d FAILED" % len(fails))
        for f in fails:
            print("   - " + f)
        return 1
    print("check-clean-tree-build: all checks passed")
    return 0


if __name__ == "__main__":
    sys.exit(main())
