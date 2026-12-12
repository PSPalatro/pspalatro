#!/usr/bin/env bash
# check_golden_compare.sh — the comparison's arithmetic and its verdicts, driven
# against synthetic frames (#2586).
#
# WHY THIS EXISTS
#
# The comparison used to be an inline Python heredoc inside
# ppsspp_headless_smoke.sh, so the only way to test a change to it was to boot
# PPSSPP and diff real screens — minutes per case, and the answer arrived after
# the code was already written. `compare_frames.py` is that logic extracted, which
# is what makes this file possible: 480x272x4 buffers built in microseconds.
#
# What it pins:
#   * a pass is a pass, with an empty bbox
#   * a mismatch names WHERE, not just how many — the point of #2586
#   * tolerance is per pixel: `d > tol` fails, `d == tol` passes
#   * a size mismatch is exit 2 (could not compare), never exit 1 (a finding)
#   * a multi-pair run reports every frame, with its own bbox
#
# Usage: check_golden_compare.sh      # no emulator, no runtime, no network

set -u

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT="$(cd "$HERE/../.." && pwd)"
MODULE="$ROOT/tests/integration/golden/compare_frames.py"
TOL=8

fails=0
pass() { printf 'PASS: %s\n' "$1"; }
fail() { printf 'FAIL: %s\n' "$1"; fails=$((fails + 1)); }

if [ ! -f "$MODULE" ]; then
    printf 'FAIL: %s does not exist — the comparison is still an inline heredoc\n' "$MODULE"
    exit 1
fi

WORK="$(mktemp -d "${TMPDIR:-/tmp}/golden-compare-check.XXXXXX")" || exit 2
trap 'rm -rf "$WORK"' EXIT

# The frames: a base, a 40x20 patch (800 px, over the 652 px ratio budget), a
# single sub-tolerance pixel, a single pixel exactly AT the tolerance, and a
# truncated file.
python3 - "$WORK" "$TOL" <<'BUILD'
import pathlib
import sys

W, H, CH = 480, 272, 4
tol = int(sys.argv[2])
d = pathlib.Path(sys.argv[1])

base = bytearray([40, 40, 40, 255] * (W * H))
(d / "gold.raw").write_bytes(bytes(base))

patch = bytearray(base)
for y in range(60, 60 + 20):
    for x in range(120, 120 + 40):
        patch[(y * W + x) * CH] = 200
(d / "patch.raw").write_bytes(bytes(patch))

sub = bytearray(base)
sub[(70 * W + 10) * CH] = 40 + (tol // 2)
(d / "subtol.raw").write_bytes(bytes(sub))

edge = bytearray(base)
edge[(80 * W + 20) * CH] = 40 + tol
(d / "edge.raw").write_bytes(bytes(edge))

(d / "short.raw").write_bytes(bytes(base)[:1000])
BUILD

# $1 label, $2 expected exit, then module args.
run_cmp() {
    local label="$1" want="$2"; shift 2
    OUT="$(python3 "$MODULE" --out "$WORK/out.json" "$@" 2>&1)"
    RC=$?
    if [ "$RC" -ne "$want" ]; then
        printf 'FAIL: %s — expected exit %s, got %s\n%s\n' "$label" "$want" "$RC" "$OUT"
        fails=$((fails + 1))
        return 1
    fi
    return 0
}

# One field by dotted path, without eval: the JSON is data, not source.
get() {
    python3 -c '
import json, sys
node = json.load(open(sys.argv[1]))
for key in sys.argv[2].split("."):
    node = node[int(key)] if key.lstrip("-").isdigit() else node[key]
print(node)
' "$WORK/out.json" "$1" 2>/dev/null
}

# 1. Identical frames pass, and the bbox is empty — a pass has no region to name.
if run_cmp "identical frames pass" 0 --pairs "$WORK/gold.raw:$WORK/gold.raw" --tolerance "$TOL" --ratio 0.005 --screen menu; then
    case "$(get within_tolerance)" in
        True) pass "identical frames pass" ;;
        *) fail "identical frames did not pass: $(cat "$WORK/out.json" 2>/dev/null)" ;;
    esac
    case "$(get bbox.w)" in
        0) pass "a pass carries an empty bbox" ;;
        *) fail "a pass carried a bbox: $(cat "$WORK/out.json" 2>/dev/null)" ;;
    esac
fi

# 2. A patch over the ratio budget is a mismatch, and its bbox names the exact
#    region. Field by field: comparing a dict repr would pin Python's spacing.
if run_cmp "a patch over the ratio budget is a mismatch" 1 --pairs "$WORK/patch.raw:$WORK/gold.raw" --tolerance "$TOL" --ratio 0.005 --screen menu; then
    if [ "$(get bbox.x)" = "120" ] && [ "$(get bbox.y)" = "60" ] \
       && [ "$(get bbox.w)" = "40" ] && [ "$(get bbox.h)" = "20" ] \
       && [ "$(get bbox.pixels_over_tolerance)" = "800" ]; then
        pass "the mismatch bbox names the exact region (120,60 40x20, 800 px)"
    else
        fail "bbox was x=$(get bbox.x) y=$(get bbox.y) w=$(get bbox.w) h=$(get bbox.h)"
    fi
fi

# 3. A pixel below the tolerance is a pass, and is not counted.
if run_cmp "a sub-tolerance pixel still passes" 0 --pairs "$WORK/subtol.raw:$WORK/gold.raw" --tolerance "$TOL" --ratio 0.005 --screen menu; then
    case "$(get bbox.pixels_over_tolerance)" in
        0) pass "a sub-tolerance pixel is not counted against the budget" ;;
        *) fail "a sub-tolerance pixel was counted" ;;
    esac
fi

# 4. The boundary itself: `d == tol` passes, because the rule is `d > tol`. An
#    off-by-one here would turn every antialiased edge into a finding.
if run_cmp "the tolerance boundary passes" 0 --pairs "$WORK/edge.raw:$WORK/gold.raw" --tolerance "$TOL" --ratio 0.005 --screen menu; then
    case "$(get bbox.pixels_over_tolerance)" in
        0) pass "a pixel exactly at the tolerance is not over it" ;;
        *) fail "the boundary pixel was counted as over tolerance" ;;
    esac
fi

# 5. A truncated frame is could-not-compare (2), not a finding (1): the reader
#    must not be told the picture is wrong when nothing was compared.
if run_cmp "a size mismatch is exit 2" 2 --pairs "$WORK/short.raw:$WORK/gold.raw" --tolerance "$TOL" --ratio 0.005 --screen menu; then
    case "$(get error)" in
        size*|*size*) pass "a size mismatch reports an error, not a pixel count" ;;
        *) fail "a size mismatch produced no error: $(cat "$WORK/out.json" 2>/dev/null)" ;;
    esac
fi

# 6. Two frames, one failing: the walk fails, both are reported, and the failing
#    one still carries its own bbox.
if run_cmp "a mixed sequence fails" 1 --pairs "$WORK/gold.raw:$WORK/gold.raw::$WORK/patch.raw:$WORK/gold.raw" --tolerance "$TOL" --ratio 0.005 --screen menu; then
    if [ "$(get frames.0.bbox.pixels_over_tolerance)" = "0" ] \
       && [ "$(get frames.1.bbox.w)" = "40" ] \
       && [ "$(get within_tolerance)" = "False" ]; then
        pass "a mixed pair reports every frame, and the failing one keeps its bbox"
    else
        fail "a mixed pair lost a frame or its bbox: $(cat "$WORK/out.json" 2>/dev/null)"
    fi
fi

# 7. The verdict names the screen: a compare_<screen>.json that does not say which
#    screen it judged is one rename away from being read as another's.
if [ "$(get screen)" = "menu" ]; then
    pass "the verdict carries the screen name"
else
    fail "the verdict does not carry the screen name"
fi

if [ "$fails" -ne 0 ]; then
    printf 'check-golden-compare: %d case(s) failed\n' "$fails"
    exit 1
fi
printf 'check-golden-compare: all cases behave\n'
