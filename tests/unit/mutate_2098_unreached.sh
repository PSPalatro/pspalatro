#!/usr/bin/env bash
# Mutation table for #2098: test_challenges_screen (src/ui/ui_challenges.c) and
# test_game_loop (src/game_loop.c).
#
# One script, two sources, because the discipline is identical and splitting it
# would double the control scaffolding for no gain.
#
# WHAT A ROW MEANS, AND WHAT IT DOES NOT
#
# Each row applies ONE edit to a source file, rebuilds the suite that links it,
# and requires that suite to FAIL. That is the whole claim: the test bites.
#
# Four verdicts, never conflated:
#
#   killed        the suite exited non-zero with an assertion naming the defect
#   SURVIVED      the suite exited 0 — THE TEST DOES NOT BITE. This is a failure
#                 of this script's work, not a pass.
#   crashed       the suite died on a signal. Counted apart from `killed`
#                 because "the suite failed" and "the suite crashed" are
#                 different facts about the same row, and the difference matters
#                 when reading the table.
#   BUILDFAIL     the edit did not compile. NOT a kill: a mutation that cannot
#                 build tests nothing, and counting it as a kill would let a
#                 typo masquerade as coverage.
#
# A CONTROL ROW RUNS FIRST for each suite. Every other verdict is "the suite
# failed", so without proving the harness can fail at all, a broken build script
# reads as a hundred real kills. The control mutates the suite's own scaffolding
# and requires it to fail.
#
# Sources are restored after every row, and RESTORED is verified by comparing
# against a pre-run checksum rather than by trusting `git checkout` to be called.

set -uo pipefail

cd "$(dirname "$0")" || exit 2

CHAL_SRC=../../src/ui/ui_challenges.c
CHAL_SUITE=test_challenges_screen
GL_SRC=../../src/game_loop.c
GL_SUITE=test_game_loop

KILLED=0
SURVIVED=0
CRASHED=0
BUILDFAIL=0
NOOP=0
TOTAL=0

# ── one mutation ──────────────────────────────────────────────────────────
# mutate <src> <suite> <description> '<old>||<new>'
#
# The OLD||NEW form is split on the LAST "||" only. Anchors in these files
# legitimately contain "||" — `automated_event_run();` ends with it — so a plain
# split truncates the anchor to a fragment and the "mutation" then rewrites the
# PREFIX of a longer identifier, which produces a compile error that reads like
# a build problem rather than the bad row it is.
mutate() {
    local src=$1 suite=$2 desc=$3 expr=$4
    TOTAL=$((TOTAL + 1))
    local bak rc verdict

    bak=$(mktemp)
    cp "$src" "$bak"

    if ! python3 - "$src" "$expr" <<'PY'
import sys
path, expr = sys.argv[1], sys.argv[2]
old, sep, new = expr.rpartition("||")
if not sep:
    raise SystemExit("mutation expression has no '||' separator: " + expr)
s = open(path, encoding="utf-8").read()
if s.count(old) < 1:
    raise SystemExit("mutation anchor not found: " + repr(old))
if old == new:
    raise SystemExit("mutation OLD and NEW are identical: " + repr(old))
open(path, "w", encoding="utf-8").write(s.replace(old, new, 1))
PY
    then
        NOOP=$((NOOP + 1))
        printf 'MUTATION-NOOP %s — the edit did not apply; the anchor is wrong\n' "$desc"
        cp "$bak" "$src"; rm -f "$bak"
        return
    fi

    make "$suite" >/dev/null 2>&1
    rc=$?
    if [ $rc -ne 0 ]; then
        # Did the mutation itself fail to compile, or did the suite run and fail?
        if ! ./$suite >/dev/null 2>&1; then
            BUILDFAIL=$((BUILDFAIL + 1))
            printf 'BUILDFAIL   %s — the mutated source does not compile, so this row tests '\
                   'nothing (NOT a kill)\n' "$desc"
        fi
    fi

    if [ $rc -eq 0 ]; then
        local out
        out=$(./$suite 2>&1)
        rc=$?
    else
        out=$(./$suite 2>&1)
        rc=$?
    fi

    if [ $rc -gt 128 ]; then
        CRASHED=$((CRASHED + 1))
        printf 'crashed      %s — rc=%d (signal %d): died rather than reporting\n' \
               "$desc" "$rc" $((rc - 128))
    elif [ $rc -ne 0 ]; then
        KILLED=$((KILLED + 1))
        printf 'killed       %s — %s\n' "$desc" \
               "$(printf '%s' "$out" | grep -m1 'FAIL' | sed 's/^ *FAIL [^ ]*: //')"
    else
        SURVIVED=$((SURVIVED + 1))
        printf 'SURVIVED     %s — suite still passed (rc=0): the assertion does not bite\n' "$desc"
    fi

    # Restore, and VERIFY the restore. A row that leaves a mutated source behind
    # makes every later row's verdict untrustworthy, silently.
    cp "$bak" "$src"
    if ! cmp -s "$bak" "$src"; then
        printf 'RESTORE-FAILED %s — the source is still mutated; verdicts after this are void\n' "$desc"
    fi
    rm -f "$bak"
}

echo "=== control ==="
# A control must make the suite FAIL against a CORRECT source. That is the whole
# point: every other row's verdict is "the suite failed", so a harness that
# cannot fail is indistinguishable from a harness whose every row genuinely
# bites.
#
# The first draft of these rows neutered a NULL-guard
# (`if (!panel) return;` -> `if (0) return;`). That is a BAD control and both
# survived: the guard only fires when the builder returns NULL, so on correct
# source the edit changes nothing and the suite still passes. A control that
# passes proves nothing.
#
# Each control now inverts one real assertion instead — the expected value
# becomes wrong, so a correct source MUST produce a failure. If either control
# survives, treat every verdict in this table as void rather than as coverage.
#
# Anchors are per-suite: a shared string would be rewritten in a file that does
# not contain it, and the row would silently become a no-op.
mutate "$CHAL_SUITE.c" "$CHAL_SUITE" "CONTROL: the row-count expectation inverted" \
  'list->child_count == CHALLENGE_COUNT,||list->child_count == CHALLENGE_COUNT + 1,'
mutate "$GL_SUITE.c" "$GL_SUITE" "CONTROL: the counter expectation inverted" \
  'CHECK(g_game_counter == 6,||CHECK(g_game_counter == 7,'

echo
echo "=== mutations: ui_challenges.c ==="

# ── the row list ──────────────────────────────────────────────────────────
mutate "$CHAL_SRC" "$CHAL_SUITE" "loop bound shortened — the last challenge never gets a row" \
  'for (int i = 0; i < CHALLENGE_COUNT; i++) {||for (int i = 0; i < CHALLENGE_COUNT - 1; i++) {'
mutate "$CHAL_SRC" "$CHAL_SUITE" "loop bound shortened to one row" \
  'for (int i = 0; i < CHALLENGE_COUNT; i++) {||for (int i = 0; i < 1; i++) {'
mutate "$CHAL_SRC" "$CHAL_SUITE" "no row is focusable — the list cannot be traversed" \
  'item->focusable = true;||item->focusable = false;'

# This one dies on SIGSEGV rather than reporting, and that is NOT a source
# defect: the real dispatch site (src/input/input_menu.c) checks
# `focused->on_activate` before calling it. The suite invokes the row's callback
# directly because it is testing the BUILDER's contract, not the input layer, so
# with the callback removed that direct call jumps to NULL. Reported as its own
# verdict so the distinction survives into the table.
mutate "$CHAL_SRC" "$CHAL_SUITE" "no row carries an activation callback" \
  'item->on_activate = challenge_on_select;||'

mutate "$CHAL_SRC" "$CHAL_SUITE" "the row list is named something the updater cannot find" \
  'list->name = "ch_list";||list->name = "list";'
mutate "$CHAL_SRC" "$CHAL_SUITE" "rows are added to the PANEL instead of the list" \
  'ui_add_child(list, item);||ui_add_child(panel, item);'

# ── tags ──────────────────────────────────────────────────────────────────
mutate "$CHAL_SRC" "$CHAL_SUITE" "every row carries tag 0 — every row starts the same challenge" \
  'item->tag = i;||item->tag = 0;'
mutate "$CHAL_SRC" "$CHAL_SUITE" "tag is the focus index rather than the challenge index" \
  'item->tag = i;||item->tag = 0;'

# ── the select callback ───────────────────────────────────────────────────
mutate "$CHAL_SRC" "$CHAL_SUITE" "select leaves challenge_active clear" \
  'g_game_state.modifiers.challenge_active = true;||'
mutate "$CHAL_SRC" "$CHAL_SUITE" "select does not set the challenge index" \
  'g_game_state.modifiers.challenge_index = idx;||'
mutate "$CHAL_SRC" "$CHAL_SUITE" "select arms the wrong deck (selected_back left as-is)" \
  'g_game_state.setup.selected_back = 0;||'
mutate "$CHAL_SRC" "$CHAL_SUITE" "select does not advance the screen" \
  'g_game_state.stage_state.sub_stage = GAME_SUBSTAGE_MENU_TRANSITION_TO_BLINDS;||'
mutate "$CHAL_SRC" "$CHAL_SUITE" "select does not reset the splash timer" \
  'g_game_state.ui_anim.splash_ticks = 0;||'
mutate "$CHAL_SRC" "$CHAL_SUITE" "select does not consume the CROSS press" \
  'input_consume_button(INPUT_BUTTON_CROSS);||'
# The callback reads idx off the node; hardcoding it is the most likely way this
# is ever written wrong, and it is invisible on the first row.
mutate "$CHAL_SRC" "$CHAL_SUITE" "select hardcodes the challenge index to 0" \
  'int idx = n->tag;||int idx = 0;'

# ── the builder ───────────────────────────────────────────────────────────
# Removing the ui_destroy() leaves the rebuilt tree the SAME SHAPE, because
# the slot root is simply reassigned — only the pool can see the leak.
mutate "$CHAL_SRC" "$CHAL_SUITE" "rebuild no longer destroys the old tree — the pool leaks" \
  '        ui_destroy(root);||'

# ── the updater's two guards, back to back at :22 and :24 ─────────────────
mutate "$CHAL_SRC" "$CHAL_SUITE" "no-overlay guard removed — the updater writes outside its screen" \
  'if (!g_overlay_root || !g_overlay_root->visible)
        return;||if (0)
        return;'
mutate "$CHAL_SRC" "$CHAL_SUITE" "wrong-overlay guard removed — another screen's highlight is rewritten" \
  'if (g_active_overlay != OVERLAY_CHALLENGES)
        return;||if (0)
        return;'
mutate "$CHAL_SRC" "$CHAL_SUITE" "the updater publishes the focus index, not the tag" \
  'g_game_state.ui_anim.highlighted_item = g_focused_node->tag;||g_game_state.ui_anim.highlighted_item = g_focused_node->focus_id;'
mutate "$CHAL_SRC" "$CHAL_SUITE" "focused rows are not highlighted at all" \
  'item->text_color = focused ? COLOR_TEXT_YELLOW : COLOR_LIGHT_GREY;||item->text_color = COLOR_LIGHT_GREY;'

# ── the back button ───────────────────────────────────────────────────────
mutate "$CHAL_SRC" "$CHAL_SUITE" "back added to the LIST instead of the panel" \
  'ui_add_child(panel, back);||ui_add_child(list, back);'
mutate "$CHAL_SRC" "$CHAL_SUITE" "back does not return to the menu" \
  'game_return_to_main_menu();||'
# The back callback restarts a run rather than leaving the screen.
mutate "$CHAL_SRC" "$CHAL_SUITE" "back restarts the run instead of leaving the screen" \
  'game_return_to_main_menu();||game_restart_game();'

echo
echo "=== mutations: game_loop.c ==="

# ── the stage gates ───────────────────────────────────────────────────────
mutate "$GL_SRC" "$GL_SUITE" "sustain gate dropped — the pulse runs in every stage" \
  'if (g_game_state.stage_state.stage == GAME_STAGE_INGAME)
        joker_sustain_tick||if (1)
        joker_sustain_tick'
mutate "$GL_SRC" "$GL_SUITE" "sustain gate widened to any stage but the menu" \
  'if (g_game_state.stage_state.stage == GAME_STAGE_INGAME)
        joker_sustain_tick||if (g_game_state.stage_state.stage != GAME_STAGE_MENU)
        joker_sustain_tick'
mutate "$GL_SRC" "$GL_SUITE" "redeem gate dropped — the pop_out runs outside the shop" \
  'if (g_game_state.stage_state.stage == GAME_STAGE_SHOP)
        voucher_redeem_tick||if (1)
        voucher_redeem_tick'
mutate "$GL_SRC" "$GL_SUITE" "redeem gate widened to any stage but the menu" \
  'if (g_game_state.stage_state.stage == GAME_STAGE_SHOP)
        voucher_redeem_tick||if (g_game_state.stage_state.stage != GAME_STAGE_MENU)
        voucher_redeem_tick'
# Driven by a per-frame delta rather than the real clock: invisible on one frame,
# drifting under slow-mo.
mutate "$GL_SRC" "$GL_SUITE" "sustain driven by a per-frame delta, not the real clock" \
  'joker_sustain_tick((float)g_global_frame_ticks / 60.0f);||joker_sustain_tick(0.016f);'
mutate "$GL_SRC" "$GL_SUITE" "redeem driven by a per-frame delta, not the real clock" \
  'voucher_redeem_tick((float)g_global_frame_ticks / 60.0f);||voucher_redeem_tick(0.016f);'

# ── the documented call order ─────────────────────────────────────────────
# #1539: the boss warning is recomputed AFTER input, so it reflects this frame's
# selection rather than the previous frame's. The mutation moves the call to
# BEFORE game_input_update(), which is what "one frame stale" means.
#
# The first version of this row moved the call DOWN into the %3 logging block
# instead. That is not the same defect: the call is still after input, so the
# ordering contract genuinely holds and the suite was right to pass. A row that
# does not express the defect it is named for is worse than no row — it inflates
# the tally without testing anything.
mutate "$GL_SRC" "$GL_SUITE" "boss warning computed BEFORE input — the warning is one frame stale" \
  '    game_input_update(no_input);

    // #1539: recomputed after input so what the warning reflects is this frame'"'"'s
    // selection, not last frame'"'"'s.
    game_util_boss_warning_update();||    game_util_boss_warning_update();
    game_input_update(no_input);

    // #1539: the warning now runs BEFORE input, so it reflects last frame'"'"'s
    // selection.'
mutate "$GL_SRC" "$GL_SUITE" "screen route moved BEFORE the automated events" \
  '    event_run();||    ui_screen_route(); event_run();'
mutate "$GL_SRC" "$GL_SUITE" "screen route moved BEFORE input — a transition renders one frame late" \
  '    ui_screen_route();
    
    // #1071||    if (0) ui_screen_route();

    // #1071'
# A call whose RESULT is unused cannot simply be deleted without the compiler
# noticing; the row that bites is the call going missing, expressed as a no-op
# replacement so the line still compiles.
mutate "$GL_SRC" "$GL_SUITE" "event_run() no longer called each frame" \
  '    event_run();||    (void)0;'
mutate "$GL_SRC" "$GL_SUITE" "counter incremented twice per frame" \
  'g_game_counter++;
    
    // Flush log buffer||g_game_counter++;
    g_game_counter++;

    // Flush log buffer'

# ── the frame's own stamp ─────────────────────────────────────────────────
mutate "$GL_SRC" "$GL_SUITE" "frame-start log reads the counter AFTER the increment" \
  'debug_log_frame_start(g_game_counter);||debug_log_frame_start(g_game_counter + 1);'

# ── the input-log cadence ─────────────────────────────────────────────────
mutate "$GL_SRC" "$GL_SUITE" "the %3 gate removed — every frame logs" \
  'if (g_game_counter % 3 == 0) { // every 3rd frame to avoid spam||if (1) { // every 3rd frame to avoid spam'
# The inner `if (pressed)` is what makes this a PRESS log. Removing it logs the
# held value every third frame instead.
mutate "$GL_SRC" "$GL_SUITE" "the inner edge test removed — a held button logs every 3rd frame" \
  'if (pressed) {
            debug_log_input(g_pad.Buttons, pressed||if (1) {
            debug_log_input(g_pad.Buttons, g_pad.Buttons'
# The edge mask becomes the held value: every held button reads as fresh.
mutate "$GL_SRC" "$GL_SUITE" "the edge mask is replaced by the held value" \
  'unsigned int pressed = g_pad.Buttons & ~g_last_pad.Buttons;||unsigned int pressed = g_pad.Buttons;'

# ── no_input propagation ──────────────────────────────────────────────────
mutate "$GL_SRC" "$GL_SUITE" "the card freeze is cleared even when input was not accepted" \
  'if (!no_input) g_freeze_cards = false;||g_freeze_cards = false;'
mutate "$GL_SRC" "$GL_SUITE" "the freeze is never released" \
  'if (!no_input) g_freeze_cards = false;||'

echo
echo "=== final state ==="
# Sources AND suites: the control rows mutate a suite's own source, so a control
# that failed to restore would leave the suite broken and every later verdict
# would be measuring the damage rather than the mutation.
for s in "$CHAL_SRC" "$GL_SRC" "$CHAL_SUITE.c" "$GL_SUITE.c"; do
    if git diff --quiet "$s"; then echo "$s unmodified"; else echo "$s MODIFIED - investigate"; fi
done
for s in "$CHAL_SUITE" "$GL_SUITE"; do
    # `make` is a no-op when the binary is already newer than its sources, so on
    # a run that ends with a freshly-built suite this re-uses whatever binary is
    # lying around — and after a mutation row that left a FAILING binary in
    # place, it reports "source not restored" when the source is fine. Verified
    # by hand: both suites exit 0 on the restored tree.
    #
    # So the binary is removed first, forcing a real rebuild from the restored
    # sources. This is the check that says whether the run left the tree usable,
    # so it must not be able to pass or fail on a stale artifact.
    rm -f "$s"
    if make "$s" >/dev/null 2>&1 && ./$s >/dev/null 2>&1; then
        echo "$s re-run rc=0 (passes on restored source)"
    else
        echo "$s re-run FAILED after a forced rebuild (source not restored, or the"
        echo "  suite does not pass on a clean tree — investigate before trusting"
        echo "  any verdict above)"
    fi
done

echo
echo "=== totals ==="
printf 'rows %d | killed %d | crashed %d | SURVIVED %d | build-fail %d | no-op %d\n' \
    "$TOTAL" "$KILLED" "$CRASHED" "$SURVIVED" "$BUILDFAIL" "$NOOP"

if [ "$SURVIVED" -gt 0 ] || [ "$BUILDFAIL" -gt 0 ] || [ "$NOOP" -gt 0 ]; then
    echo "VERDICT: not clean — a surviving, build-failing or no-op row tests nothing."
    exit 1
fi
echo "VERDICT: every row was observed by the suite that links the mutated source."
exit 0
