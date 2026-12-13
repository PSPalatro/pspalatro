#!/usr/bin/env bash
# Mutation table for #2109 (test_blinds_draw).
#
# The point of this suite is that it can FAIL. #2109's proof was that making
# game_draw_blind_select() draw nothing left the old suite green; M1 is that
# exact mutation, and it is the row that matters.
#
#   C0  control          unmodified -- must pass
#   M1  draw nothing     #2109's mutation verbatim
#   M2  no early return  the #1334 NULL-root guard removed
#   M3  boss glow gate   the GAME_BLIND_BOSS condition inverted
#   M4  no frame clock   the menu_ticks increment removed
#
# Restore is byte-exact and verified with cmp, so a run that "passes" after a
# leaked mutation cannot be mistaken for a clean result.

set -u
cd "$(dirname "$0")"

TARGET=test_blinds_draw
SRC=../../src/screen/blinds.c
SAVE=$(mktemp -d)

restore() { cp "$SAVE/blinds.c" "$SRC"; }
trap restore EXIT
cp "$SRC" "$SAVE/blinds.c"

# rebuild forces a relink; a stale binary would report the PREVIOUS mutation's
# verdict, which is how a mutation table silently green-lights itself.
build() { rm -f "$TARGET"; make "$TARGET" >/dev/null 2>&1; }
run()   { ./"$TARGET" >/tmp/2109_run.txt 2>&1; echo $?; }

verdict() {
  case "$1" in
    0)   echo "PASS (survived)" ;;
    134) echo "CAUGHT (assert)" ;;
    139) echo "CAUGHT (SIGSEGV)" ;;
    *)   echo "exit=$1" ;;
  esac
}

row() {
  local name="$1" want="$2" rc
  # A build failure is NOT a pass. It used to be: `build || { printf ...; return; }`
  # returned from row() only, so FAILED stayed 0 and the script printed "all four
  # mutations caught" and exited 0 while every row had failed to compile. A table
  # that cannot distinguish "the mutation was caught" from "the harness is broken"
  # is worse than no table.
  if ! build; then
    printf "%-22s BUILD FAILED -- cannot judge this row\n" "$name"
    FAILED=1
    return 0
  fi
  rc=$(run)
  printf "%-22s exit=%-4s %s\n" "$name" "$rc" "$(verdict "$rc")"
  if [ "$want" = "CAUGHT" ] && [ "$rc" = "0" ]; then
    printf "  !! SURVIVOR -- the suite passed with the mutation in place\n"
    FAILED=1
  fi
  if [ "$want" = "PASS" ] && [ "$rc" != "0" ]; then
    printf "  !! control failed -- fix that before reading the rest\n"
    FAILED=1
  fi
}

mutate() { # $1 = python replacement block file
  python3 "$1"
}

FAILED=0
echo "=== #2109 mutation table (test_blinds_draw) ==="

restore
row "C0 control" PASS

# M1 — #2109's own mutation: the screen draws absolutely nothing.
restore
cat >/tmp/m1.py <<'PY'
import pathlib
p = pathlib.Path('../../src/screen/blinds.c')
s = p.read_text()
old = "void game_draw_blind_select() {\n    DEBUG_PRINTF"
new = "void game_draw_blind_select() {\n    return; /* M1 */\n    DEBUG_PRINTF"
assert s.count(old) == 1
p.write_text(s.replace(old, new))
PY
mutate /tmp/m1.py
row "M1 draws nothing" CAUGHT

# M2 — drop the #1334 early return on a NULL tree.
restore
cat >/tmp/m2.py <<'PY'
import pathlib
import re
p = pathlib.Path('../../src/screen/blinds.c')
s = p.read_text()
# Scope to the draw function: ui_update_blind_select (blinds.c:501) has the
# same guard, and mutating that one would not test the draw path.
draw_start = s.index('void game_draw_blind_select()')
head, tail = s[:draw_start], s[draw_start:]
tail, n = re.subn(r'    if \(!root\)\n        return;[^\n]*\n',
                 '    /* M2: guard removed */\n', tail)
assert n == 1, f'M2 anchor matched {n} times inside game_draw_blind_select'
s = head + tail
p.write_text(s)
PY
mutate /tmp/m2.py
row "M2 no NULL-root guard" CAUGHT

# M3 — invert the boss glow gate so the glow fires on every blind.
restore
cat >/tmp/m3.py <<'PY'
import pathlib
p = pathlib.Path('../../src/screen/blinds.c')
s = p.read_text()
old = "if (g_game_state.run.blind == GAME_BLIND_BOSS && g_game_state.boss.current_boss >= 0) {"
new = "if (g_game_state.run.blind != GAME_BLIND_BOSS && g_game_state.boss.current_boss >= 0) { /* M3 */"
assert s.count(old) == 1
p.write_text(s.replace(old, new))
PY
mutate /tmp/m3.py
row "M3 boss glow inverted" CAUGHT

# M4 — stop advancing the frame clock.
restore
cat >/tmp/m4.py <<'PY'
import pathlib
p = pathlib.Path('../../src/screen/blinds.c')
s = p.read_text()
old = "    g_game_state.ui_anim.menu_ticks++; // frame counter for chip animation\n"
assert s.count(old) == 1
p.write_text(s.replace(old, "    /* M4: clock no longer advances */\n"))
PY
mutate /tmp/m4.py
row "M4 clock frozen" CAUGHT

restore
echo "=== restore ==="
if cmp -s "$SAVE/blinds.c" "$SRC"; then
  echo "src/screen/blinds.c identical after restore (cmp clean)"
else
  echo "!! RESTORE FAILED"
  FAILED=1
fi

rm -f /tmp/m1.py /tmp/m2.py /tmp/m3.py /tmp/m4.py
if [ "$FAILED" = "1" ]; then
  echo "=== RESULT: at least one row did not behave as required ==="
  exit 1
fi
echo "=== RESULT: control green, all four mutations caught ==="
exit 0