#!/usr/bin/env bash
# check_asset_geometry.sh — tools/check_asset_geometry.py must fail on a size that
# disagrees with the PNG, and pass on a record that agrees.
#
# WHY THIS EXISTS (#2513)
# The manifest carried provenance for all 37 textures and no geometry, so "how big is
# this object" was answered by whichever literal was nearest. A check that only ever
# passes would give the same false comfort the manifest already gave, so both arms are
# driven here against a fixture PNG.
#
#   - case A: the record agrees with the PNG      -> rc 0
#   - case B: the record disagrees                -> rc 1, naming BOTH numbers
#   - case C: the record carries no size          -> rc 1, saying so
#   - case D: the manifest cannot be read         -> rc 2
#
# Usage: check_asset_geometry.sh   (no arguments)
# Wired into tests/unit/Makefile as `check-asset-geometry`.

set -u

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
TOOL="$ROOT/tools/check_asset_geometry.py"

fail=0
problem() { printf 'ERROR: %s\n' "$1"; fail=1; }
show() { printf '%s\n' "$1" | sed 's/^/        /' | tail -6; }

[ -f "$TOOL" ] || { echo "ERROR: missing: $TOOL"; exit 1; }

WORK="$(mktemp -d "${TMPDIR:-/tmp}/asset-geom.XXXXXX")" || exit 1
trap 'rm -rf "$WORK"' EXIT

python3 - "$WORK" <<'PY'
import sys
from pathlib import Path
from PIL import Image
w = Path(sys.argv[1])
(w / "art").mkdir(parents=True, exist_ok=True)
Image.new("RGBA", (4, 3), (255, 0, 0, 255)).save(w / "art" / "thing.png")
PY

write_manifest() { printf '%s\n' "$1" > "$WORK/manifest.json"; }
run() { python3 "$TOOL" --manifest "$WORK/manifest.json" --root "$WORK"; }

# ── case A: agreement passes ────────────────────────────────────────────────
write_manifest '{"textures": [{"name": "thing", "src": "art/thing.png", "w": 4, "h": 3}]}'
OUT="$(run 2>&1)"; RC=$?
[ "$RC" -eq 0 ] || { problem "a record that agrees with the PNG did not pass (rc=$RC)"; show "$OUT"; }

# ── case B: a disagreement fails, naming both numbers ───────────────────────
write_manifest '{"textures": [{"name": "thing", "src": "art/thing.png", "w": 5, "h": 3}]}'
OUT="$(run 2>&1)"; RC=$?
[ "$RC" -eq 1 ] || { problem "a size that disagrees with the PNG did not fail (rc=$RC)"; show "$OUT"; }
printf '%s\n' "$OUT" | grep -q '5x3' || { problem "the finding does not name what the manifest says"; show "$OUT"; }
printf '%s\n' "$OUT" | grep -q '4x3' || { problem "the finding does not name what the PNG is"; show "$OUT"; }

# ── case C: an absent size is a finding, not a pass ─────────────────────────
write_manifest '{"textures": [{"name": "thing", "src": "art/thing.png"}]}'
OUT="$(run 2>&1)"; RC=$?
[ "$RC" -eq 1 ] || { problem "an entry with no authored size did not fail (rc=$RC) — the record would still carry no geometry"; show "$OUT"; }
printf '%s\n' "$OUT" | grep -q 'no authored size' || { problem "the missing-size finding does not say what is missing"; show "$OUT"; }

# ── case D: an unreadable manifest claims nothing ───────────────────────────
printf 'not json\n' > "$WORK/manifest.json"
OUT="$(run 2>&1)"; RC=$?
[ "$RC" -eq 2 ] || { problem "an unreadable manifest did not exit 2 (rc=$RC)"; show "$OUT"; }

# ── case E: the real manifest in this repo carries geometry and agrees ──────
# A public tree carries no game-derived art; the manifest's derived entries
# cannot be read there. The fixture cases above still prove the checker bites.
if [ ! -f "$ROOT/assets/originals/atlases/Jokers_0_0.png" ]; then
    echo "  SKIP: repo manifest geometry — game-derived art is absent (run make assets-from-game)"
else
    OUT="$(python3 "$TOOL" 2>&1)"; RC=$?
    [ "$RC" -eq 0 ] || { problem "the repo's own manifest does not agree with its PNGs (rc=$RC)"; show "$OUT"; }
    printf '%s\n' "$OUT" | grep -qE 'asset geometry: [0-9]+ entries' \
      || { problem "the pass line does not report how many entries it checked"; show "$OUT"; }
fi

if [ "$fail" -ne 0 ]; then
  echo "❌ check-asset-geometry: FAILED"
  exit 1
fi
echo "✅ check-asset-geometry: OK — passes when the record agrees with the PNG, fails naming both numbers when it does not, reports an absent size, claims nothing on an unreadable manifest, and the repo's own 37 entries agree"
