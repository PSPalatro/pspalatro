#!/usr/bin/env bash
# check_shop_sidebar_hoist.sh — #1840
#
# WHY THIS EXISTS
# Opening a booster pack once left the sidebar showing only its baked textures
# -- the SHOP sign and every panel outline -- and none of its data nodes: no
# score, no chips/mult, no hand name, no cash, no "Opt". #1832 fixed it by
# hoisting the sidebar draw above the substage switch, the shape
# src/screen/ingame.c already uses.
#
# Nothing caught that, and nothing will catch a regression either. No host suite
# can drive game_draw_shop(): it reaches ui_draw(), graphics_draw_text* and the
# booster hand/item draws, all of which need GPU symbols. tests/unit/
# test_shop_screen.c says so outright -- "draw/build/update stay out (need the
# full render + game link set)". So `make test` was green throughout, including
# while the sidebar was broken. This is the same shape as #1828, where a failing
# fixture-metadata check had disabled the check that would have caught it: a
# missing capability disables the check that covers it.
#
# WHAT THIS CHECKS, PRECISELY
# A static property of src/screen/shop.c: the sidebar's draw call appears BEFORE
# the first `case GAME_SUBSTAGE_` in game_draw_shop(). That ordering is the
# invariant #1832 established, and it is checkable without a GPU.
#
# It is WEAKER than executing the draw, and it would not catch a substage that
# draws the sidebar and then paints over it, or one that clears the shop root.
# It catches the regression that actually happened: the sidebar draw moving back
# inside a single substage's branch. A real draw harness needs stubs for
# game_draw_booster_hand and game_draw_booster_items and is real work; this is
# the cheap version, and it is honest about being cheap.
#
# The check runs against a fixture, not the live file, and asserts the fixture
# check bites in BOTH directions -- a passing layout and a broken one. A guard
# that has only ever passed is not evidence, and #1550 is the precedent for that
# having mattered here.
#
# Usage: check_shop_sidebar_hoist.sh [path/to/shop.c]   # default: ../../src/screen/shop.c
set -uo pipefail

REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
TARGET="${1:-$REPO_ROOT/src/screen/shop.c}"

fails=0
pass() { echo "  PASS: $*"; }
fail() { echo "  FAIL: $*"; fails=$((fails + 1)); }

if [ ! -f "$TARGET" ]; then
    echo "  FAIL: no such file: $TARGET"
    exit 1
fi

# The sidebar draw is draw_screen_chrome(root), where root is the shop slot root
# fetched at the top of game_draw_shop(). Anchor on the call with its argument
# rather than the bare identifier: the name also appears in comments and in
# ui_build_shop(), and matching those would make the check pass for the wrong
# reason -- which is the failure mode a source-shape test is most exposed to.
sidebar_line() {
    grep -n 'draw_screen_chrome(root)' "$1" | head -1 | cut -d: -f1
}
first_case_line() {
    grep -n 'case GAME_SUBSTAGE_' "$1" | head -1 | cut -d: -f1
}

# Returns 0 when the sidebar draw precedes the first substage case.
invariant_holds() {
    local s c
    s="$(sidebar_line "$1")"
    c="$(first_case_line "$1")"
    # Both must be found. A file where either is absent has not been checked,
    # and reporting that as a pass would be the guard lying.
    [ -n "$s" ] && [ -n "$c" ] && [ "$s" -lt "$c" ]
}

# ---- 1. the live file satisfies the invariant ------------------------------
if invariant_holds "$TARGET"; then
    pass "sidebar draw (line $(sidebar_line "$TARGET")) precedes the first case GAME_SUBSTAGE_ (line $(first_case_line "$TARGET"))"
else
    fail "the sidebar draw is not hoisted above the substage switch in $TARGET"
    fail "  sidebar draw at line '$(sidebar_line "$TARGET")', first case at line '$(first_case_line "$TARGET")'"
    fail "  -> every substage below the draw loses its sidebar (the #1832/#1833 pack bug)."
    fail "  -> game_draw_shop() must draw the sidebar BEFORE the switch, the shape"
    fail "     src/screen/ingame.c already uses."
fi

# ---- 2. the check bites: a broken fixture must fail -----------------------
# A regression-shaped copy: the sidebar draw moved back inside the SHOP_MAIN
# branch, which is exactly what #1832 reversed.
BROKEN="$(mktemp)"
GOOD="$(mktemp)"
trap 'rm -f "$BROKEN" "$GOOD"' EXIT

cat >"$GOOD" <<'EOF'
void game_draw_shop(void) {
    draw_screen_chrome(root);
    switch (g_game_state.stage_state.sub_stage) {
    case GAME_SUBSTAGE_SHOP_MAIN: {
        ui_draw(root);
        break;
    }
    case GAME_SUBSTAGE_SHOP_BOOSTER_NO_HAND: {
        ui_draw(booster_root);
        break;
    }
    }
}
EOF

cat >"$BROKEN" <<'EOF'
void game_draw_shop(void) {
    switch (g_game_state.stage_state.sub_stage) {
    case GAME_SUBSTAGE_SHOP_MAIN: {
        draw_screen_chrome(root);
        ui_draw(root);
        break;
    }
    case GAME_SUBSTAGE_SHOP_BOOSTER_NO_HAND: {
        ui_draw(booster_root);
        break;
    }
    }
}
EOF

if invariant_holds "$GOOD"; then
    pass "control: a hoisted layout satisfies the invariant"
else
    fail "control: a hoisted layout was rejected — the check is broken"
fi

if invariant_holds "$BROKEN"; then
    fail "control: the #1832 regression shape PASSED — the check does not bite"
    fail "  -> a guard that cannot fail is worse than no guard: it reports safety"
    fail "     it never tested (#1550)."
else
    pass "control: the #1832 regression shape is rejected"
fi

# ---- 3. a file with neither marker is refused, not passed -----------------
# Renaming the call or restructuring game_draw_shop() would leave this check
# with nothing to compare. Saying "pass" there would silently retire the guard.
EMPTY="$(mktemp)"
trap 'rm -f "$BROKEN" "$GOOD" "$EMPTY"' EXIT
printf 'void game_draw_shop(void) {\n    /* restructured */\n}\n' >"$EMPTY"
if invariant_holds "$EMPTY"; then
    fail "a shop.c with no sidebar draw and no case GAME_SUBSTAGE_ was PASSED"
    fail "  -> the guard must refuse when it cannot find what it checks, so that a"
    fail "     rename or restructure surfaces here instead of retiring the check."
else
    pass "a file missing both markers is refused rather than passed"
fi

if [ "$fails" -ne 0 ]; then
    echo
    echo "  fix: game_draw_shop() in src/screen/shop.c must call"
    echo "       draw_screen_chrome(root) BEFORE the substage switch."
    echo "       See docs/changes/CHG-1832-sidebar-visible-on-pack-open.md (#1840)"
    exit 1
fi

echo "check-shop-sidebar-hoist: OK — live file hoisted; 3 control cases (good, regression, empty)"
