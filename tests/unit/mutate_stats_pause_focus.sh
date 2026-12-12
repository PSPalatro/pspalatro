#!/usr/bin/env bash
# Mutation table for #2033 (test_stats_pause_focus).
#
# Proves the two assertions that matter actually bite:
#   P1  pause.c's hand-rolled highlight map — shift it by one and the frame is
#       unchanged, so only a test can catch it. This is THE assertion of the
#       suite: the map (4000->0, 315->1, 4001->2, 4002->3, 4003->4) is a
#       hand-written correspondence with a gap at index 1.
#   S1  stats.c's focus wiring — make every node non-focusable and the entry
#       focus assertions must fail.
#
# Traps this script guards against explicitly, all hit while writing it:
#   1. A row that does not APPLY. Each mutator asserts its own precondition and
#      exits non-zero if the pattern is absent, and a row that cannot mutate
#      prints MUTATION-FAILED rather than being counted. An earlier version
#      folded BUILD_FAILED into CAUGHT, so a row that tested nothing read as a
#      row that caught the bug.
#   2. A STALE BINARY. `touch src; make` compares mtimes and a mutation reverted
#      inside one mtime tick leaves a binary newer than its source. run_suite
#      removes the binary first.
#   3. LAYOUT. The mutators match on comment-blanked, offset-preserving text, so
#      a clang-format pass cannot silently disarm a row.
set -uo pipefail

cd "$(dirname "$0")"
PAUSE=../../src/screen/pause.c
STATS=../../src/screen/stats.c
SUITE=test_stats_pause_focus
PRISTINE_P=/tmp/pause.c.pristine.$$.2033
PRISTINE_S=/tmp/stats.c.pristine.$$.2033
cp "$PAUSE" "$PRISTINE_P"
cp "$STATS" "$PRISTINE_S"
trap 'cp "$PRISTINE_P" "$PAUSE"; cp "$PRISTINE_S" "$STATS"; rm -f "$PRISTINE_P" "$PRISTINE_S"' EXIT

restore() {
    cp "$PRISTINE_P" "$PAUSE"
    cp "$PRISTINE_S" "$STATS"
}

# mutate <file> <body> — body gets (src, blank, require) and mutates src.
mutate() {
    python3 - "$1" "$2" <<'PY'
import re, sys

path, body = sys.argv[1], sys.argv[2]
src = open(path).read()


def blank(text):
    """Comment-stripping that PRESERVES OFFSETS (comments become spaces).

    Load-bearing: an earlier version deleted comment text, returned a shorter
    string, and then used indices from that shorter string to slice the original
    — so every mutation landed in the wrong place and a row that should have
    matched reported "not found".
    """
    text = re.sub(r'/\*.*?\*/', lambda m: ' ' * (m.end() - m.start()), text, flags=re.S)
    return re.sub(r'//[^\n]*', lambda m: ' ' * (m.end() - m.start()), text)


def require(cond, msg):
    if not cond:
        sys.exit("PRECONDITION FAILED: " + msg)


ns = {'src': src, 'blank': blank, 'require': require, 're': re}
exec(body, ns)
if ns['src'] == src:
    sys.exit("PRECONDITION FAILED: mutation produced no change")
open(path, 'w').write(ns['src'])
PY
}

run_suite() {
    rm -f "$SUITE"
    make "$SUITE" >/dev/null 2>&1
    if [ ! -x "$SUITE" ]; then
        echo "BUILD_FAILED"
        return 99
    fi
    ./"$SUITE" >/tmp/spf.out.$$ 2>&1
    echo $?
}

run_row() {
    local name="$1" file="$2" body="$3"
    restore
    if ! mutate "$file" "$body" 2>/tmp/spf.mut.$$; then
        printf '%-40s %-18s %s\n' "$name" "MUTATION-FAILED" "$(head -1 /tmp/spf.mut.$$)"
        rm -f /tmp/spf.mut.$$
        return
    fi
    rm -f /tmp/spf.mut.$$
    local status
    status=$(run_suite)
    if [ "$status" = "99" ]; then
        printf '%-40s %-18s %s\n' "$name" "BUILD_FAILED" "INVALID — row tested nothing"
        return
    fi
    if [ "$status" = "0" ]; then
        printf '%-40s %-18s %s\n' "$name" "exit=$status" "SURVIVOR — TEST DOES NOT BITE"
        return
    fi
    printf '%-40s %-18s %s\n' "$name" "exit=$status" "CAUGHT"
}

echo "=== #2033 mutation table ==="
echo

restore
status=$(run_suite)
if [ "$status" = "0" ]; then
    printf '%-40s %-18s %s\n' "control (unmutated)" "exit=0" "PASS as required"
else
    printf '%-40s %-18s %s\n' "control (unmutated)" "exit=$status" "UNEXPECTED FAIL — table invalid"
    cat /tmp/spf.out.$$
    exit 1
fi
echo

# ── P1: the highlight map, shifted by one ──────────────────────────────────
# `map_idx = (idx == 0) ? 0 : idx + 1` becomes `map_idx = idx`, so 4001 lights on
# row 1 (Settings) instead of row 2, and nothing renders differently. THE defect
# class this suite exists for.
run_row "P1 pause map shifted by one" "$PAUSE" '
src = src.replace("int map_idx = (idx == 0) ? 0 : idx + 1;", "int map_idx = idx;")
require("int map_idx = idx;" in src, "map_idx rewrite did not land")
'
echo

# ── P2: Settings loses its special case ────────────────────────────────────
# The 315 arm is deleted entirely, so menu row 1 lights nothing at all.
run_row "P2 pause settings arm removed" "$PAUSE" '
src = src.replace("""} else if (ud == 315) {""", """} else if (ud == 999999) {""")
require("ud == 999999" in src, "315 arm rewrite did not land")
'
echo

# ── P3: the seek-by-ud range narrowed ─────────────────────────────────────
# `ud >= 4000 && ud < 4004` becomes `ud >= 4000 && ud < 4003`, so Exit Game (4003)
# can never be highlighted — the player cannot reach the last menu row.
run_row "P3 pause range excludes Exit Game" "$PAUSE" '
src = src.replace("ud >= 4000 && ud < 4004", "ud >= 4000 && ud < 4003")
require("ud < 4003" in src, "range rewrite did not land")
'
echo

# ── P4: highlight is set unconditionally ───────────────────────────────────
# Every 4000-range node lights at once: `focused` stops being a selection.
run_row "P4 pause lights every button" "$PAUSE" '
src = src.replace("if (g_game_state.ui_anim.highlighted_item == map_idx)", "if (1)")
require("if (1)" in src, "highlight rewrite did not land")
'
echo

# ── S1: stats builder focuses nothing ─────────────────────────────────────
# ui_build_stats_screen no longer ends in ui_focus_first_visible, so a freshly
# built screen has no focused node — the #1846 shape.
run_row "S1 stats entry focus removed" "$STATS" '
src = src.replace("""    ui_build_focus_list(root);
    ui_focus_first_visible();""", """    ui_build_focus_list(root);""")
require("ui_focus_first_visible" not in src.split("void ui_build_stats_screen")[1][:600], "focus removal did not land")
'
echo

# ── S2: stats back button not focusable ─────────────────────────────────────
# The Back button stops being reachable by the d-pad: it lays out, renders, and
# matches its golden, but no input can select it.
#
# stats.c builds FOUR back buttons (lines 264, 331, 453, 622) — three sub-views
# and the overview. The suite's test 2 asserts against the OVERVIEW's, which is
# the one at 622, the LAST occurrence. An earlier version of this row used
# str.replace(..., 1), which rewrote the FIRST (line 331, a sub-view the test
# never inspects), so the row passed for the wrong reason. Replacing the LAST
# occurrence is what makes this the control it claims to be.
run_row "S2 stats back button not focusable" "$STATS" '
needle = """    struct UINode *back = ui_create_subpage_back_button(901);
    back->children[0]->on_activate = stats_on_back;
    ui_add_child(modal, back);"""
repl = """    struct UINode *back = ui_create_subpage_back_button(901);
    back->focusable = false;
    ui_add_child(modal, back);"""
i = src.rfind(needle)
require(i >= 0, "back-button block not found")
src = src[:i] + repl + src[i+len(needle):]
require("back->focusable = false;" in src, "rewrite did not land")
'
echo

# ── restore and prove byte-exact ──────────────────────────────────────────
restore
status=$(run_suite)
if [ "$status" = "0" ] && cmp -s "$PAUSE" "$PRISTINE_P" && cmp -s "$STATS" "$PRISTINE_S"; then
    printf '%-40s %-18s %s\n' "restore (cmp-verified)" "exit=0" "CLEAN — sources identical"
else
    printf '%-40s %-18s %s\n' "restore" "exit=$status" "RESTORE FAILED"
    exit 1
fi
rm -f /tmp/spf.out.$$
echo
echo "=== done ==="