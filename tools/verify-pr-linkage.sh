#!/usr/bin/env bash
# Verify PR Linkage — audit issues for a linked PR (webhook) or pr_numbers
# metadata; flag code-changing tickets with neither. Enforces the PR-tracking rule.
set -uo pipefail

REPO="scotthawes/PSP-latro"
PROJECT="861c17ce-763e-4e89-bfd4-63907034dfbb"
ONLY_OPEN=1

while [[ $# -gt 0 ]]; do
  case "$1" in
    --all) ONLY_OPEN=0 ;;
    --project) PROJECT="$2"; shift ;;
    --repo) REPO="$2"; shift ;;
    -h|--help) echo "Usage: $0 [--all]"; exit 0 ;;
  esac
  shift
done

echo "=== Verify PR Linkage (project=$PROJECT) ==="
# Page through ALL issues — a single `multica issue list` caps at 100
# and would silently skip every issue past the first page.
"$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)/multica-list-all.sh" --project "$PROJECT" --out /tmp/vpl.json

python3 - "$REPO" "$ONLY_OPEN" <<'PY'
import sys, json, subprocess
repo, only_open = sys.argv[1], sys.argv[2] == "1"
try:
    data = json.load(open("/tmp/vpl.json", "")) if False else json.load(open("/tmp/vpl.json"))
except Exception:
    data = []
issues = data.get("issues", data) if isinstance(data, dict) else data
print(f"{'ISSUE':10} {'STATUS':10} {'LINK'} {'META'}  RESULT")
gaps = 0
for i in issues:
    if not isinstance(i, dict):
        continue
    ident = i.get("identifier", ""); status = i.get("status", "")
    if not ident:
        continue
    if only_open and status not in ("in_progress", "in_review", "todo"):
        continue
    linked = False
    try:
        for p in json.loads(subprocess.run(["multica", "issue", "pull-requests", ident,
                                            "--output", "json"], capture_output=True, text=True).stdout
                              ).get("pull_requests", []):
            if p.get("state") in ("open", "merged"):
                linked = True
    except Exception:
        pass
    meta = False
    try:
        md = json.loads(subprocess.run(["multica", "issue", "metadata", "list", ident,
                                        "--output", "json"], capture_output=True, text=True).stdout)
        if isinstance(md, dict) and "pr_numbers" in md:
            meta = True
    except Exception:
        pass
    ok = "OK" if (linked or meta) else "GAP"
    if not (linked or meta):
        gaps += 1
    print(f"{ident:10} {status:10} {'Y' if linked else '-'}   {'Y' if meta else '-'}    {ok}")
print(f"\nGaps (no linked PR, no pr_numbers): {gaps}")
PY
