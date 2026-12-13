#!/usr/bin/env python3
"""Test reachability check for src/ modules (GH #1288).

A module is *reachable* when a host unit test can exercise it: a `tests/unit`
target links it, or a test TU includes it textually, transitively closed through
the `.c`-level includes unity builds rely on. Reachability is not correctness —
but a module no host test can even link is a module nothing can fail on, which is
how the 2026-08-07 audit's untested items were fixed by hand (#1253) with no
guard behind them and why this exists.

Method (docs/audit/CODEBASE-HEALTH-2026-09.md finding 1): BFS from the `_SRCS`
lists in `tests/unit/Makefile` (both test TUs and `../../src/**.c` links) over
`#include "...c"` edges, resolved relative to the including file, then to `src/`,
then to `tests/unit/`.

The check compares reachability against the committed baseline
(`tests/unit/reachability-baseline.txt` = the modules currently unreachable) and
fails when the two DISAGREE in either direction (#2124):

  - a module that WAS reachable and no longer is  — rot, the thing this exists for
  - a module that is reachable but still listed  — baseline debt

The second direction used to be reported as "progress" and exit 0. That made the
guard vacuous: with every one of the 29 baselined modules in fact reachable, the
check had nothing left to guard and nothing to complain about, while `100%` in the
header read like coverage it does not describe. Half the disagreement was invisible.
Clearing the debt is one command, and it now has to happen in the same change that
earned it.

WHAT AN EMPTY BASELINE MEANS (#2124) — read this before trusting a green run:

    A baseline of zero rows means every src/ module is LINKABLE from a host test.
    It does NOT mean every module is EXERCISED.

Those are different and much weaker guarantees. A suite can link a module and
execute a weak stub for all of it, which is #2109: green, linked, and not testing
the thing. Reachability was never correctness — see the module docstring — and at
100% the gate can only catch a module becoming unlinkable, nothing more.

Exit codes: 0 = baseline and tree agree · 1 = they disagree, or no baseline at all ·
2 = usage or IO error.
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
BASELINE = TESTS / "reachability-baseline.txt"

INCLUDE_RE = re.compile(r'^\s*#\s*include\s+"([^"]+)"', re.MULTILINE)
SRC_PATH_IN_MAKE_RE = re.compile(r'((?:\.\./)+src/[A-Za-z0-9_./-]+\.c)\b')
TU_PATH_IN_MAKE_RE = re.compile(r'\b([A-Za-z0-9_./-]*test_[A-Za-z0-9_./-]*\.c)\b')


def rel(path: Path) -> str:
    try:
        return str(path.resolve().relative_to(REPO))
    except ValueError:
        return str(path)


def makefile_roots() -> tuple[set[Path], list[str]]:
    """Paths the test Makefile names as sources, plus the names it could not resolve."""
    text = MAKEFILE.read_text(encoding="utf-8", errors="replace")
    roots: set[Path] = set()
    missing: list[str] = []
    for pattern in (SRC_PATH_IN_MAKE_RE, TU_PATH_IN_MAKE_RE):
        for m in pattern.finditer(text):
            token = m.group(1)
            candidate = (TESTS / token).resolve()
            if candidate.exists():
                roots.add(candidate)
            else:
                missing.append(token)
    return roots, missing


def include_edges(path: Path) -> set[Path]:
    """`.c` files this file includes textually — unity includes, resolved in three places."""
    try:
        text = path.read_text(encoding="utf-8", errors="replace")
    except OSError:
        return set()
    edges: set[Path] = set()
    for target in INCLUDE_RE.findall(text):
        if not target.endswith(".c"):
            continue  # .h headers carry declarations, not code; the audit's graph is .c-level
        for base in (path.parent, SRC, TESTS, REPO):
            candidate = (base / target).resolve()
            if candidate.exists():
                edges.add(candidate)
                break
    return edges


def all_modules() -> list[Path]:
    return sorted(p.resolve() for p in SRC.rglob("*.c"))


def reachable(modules: set[Path], roots: set[Path]) -> set[Path]:
    """BFS from the roots over include edges, kept inside the module set."""
    seen: set[Path] = set()
    queue = [r for r in roots if r in modules]
    seen.update(queue)
    while queue:
        current = queue.pop()
        for nxt in include_edges(current):
            if nxt in modules and nxt not in seen:
                seen.add(nxt)
                queue.append(nxt)
    return seen


def cluster(path: str) -> str:
    parts = Path(path).parts
    return parts[1] if len(parts) > 2 else "(top level)"


def read_baseline() -> set[str] | None:
    if not BASELINE.exists():
        return None
    out = set()
    for line in BASELINE.read_text(encoding="utf-8").splitlines():
        line = line.strip()
        if line and not line.startswith("#"):
            out.add(line)
    return out


def write_baseline(unreachable: list[str]) -> None:
    # #2124: the header used to describe a one-way check ("fails when this set
    # GROWS"), which is why the file was allowed to drift into describing nothing —
    # the failure direction it described was the only one it enforced. It now also
    # names what an empty file means, because 100% reachable is routinely misread as
    # "everything is tested" and #2109 is the case where that is false.
    header = (
        "# src/ modules no host test can REACH, i.e. that no tests/unit target links\n"
        "# and no test TU includes (GH #1288). The check fails when this file and the\n"
        "# tree disagree in EITHER direction (#2124):\n"
        "#\n"
        "#   a row here that is now reachable  -> stale debt, clear with --update\n"
        "#   a module that stops being reachable -> rot, the thing this exists to catch\n"
        "#\n"
        "# An EMPTY file means every module is LINKABLE from a host test. It does NOT\n"
        "# mean every module is EXERCISED: a suite may link a module and run a weak\n"
        "# stub for all of it (#2109). Reachability is linkability, never coverage.\n"
        "#\n"
        "# Regenerate with: python3 scripts/check-test-reachability.py --update\n"
    )
    BASELINE.write_text(header + "".join(f"{p}\n" for p in unreachable), encoding="utf-8")


def main() -> int:
    ap = argparse.ArgumentParser(description="Host-test reachability for src/ modules (GH #1288).")
    ap.add_argument("--update", action="store_true", help="rewrite the baseline from the current tree")
    ap.add_argument("--json", action="store_true", help="machine-readable summary on stdout")
    ap.add_argument("--quiet", action="store_true", help="only report problems")
    args = ap.parse_args()

    if not MAKEFILE.exists():
        print(f"error: {rel(MAKEFILE)} not found — run from a checkout", file=sys.stderr)
        return 2

    modules = set(all_modules())
    roots, unresolved = makefile_roots()
    seen = reachable(modules, roots)
    unreachable = sorted(rel(m) for m in modules - seen)
    reachable_list = sorted(rel(m) for m in seen)

    if args.json:
        import json
        print(json.dumps({
            "total": len(modules), "reachable": len(reachable_list),
            "unreachable": unreachable, "roots": sorted(rel(r) for r in roots),
            "unresolved_tokens": sorted(set(unresolved)),
        }, indent=2))
        return 0

    pct = (100.0 * len(reachable_list) / len(modules)) if modules else 0.0
    if not args.quiet:
        print(f"=== host-test reachability: {len(reachable_list)}/{len(modules)} src modules ({pct:.0f}%) ===")
        print(f"    roots: {len(roots)} paths named by {rel(MAKEFILE)}")
        by_cluster: dict[str, list[str]] = {}
        for p in unreachable:
            by_cluster.setdefault(cluster(p), []).append(Path(p).name)
        for name in sorted(by_cluster):
            mods = by_cluster[name]
            print(f"    unreachable in {name}: {len(mods)}")
            if not args.quiet:
                print(f"      {', '.join(sorted(mods))}")
        if unresolved:
            print(f"    note: {len(set(unresolved))} Makefile path(s) did not resolve: "
                  f"{', '.join(sorted(set(unresolved))[:5])}")

    if args.update:
        write_baseline(unreachable)
        print(f"    baseline written: {rel(BASELINE)} ({len(unreachable)} modules)")
        return 0

    baseline = read_baseline()
    if baseline is None:
        print(f"\n❌ no baseline at {rel(BASELINE)} — the check cannot judge reachability without one.")
        print("   create it from the current tree: python3 scripts/check-test-reachability.py --update")
        return 1

    dropped = sorted(set(unreachable) - baseline)
    improved = sorted(baseline - set(unreachable))

    if dropped:
        print(f"\n❌ reachability dropped for {len(dropped)} module(s) that host tests could reach before:")
        for p in dropped:
            print(f"     {p}")
        print("   Either a test target lost a source from tests/unit/Makefile, or an include chain broke.")
        print("   If the drop is deliberate, record why and run --update in the same change.")
        return 1

    if improved:
        # #2124: this used to print "progress" and fall through to a green exit.
        # Every PR that made a module reachable improved the graph, nothing rewarded
        # clearing the row, and --update appeared only in the output text — so the
        # debt accumulated into a baseline that described nothing. With all 29 rows
        # stale the guard had nothing left to guard. The baseline is supposed to
        # describe the tree, so a disagreement is a finding in BOTH directions.
        print(f"\n❌ baseline is stale: {len(improved)} module(s) are reachable but still listed "
              f"as unreachable:")
        for p in improved:
            print(f"     {p}")
        print("   This is not a failure of your change — it is debt this guard was built to "
              "surface and\n   then stopped reporting. Clear it in the same change:")
        print("     python3 scripts/check-test-reachability.py --update")
        print("   If you only want the exit code, --quiet now reports this too.")
        return 1

    print("\n  ✅ baseline and tree agree — no module lost reachability, none gained")
    return 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except Exception as exc:  # never a silent pass
        print(f"error: {exc}", file=sys.stderr)
        sys.exit(2)
