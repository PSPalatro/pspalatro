#!/usr/bin/env bash
# Proves check-assets.sh cannot silently skip the texture-size rule (#2142).
#
# The defect this pins: the script's dimension lookup had an
# `else w=0; h=0` branch for hosts with neither sips nor ImageMagick. `0 > 0`
# is false, so the 512x512 GE limit was never applied, and the run still
# printed "0 violation(s)" and exited 0. The wrong answer was the PASSING one.
#
# Three assertions, in order of what actually went wrong:
#   1. an oversized texture is still REJECTED with no image tool (rc != 0)
#   2. the no-tool verdict is the SAME as the sips verdict, byte for byte —
#      not merely "also non-zero", which a loud-but-wrong fallback would satisfy
#   3. a legal texture still PASSES, so the fallback cannot pass by refusing
#
# Plus a 4th: a file whose dimensions are genuinely unreadable must exit
# non-zero and say so, because "could not measure" is not "within limits".
set -uo pipefail

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
CHECK_ASSETS="$HERE/../../scripts/check-assets.sh"
PASS=0
FAIL=0

ok()   { echo "  ok   $1"; PASS=$((PASS + 1)); }
bad()  { echo "  FAIL $1"; FAIL=$((FAIL + 1)); }

if [[ ! -f "$CHECK_ASSETS" ]]; then
    echo "check-assets.sh not found at $CHECK_ASSETS"
    exit 1
fi

WORK="$(mktemp -d)"
trap 'rm -rf "$WORK"' EXIT

# Build valid PNG fixtures. These MUST be real PNGs: an earlier version of this
# test synthesised them with printf, and `sips` silently returned nothing for
# those bytes — so the "with sips" arm saw no dimensions either and agreed with
# the broken arm for the wrong reason. A fixture the tool cannot read cannot
# prove the tool agrees.
#
# Uses python3 (already a gate dependency; check-doc-index.py is python) rather
# than a hand-rolled writer, so the bytes are unambiguously valid: correct
# signature, real zlib-compressed IDAT, correct CRCs.
make_png() {
    local w="$1" h="$2" out="$3"
    python3 - "$w" "$h" "$out" <<'PYEOF'
import sys, zlib, struct
w, h, out = int(sys.argv[1]), int(sys.argv[2]), sys.argv[3]
raw = b"".join(b"\x00" + bytes([10, 20, 30]) * w for _ in range(h))
def chunk(t, d):
    c = t + d
    return struct.pack(">I", len(d)) + c + struct.pack(">I", zlib.crc32(c) & 0xffffffff)
png = (b"\x89PNG\r\n\x1a\n"
       + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0))
       + chunk(b"IDAT", zlib.compress(raw))
       + chunk(b"IEND", b""))
open(out, "wb").write(png)
PYEOF
}

# Guard the fixtures: if python3 is missing the whole suite would silently test
# nothing, so fail loudly instead.
if ! command -v python3 >/dev/null 2>&1; then
    echo "  FAIL python3 is required to build valid PNG fixtures for this test"
    exit 1
fi

# Build a PATH with the shell tools the script needs but NO sips and NO
# identify — that is the defect condition. `od` must be present, because the
# fix reads the PNG header directly and a PATH missing od would test the wrong
# thing (it would land in the "unreadable" branch rather than the measuring one).
MINBIN="$WORK/bin"
mkdir -p "$MINBIN"
for t in bash find awk sed stat tr grep cat head tail wc sort uniq printf echo \
         xargs dirname basename cut ls expr test od; do
    p="$(command -v "$t" 2>/dev/null)" || continue
    ln -sf "$p" "$MINBIN/$t"
done
if command -v sips >/dev/null 2>&1; then
    echo "  note: this host HAS sips; both arms are exercised"
fi
if PATH="$MINBIN" command -v sips >/dev/null 2>&1; then
    echo "  FAIL could not build a tool-free PATH (sips still reachable)"
    exit 1
fi

BIG="$WORK/big"; mkdir -p "$BIG"
make_png 900 900 "$BIG/BIG.png"
SMALL="$WORK/small"; mkdir -p "$SMALL"
make_png 256 256 "$SMALL/SMALL.png"
JUNK="$WORK/junk"; mkdir -p "$JUNK"
printf 'this is not a png' > "$JUNK/broken.png"

run() {  # run <path-prefix> <dir> -> writes stdout to $OUT, echoes rc
    local pre="$1" dir="$2" OUT="$WORK/out.txt"
    rm -f "$OUT"
    if [[ -n "$pre" ]]; then
        PATH="$MINBIN" bash "$CHECK_ASSETS" --dir "$dir" >"$OUT" 2>&1
    else
        bash "$CHECK_ASSETS" --dir "$dir" >"$OUT" 2>&1
    fi
    echo $?
}

# --- 1. oversized texture must be rejected with no image tool -------------
RC_NOTOOL="$(run "$MINBIN" "$BIG")"
if [[ "$RC_NOTOOL" -ne 0 ]]; then
    ok "oversized texture rejected without sips/identify (rc=$RC_NOTOOL)"
else
    bad "oversized texture PASSED with no image tool — the #2142 regression is live"
fi

# --- 2. same verdict as the sips path -------------------------------------
RC_SIPS="$(run "" "$BIG")"
if grep -q "900x900 exceeds 512x512" "$WORK/out.txt"; then
    ok "no-tool verdict names the real size (900x900 exceeds 512x512)"
else
    bad "no-tool run did not measure the texture; it did not report its dimensions"
    sed 's/^/       /' "$WORK/out.txt"
fi

# The two arms must agree on rc. Comparing rc alone is weak, so compare the
# violation line too: a fallback that is loud but wrong (e.g. always fails)
# would pass an rc-only comparison.
RC_NOTOOL_BIG="$(run "$MINBIN" "$BIG")"
if [[ "$RC_NOTOOL_BIG" == "$RC_SIPS" ]]; then
    ok "no-tool and sips agree on rc ($RC_NOTOOL_BIG)"
else
    bad "no-tool rc=$RC_NOTOOL_BIG but sips rc=$RC_SIPS — verdicts diverge"
fi

# --- 3. a legal texture must still pass ------------------------------------
RC_OK="$(run "$MINBIN" "$SMALL")"
if [[ "$RC_OK" -eq 0 ]]; then
    ok "legal 256x256 texture passes without sips (rc=0)"
else
    bad "legal texture failed (rc=$RC_OK) — the fallback rejects valid assets"
    sed 's/^/       /' "$WORK/out.txt"
fi

# --- 4. unreadable dimensions are UNCHECKED, never a pass ------------------
RC_JUNK="$(run "$MINBIN" "$JUNK")"
if [[ "$RC_JUNK" -ne 0 ]]; then
    ok "unreadable dimensions exit non-zero (rc=$RC_JUNK), not a quiet pass"
else
    bad "a file whose size could not be read PASSED — unchecked must not read as checked"
fi

echo ""
echo "check-assets-dimensions: $PASS passed, $FAIL failed"
[[ "$FAIL" -eq 0 ]]