#!/usr/bin/env bash
# multica-list-all.sh — Page through `multica issue list` until every matching
# issue is fetched, then emit a single combined JSON document.
#
# WHY THIS EXISTS
#   `multica issue list` defaults to 50 results and caps at 100 per request
#   (see `multica issue list --help`: --limit default 50; --offset for paging).
#   Any sweep that issues a single call silently drops every row past the cap.
#   During 2026-08-21 triage a single call reported "50 issues" when 218 existed.
#   Every board sweep (Board drain, GitHub sync, Pipeline health stale-sweep,
#   Verification Round Assembler) MUST page.
#
# USAGE
#   multica-list-all.sh [--out FILE] [--limit N] <same args as `multica issue list`>
#
#   --out FILE   Write the combined {"issues":[...]} JSON to FILE instead of stdout.
#   --limit N    Per-page size. Clamped to the API maximum of 100. Default 100.
#   All other args (--project, --status, --assignee, --label, --sort, ...) are
#   passed straight through to `multica issue list`.
#
# OUTPUT
#   A single JSON object: {"issues": [ ...every row across all pages... ]}.
#   This matches what consumers already parse (data.get("issues", data)).
#
# EXAMPLES
#   # Full board sweep (the thing single calls get wrong):
#   multica-list-all.sh --out /tmp/all.json
#   # Just the in_review tickets for a project:
#   multica-list-all.sh --status in_review --project "$PROJECT" --out /tmp/x.json
#
# The helper owns --limit (clamped to 100) and --offset (auto-incremented).
# It stops when a page returns fewer rows than the page size (i.e. the last page).

set -uo pipefail

OUT=""
LIMIT=100
# Pass-through args for `multica issue list` (everything except our own flags).
PASSTHRU=()
while [[ $# -gt 0 ]]; do
  case "$1" in
    --out)   OUT="$2"; shift 2 ;;
    --limit) LIMIT="$2"; shift 2 ;;
    *)       PASSTHRU+=("$1"); shift ;;
  esac
done

# Clamp the per-page size to the API maximum (100).
if (( LIMIT > 100 )); then LIMIT=100; fi
if (( LIMIT < 1 ));  then LIMIT=1;  fi

WORK=$(mktemp -d)
trap 'rm -rf "$WORK"' EXIT

OFFSET=0
TOTAL=0
IDX=0
while :; do
  PF="$WORK/page.$IDX.json"
  if ! multica issue list "${PASSTHRU[@]}" --limit "$LIMIT" --offset "$OFFSET" --output json > "$PF" 2>/dev/null; then
    # Non-zero exit from the CLI: stop paging, keep what we already have.
    rm -f "$PF"
    break
  fi

  # Normalize the page to a bare JSON array of issues so concatenation is uniform.
  python3 - "$PF" <<'PY'
import sys, json
p = sys.argv[1]
try:
    d = json.load(open(p))
except Exception:
    d = {}
issues = d.get("issues", d) if isinstance(d, dict) else d
if not isinstance(issues, list):
    issues = []
json.dump(issues, open(p, "w"))
PY

  COUNT=$(python3 -c 'import sys,json; print(len(json.load(open(sys.argv[1]))))' "$PF")
  TOTAL=$((TOTAL + COUNT))
  OFFSET=$((OFFSET + LIMIT))
  IDX=$((IDX + 1))

  # A short page means we've reached the end.
  (( COUNT < LIMIT )) && break
done

# Combine every page into one {"issues":[...]} document.
if [[ -n "$OUT" ]]; then
  python3 - "$WORK" "$OUT" "$TOTAL" "$IDX" <<'PY'
import sys, json, glob, os
work, out = sys.argv[1], sys.argv[2]
total, pages = int(sys.argv[3]), int(sys.argv[4])
all_issues = []
for pf in sorted(glob.glob(os.path.join(work, "page.*.json"))):
    all_issues.extend(json.load(open(pf)))
json.dump({"issues": all_issues}, open(out, "w"), indent=2)
print(f"Fetched {len(all_issues)} issue(s) across {pages} page(s).", file=sys.stderr)
PY
else
  python3 - "$WORK" <<'PY'
import sys, json, glob, os
work = sys.argv[1]
all_issues = []
for pf in sorted(glob.glob(os.path.join(work, "page.*.json"))):
    all_issues.extend(json.load(open(pf)))
json.dump({"issues": all_issues}, sys.stdout, indent=2)
PY
fi
