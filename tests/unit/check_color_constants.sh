#!/usr/bin/env bash
# Guard: a COLOR_* constant that documents its own hex must decode to that hex.
#
# src/colors.h stores colours as 0xAABBGGRR (ABGR) — the three low bytes read
# right-to-left as #RRGGBB. So `COLOR_STAKE_ORANGE 0xFF4488FFu` is #FF8844. A
# constant transcribed from the prose into the other order (0xFFFF8844u) renders
# as its own colour with R and B swapped — #4488FF, blue — while its comment
# still claims the right hex and the source reads correctly at a glance.
#
# That happened to COLOR_BACK_ORANGE (#1687): added by the fix for a neighbouring
# finding, one line from a constant that spells the identical target colour
# correctly. The defect is decidable from the file alone, so it needs neither the
# emulator nor the Balatro reference — which is why it is a guard and not a habit.
#
# Two traps this guard's own construction hit, both worth keeping in mind when
# reading it: the value must be matched ANCHORED after the define name (a greedy
# match takes the last `0x…` in the line, which for COLOR_FELT_STANDARD is the
# old value quoted in its own comment), and the decode must consume exactly the
# eight hex digits of the literal (an extra pair made every line fail to match,
# so the guard passed on nothing).
#
# Contract: exit 0 clean, 1 a mismatch, 2 usage error (unreadable root).
# Usage: check_color_constants.sh [dir]      (default: src/)
#        check_color_constants.sh --selftest (prove the guard bites)

set -uo pipefail

# Resolve the repo's src from this script's own location: the suite is driven
# from tests/unit (and from tests/unit/Makefile's `run:`), so a bare relative
# `src` would be judged against a directory that is not there.
SCRIPT_DIR=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
DEFAULT_SRC=$(cd "$SCRIPT_DIR/../.." && pwd)/src

SCAN='
import re, sys, os

root = sys.argv[1]
raw_pat = re.compile(
    r"^\s*#define\s+(COLOR_[A-Za-z0-9_]+)\s+(0x[0-9A-Fa-f]{8})u?\s*(?://(.*))?$")
mac_pat = re.compile(
    r"^\s*#define\s+(COLOR_[A-Za-z0-9_]+)\s+RGBA_TO_PSP\(\s*(\d+)\s*,\s*(\d+)\s*,\s*(\d+)\s*,\s*(\d+)\s*\)\s*(?://(.*))?$")
checked = bad = 0
for dirpath, _, names in os.walk(root):
    for n in sorted(names):
        if not n.endswith((".h", ".c", ".inc")):
            continue
        path = os.path.join(dirpath, n)
        for i, line in enumerate(open(path, errors="ignore"), 1):
            m = raw_pat.match(line.rstrip("\n"))
            is_macro = False
            if not m:
                m = mac_pat.match(line.rstrip("\n"))
                is_macro = bool(m)
            if not m:
                continue
            if is_macro:
                name = m.group(1)
                rr, gg, bb, aa = int(m.group(2)), int(m.group(3)), int(m.group(4)), int(m.group(5))
                comment = m.group(6) or ""
                r, g, b = "%02X" % rr, "%02X" % gg, "%02X" % bb
            else:
                name, lit, comment = m.group(1), m.group(2), m.group(3) or ""
                v = lit[2:]
                r, g, b = v[6:8], v[4:6], v[2:4]
            docs = re.findall(r"#([0-9A-Fa-f]{6})(?![0-9A-Fa-f])", comment)
            if (not is_macro) and (not docs):
                continue
            checked += 1
            if docs and docs[0].upper() != f"{r}{g}{b}".upper():
                bad += 1
                print("  \u274c %s documents #%s but decodes to #%s (ABGR)"
                      % (name, docs[0].upper(), f"{r}{g}{b}".upper()))
if bad:
    print(f"check-color-constants: {bad} of {checked} documented colour(s) "
          f"do not decode to their own hex")
    sys.exit(1)
print(f"  \u2705 check-color-constants: {checked} documented colour(s), "
      f"each decodes to the hex it claims")
'

if [ "${1:-}" = "--selftest" ]; then
    tmp=$(mktemp -d)
    trap 'rm -rf "$tmp"' EXIT
    mkdir -p "$tmp/src" "$tmp/clean"

    # 1. the real defect, verbatim from the tree before #1687
    printf '#define COLOR_BACK_ORANGE 0xFFFF8844u // Orange (#FF8844) — back button bg\n' >"$tmp/src/colors.h"
    out=$(python3 -c "$SCAN" "$tmp/src" 2>&1); rc=$?
    if [ "$rc" -ne 1 ]; then
        echo "  ❌ selftest: expected exit 1 on the reversed literal, got $rc"; echo "$out" | sed 's/^/     /'; exit 1
    fi
    case "$out" in
    *COLOR_BACK_ORANGE*documents*FF8844*decodes*4488FF*) ;;
    *) echo "  ❌ selftest: the failure line does not name the constant and both hexes"
       echo "$out" | sed 's/^/     /'; exit 1 ;;
    esac

    # 2. the corrected literal passes
    printf '#define COLOR_BACK_ORANGE 0xFF4488FFu // Orange (#FF8844) — back button bg\n' >"$tmp/clean/colors.h"
    if ! python3 -c "$SCAN" "$tmp/clean" >/dev/null 2>&1; then
        echo "  ❌ selftest: the corrected literal is still rejected"; exit 1
    fi

    # 3. a literal QUOTED IN THE COMMENT must not be read as the value — the
    #    false positive that made this guard flag COLOR_FELT_STANDARD.
    printf '#define COLOR_FELT_STANDARD 0xFF6E8450u // Real felt #50846e (was 0xFF1B5E20)\n' >"$tmp/clean/colors.h"
    if ! python3 -c "$SCAN" "$tmp/clean" >/dev/null 2>&1; then
        echo "  ❌ selftest: a quoted literal in the comment was read as the value"; exit 1
    fi

    # 4. a constant with no documented hex is not judged, and the count proves
    #    the guard saw something rather than passing on an empty parse.
    printf '#define COLOR_PLAIN 0xFF112233u // no hex documented here\n' >"$tmp/clean/colors.h"
    out=$(python3 -c "$SCAN" "$tmp/clean" 2>&1)
    case "$out" in
    *"0 documented"*) ;;
    *) echo "  ❌ selftest: an undocumented constant was judged anyway"; echo "$out" | sed 's/^/     /'; exit 1 ;;
    esac

    echo "  ✅ check-color-constants: selftest — the reversed literal is caught, the fix passes, a quoted literal is not the value"
    exit 0
fi

python3 -c "$SCAN" "${1:-$DEFAULT_SRC}"
