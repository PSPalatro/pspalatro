#!/usr/bin/env python3
"""resolve_paths.py — map changed paths to build impact and host suites.

Reads tests/gates/path-map.toml (generated) and path-map.overlay.toml (hand
written), takes paths on stdin, and prints one TSV row per path:

    <path>|<build:0|1>|<suite,suite,...>|<gap:0|1>

Kept out of edit-gate.sh because TOML with 81 long rows is not something bash
should be parsing. No third-party imports: tomllib is stdlib from 3.11, and the
gate says so plainly if the interpreter is older.
"""

from __future__ import annotations

import sys
from pathlib import Path

try:
    import tomllib
except ModuleNotFoundError:  # pragma: no cover - depends on the host python
    sys.exit("ERROR: python 3.11+ is required for tomllib (found "
             f"{sys.version.split()[0]})")

ROOT = Path(__file__).resolve().parents[2]
GATES = ROOT / "tests" / "gates"


def load(name: str) -> dict:
    path = GATES / name
    if not path.is_file():
        sys.exit(f"ERROR: missing {path.relative_to(ROOT)}")
    with path.open("rb") as handle:
        return tomllib.load(handle)


def main() -> int:
    files = load("path-map.toml").get("files", {})
    overlay = load("path-map.overlay.toml")
    prefixes = overlay.get("prefixes", {})
    files_build = overlay.get("files_build", {})
    allowlist = overlay.get("allowlist", {})

    # Longest prefix first, so a specific rule always beats a broad one.
    ordered = sorted(prefixes.items(), key=lambda item: len(item[0]), reverse=True)

    for raw in sys.stdin:
        path = raw.strip()
        if not path:
            continue

        suites = list(files.get(path, []))
        build = files_build.get(path)
        known = path in files_build
        gap = False

        # A header is included, never linked, so no *_SRCS list can name it and the
        # inversion above cannot see it. Reporting one as a coverage gap would be
        # wrong in the loud direction: the two hundredth false gap is when people
        # stop reading the gate. It selects no suites, it does rebuild the binary,
        # and the landing gate covers the pixels it could move. There is no include
        # graph here and inventing one is a different change.
        if path.endswith((".h", ".hpp")) and path not in files:
            build = True if build is None else build
            print("|".join([path, "1" if build else "0", "", "0", ""]))
            continue

        # #2593: a known-uncovered source is build-only (not a gap), and its
        # reason travels in the fifth field so edit-gate can name the list.
        if path in allowlist and path not in files:
            print("|".join([path, "1", "", "0", str(allowlist[path])]))
            continue

        if path in files:
            # A source a suite links: build impact comes from its prefix.
            build = True if build is None else build
        else:
            rule = None
            for prefix, candidate in ordered:
                if path == prefix or path.startswith(prefix):
                    rule = candidate
                    break
            if rule is None:
                # A named root-level file is mapped; anything else is not.
                gap = not known
                build = True if build is None else build
            else:
                if rule.get("suites_from_files"):
                    # No suite links it: a coverage gap, and the gate says so.
                    gap = True
                build = bool(rule.get("build", False)) if build is None else build

        print("|".join([
            path,
            "1" if build else "0",
            ",".join(suites),
            "1" if gap else "0",
            "",
        ]))
    return 0


if __name__ == "__main__":
    sys.exit(main())
