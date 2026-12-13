#!/usr/bin/env bash
# build-and-launch.sh — build PSP-latro (EBOOT.PBP) and launch it in PPSSPP.
# Reusable by agents/members so the build+launch flow is never hand-rolled.
# No GitHub CI involved. Requires PSPSDK (build) and, for launch, PPSSPP on host.
set -uo pipefail

LAUNCH=1
HEADLESS=0
PPSSPP=""
REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"

while [[ $# -gt 0 ]]; do
  case "$1" in
    --no-launch) LAUNCH=0 ;;
    --headless) HEADLESS=1 ;;
    --ppsspp) PPSSPP="$2"; shift ;;
    -h|--help) echo "Usage: $0 [--no-launch] [--headless] [--ppsspp /path/PPSSPPSDL]"; exit 0 ;;
  esac
  shift
done

cd "$REPO_ROOT"

# 1. PSPSDK on PATH
if ! command -v psp-config >/dev/null 2>&1; then
  if [ -x "$HOME/pspdev/bin/psp-config" ]; then
    export PATH="$HOME/pspdev/bin:$PATH"
  else
    echo "ERROR: PSPSDK not found (psp-config missing and ~/pspdev/bin absent). Install PSPSDK." >&2
    exit 1
  fi
fi
echo "PSPSDK: $(psp-config --version 2>/dev/null || echo present)"

# 2. Build
echo "=== Building EBOOT.PBP ==="
rm -f src/main.d
if ! make EBOOT.PBP; then
  echo "ERROR: make EBOOT.PBP failed" >&2
  exit 1
fi
EBOOT="$REPO_ROOT/EBOOT.PBP"
echo "Built: $EBOOT"

# 3. Launch in PPSSPP
if [[ $LAUNCH -eq 0 ]]; then
  echo "Skipping launch (--no-launch). EBOOT at $EBOOT"
  exit 0
fi

if [ -z "$PPSSPP" ]; then
  PPSSPP="$(command -v PPSSPPSDL || command -v ppsspp || command -v PPSSPP)"
fi
if [ -z "$PPSSPP" ]; then
  echo "WARN: PPSSPP binary not found; cannot launch. EBOOT at $EBOOT" >&2
  exit 0
fi

if [[ $HEADLESS -eq 1 ]]; then
  if command -v xvfb-run >/dev/null 2>&1; then
    echo "=== Launching headless via xvfb ==="
    xvfb-run -a "$PPSSPP" --headless "$EBOOT"
  else
    echo "=== Launching headless (no xvfb) ==="
    "$PPSSPP" --headless "$EBOOT"
  fi
else
  echo "=== Launching PPSSPP (GUI) ==="
  "$PPSSPP" "$EBOOT"
fi
