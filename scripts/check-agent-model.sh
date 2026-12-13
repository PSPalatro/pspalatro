#!/usr/bin/env bash
# Model preflight check — verify configured models are still available
#
# Usage:
#   scripts/check-agent-model.sh
#
# Reads model/small_model from the OpenCode config ($OPENCODE_CONFIG or
# $HOME/.config/opencode/opencode.json) and compares against
# `opencode models` output. A deprecated/removed configured model will
# not appear there, so run this before dispatching agent waves.
#
# Prints JSON {config, configured:{model,small_model}, missing[], status}.
#
# Exit codes:
#   0 — all configured models present
#   1 — at least one configured model missing
#   2 — could not read the config or query `opencode models` (error)

set -euo pipefail

cfg=${OPENCODE_CONFIG:-"$HOME/.config/opencode/opencode.json"}

python3 - "$cfg" <<'PY'
import json
import subprocess
import sys

cfg = sys.argv[1]
try:
    with open(cfg) as f:
        config = json.load(f)
except Exception as e:
    result = {
        "config": cfg,
        "configured": {"model": "", "small_model": ""},
        "missing": [],
        "status": "error",
        "error": f"could not read config: {e}",
    }
    print(json.dumps(result, indent=2, sort_keys=True))
    raise SystemExit(2)

model = config.get("model", "")
small_model = config.get("small_model", "")
configured = {name for name in (model, small_model) if name}

try:
    proc = subprocess.run(
        ["opencode", "models"],
        capture_output=True,
        text=True,
    )
except Exception as e:
    result = {
        "config": cfg,
        "configured": {"model": model, "small_model": small_model},
        "missing": [],
        "status": "error",
        "error": f"opencode models failed: {e}",
    }
    print(json.dumps(result, indent=2, sort_keys=True))
    raise SystemExit(2)

if proc.returncode != 0:
    detail = proc.stderr.strip() or f"exit {proc.returncode}"
    result = {
        "config": cfg,
        "configured": {"model": model, "small_model": small_model},
        "missing": [],
        "status": "error",
        "error": f"opencode models failed: {detail}",
    }
    print(json.dumps(result, indent=2, sort_keys=True))
    raise SystemExit(2)

available = {
    line.strip() for line in proc.stdout.splitlines() if line.strip()
}

missing = sorted(name for name in configured if name not in available)
result = {
    "config": cfg,
    "configured": {"model": model, "small_model": small_model},
    "missing": missing,
    "status": "ok" if not missing else "missing",
}

print(json.dumps(result, indent=2, sort_keys=True))
raise SystemExit(0 if not missing else 1)
PY
