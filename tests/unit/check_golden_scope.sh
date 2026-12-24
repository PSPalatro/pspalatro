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

case_set "shared infra global" "src/global.h"
[ "$(printf '%s' "$OUT" | wc -w | tr -d ' ')" = "$TOTAL" ] \
    && ok "a global shared-infra header still claims all $TOTAL screens" \
    || bad "src/global.h selected $(printf '%s' "$OUT" | wc -w | tr -d ' ') screens"

case_set "shared infra draw api" "src/draw_api.h"
[ "$(printf '%s' "$OUT" | wc -w | tr -d ' ')" = "$TOTAL" ] \
    && ok "draw_api.h still claims all $TOTAL screens" \
    || bad "src/draw_api.h selected $(printf '%s' "$OUT" | wc -w | tr -d ' ') screens"

case_set "shared infra partial closure" "src/automated_events.c"
[ "$OUT" = "shop:3 runinfo:8 booster:9 booster_hand:14" ] \
    && ok "a shared_infra file claims exactly the screens whose closure reaches it" \
    || bad "src/automated_events.c selected '$OUT'"

case_set "shared infra unreachable closure" "src/archive.c"
[ -z "$OUT" ] && ok "a shared_infra file reached by no screen claims no screen" \
    || bad "src/archive.c selected '$OUT'"

printf 'src/archive.c\n' >"$WORK/changed"
ZERO_REASON=$(bash "$SCOPE" --changed-file "$WORK/changed" 2>&1 >/dev/null)
case "$ZERO_REASON" in
    *"src/archive.c"*"no screen"*"frame closure"*|*"src/archive.c"*"frame closure"*"no screen"*)
        ok "an unreachable shared_infra reason names the file and closure result" ;;
    *) bad "unreachable shared_infra reason was: $ZERO_REASON" ;;
esac

case_set "docs only" "docs/README.md"
[ -z "$OUT" ] && ok "a diff that touches no declared source derives an empty set" \
    || bad "docs-only derived '$OUT'"

# #2567: a changed build number (HEAD's commit count differs from the base)
# claims the screens golden.json names in `build_number_screens`, even when no
# source path is in the diff. Unchanged build number adds nothing.
printf '' > "$WORK/changed"
OUT=$(bash "$SCOPE" --changed-file "$WORK/changed" --base HEAD --quiet)
[ -z "$OUT" ] && ok "an unchanged build number adds no screens" \
    || bad "unchanged build number added '$OUT'"
OUT=$(bash "$SCOPE" --changed-file "$WORK/changed" --base HEAD~1 --quiet)
[ "$OUT" = "menu:0 title:4" ] \
    && ok "a changed build number selects the golden.json build-number screens" \
    || bad "changed build number selected '$OUT'"
printf 'docs/README.md\n' > "$WORK/changed"
OUT=$(bash "$SCOPE" --changed-file "$WORK/changed" --base HEAD~1 --quiet)
[ "$OUT" = "menu:0 title:4" ] \
    && ok "a docs-only diff still selects menu and title when the build number changed" \
    || bad "docs-only diff with changed build number selected '$OUT'"
REASONS=$(bash "$SCOPE" --changed-file "$WORK/changed" --base HEAD~1 2>&1 >/dev/null)
case "$REASONS" in
    *"build number changed"*"menu:0"*|*"menu:0"*"build number changed"*)
        ok "the changed-build-number reason names the screen and reason" ;;
    *) bad "changed-build-number reason was: $REASONS" ;;
esac

case_set "undeclared file" "src/not_a_file_any_screen_declares.c"
[ -z "$OUT" ] && ok "a source no screen declares derives nothing (the closure check names it)" \
    || bad "undeclared file derived '$OUT'"

# #2569: an untracked new file inherits the screens declaring siblings in its
# directory; with no declared sibling it still sweeps every screen.
printf '' > "$WORK/changed"
printf 'src/screen/shop.h\n' > "$WORK/untracked"
OUT=$(bash "$SCOPE" --changed-file "$WORK/changed" --untracked-file "$WORK/untracked" --quiet)
[ "$OUT" = "shop:3 runinfo:8 booster:9 booster_hand:14" ] \
    && ok "a new header inherits its module siblings' screens" \
    || bad "new sibling header selected '$OUT'"
REASONS=$(bash "$SCOPE" --changed-file "$WORK/changed" --untracked-file "$WORK/untracked" 2>&1 >/dev/null)
case "$REASONS" in
    *"src/screen/shop.h"*"inherited"*"src/screen/shop.c"*)
        ok "the new-file reason names the file, sibling and inheritance" ;;
    *) bad "new-file reason did not name file/sibling: $REASONS" ;;
esac

printf 'src/new_module/new.c\n' > "$WORK/untracked"
OUT=$(bash "$SCOPE" --changed-file "$WORK/changed" --untracked-file "$WORK/untracked" --quiet)
[ "$(printf '%s' "$OUT" | wc -w | tr -d ' ')" = "$TOTAL" ] \
    && ok "a new file with no declared sibling still sweeps all $TOTAL screens" \
    || bad "new orphan file selected '$(printf '%s' "$OUT" | wc -w | tr -d ' ') screens'"
REASONS=$(bash "$SCOPE" --changed-file "$WORK/changed" --untracked-file "$WORK/untracked" 2>&1 >/dev/null)
case "$REASONS" in
    *"src/new_module/new.c"*"no declared sibling"*) ok "the orphan sweep names why it widened" ;;
    *) bad "orphan sweep reason missing: $REASONS" ;;
esac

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
