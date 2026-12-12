#!/usr/bin/env bash
# Layout validator — checks PPSSPP dump against screen spec
# Usage: scripts/validate_layout.sh <spec> <dump>
#
# Reads a screen spec file and a PPSSPP --log dump, then validates
# element positions (within ±2px tolerance), colors, canvas bounds,
# and texture load status.
#
# Exit codes: 0=PASS  1=FAIL  2=ERROR
set -u
# ponytail: no set -e / pipefail — grep may return 1 (no match) in pipes
# All failures handled explicitly

SPEC="$1"
DUMP="$2"
PASS=0
FAIL=0
WARN=0

warn()  { echo "  ⚠ $1"; WARN=$((WARN+1)); }
pass()  { echo "  ✅ $1"; PASS=$((PASS+1)); }
fail()  { echo "  ❌ $1"; FAIL=$((FAIL+1)); }

echo "═══ validate_layout.sh ═══"
echo "spec: $SPEC"
echo "dump: $DUMP"
echo ""

# ── file validation ──────────────────────────────────────────────
if [ ! -f "$SPEC" ]; then echo "  ERROR: Spec file not found: $SPEC"; exit 2; fi
if [ ! -f "$DUMP" ]; then echo "  ERROR: Dump file not found: $DUMP"; exit 2; fi

# ── extract data from dump ───────────────────────────────────────
DUMP2_START=$(grep -n "Game State Dump #2" "$DUMP" | head -1 | cut -d: -f1) || true
if [ -z "$DUMP2_START" ]; then
    echo "  ERROR: No Game State Dump #2 found in dump"
    exit 2
fi

# Extract stdout content from I[PRINTF] lines in dump #2
# Use an intermediate file to avoid pipe issues with large dumps
TMPFILE=$(mktemp /tmp/validate_layout.XXXXXX)
# ponytail: works on 65MB PPSSPP dumps; tmpfile avoids pipe-SIGPIPE on huge output
sed -n "${DUMP2_START},\$p" "$DUMP" > "$TMPFILE" 2>/dev/null || true

DUMP2_OUT=$(grep "I\[PRINTF\]" "$TMPFILE" | sed 's/.*stdout: //') || true

# Extract UI tree: indented lines after "-- UI Trees" until next non-indented line
UI_TREE=$(echo "$DUMP2_OUT" | awk '
    /^-- UI Trees/        { found=1; next }
    found && /^[^ ]/      { exit }
    found                 { print }
') || true

# Extract texture status: indented lines after "-- Sidebar" until next "--" section
TEX_STATUS=$(echo "$DUMP2_OUT" | awk '
    /^-- Sidebar/         { found=1; next }
    found && /^-- /       { exit }
    found                 { print }
') || true

rm -f "$TMPFILE"

# Debug: show what we extracted
if [ -z "$UI_TREE" ]; then
    echo "  ⚠ No UI tree found in dump (dump may not have trees yet)"
fi
if [ -z "$TEX_STATUS" ]; then
    echo "  ⚠ No texture status found in dump"
fi

# ── Canvas ───────────────────────────────────────────────────────
echo "─── Canvas ───"

ROOT_LINE=$(echo "$UI_TREE" | grep 'menu:' | head -1)
if [ -n "$ROOT_LINE" ]; then
    ROOT_XYWH=$(echo "$ROOT_LINE" | grep -o 'xywh=([^)]*)' | head -1 | sed 's/xywh=(//;s/)//')
    if [ -n "$ROOT_XYWH" ]; then
        rw=$(echo "$ROOT_XYWH" | cut -d, -f3)
        rh=$(echo "$ROOT_XYWH" | cut -d, -f4)
        if [ "$rw" -le 480 ] && [ "$rh" -le 272 ]; then
            pass "canvas: root ($rw x $rh) fits in 480x272"
        else
            fail "canvas: root ($rw x $rh) exceeds 480x272"
        fi
    else
        warn "canvas: could not parse root xywh"
    fi
else
    warn "canvas: no root container found (menu: not in tree)"
fi

# ── Elements ─────────────────────────────────────────────────────
echo ""
echo "─── Elements ───"

SPEC_LINES=$(sed -n '/^\[ELEMENTS\]/,/^\[/p' "$SPEC" \
    | grep -v '^\[ELEMENTS\]' | grep -v '^\[' \
    | grep -v '^#' | grep -v '^$' | grep -v '^Format:' | grep -v '^NAME')

if [ -z "$SPEC_LINES" ]; then
    warn "No elements found in spec"
fi

while IFS= read -r line; do
    [[ -z "$line" ]] && continue
    [[ "$line" =~ ^[[:space:]]*$ ]] && continue

    # Parse: NAME TYPE "TEXT" X Y W H COLOR TEXT_COLOR FOCUS
    # ponytail: text cannot contain unquoted spaces; split by whitespace
    # shellcheck disable=SC2086
    set -- $line
    name="$1"
    # shellcheck disable=SC2034
    type="$2"
    text_raw="$3"
    sx="$4"
    sy="$5"
    sw="$6"
    sh="$7"
    scolor="$8"
    sfocus="${10}"
    # strip surrounding quotes from text
    text="${text_raw%\"}"
    text="${text#\"}"

    [[ -z "$name" || -z "$sx" ]] && continue

    # ── canvas bounds ──
    overflow=""
    if [ $((sx + sw)) -gt 480 ]; then
        overflow="X+W=${sx}+${sw}=$((sx+sw)) > 480"
    fi
    if [ $((sy + sh)) -gt 272 ]; then
        [ -n "$overflow" ] && overflow+=", "
        overflow+="Y+H=${sy}+${sh}=$((sy+sh)) > 272"
    fi
    if [ -n "$overflow" ]; then
        fail "$name: OVERFLOW ($overflow)"
        continue
    fi

    # ── find node in dump by text ──
    match=$(echo "$UI_TREE" | grep -F "txt=\"$text\"" | head -1)

    if [ -z "$match" ]; then
        fail "$name: NOT FOUND — no node with text=\"$text\""
        continue
    fi

    # ── parse dump node properties ──
    xywh=$(echo "$match" | grep -o 'xywh=([^)]*)' | head -1 | sed 's/xywh=(//;s/)//')
    dx=$(echo "$xywh" | cut -d, -f1)
    dy=$(echo "$xywh" | cut -d, -f2)
    dw=$(echo "$xywh" | cut -d, -f3)
    dh=$(echo "$xywh" | cut -d, -f4)

    dcolor=$(echo "$match" | grep -o 'col=0x[0-9A-Fa-f]*' | head -1 | sed 's/col=//')
    dfocus=$(echo "$match" | grep -o 'foc=[0-9]*' | head -1 | sed 's/foc=//')

    # ── compare with tolerance (±2 px) ──
    errors=""

    dx_diff=$((dx - sx)); adx=${dx_diff#-}
    [ "$adx" -gt 2 ] && errors+=" X off by ${dx_diff}px"

    dy_diff=$((dy - sy)); ady=${dy_diff#-}
    [ "$ady" -gt 2 ] && errors+=" Y off by ${dy_diff}px"

    dw_diff=$((dw - sw)); adw=${dw_diff#-}
    [ "$adw" -gt 2 ] && errors+=" W off by ${dw_diff}px"

    dh_diff=$((dh - sh)); adh=${dh_diff#-}
    [ "$adh" -gt 2 ] && errors+=" H off by ${dh_diff}px"

    # color
    dcolor_upper=$(echo "$dcolor" | tr '[:lower:]' '[:upper:]')
    scolor_upper=$(echo "$scolor" | tr '[:lower:]' '[:upper:]')
    if [ "$dcolor_upper" != "$scolor_upper" ]; then
        errors+=" COLOR mismatch (dump=$dcolor, spec=$scolor)"
    fi

    # focus (informational, not a hard failure)
    if [ "$dfocus" != "$sfocus" ]; then
        errors+=" FOCUS mismatch (dump=$dfocus, spec=$sfocus)"
    fi

    if [ -n "$errors" ]; then
        fail "$name:$errors"
    else
        pass "$name: at ($sx,$sy,$sw,$sh) color=$scolor"
    fi
done <<< "$SPEC_LINES"

# ── Texture Check ────────────────────────────────────────────────
echo ""
echo "─── Texture Check ───"

# Helper: extract non-comment, non-empty lines from a spec section
# Usage: extract_textures <spec_file> <section_name>
extract_textures() {
    sed -n "/^\[$2\]/,/^\[/p" "$1" \
        | grep -v '^\[' \
        | grep -v '^[[:space:]]*#' \
        | grep -v '^[[:space:]]*$' \
        | sed 's/^[[:space:]]*//;s/[[:space:]]*$//' \
        | grep -v '^Format:' | grep -v '^NAME' || true
}

# Required textures (fail if not loaded)
TEX_REQ=$(extract_textures "$SPEC" "TEXTURES_REQUIRED")
if [ -n "$TEX_REQ" ]; then
    while IFS= read -r tex; do
        [[ -z "$tex" ]] && continue
        if echo "$TEX_STATUS" | grep -qiF "$tex" 2>/dev/null | grep -qi ": loaded" 2>/dev/null; then
            pass "TEX: $tex"
        elif echo "$TEX_STATUS" | grep -qiF "$tex" 2>/dev/null | grep -qi ": FAILED" 2>/dev/null; then
            fail "TEX: $tex FAILED"
        else
            warn "TEX: $tex — status unknown"
        fi
    done <<< "$TEX_REQ"
fi

# Optional textures (warn if not loaded)
TEX_OPT=$(extract_textures "$SPEC" "TEXTURES_OPTIONAL")
if [ -n "$TEX_OPT" ]; then
    while IFS= read -r tex; do
        [[ -z "$tex" ]] && continue
        if echo "$TEX_STATUS" | grep -qiF "$tex" 2>/dev/null | grep -qi ": loaded" 2>/dev/null; then
            pass "TEX: $tex (optional)"
        elif echo "$TEX_STATUS" | grep -qiF "$tex" 2>/dev/null | grep -qi ": FAILED" 2>/dev/null; then
            warn "TEX: $tex not loaded (optional)"
        else
            warn "TEX: $tex — status unknown"
        fi
    done <<< "$TEX_OPT"
fi

# ── Summary ──────────────────────────────────────────────────────
echo ""
echo "─── Summary ───"
echo "  PASS: $PASS  FAIL: $FAIL  WARN: $WARN"
if [ "$FAIL" -gt 0 ]; then
    echo "  ❌ VALIDATION FAILED"
    exit 1
else
    echo "  ✅ VALIDATION PASSED"
    exit 0
fi
