#!/usr/bin/env python3
"""Print the audit's current DRIFT rows, one per line, in baseline format.

python3 tools/citation_drift_rows.py [--root .]

Shared by `tools/make_citation_baseline.py` (which writes the baseline) and
`tests/unit/check_citation_freshness.sh` (which compares against it), so the two
cannot disagree about what a DRIFT row looks like. Extracted rather than inlined in
the shell script because a bash-embedded f-string with escaped quotes is not
readable and was wrong on the first attempt.
"""

import argparse
import json
import subprocess
import sys


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--root", default=".")
    ap.add_argument("--verdict", default="DRIFT")
    args = ap.parse_args()

    out = subprocess.check_output(
        [sys.executable, "tools/audit_citations.py", "--root", args.root, "--json"])
    rows = json.loads(out)
    for r in sorted(rows, key=lambda r: (r["doc"], r["path"], r["line"])):
        if r["verdict"] == args.verdict:
            print(f"{r['doc']}|{r['path']}:{r['line']}|{r['claim']}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
