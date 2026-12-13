#!/usr/bin/env bash
# Assemble Verification Round — pull in_review tickets with a linked PR, emit a
# PASS/FAIL checklist, attach it, and post it to the verification-build issue.
set -uo pipefail

REPO="scotthawes/PSP-latro"
PROJECT="861c17ce-763e-4e89-bfd4-63907034dfbb"
VERIFY="PSP-211"
OUT="verification-round.md"

while [[ $# -gt 0 ]]; do
  case "$1" in
    --project) PROJECT="$2"; shift ;;
    --verify) VERIFY="$2"; shift ;;
    --out) OUT="$2"; shift ;;
    -h|--help) echo "Usage: $0 [--verify PSP-XXX] [--out file.md]"; exit 0 ;;
  esac
  shift
done

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
echo "=== Assemble Verification Round (post to $VERIFY) ==="
# Page through ALL in_review tickets — a single `multica issue list` caps at 100
# and would silently drop tickets past the first page.
"$SCRIPT_DIR/multica-list-all.sh" --status in_review --project "$PROJECT" --out /tmp/ar_issues.json

python3 - "$REPO" "$VERIFY" "$OUT" <<'PY'
import sys, json, subprocess
repo, verify, out = sys.argv[1], sys.argv[2], sys.argv[3]
with open("/tmp/ar_issues.json") as f:
    data = json.load(f)
issues = data.get("issues", data) if isinstance(data, dict) else data
lines = []
for i in issues:
    if not isinstance(i, dict):
        continue
    ident, title = i.get("identifier", ""), i.get("title", "")
    if not ident:
        continue
    prs = subprocess.run(["multica", "issue", "pull-requests", ident, "--output", "json"],
                         capture_output=True, text=True).stdout
    prnums = []
    try:
        for p in json.loads(prs).get("pull_requests", []):
            if p.get("state") in ("open", "merged"):
                prnums.append(str(p.get("number")))
    except Exception:
        pass
    if not prnums:
        meta = subprocess.run(["multica", "issue", "metadata", "list", ident, "--output", "json"],
                              capture_output=True, text=True).stdout
        try:
            md = json.loads(meta)
            if isinstance(md, dict) and "pr_numbers" in md:
                prnums = [x.strip() for x in str(md["pr_numbers"]).split(",") if x.strip()]
        except Exception:
            pass
    prtext = ("PR #" + ", #".join(prnums)) if prnums else "NO PR LINKED"
    lines.append(f"- [ ] **{ident}** — {title}. {prtext}")
checklist = ("# PSP-latro Verification Round\n\n"
             "**Rule:** one binary PASS/FAIL per item. A fail reopens the ticket with the exact symptom.\n\n"
             + "\n".join(lines) + "\n")
with open(out, "w") as f:
    f.write(checklist)
print(checklist)
up = subprocess.run(["multica", "attachment", "upload", out], capture_output=True, text=True).stdout
print("--- attachment ---"); print(up.strip())
subprocess.run(["multica", "issue", "comment", "add", verify, "--content-file", out],
               capture_output=True, text=True)
print(f"Posted checklist to {verify}.")
PY
