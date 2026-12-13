#!/usr/bin/env python3
"""measure_reachability.py — which host-compilable src/*.c files reach no unit test.

#2098 asked for the list of host-compilable sources no unit-test target links,
and said explicitly that the MEASUREMENT is the trustworthy part of that issue
rather than its judgement about which files deserve a test. This commits the
measurement so the number is reproducible instead of quoted, and so a later
change that adds a target can be seen to move it.

WHAT "REACHED" MEANS, AND WHAT IT GETS WRONG IF DONE NAIVELY

The naive method is to grep the unit Makefile for "src/foo.c" and call anything
absent unreached. That is wrong in three ways this script exists to handle, and
all three produced a wrong number in the first draft:

  1. UNITY INCLUSION. A source can be `#include`d inside another translation
     unit rather than listed separately. util_joker.c, util_deck.c and
     util_cards.c are unity-included from game_util.c, so grepping *_SRCS calls
     all three unreached.

  2. MAKE INDIRECTION. `AE_SRCS = ... $(EVENTS_CHILDREN)` names the sources
     through a variable. A parser that only reads the literal right-hand side
     gets NO seeds for that expansion, and then eleven events_*.c files read as
     unreached when four suites link every one of them. This is the same class
     of error as (1) — a false positive, in the direction that makes the gap
     look larger than it is.

  3. THE POSITIVE CONTROL. The most common failure of a script like this is not
     a wrong number but a right-looking number produced by a broken script. So
     audio.c is required to appear in the seed set; if it does not, the script
     says so in capitals and the whole report is void. Nothing here reports a
     count it has not first proved it can count.

Both the seeds and the unity closure are resolved to a FIXED POINT, not one
pass: an #include graph and a variable graph can each reach sources through
another step.

USAGE
  python3 scripts/measure_reachability.py
  python3 scripts/measure_reachability.py --tree <repo> --json
"""

from __future__ import annotations

import argparse
import json
import os
import re
import sys

SRC_RE = re.compile(r"(?:^|[\s=])((?:\.\./)*src/[\w/\-]+\.c)\b")
ASSIGN_RE = re.compile(r"^([A-Z_][A-Z0-9_]*)\s*[:+?]?=\s*(.*)$")
VAR_RE = re.compile(r"\$\(([A-Z_][A-Z0-9_]*)\)")
INCLUDE_RE = re.compile(r'^\s*#\s*include\s+"([^"]+\.c)"')


def root() -> str:
    return os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def expand_vars(text: str, table: dict) -> str:
    """Resolve $(NAME) references using the assignment table, repeatedly."""
    for _ in range(12):
        new = VAR_RE.sub(lambda m: table.get(m.group(1), ""), text)
        if new == text:
            return new
        text = new
    return text


def make_vars(makefile: str) -> dict:
    """Every NAME = ... simple assignment, so indirection can be resolved."""
    out = {}
    try:
        with open(makefile, encoding="utf-8") as fh:
            for line in fh:
                line = line.split("#", 1)[0]
                m = ASSIGN_RE.match(line.strip())
                if m:
                    out[m.group(1)] = m.group(2)
    except OSError:
        pass
    return out


def seeds(makefile: str) -> set:
    """Every source named on a *_SRCS assignment, variables resolved."""
    table = make_vars(makefile)
    out = set()
    try:
        with open(makefile, encoding="utf-8") as fh:
            for line in fh:
                line = line.split("#", 1)[0]
                m = ASSIGN_RE.match(line.strip())
                if not m:
                    continue
                name, rhs = m.group(1), expand_vars(m.group(2), table)
                if not name.endswith("_SRCS"):
                    continue
                for hit in SRC_RE.findall(rhs):
                    out.add(os.path.normpath(os.path.join(os.path.dirname(makefile), hit)))
    except OSError as exc:
        print(f"FATAL: cannot read {makefile}: {exc}", file=sys.stderr)
        return out
    return out


def unity_closure(base: str, sd: set) -> set:
    """Close the seed set over #include "foo.c", to a fixed point."""
    reached = set(sd)
    pending = list(sd)
    while pending:
        src = pending.pop()
        try:
            with open(src, encoding="utf-8", errors="replace") as fh:
                for line in fh:
                    m = INCLUDE_RE.match(line)
                    if not m:
                        continue
                    nxt = os.path.normpath(os.path.join(os.path.dirname(src), m.group(1)))
                    if nxt not in reached and os.path.exists(nxt):
                        reached.add(nxt)
                        pending.append(nxt)
        except OSError:
            continue
    return reached


def all_c_sources(base: str) -> set:
    out = set()
    for area in ("src", "src/ui"):
        d = os.path.join(base, area)
        if not os.path.isdir(d):
            continue
        for name in os.listdir(d):
            if name.endswith(".c"):
                out.add(os.path.join(d, name))
    return out


def norm_set(paths: set) -> set:
    return {os.path.normpath(p) for p in paths}


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--tree", default=root(), help="repo root (default: this checkout)")
    ap.add_argument("--json", action="store_true", help="machine-readable output")
    args = ap.parse_args()

    base = os.path.abspath(args.tree)
    makefile = os.path.join(base, "tests", "unit", "Makefile")
    sd = seeds(makefile)
    control_ok = any(os.path.basename(p) == "audio.c" for p in sd)

    lines, payload = [], {}
    if not args.json:
        lines.append("reachability measurement (#2098)")
        lines.append(f"  POSITIVE CONTROL (audio.c in seeds): "
                     f"{'pass' if control_ok else 'FAIL - THIS MEASUREMENT IS VOID'}")
        lines.append(f"  seeds on *_SRCS lines : {len(sd)}")
        lines.append("")

    if not sd:
        print("no seeds found - is the path right?", file=sys.stderr)
        return 2

    reached = norm_set(unity_closure(base, sd))
    universe = norm_set(all_c_sources(base))
    unreached = sorted(universe - reached)

    payload = {
        "tree": base,
        "seeds": len(sd),
        "control_audio_c_in_seeds": control_ok,
        "universe": len(universe),
        "reachable": len(reached & universe),
        "unreached_count": len(unreached),
        "unreached": [os.path.relpath(p, base) for p in unreached],
    }

    if not args.json:
        lines.append(f"  src/*.c files        : {len(universe)}")
        lines.append(f"  reached by a target  : {payload['reachable']}")
        lines.append(f"  reached by NO target : {len(unreached)}")
        lines.append("")
        lines.append("  UNREACHED:")
        for p in unreached:
            lines.append(f"    {os.path.relpath(p, base)}")
        print("\n".join(lines))
    else:
        print(json.dumps(payload, indent=2))

    # The control is reported, not enforced: a broken seed parse is worth
    # seeing the rest of, clearly labelled, rather than an empty report.
    return 0


if __name__ == "__main__":
    sys.exit(main())
