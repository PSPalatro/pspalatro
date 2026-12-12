#!/usr/bin/env bash
# check_golden_scope.sh — the record path's derivation (#2566).
#
# golden-scope.sh is the one rule both golden paths read. It is pure (a changed-file
# list in, pairs out), so its answers can be pinned here without git or an emulator.
# The cases that matter are the four ways a set is chosen, plus the one the ticket
# calls out: an empty set is empty, not "all screens".
set -uo pipefail

ROOT=$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)
cd "$ROOT" || exit 2

# #2617 prototype: without the map there is nothing to derive from. (Map-only is
# enough — this check judges the map, not pixels — so it keeps running there.)
. "$ROOT/scripts/lib/golden-record.sh"
if [ "$(golden_record_state)" = "absent" ]; then
    golden_record_report "check-golden-scope"
    exit "$GOLDEN_NOT_RECORDED_RC"
fi

SCOPE=scripts/golden-scope.sh
WORK=$(mktemp -d)
trap 'rm -rf "$WORK"' EXIT

pass=0
fail=0
ok() { pass=$((pass + 1)); printf '  PASS: %s\n' "$1"; }
bad() { fail=$((fail + 1)); printf '  FAIL: %s\n' "$1"; }

TOTAL=$(python3 -c "import json;d=json.load(open('tests/integration/golden/golden.json'));print(len(d['screens']))")

case_set() { # $1 = name, $2 = changed list body, rest = extra args
    local name="$1" body="$2"
    shift 2
    printf '%s\n' "$body" >"$WORK/changed"
    OUT=$(bash "$SCOPE" --changed-file "$WORK/changed" --quiet "$@")
}

case_set "a screen source" "src/screen/shop.c"
[ "$OUT" = "shop:3 runinfo:8 booster:9 booster_hand:14" ] \
    && ok "a declared source selects the screens that declare it" \
    || bad "shop.c selected '$OUT'"

case_set "no core backstop" "src/screen/shop.c"
case " $OUT " in
    *" blinds:1 "* | *" ingame:2 "* | *" cashout:7 "*) bad "the record path added a core screen: $OUT" ;;
    *) ok "no core-set backstop on the record path" ;;
esac

case_set "core on request" "src/screen/shop.c" --core
case " $OUT " in
    *" blinds:1 "* | *" ingame:2 "*) ok "--core adds the compare path's backstop when asked" ;;
    *) bad "--core did not add the core set: $OUT" ;;
esac

case_set "shared infra" "src/ui.h"
[ "$(printf '%s' "$OUT" | wc -w | tr -d ' ')" = "$TOTAL" ] \
    && ok "a shared-infra change widens to all $TOTAL screens" \
    || bad "src/ui.h selected $(printf '%s' "$OUT" | wc -w | tr -d ' ') screens"

case_set "docs only" "docs/README.md"
[ -z "$OUT" ] && ok "a diff that touches no declared source derives an empty set" \
    || bad "docs-only derived '$OUT'"

case_set "undeclared file" "src/not_a_file_any_screen_declares.c"
[ -z "$OUT" ] && ok "a source no screen declares derives nothing (the closure check names it)" \
    || bad "undeclared file derived '$OUT'"

# The reasons are the other half of the contract: a scoped run must say why.
printf 'src/screen/shop.c\n' >"$WORK/changed"
REASONS=$(bash "$SCOPE" --changed-file "$WORK/changed" 2>&1 >/dev/null)
case "$REASONS" in
    *"shop:3 declared source(s) changed: src/screen/shop.c"*) ok "the derived set says why" ;;
    *) bad "no reason line for shop:3: $REASONS" ;;
esac

echo ""
echo "=== $((pass + fail)) checks: $pass passed, $fail failed ==="
[ "$fail" -eq 0 ]
