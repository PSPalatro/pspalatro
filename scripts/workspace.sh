#!/usr/bin/env bash
# Open a worktree workspace in the fleet layout, for any session.
#
# The layout is three tabs, and each one has a job:
#
#   fleet   the worktree the agents run in. Busy is fine; usability is not
#           needed here. This is where prompts go.
#   mine    a single pane kept clean for the operator. Where dispatch.py runs.
#   build   split in two: an interactive shell on top, the long loop (make
#           test, release-gate, a PPSSPP capture) on the bottom. The
#           bottom pane blocks; that is what it is for.
#
# Why a script and not the herdr layout plugins (herdr-spreader,
# herdr-plugin-workspace-manager): both build from source with cargo, which
# this machine does not have. This is the same layout with no toolchain and
# no third-party code, and it encodes the one rule the layout exists to
# enforce -- never --wait in the pane you are using.
#
# Usage:
#   scripts/workspace.sh [worktree-path]     # default: the current directory
#   scripts/workspace.sh --new <branch>     # create a worktree, then open it
#
# Idempotent: an existing tab of the same label is reused, so running it
# twice does not stack tabs.
set -uo pipefail

ROOT="$(git rev-parse --show-toplevel 2>/dev/null)" || {
  echo "workspace: not inside a git repository" >&2
  exit 2
}
HERDR="${HERDR_BIN_PATH:-herdr}"
command -v "$HERDR" >/dev/null 2>&1 || [ -x "$HERDR" ] || {
  echo "workspace: herdr not on PATH" >&2
  exit 2
}

jq_() { python3 -c "import json,sys;d=json.load(sys.stdin);print(eval('d'+sys.argv[1]))" "$1"; }

# ---------------------------------------------------------------- arg parsing
TARGET=""
NEW_BRANCH=""
while [ $# -gt 0 ]; do
  case "$1" in
    --new) NEW_BRANCH="${2:-}"; shift 2 ;;
    -h|--help) sed -n '2,20p' "$0" | sed 's/^# \{0,1\}//'; exit 0 ;;
    *) TARGET="$1"; shift ;;
  esac
done
[ -n "$TARGET" ] || TARGET="$ROOT"

# ------------------------------------------------------- open or make a tree
if [ -n "$NEW_BRANCH" ]; then
  echo "workspace: creating worktree on $NEW_BRANCH"
  out=$("$HERDR" worktree create --cwd "$ROOT" --branch "$NEW_BRANCH" --no-focus 2>&1) || {
    echo "$out" >&2
    exit 1
  }
  TARGET=$(printf '%s' "$out" | jq_ "['result']['worktree']['checkout_path']")
  [ -d "$TARGET" ] || { echo "workspace: could not resolve new worktree path" >&2; exit 1; }
  echo "workspace: created $TARGET"
fi

[ -d "$TARGET" ] || { echo "workspace: no such directory: $TARGET" >&2; exit 2; }

WS=$(printf '%s' "$("$HERDR" workspace list 2>/dev/null)" | python3 -c "
import json,sys
target=sys.argv[1]
d=json.load(sys.stdin)
for w in d.get('result',{}).get('workspaces',[]):
    wt=w.get('worktree') or {}
    if wt.get('checkout_path')==target:
        print(w['workspace_id']); break
" "$TARGET")

if [ -z "$WS" ]; then
  echo "workspace: opening $TARGET as a new workspace"
  out=$("$HERDR" workspace create --cwd "$TARGET" --no-focus 2>&1) || { echo "$out" >&2; exit 1; }
  WS=$(printf '%s' "$out" | jq_ "['result']['workspace']['workspace_id']")
else
  echo "workspace: reusing $WS for $TARGET"
fi

# ---------------------------------------------------------------- the layout
# A tab is found by its label, so re-running is safe.
tab_id() {
  printf '%s' "$("$HERDR" tab list --workspace "$WS" 2>/dev/null)" | python3 -c "
import json,sys
label=sys.argv[1]
for t in json.load(sys.stdin).get('result',{}).get('tabs',[]):
    if t.get('label')==label:
        print(t['tab_id']); break
" "$1"
}

root_pane() {
  printf '%s' "$("$HERDR" tab list --workspace "$WS" 2>/dev/null)" | python3 -c "
import json,sys
tid=sys.argv[1]
for t in json.load(sys.stdin).get('result',{}).get('tabs',[]):
    if t.get('tab_id')==tid:
        print(t.get('active_tab_id') and t['tab_id'] or t['tab_id']); break
" "$1" >/dev/null
}

ensure_tab() {  # label -> tab_id on stdout
  local label="$1" t
  t=$(tab_id "$label")
  if [ -z "$t" ]; then
    t=$(printf '%s' "$("$HERDR" tab create --workspace "$WS" --cwd "$TARGET" --label "$label" --no-focus 2>/dev/null)" \
        | jq_ "['result']['tab']['tab_id']")
    echo "  + $label -> $t"
  else
    echo "  = $label -> $t"
  fi
  echo "$t" | tail -1
}

echo "workspace: tabs"
T_FLEET=$(ensure_tab fleet | tail -1)
T_MINE=$(ensure_tab mine  | tail -1)
T_BUILD=$(ensure_tab build | tail -1)

# build splits into shell + long loop, once.
BUILD_PANES=$(printf '%s' "$("$HERDR" pane list --workspace "$WS" 2>/dev/null)" | python3 -c "
import json,sys
tid=sys.argv[1]
print(sum(1 for p in json.load(sys.stdin).get('result',{}).get('panes',[]) if p.get('tab_id')==tid))
" "$T_BUILD")

if [ "${BUILD_PANES:-0}" -lt 2 ]; then
  # pane split takes no --workspace/--tab: it splits the CALLING pane. So split
  # beside the build tab's own pane, then move the new pane out to the build
  # tab. Herdr re-qualifies the id on move, so the new one is read back from
  # move_result, never from the pre-move value.
  BUILD_ROOT=$(printf '%s' "$("$HERDR" pane list --workspace "$WS" 2>/dev/null)" | python3 -c "
import json,sys
tid=sys.argv[1]
for p in json.load(sys.stdin).get('result',{}).get('panes',[]):
    if p.get('tab_id')==tid:
        print(p['pane_id']); break
" "$T_BUILD")

  if [ -n "$BUILD_ROOT" ]; then
    newp=$(printf '%s' "$("$HERDR" pane split "$BUILD_ROOT" --direction down --cwd "$TARGET" --no-focus 2>/dev/null)" \
           | jq_ "['result']['pane']['pane_id']")
    if [ -n "$newp" ]; then
      moved=$(printf '%s' "$("$HERDR" pane move "$newp" --tab "$T_BUILD" --split down --no-focus 2>/dev/null)" \
              | jq_ "['result']['move_result']['pane']['pane_id']")
      [ -n "$moved" ] || moved="$newp"
      "$HERDR" pane run "$moved" "make test" >/dev/null 2>&1 && \
        echo "  + build/bottom $moved running 'make test'"
    fi
  fi
fi

"$HERDR" tab rename "$T_FLEET" fleet   >/dev/null 2>&1
"$HERDR" tab rename "$T_MINE"  mine    >/dev/null 2>&1
"$HERDR" tab rename "$T_BUILD" build   >/dev/null 2>&1

cat <<EOF

workspace: ready in $WS ($TARGET)

  fleet  $T_FLEET   agents work here; prompts go here
  mine   $T_MINE    keep clean; dispatch.py runs here
  build  $T_BUILD   top = shell, bottom = long loop

  scripts/dispatch.py --execute      # from 'mine'
  herdr agent list                   # check without blocking
  herdr agent read <name> --source recent-unwrapped --lines 60

Never --wait in 'build' or 'mine': --wait belongs in 'fleet', and even
there a throwaway split is better.
EOF
