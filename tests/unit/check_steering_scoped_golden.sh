#!/usr/bin/env bash
# check_steering_scoped_golden.sh — the versioning steering names the scoped golden record (#2568).
set -uo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
cd "$ROOT" || exit 2

fails=0
pass=0
ok() { pass=$((pass + 1)); printf '  PASS: %s\n' "$1"; }
bad() { fails=$((fails + 1)); printf '  FAIL: %s\n' "$1"; }

# #2567: the advice must match the data list golden-scope/golden-fast/check-golden-stale
# read. Derive the pair list from golden.json + GOLDEN_ALL_SCREENS rather than restating it.
PAIRS=$(python3 - <<'PY'
import json, re
d = json.load(open('tests/integration/golden/golden.json'))
names = d.get('build_number_screens') or []
m = re.search(r'^GOLDEN_ALL_SCREENS\s*\?=\s*(.+)$', open('Makefile').read(), re.M)
slots = dict(p.split(':', 1) for p in (m.group(1).split() if m else []) if ':' in p)
print(' '.join('%s:%s' % (n, slots[n]) for n in names if n in slots))
PY
)
if [ "$PAIRS" = "menu:0 title:4" ]; then
    ok "golden.json build_number_screens resolves to menu:0 title:4"
else
    bad "golden.json build_number_screens resolved to '$PAIRS'"
fi
grep -Fq "make golden-update GOLDEN_UPDATE_ARGS='--screens \"$PAIRS\"'" AGENTS.md \
    && ok "AGENTS uses the build-number pair list from golden.json" \
    || bad "AGENTS does not use the build-number pair list '$PAIRS' from golden.json"

grep -Fq 'make golden-update GOLDEN_UPDATE_ARGS='"'"'--screens "menu:0 title:4"'"'"'' AGENTS.md \
    && ok "AGENTS names the scoped golden-update command for menu:0 title:4" \
    || bad "AGENTS does not name the scoped golden-update command for menu:0 title:4"
grep -Fq 'tests/integration/golden/README.md' AGENTS.md \
    && ok "AGENTS points at the golden README map/scope" \
    || bad "AGENTS does not point at the golden README"

if ! command -v psp-config >/dev/null 2>&1; then
    echo "  SKIP: scoped golden-update — psp-config is not on PATH (host-only runner)"
else
    OUT="$(make -s golden-update GOLDEN_UPDATE_ARGS='--screens "menu:0 title:4" --print-only' 2>&1)"
    RC=$?
    if [ "$RC" -eq 0 ] && printf '%s' "$OUT" | grep -q 'recording 2 of 25 screens'; then
        ok "the documented scoped command resolves exactly two screens"
    else
        bad "scoped golden-update print-only failed (rc=$RC): $OUT"
    fi
    if printf '%s' "$OUT" | grep -q 'menu:0' && printf '%s' "$OUT" | grep -q 'title:4'; then
        ok "the scoped list names menu:0 and title:4"
    else
        bad "scoped print-only did not list menu:0 and title:4: $OUT"
    fi
fi

printf '\nsteering-scoped-golden: %d passed, %d failed\n' "$pass" "$fails"
[ "$fails" -eq 0 ]
