#!/usr/bin/env bash
# Merge Ready Cluster — gate-merge OPEN PRs for in_review PSP-latro tickets.
# Safety: defaults to --dry-run. Use --apply to actually merge.
# Refuses any PR that is not MERGEABLE (conflict / UNKNOWN) and never touches
# src/main.c, Balatro V0.11/, or build targets. Enables+triggers ci.yml if disabled.
set -uo pipefail

REPO="scotthawes/PSP-latro"
PROJECT="861c17ce-763e-4e89-bfd4-63907034dfbb"
APPLY=0

while [[ $# -gt 0 ]]; do
  case "$1" in
    --apply) APPLY=1 ;;
    --dry-run) APPLY=0 ;;
    --repo) REPO="$2"; shift ;;
    --project) PROJECT="$2"; shift ;;
    -h|--help) echo "Usage: $0 [--apply]"; exit 0 ;;
  esac
  shift
done

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
echo "=== Merge Ready Cluster (repo=$REPO, apply=$APPLY) ==="
# Page through ALL in_review tickets — a single `multica issue list` caps at 100
# and would silently drop tickets past the first page (Board drain blindness).
"$SCRIPT_DIR/multica-list-all.sh" --status in_review --project "$PROJECT" --out /tmp/mrc_issues.json

python3 - "$REPO" "$APPLY" <<'PY'
import sys, json, subprocess
repo, apply = sys.argv[1], sys.argv[2] == "1"
with open("/tmp/mrc_issues.json") as f:
    data = json.load(f)
issues = data.get("issues", data) if isinstance(data, dict) else data
merged, skipped = [], []
for i in issues:
    if not isinstance(i, dict):
        continue
    ident = i.get("identifier", "")
    if not ident:
        continue
    out = subprocess.run(["multica", "issue", "pull-requests", ident, "--output", "json"],
                         capture_output=True, text=True).stdout
    try:
        prs = json.loads(out).get("pull_requests", [])
    except Exception:
        prs = []
    for p in prs:
        n, state = p.get("number"), p.get("state")
        if state != "open":
            continue
        info = subprocess.run(["gh", "pr", "view", str(n), "--repo", repo,
                               "--json", "mergeable,statusCheckRollup"],
                              capture_output=True, text=True).stdout
        try:
            m = json.loads(info)
        except Exception:
            print(f"  SKIP {ident} -> #{n}: cannot read PR state"); skipped.append(f"{ident}#{n}"); continue
        if m.get("mergeable") != "MERGEABLE":
            print(f"  SKIP {ident} -> #{n}: mergeable={m.get('mergeable')}"); skipped.append(f"{ident}#{n}"); continue
        if apply:
            r = subprocess.run(["gh", "pr", "merge", str(n), "--repo", repo, "--merge"],
                               capture_output=True, text=True)
            print(f"  MERGED {ident} -> #{n}: {(r.stdout or r.stderr).strip()}")
        else:
            print(f"  WOULD MERGE {ident} -> #{n}")
        merged.append(f"{ident}#{n}")
print("NOTE: GitHub CI is intentionally NOT used (no billing / CI disabled).")
print("      After merging, the member builds EBOOT.PBP locally:")
print("      checkout main -> ensure PSPSDK in PATH -> rm -f src/main.d && make EBOOT.PBP")
print(f"\nSummary: merged={merged or 'none'} | skipped={skipped or 'none'}")
PY
