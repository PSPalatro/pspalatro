#!/usr/bin/env python3
"""Unity-build fidelity check for host unit tests (GH #2325).

WHAT THIS GUARDS
The PSP binary is built as ONE unity translation unit: `src/main.c` #includes every
other `.c` in the tree, so the code the binary runs is exactly the file contents on
disk in that order. Host unit tests cannot compile the whole unity TU (they are
cross-compiled against host gcc), so each suite links a *hand-picked* subset of
`src/*.c`. Two things can go wrong, and neither shows up in a green suite:

  1. A suite links a `src/foo.c` that the unity build does NOT compile (orphan
     test code) — it tests something the binary never ships.
  2. A suite re-implements a production function locally instead of linking the
     real source (a "mirror") and drifts from the shipped table silently
     (#2296 is the tracked instance).

CHECK 1 (this script, automated): every `../../src/...c` path that any
`*_SRCS` list in `tests/unit/Makefile` names must be a file `src/main.c`
actually #includes. A failure here names the orphan directly.

CHECK 2 (manual, documented in docs/testing/unity-build-fidelity.md): no
production function may be re-defined inside a test file. Reviewers look for
"Mirror of", local copies of tables, or a function whose name + body agree with
`src/`. The script reports candidate overlaps as a warning (not a hard fail)
because name collisions on helpers are legitimate.

Usage:
    python3 scripts/check-unity-build-fidelity.py [--strict]
    --strict: treat candidate overlaps as failures (for CI hard gate)

Exit codes: 0 = fidelity holds · 1 = orphan tested source (or overlap under
--strict) · 2 = usage/IO error.
"""
from __future__ import annotations

import argparse
import re
import sys
from pathlib import Path

REPO = Path(__file__).resolve().parent.parent
SRC = REPO / "src"
TESTS = REPO / "tests" / "unit"
MAKEFILE = TESTS / "Makefile"
MAIN_C = SRC / "main.c"

INCLUDE_C_RE = re.compile(r'^\s*#\s*include\s+"([^"]+\.c)"', re.MULTILINE)
SRC_IN_MAKE_RE = re.compile(r'(?:\.\./)+src/([A-Za-z0-9_./-]+\.c)\b')

# Function-definition signatures: a top-level `TYPE name(args) {` (or trailing ;)
FUNC_DEF_RE = re.compile(r'^[A-Za-z_][\w\s\*]*\b([A-Za-z_]\w*)\s*\([^)]*\)\s*\{',
                        re.MULTILINE)


def _include_edges(path: Path) -> set[Path]:
    try:
        text = path.read_text(encoding="utf-8", errors="replace")
    except OSError:
        return set()
    out = set()
    for inc in INCLUDE_C_RE.findall(text):
        for base in (path.parent, SRC, TESTS, REPO):
            cand = (base / inc).resolve()
            if cand.exists():
                out.add(cand)
                break
    return out


def unity_sources() -> set[str]:
    # BFS from src/main.c over #include "...c" edges — matches reachability logic,
    # because the unity TU pulls in modules transitively (e.g. util_cards.c via
    # game_util.c), not only the files main.c names directly.
    seen = {MAIN_C.resolve()}
    stack = [MAIN_C.resolve()]
    while stack:
        cur = stack.pop()
        for nxt in _include_edges(cur):
            if nxt not in seen:
                seen.add(nxt)
                stack.append(nxt)
    return {p.relative_to(SRC).as_posix() for p in seen if p.is_relative_to(SRC)}


def tested_sources() -> set[str]:
    text = MAKEFILE.read_text(encoding="utf-8", errors="replace")
    out = set()
    for m in SRC_IN_MAKE_RE.finditer(text):
        out.add(m.group(1))
    return out


def top_level_functions(path: Path) -> set[str]:
    try:
        text = path.read_text(encoding="utf-8", errors="replace")
    except OSError:
        return set()
    # crude: strip preprocessor lines, then find defs
    return set(FUNC_DEF_RE.findall(text))


def candidate_overlaps() -> list[tuple[str, str]]:
    src_names: dict[str, list[str]] = {}
    for p in SRC.rglob("*.c"):
        for fn in top_level_functions(p):
            src_names.setdefault(fn, []).append(str(p.relative_to(REPO)))
    overlaps = []
    for p in TESTS.glob("test_*.c"):
        for fn in top_level_functions(p):
            if fn in src_names:
                overlaps.append((str(p.relative_to(REPO)), fn))
    return overlaps


def main() -> int:
    ap = argparse.ArgumentParser(description="Host unit-test unity-build fidelity (GH #2325).")
    ap.add_argument("--strict", action="store_true",
                    help="treat candidate function-name overlaps as failures")
    args = ap.parse_args()

    try:
        unity = unity_sources()
        tested = tested_sources()
    except OSError as e:
        print(f"error: {e}", file=sys.stderr)
        return 2

    if not unity:
        print("error: no unity sources parsed from src/main.c", file=sys.stderr)
        return 2
    if not tested:
        print("error: no tested production sources parsed from tests/unit/Makefile", file=sys.stderr)
        return 2

    orphans = sorted(tested - unity)
    overlaps = candidate_overlaps()

    print(f"=== unity-build fidelity: {len(tested)} tested src files, "
          f"{len(unity)} unity-listed ===")
    if orphans:
        print(f"\n❌ {len(orphans)} tested production source(s) are not in the unity build "
              f"(orphan test code — the binary never ships them):")
        for p in orphans:
            print(f"     {p}")
        print("   fix: link a file src/main.c actually #includes, or remove the suite's link")
    else:
        print("  ✅ every tested production source is unity-listed")

    if overlaps:
        word = "❌" if args.strict else "⚠️ "
        print(f"\n{word} {len(overlaps)} candidate function-name overlap(s) between tests and src "
              f"(possible mirrors — review each):")
        for f, fn in sorted(overlaps)[:40]:
            print(f"     {f}: {fn}()")
        if len(overlaps) > 40:
            print(f"     ...and {len(overlaps)-40} more")
        print("   docs/testing/unity-build-fidelity.md explains when an overlap is legitimate")

    if orphans or (args.strict and overlaps):
        return 1
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except Exception as exc:
        print(f"error: {exc}", file=sys.stderr)
        sys.exit(2)
