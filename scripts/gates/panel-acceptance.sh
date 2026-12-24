#!/usr/bin/env bash
# panel-acceptance.sh — the panel system's acceptance pass in one command (#2555).
#
# Runs the panel suite (overflow, registry, bands, locks against the real tree)
# and reports the golden baseline state: a stale/frozen baseline is reported
# explicitly and is NEVER green; an unreadable golden state is could-not-audit;
# a clean live baseline is reported as clean. No per-screen golden re-record
# runs here.
#
# Environment overrides exist for the hermetic control:
#   PANEL_ACCEPTANCE_BUILD, PANEL_ACCEPTANCE_RUN, PANEL_ACCEPTANCE_GOLDEN

set -uo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
cd "$ROOT" || exit 2

BUILD_CMD="${PANEL_ACCEPTANCE_BUILD:-make -C tests/unit test_panel}"
RUN_CMD="${PANEL_ACCEPTANCE_RUN:-tests/unit/test_panel}"
GOLDEN_CMD="${PANEL_ACCEPTANCE_GOLDEN:-python3 scripts/check-golden-stale.py --all}"

echo "== panel acceptance: overflow / registry / bands / locks =="
if ! bash -c "$BUILD_CMD"; then
    echo "panel-acceptance: FAIL — panel suite did not build"
    exit 1
fi
if ! bash -c "$RUN_CMD"; then
    echo "panel-acceptance: FAIL — panel acceptance checks failed"
    exit 1
fi

echo "== golden baseline =="
rc=0
out="$(bash -c "$GOLDEN_CMD" 2>&1)" || rc=$?
case "$rc" in
    0)
        printf '%s\n' "$out" | tail -3
        echo "GOLDEN: CLEAN — live pixel baseline"
        ;;
    5)
        printf '%s\n' "$out" | tail -3
        echo "GOLDEN: FROZEN / KNOWN-STALE (#2585) — explicit deferral, NOT GREEN"
        echo "        the route back is a deliberate all-25 refresh, not per-screen re-records"
        ;;
    *)
        printf '%s\n' "$out" | tail -10
        echo "GOLDEN: COULD-NOT-AUDIT (rc=$rc) — incomplete, not green"
        echo "panel-acceptance: COULD-NOT-AUDIT"
        exit 2
        ;;
esac

echo "panel-acceptance: OK — panel checks pass; golden tier reported above"
exit 0
