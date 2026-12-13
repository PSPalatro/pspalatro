#!/usr/bin/env bash
# Triage to Clarity Standard — scaffold an issue to the Problem / Scope /
# Out-of-scope / Investigation / Acceptance / References template. Dry-run prints
# the draft; --apply writes it via multica issue update.
set -uo pipefail

APPLY=0
ID=""

while [[ $# -gt 0 ]]; do
  case "$1" in
    --apply) APPLY=1 ;;
    --id) ID="$2"; shift ;;
    -h|--help) echo "Usage: $0 --id PSP-XXX [--apply]"; exit 0 ;;
  esac
  shift
done

[ -z "$ID" ] && { echo "ERROR: pass --id PSP-XXX"; exit 1; }

multica issue get "$ID" --output json > /tmp/tc.json 2>/dev/null

python3 - "$ID" "$APPLY" <<'PY'
import sys, json, subprocess
ident, apply = sys.argv[1], sys.argv[2] == "1"
d = json.load(open("/tmp/tc.json"))
title = d.get("title", "")
desc = d.get("description", "") or ""
secs = ["## Problem", "## Scope", "## Out of scope", "## Investigation",
        "## Acceptance", "## References"]
present = {s: (s.lower() in desc.lower()) for s in secs}
missing = [s for s, v in present.items() if not v]
raw = desc.strip()
if raw.lower().startswith("## problem"):
    prob = raw
else:
    prob = "## Problem\n" + (raw or "TODO: describe the observable symptom.")
draft = (
    f"{prob}\n\n"
    "## Scope\nTODO: exactly what to change.\n\n"
    "## Out of scope\nDo NOT modify Balatro V0.11/, src/main.c, or build targets.\n\n"
    "## Investigation\nTODO: root-cause hints / files to look at.\n\n"
    "## Acceptance\nTODO: testable criteria + how to verify on-device (PPSSPP/PSP).\n\n"
    "## References\nTODO: related issues, PRs, Balatro V0.11 comparison.\n"
)
if apply:
    with open("/tmp/tc_draft.md", "w") as f:
        f.write(draft)
    r = subprocess.run(["multica", "issue", "update", ident, "--description-file", "/tmp/tc_draft.md"],
                      capture_output=True, text=True)
    print(f"Applied draft to {ident}: {(r.stdout or r.stderr).strip()}")
else:
    print(f"### DRAFT for {ident} ({title})")
    print(f"Missing sections: {missing or 'none (already conforms)'}")
    print("---")
    print(draft)
    print("--- re-run with --apply to write this draft")
PY
