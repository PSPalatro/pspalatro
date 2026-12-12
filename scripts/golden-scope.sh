#!/usr/bin/env bash
# golden-scope.sh — the screens a changed-file list can move (#2566).
#
# ONE RULE, TWO CALLERS. The compare path (scripts/golden-fast.sh) and the record
# path (scripts/golden-update.sh) ask the same question; this script is the answer
# they share. A difference the compare path needs is `--core`: the always-run
# backstop covers the map's blind spots there, while the record path must NOT add
# it — re-recording a screen whose frame did not move churns a good anchor.
#
# usage: golden-scope.sh [--base <ref>] [--changed-file <f>] [--untracked-file <f>]
#                        [--core] [--quiet]
#
#   --base REF          diff REF..HEAD (default: merge-base with the integration line)
#   --changed-file F    read the changed paths from F instead of git (fixtures, tests)
#   --untracked-file F  read the untracked source paths from F (default: git status)
#   --core              add the compare path's core five
#   --quiet             no reasons on stderr
#
# stdout: the `name:id` pairs in GOLDEN_ALL_SCREENS order, space-separated.
# stderr: one `golden-scope:` line per screen (or per widening) saying why.
# exit:   0 derived (possibly empty), 2 cannot derive (no ref, no map, no order).
set -uo pipefail

ROOT=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
cd "$ROOT" || exit 2

. "$ROOT/scripts/lib/mainline.sh" \
    || { echo "ERROR: cannot source scripts/lib/mainline.sh" >&2; exit 2; }
. "$ROOT/scripts/lib/golden-record.sh" \
    || { echo "ERROR: cannot source scripts/lib/golden-record.sh" >&2; exit 2; }

BASE=""
CHANGED_FILE=""
UNTRACKED_FILE=""
CORE=0
QUIET=0
while [ $# -gt 0 ]; do
    case "$1" in
        --base) BASE="${2:-}"; shift 2 ;;
        --changed-file) CHANGED_FILE="${2:-}"; shift 2 ;;
        --untracked-file) UNTRACKED_FILE="${2:-}"; shift 2 ;;
        --core) CORE=1; shift ;;
        --quiet) QUIET=1; shift ;;
        -h | --help)
            sed -n '2,24p' "${BASH_SOURCE[0]}" | sed 's/^# \{0,1\}//'
            exit 0
            ;;
        *)
            echo "usage: golden-scope.sh [--base <ref>] [--changed-file <f>] [--untracked-file <f>] [--core] [--quiet]" >&2
            exit 2
            ;;
    esac
done

# #2617: the map is this script's input. Deriving a scope needs golden.json (the
# `sources` lists), not the frames — so a map-only tree derives, while an absent
# map refuses here with the state report instead of a Python traceback (#2617
# review). The caller that then COMPARES (golden-fast) refuses map-only on its own.
golden_require_map "golden-scope" || exit $?

if [ -n "$CHANGED_FILE" ]; then
    CHANGED_LIST=$(cat "$CHANGED_FILE")
else
    if [ -z "$BASE" ]; then
        MAINLINE=$(mainline_integration_record 2>/dev/null | {
            read -r state _ full _ || true
            [ "$state" = "OK" ] && echo "$full"
        })
        BASE=$(git merge-base HEAD "$MAINLINE" 2>/dev/null) || BASE=""
        if [ -z "$BASE" ]; then
            echo "ERROR: no integration ref or no merge-base — run 'git fetch github', or pass --base." >&2
            exit 2
        fi
    fi
    CHANGED_LIST=$(git diff --name-only "$BASE"..HEAD 2>/dev/null) || {
        echo "ERROR: cannot diff $BASE..HEAD — refusing to guess the screen scope." >&2
        exit 2
    }
    # The working tree counts too: an edit in flight is what a record run is for.
    CHANGED_LIST="$CHANGED_LIST
$(git diff --name-only HEAD 2>/dev/null || true)"
fi

if [ -n "$UNTRACKED_FILE" ]; then
    UNTRACKED_LIST=$(cat "$UNTRACKED_FILE")
elif [ -z "$CHANGED_FILE" ]; then
    UNTRACKED_LIST=$(git ls-files --others --exclude-standard -- src/ | grep -E '\.(c|h)$' || true)
else
    UNTRACKED_LIST=""
fi

ORDER=$(sed -n 's/^GOLDEN_ALL_SCREENS[[:space:]]*?*=[[:space:]]*//p' Makefile | head -1)
[ -n "$ORDER" ] || { echo "ERROR: GOLDEN_ALL_SCREENS is unreadable in the Makefile." >&2; exit 2; }

CHANGED_LIST="$CHANGED_LIST" UNTRACKED_LIST="$UNTRACKED_LIST" ORDER="$ORDER" CORE="$CORE" QUIET="$QUIET" \
python3 - <<'PY'
import json, os, re, sys

changed = {l.strip() for l in os.environ["CHANGED_LIST"].splitlines() if l.strip()}
untracked = [l.strip() for l in os.environ["UNTRACKED_LIST"].splitlines() if l.strip()]
order = os.environ["ORDER"].split()
core = set(os.environ["CORE"] == "1" and {"menu", "ingame", "shop", "blinds", "cashout"} or ())
quiet = os.environ["QUIET"] == "1"

doc = json.load(open("tests/integration/golden/golden.json"))
screens = doc["screens"] if isinstance(doc, dict) and "screens" in doc else doc[0]["screens"]
shared = set(doc.get("shared_infra") or []) if isinstance(doc, dict) else set()

# A header's scope is its include closure (#2583). shared_infra still names headers
# because the fixture checker needs every reached file in a bucket; the scope reads a
# header through the declared sources that include it, so a panel change compares the
# screens that read the panel rather than all 25.
def expand(roots):
    seen = set()
    stack = [p for p in roots]
    while stack:
        p = stack.pop()
        if not p or p in seen or not os.path.exists(p):
            continue
        seen.add(p)
        try:
            text = open(p, encoding="utf-8", errors="ignore").read()
        except OSError:
            continue
        for line in text.splitlines():
            m = re.match(r'\s*#\s*include\s+"([^"]+)"', line)
            if not m:
                continue
            cand = os.path.normpath(os.path.join(os.path.dirname(p), m.group(1)))
            if not os.path.exists(cand):
                cand = os.path.normpath(os.path.join("src", m.group(1)))
            if os.path.exists(cand):
                stack.append(cand)
    return seen

changed_headers = {f for f in changed if f.endswith(".h")}
changed_code = changed - changed_headers

def say(msg):
    if not quiet:
        print("golden-scope: " + msg, file=sys.stderr)

widen = None
hit = sorted(shared & changed_code)  # a shared .c widens; a header is expanded below
if hit:
    widen = ("shared infra: " + ", ".join(hit), "all screens")
elif untracked:
    widen = ("untracked source: " + ", ".join(untracked), "all screens")

if widen:
    say("%s — %s (every screen can move)" % (widen[1], widen[0]))
    print(" ".join(order))
    sys.exit(0)

want = []
for pair in order:
    name = pair.split(":")[0]
    declared = set(screens[name].get("sources", []))
    hits = sorted(declared & changed_code)
    header_hits = sorted(expand(declared) & changed_headers)
    if hits or header_hits:
        want.append(pair)
        say("%s declared source(s) changed: %s" % (pair, ", ".join(hits + header_hits)))
    elif name in core:
        want.append(pair)
        say("%s core set (compare backstop)" % pair)

if not want:
    say("no screen's declared source changed — 0 screens")
print(" ".join(want))
PY
