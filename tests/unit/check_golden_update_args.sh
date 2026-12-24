#!/usr/bin/env bash
# check_golden_update_args.sh — golden-update must reject ambiguous/incorrect screen lists (#2559).
set -uo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
cd "$ROOT" || exit 2

fails=0; pass=0
ok() { pass=$((pass + 1)); printf '  PASS: %s\n' "$1"; }
bad() { fails=$((fails + 1)); printf '  FAIL: %s\n' "$1"; }
run() {
    OUT="$(bash scripts/golden-update.sh "$@" 2>&1)"; RC=$?
}

run --screens "menu:0" --screens "title:4" --print-only
if [ "$RC" -eq 2 ] && printf '%s' "$OUT" | grep -qi 'passed once'; then
    ok "repeated --screens is refused"
else
    bad "repeated --screens should exit 2 naming 'passed once' (rc=$RC): $OUT"
fi

run --screens "menu:9" --print-only
if [ "$RC" -eq 2 ] && printf '%s' "$OUT" | grep -q 'slot 0'; then
    ok "wrong screen id is refused naming the expected slot"
else
    bad "wrong screen id should exit 2 naming expected slot 0 (rc=$RC): $OUT"
fi

run --screens "not_a_screen:0" --print-only
if [ "$RC" -eq 2 ] && printf '%s' "$OUT" | grep -q 'not_a_screen'; then
    ok "unknown screen name is refused"
else
    bad "unknown screen should exit 2 naming it (rc=$RC): $OUT"
fi

run --all --screens "menu:0" --print-only
if [ "$RC" -eq 2 ] && printf '%s' "$OUT" | grep -qi 'all.*screens\|both'; then
    ok "--all with --screens is refused"
else
    bad "--all plus --screens should exit 2 (rc=$RC): $OUT"
fi

run --screens "menu:0 title:4" --print-only
if [ "$RC" -eq 0 ] && printf '%s' "$OUT" | grep -q 'recording 2 of 25 screens'; then
    ok "valid scoped pair list resolves two screens"
else
    bad "valid --screens 'menu:0 title:4' --print-only failed (rc=$RC): $OUT"
fi
if printf '%s' "$OUT" | grep -q 'menu:0' && printf '%s' "$OUT" | grep -q 'title:4'; then
    ok "valid scoped list prints menu:0 and title:4"
else
    bad "valid scoped list did not print both pairs: $OUT"
fi

printf '\ngolden-update-args: %d passed, %d failed\n' "$pass" "$fails"
[ "$fails" -eq 0 ]
