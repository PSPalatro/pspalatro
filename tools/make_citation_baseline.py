#!/usr/bin/env python3
"""Generate the citation-drift baseline for `make check-citation-freshness` (#2222).

python3 tools/make_citation_baseline.py > tests/unit/citation-drift-baseline.txt

The baseline is the audit's current DRIFT set. The gate fails when a NEW drifted
citation appears, or when a baseline line names a citation that has since been
fixed — so the list is expected to shrink, and a fix means deleting a line rather
than adding one.
"""

import json
import subprocess
import sys

HEADER = """# Known citation drift — the baseline for `make check-citation-freshness` (#2222).
#
# Each line is `<doc>|<path>:<line>|<symbol>` for a citation the audit currently
# reports as DRIFT: the named symbol is in the file but not on the cited line.
#
# This file is a BASELINE, not a wish list. A gate that fails on day one teaches the
# bypass it exists to prevent, so the count is recorded and enforced — the gate fails
# when a NEW drifted citation appears, or when a line here names a citation that has
# since been fixed.
#
# Fixing a drift means DELETING its line, not adding one.
"""


def main():
    out = subprocess.check_output(
        [sys.executable, "tools/audit_citations.py", "--root", ".", "--json"])
    rows = json.loads(out)
    drift = [r for r in rows if r["verdict"] == "DRIFT"]
    print(HEADER.rstrip())
    for r in sorted(drift, key=lambda r: (r["doc"], r["path"], r["line"])):
        print(f"{r['doc']}|{r['path']}:{r['line']}|{r['claim']}")
    print(f"\n# {len(drift)} drifted citations across "
          f"{len(set(r['doc'] for r in drift))} documents.", file=sys.stderr)
    return 0


if __name__ == "__main__":
    sys.exit(main())
