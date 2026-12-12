#!/usr/bin/env bash
# Mutation table for test_shop_focus (#2062).
# Each mutation edits src/screen/shop.c, forces a FULL rebuild of the suite
# (shop.c is a static TU; a partial rebuild keeps the old object — see #2077),
# runs it, and requires the run to FAIL. Restores from a pristine copy and
# cmp-verifies the restore.
set -u
cd "$(dirname "$0")" || exit 1

SRC=../../src/screen/shop.c
BAK=$(mktemp)
SUITE=test_shop_focus
cp "$SRC" "$BAK"

run_suite() {
  # A BUILD failure must never be counted as a kill: if the mutated tree does
  # not compile, ./$SUITE is a stale binary (or absent) and "rc != 0" would be
  # the linker talking, not the assertion. Rebuild errors are reported as their
  # own verdict.
  rm -f "$SUITE"
  if ! make "$SUITE" >/tmp/shfocus.build 2>&1; then
    echo "BUILDFAIL"
    return
  fi
  ./"$SUITE" >/tmp/shfocus.out 2>&1
  echo $?
}

mutate() { # name, sed-expr
  local name="$1" expr="$2" rc
  cp "$BAK" "$SRC"
  python3 - "$SRC" "$expr" <<'PY'
import sys
path, expr = sys.argv[1], sys.argv[2]
old, new = expr.split("||")
s = open(path).read()
assert s.count(old) >= 1, "mutation anchor not found: " + old
# replace only the FIRST occurrence unless the anchor is meant to be global
s = s.replace(old, new, 1)
open(path, "w").write(s)
PY
  if cmp -s "$BAK" "$SRC"; then
    echo "MUTATION-NOOP  $name — the edit changed nothing; the anchor did not apply"
    return
  fi
  rc=$(run_suite)
  if [ "$rc" = "BUILDFAIL" ]; then
    echo "BUILDFAIL    $name — the mutation does not compile, so nothing was proved: $(grep -m1 -i 'error' /tmp/shfocus.build | sed 's/^ *//')"
  elif [ "$rc" -gt 128 ]; then
    # A crash is a kill, but it is NOT the assertion biting: the suite died
    # before it could report. Recorded as its own verdict so the table cannot
    # claim more than it proved.
    echo "crashed      $name — rc=$rc (signal $((rc - 128))): the suite died rather than reporting; real breakage, but not this assertion"
  elif [ "$rc" -eq 0 ]; then
    echo "SURVIVED     $name — suite still passed (rc=0): the assertion does not bite"
  else
    echo "killed       $name — rc=$rc: $(grep -m1 'FAIL' /tmp/shfocus.out | sed 's/^ *//')"
  fi
  cp "$BAK" "$SRC"
  cmp -s "$BAK" "$SRC" && echo "              restored+cmp-verified" || echo "              RESTORE FAILED"
}

# Exchange two whole blocks in place, keeping everything around them. Needed
# where a one-token edit will not do: swapping which button is added to the
# column first means moving the two construction blocks (shop.c:1206-1243 and
# :1246-1271), because `rb` does not exist yet at the point `nb` is added and a
# single-line rewrite cannot compile.
swap_blocks() { # name, marker-a, marker-b
  local name="$1" a="$2" b="$3" rc
  cp "$BAK" "$SRC"
  python3 - "$SRC" "$a" "$b" <<'PY'
import sys
path, a, b = sys.argv[1], sys.argv[2], sys.argv[3]
s = open(path).read()
ia, ib = s.index(a), s.index(b)
assert ia < ib, "swap_blocks expects the first marker to precede the second"
# a's block runs from its marker to just before b's marker (inclusive of the
# trailing "}" line), and b's block runs to its own closing "}" line.
mid = s[ia:ib]
# the end of b's block is the first "}\n" at or after ib that closes at the
# same indentation as b's marker line
indent = len(s[:ib].split("\n")[-1]) - len(s[:ib].split("\n")[-1].lstrip())
close = "\n" + " " * indent + "}"
j = s.index(close, ib) + len(close)
block_a, block_b = mid, s[ib:j]
open(path, "w").write(s[:ia] + block_b + block_a + s[j:])
PY
  rc=$(run_suite)
  if [ "$rc" = "BUILDFAIL" ]; then
    echo "BUILDFAIL    $name — does not compile: $(grep -m1 -i 'error' /tmp/shfocus.build | sed 's/^ *//')"
  elif [ "$rc" -gt 128 ]; then
    echo "crashed      $name — rc=$rc (signal $((rc - 128)))"
  elif [ "$rc" -eq 0 ]; then
    echo "SURVIVED     $name — suite still passed (rc=0): the assertion does not bite"
  else
    echo "killed       $name — rc=$rc: $(grep -m1 'FAIL' /tmp/shfocus.out | sed 's/^ *//')"
  fi
  cp "$BAK" "$SRC"
  cmp -s "$BAK" "$SRC" && echo "              restored+cmp-verified" || echo "              RESTORE FAILED"
}

echo "=== baseline ==="
rc=$(run_suite)
echo "baseline rc=$rc $([ "$rc" -eq 0 ] && echo '(passes)' || echo '(FAILS — fix before mutating)')"
echo
echo "=== mutations ==="

# Control. Every verdict below is "the suite failed", so a suite that failed for
# an unrelated reason — a broken harness, a stale object — would be
# indistinguishable from a real kill. This row mutates the TEST's own expectation
# and must be reported as a kill; if it is not, no other row means anything.
cp "$SRC" /tmp/shfocus.src.probe
cp test_shop_focus.c /tmp/shfocus.suite.probe
python3 - <<'PY'
s = open("test_shop_focus.c").read()
old = 'CHECK(ui_focus_count() == 2,'
new = 'CHECK(ui_focus_count() == 99,'
assert s.count(old) == 1
open("test_shop_focus.c", "w").write(s.replace(old, new, 1))
PY
rc=$(run_suite)
if [ "$rc" = "1" ]; then
  echo "killed       CONTROL (test's own expectation broken) — the harness reports failures at all"
else
  echo "CONTROL-BROKEN rc=$rc — the harness does not report failures; NO ROW BELOW PROVES ANYTHING"
fi
cp /tmp/shfocus.suite.probe test_shop_focus.c
cmp -s /tmp/shfocus.suite.probe test_shop_focus.c && echo "              restored+cmp-verified" || echo "              RESTORE FAILED"
rm -f /tmp/shfocus.src.probe /tmp/shfocus.suite.probe
echo

mutate "focusable=false on the Next Round button (shop.c:1240)" \
  'nb->focusable = true;||nb->focusable = false;'
mutate "focusable=false on the Reroll button (shop.c:1268)" \
  'rb->focusable = true;||rb->focusable = false;'
swap_blocks "button order swapped: Reroll built and added to the column first" \
  'struct UINode *nb = ui_create(UI_BUTTON);' 'struct UINode *rb = ui_create(UI_BUTTON);'
mutate "id 431 not assigned to the consumable zone" \
  'ui_set_id(consumable_zone, 431);||ui_set_id(consumable_zone, 0);'
mutate "id 431 reused on the booster bay (collision with another family)" \
  'ui_set_id(bbay_o, 204);||ui_set_id(bbay_o, 431);'
# The 150/431 collisions are recorded separately below: a duplicate id on a
# node that ui_find_by_id() also hashes corrupts the chain and the suite dies on
# SIGSEGV before it can report. That is a real finding about the failure mode,
# but it is NOT this assertion biting, so it gets its own row rather than being
# counted as a kill.
mutate "voucher bay takes the booster bay's id (collision, reported)" \
  'ui_set_id(vbay_o, 203);||ui_set_id(vbay_o, 204);'
mutate "COLLISION-CRASH id 150 reused on the voucher bay" \
  'ui_set_id(vbay_o, 203);||ui_set_id(vbay_o, 150);'
mutate "id 151 not assigned to the Next Round button" \
  'ui_set_id(nb, 151);||ui_set_id(nb, 0);'
mutate "zone 430 not assigned to the joker zone" \
  'ui_set_id(joker_zone, 430);||ui_set_id(joker_zone, 0);'
mutate "id and userdata split on the Reroll button (found by one caller, not the other)" \
  'rb->userdata = 150;||rb->userdata = 152;'
# Extent. Two rows in the first pass were survivors for reasons that had nothing
# to do with the assertion, and both were the mutation's fault:
#
#   "min_h = 0" — layout_vbox() hands a min_h-less child the FULL available
#   height (ui.c:405-408), so dropping the floor makes the button TALLER (48x58
#   in the probe), not zero-sized. max_h == 0 is likewise "no cap" to the same
#   function, so a zero cap shrinks nothing.
#   "ui_layout(..., SCREEN_HEIGHT -> 0)" — the buttons sit inside fixed-height
#   nested boxes, so the root's height never reaches them. Probe: 1, 0 and -40
#   all still lay out at 48x32.
#
# What does move a button's rect is the type (a UI_LABEL takes min_h literally,
# a UI_BUTTON is handed the leftover space) and the offsets. Those are the rows
# below, plus the two that were already killing.
mutate "buttons built as labels with no min_h — a zero-height focusable node" \
  'nb->min_h = 32;||nb->min_h = 0; nb->type = UI_LABEL;'
mutate "shop tree laid out off the bottom-right of the frame" \
  'ui_layout(root, 0, 0, SCREEN_WIDTH, SCREEN_HEIGHT);||ui_layout(root, 900, 900, SCREEN_WIDTH, SCREEN_HEIGHT);'
mutate "button column pushed off the bottom of the frame" \
  'bst->margin[0] = 10;||bst->margin[0] = 400;'
mutate "SHOP_REROLL no longer focuses the Reroll node" \
  'if (g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_SHOP_REROLL) {||if (0) {'
mutate "SHOP_NEXT_ROUND no longer focuses the Next Round node" \
  'if (g_game_state.input_state.input_focused_zone == INPUT_FOCUSED_ZONE_SHOP_NEXT_ROUND) {||if (0) {'
mutate "SHOP_NEXT_ROUND focuses the REROLL branch — both buttons lit at once" \
  'else if (ud == 151) {||else if (ud == 150) {'
mutate "focus never cleared on entry (a stale highlight survives the zone change)" \
  'ui_clear_all_focus(root);||;'
mutate "affordability colour inverted: unaffordable reads affordable" \
  '(g_game_state.economy.wealth >= rc) ? COLOR_SHOP_GREEN : COLOR_REROLL_DIM||(g_game_state.economy.wealth < rc) ? COLOR_SHOP_GREEN : COLOR_REROLL_DIM'
mutate "Reroll label no longer rewritten from the current cost" \
  'ui_text_set(n, ui_strpool_fmt("Reroll $%d", game_util_get_reroll_cost()));||ui_text_set(n, "Reroll");'
mutate "builder stops building the focus list at all" \
  'ui_build_focus_list(root);||;'

cp "$BAK" "$SRC"
if cmp -s "$BAK" "$SRC"; then
  echo && echo "final restore: cmp clean"
else
  echo && echo "FINAL RESTORE FAILED — $SRC differs from its pre-mutation state"
fi
rm -f "$BAK"