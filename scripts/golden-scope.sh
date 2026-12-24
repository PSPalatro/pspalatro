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
#   --base REF          diff REF..HEAD (default: merge-base with the integration line).
#                       With --changed-file, REF is still used to compare the derived
#                       build number (git rev-list --count HEAD) with REF's (#2567).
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

# #2567: a changed build number (git rev-list --count HEAD vs the base) moves the
# screens that draw the label, even when no source path in the diff does. The
# screens are named once in golden.json (`build_number_screens`).
VERSION_CHANGED=0
BASE_BUILD=""
HEAD_BUILD=""
if [ -n "$BASE" ]; then
    BASE_BUILD=$(git rev-list --count "$BASE" 2>/dev/null) || BASE_BUILD=""
    HEAD_BUILD=$(git rev-list --count HEAD 2>/dev/null) || HEAD_BUILD=""
    if [ -z "$BASE_BUILD" ] || [ -z "$HEAD_BUILD" ]; then
        echo "ERROR: cannot read the build number for base '$BASE' and HEAD." >&2
        exit 2
    fi
    [ "$BASE_BUILD" != "$HEAD_BUILD" ] && VERSION_CHANGED=1
fi

ORDER=$(sed -n 's/^GOLDEN_ALL_SCREENS[[:space:]]*?*=[[:space:]]*//p' Makefile | head -1)
[ -n "$ORDER" ] || { echo "ERROR: GOLDEN_ALL_SCREENS is unreadable in the Makefile." >&2; exit 2; }

CHANGED_LIST="$CHANGED_LIST" UNTRACKED_LIST="$UNTRACKED_LIST" ORDER="$ORDER" CORE="$CORE" QUIET="$QUIET" \
VERSION_CHANGED="$VERSION_CHANGED" BASE_BUILD="$BASE_BUILD" HEAD_BUILD="$HEAD_BUILD" \
python3 - <<'PY'
import json, os, sys

changed = {l.strip() for l in os.environ["CHANGED_LIST"].splitlines() if l.strip()}
untracked = [l.strip() for l in os.environ["UNTRACKED_LIST"].splitlines() if l.strip()]
order = os.environ["ORDER"].split()
core = set(os.environ["CORE"] == "1" and {"menu", "ingame", "shop", "blinds", "cashout"} or ())
quiet = os.environ["QUIET"] == "1"
version_changed = os.environ.get("VERSION_CHANGED") == "1"
base_build = os.environ.get("BASE_BUILD", "")
head_build = os.environ.get("HEAD_BUILD", "")

# #2602: one closure view. The fixture checker owns include/source reachability,
# so the scope cannot drift into a second definition of "reaches".
sys.path.insert(0, os.path.join(os.getcwd(), "tests", "unit"))
try:
    import check_golden_fixtures as closure
except Exception as exc:  # pragma: no cover - a broken checkout must refuse
    print("ERROR: cannot load tests/unit/check_golden_fixtures.py: %s" % exc, file=sys.stderr)
    sys.exit(2)

doc = json.load(open("tests/integration/golden/golden.json"))
screens = doc["screens"] if isinstance(doc, dict) and "screens" in doc else doc[0]["screens"]
shared = set(doc.get("shared_infra") or []) if isinstance(doc, dict) else set()
build_screens = set(doc.get("build_number_screens") or []) if isinstance(doc, dict) else set()

changed_headers = {f for f in changed if f.endswith(".h")}
changed_code = changed - changed_headers

def say(msg):
    if not quiet:
        print("golden-scope: " + msg, file=sys.stderr)

# #2569: a new file inherits the screens that declare its module's siblings in
# the same directory; a new file with no declared sibling keeps the full sweep.
declared_by = {}
for name, info in screens.items():
    for src in ((info or {}).get("sources") or []):
        declared_by.setdefault(src, set()).add(name)
untracked_owners = {}
orphans = []
for f in untracked:
    directory = os.path.dirname(f)
    stem = os.path.splitext(os.path.basename(f))[0]
    siblings = sorted(src for src in declared_by
                      if os.path.dirname(src) == directory
                      and os.path.splitext(os.path.basename(src))[0] == stem)
    if not siblings:
        orphans.append(f)
        continue
    owners = set()
    for src in siblings:
        owners |= declared_by[src]
    untracked_owners[f] = (owners, siblings)
    say("%s inherited from sibling module file(s) %s: %s" %
        (f, ", ".join(siblings), ", ".join(p for p in order if p.split(":")[0] in owners)))
if orphans:
    say("untracked source: %s — all screens (no declared sibling)" % ", ".join(orphans))
    print(" ".join(order))
    sys.exit(0)

# A shared file claims the screens whose frame closure reaches it (#2602).
# A zero-owner shared file claims nothing; genuinely global headers
# (global.h, draw_api.h) still resolve to all 25 through the include closure.
shared_hits = {}
for f in sorted(shared & changed):
    owners = closure.screens_reaching(screens, f)
    if not owners:
        say("%s is shared_infra but reached by no screen's frame closure — claims no screens" % f)
        continue
    for name in owners:
        shared_hits.setdefault(name, []).append(f)
    say("%s shared_infra reached by frame closure: %s" % (", ".join(
        p for p in order if p.split(":")[0] in owners), f))

want = []
for pair in order:
    name = pair.split(":")[0]
    declared = set(screens[name].get("sources", []))
    hits = sorted((declared & changed_code) - shared)
    header_hits = sorted((closure.include_closure(declared) & changed_headers) - shared)
    shared_files = sorted(shared_hits.get(name, []))
    inherited = sorted(f for f, (owners, _sibs) in untracked_owners.items() if name in owners)
    version_hit = version_changed and name in build_screens
    if hits or header_hits or shared_files or inherited or version_hit:
        want.append(pair)
        if hits or header_hits:
            say("%s declared source(s) changed: %s" % (pair, ", ".join(hits + header_hits)))
        if shared_files:
            say("%s shared_infra reached by frame closure: %s" % (pair, ", ".join(shared_files)))
        if inherited:
            say("%s new file inherited via sibling module: %s" % (pair, ", ".join(inherited)))
        if version_hit:
            say("%s build number changed (%s -> %s) — its frame draws the version label"
                % (pair, base_build, head_build))
    elif name in core:
        want.append(pair)
        say("%s core set (compare backstop)" % pair)

if not want:
    say("no screen's declared source changed — 0 screens")
print(" ".join(want))
PY
