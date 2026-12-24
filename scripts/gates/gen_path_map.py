#!/usr/bin/env python3
"""gen_path_map.py — invert the host suites' `*_SRCS` into a path -> suites map.

The edit gate (#2573) has to answer one question in under a minute: which host
suites does this diff actually exercise? Answering it by hand means a table of
116 abbreviation-named suites (`AE_TARGET`, `AOGB_TARGET`, ...) that nobody
keeps true, and a stale table fails in the worst direction — it names a suite
that no longer covers the file, and the gate goes green on coverage it does not
have.

So the map is DERIVED. Every suite in `tests/unit/Makefile` already declares the
sources it links (`GU_SRCS = test_game_util.c ../../src/game_util.c ...`); the
path -> suites relation is that declaration read backwards, and it cannot drift
from the Makefile because it is a function of it.

What is NOT here: golden screens. `tests/integration/golden/golden.json` already
carries a `sources` list per screen plus `shared_infra` (#2565), and a second
definition of the same relation is the duplication that change removed.

Output: tests/gates/path-map.toml (generated; do not edit).
Exit codes: 0 written or up to date · 1 --check found drift · 2 could not parse.
"""

from __future__ import annotations

import argparse
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
UNIT_MAKEFILE = ROOT / "tests" / "unit" / "Makefile"
OUTPUT = ROOT / "tests" / "gates" / "path-map.toml"

# The suites do not always name their sources directly: `EVENTS_SRCS` pulls in
# `$(EVENTS_CHILDREN)`, which is 11 files. A literal parse of the text sees the
# variable NAME, not the files, so `src/events_score.c` looked uncovered and the
# gate reported a gap for a source three suites link (#2578 review). Make already
# knows how to expand this, so the generator asks make rather than re-implementing
# expansion badly.
PROBE_MAKEFILE = """
dump-suite-srcs:
\t@$(foreach v,$(filter %_SRCS,$(.VARIABLES)),echo "$(v)|$($(subst _SRCS,_TARGET,$(v)))|$($(v))";)
"""


# A suite may #include a source instead of compiling it, which make's expansion
# cannot see. test_settings_components includes ui_settings.c (and ui_common.c)
# and lists them only as prerequisites, "so editing either left a stale binary"
# (#1490) — the suite does exercise them. Spelled out because the alternative is
# a source a suite proves but the map calls uncovered: the coverage gap the gate
# exists to surface.
TEXTUAL_INCLUDES = {
    "src/ui/ui_settings.c": ["test_settings_components"],
    # #2873: test_cashout_components.c includes ui_cashout.c, and names it only as
    # a prerequisite — same shape as ui_settings.c above, same reason.
    "src/ui/ui_cashout.c": ["test_cashout_components"],
    # #2928: src/util_joker.c is unity-included from src/game_util.c
    # (`#include "util_joker.c"`), so suites that exercise its Blueprint/
    # Brainstorm resolution and passive queries link it through game_util.c
    # rather than naming the file in *_SRCS. Name the suites that pin the
    # #2928 changes so the edit gate does not report a false coverage gap.
    "src/util_joker.c": ["test_card_effect_audit", "test_game_util",
                         "test_events_score", "test_events_cashout",
                         "test_game_shop"],
}


def normalise(token: str) -> str | None:
    """Makefile source token -> repo-relative path, or None if not under src/."""
    if not token.endswith((".c", ".h")):
        return None
    path = token
    while path.startswith("../"):
        path = path[3:]
    return path if path.startswith("src/") else None


def dump_suites() -> list[tuple[str, str, list[str]]]:
    """(var, target, expanded sources) for every suite make knows about."""
    with tempfile.NamedTemporaryFile("w", suffix=".mk", delete=False) as probe:
        probe.write(PROBE_MAKEFILE)
        probe_path = probe.name
    try:
        out = subprocess.run(
            ["make", "-s", "-C", str(UNIT_MAKEFILE.parent), "-f", "Makefile",
             "-f", probe_path, "dump-suite-srcs"],
            capture_output=True, text=True, timeout=120,
        )
    finally:
        Path(probe_path).unlink(missing_ok=True)
    if out.returncode != 0:
        sys.exit(f"ERROR: make could not dump suite sources: {out.stderr.strip()[:400]}")

    suites = []
    for line in out.stdout.splitlines():
        parts = line.split("|")
        if len(parts) != 3:
            continue
        var, target, sources = (p.strip() for p in parts)
        paths = [p for p in (normalise(tok) for tok in sources.split()) if p]
        if target and paths:
            suites.append((var, target, paths))
    return suites


def build_map() -> dict[str, list[str]]:
    files: dict[str, set[str]] = {}
    for _var, target, sources in dump_suites():
        for source in sources:
            files.setdefault(source, set()).add(target)
    for source, targets in TEXTUAL_INCLUDES.items():
        files.setdefault(source, set()).update(targets)
    return {path: sorted(files[path]) for path in sorted(files)}


def render(mapping: dict[str, list[str]]) -> str:
    lines = [
        "# GENERATED by scripts/gates/gen_path_map.py — do not edit by hand.",
        "#",
        "# Path -> the host suites that link it. Derived by inverting each suite's",
        "# *_SRCS in tests/unit/Makefile, so it cannot drift from the suites it names.",
        "# Regenerate with `make path-map`; `make check-path-map` fails on drift.",
        "#",
        "# A source that appears here and in no suite is a coverage gap, not an edit",
        "# gate decision: it is absent, so the gate reports it as unmapped and stops",
        "# guessing (scripts/gates/edit-gate.sh, exit 3).",
        "#",
        "# Golden screens are NOT in this file. tests/integration/golden/golden.json",
        "# owns the screen -> sources relation (#2565); a second copy is the",
        "# duplication that change removed.",
        "",
        "[files]",
    ]
    for path, targets in mapping.items():
        rendered = ", ".join(f'"{t}"' for t in targets)
        lines.append(f'"{path}" = [{rendered}]')
    return "\n".join(lines) + "\n"


def main() -> int:
    parser = argparse.ArgumentParser(add_help=True)
    parser.add_argument("--check", action="store_true", help="fail on drift instead of writing")
    args = parser.parse_args()

    if not UNIT_MAKEFILE.is_file():
        print(f"ERROR: cannot read {UNIT_MAKEFILE.relative_to(ROOT)}", file=sys.stderr)
        return 2

    mapping = build_map()
    if not mapping:
        print("ERROR: parsed no source-bearing suites — refusing to write an empty map",
              file=sys.stderr)
        return 2

    text = render(mapping)
    if args.check:
        current = OUTPUT.read_text(encoding="utf-8") if OUTPUT.is_file() else ""
        if current != text:
            print(f"FAIL: {OUTPUT.relative_to(ROOT)} is stale — run `make path-map`",
                  file=sys.stderr)
            return 1
        print(f"OK: {OUTPUT.relative_to(ROOT)} matches tests/unit/Makefile "
              f"({len(mapping)} paths)")
        return 0

    OUTPUT.parent.mkdir(parents=True, exist_ok=True)
    OUTPUT.write_text(text, encoding="utf-8")
    print(f"wrote {OUTPUT.relative_to(ROOT)}: {len(mapping)} paths from "
          f"{len(set(t for v in mapping.values() for t in v))} suites")
    return 0


if __name__ == "__main__":
    sys.exit(main())
