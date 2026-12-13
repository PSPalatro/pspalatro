#!/usr/bin/env bash
# decode-crash.sh — Decode PSP crash addresses to source via psp-addr2line
#
# Usage:
#   scripts/decode-crash.sh [crash.log] [elf]
#
#   crash.log  — crash log containing EPC/RA/PC hex addresses. Defaults to
#                the game's crash.log on the PPSSPP Memory Stick, then
#                ppsspp-crash.log in the project root.
#   elf        — unstripped ELF with symbols. Defaults to pspalatro.elf
#                (release) or build/dev/pspalatro_dev.elf (dev -O0 -g build).
#
# Extracts candidate addresses (0x088xxxxx PSP user-RAM range, plus anything
# after EPC=/RA=/PC: markers), runs psp-addr2line on each, and prints
# `addr -> file.c:line (function)`. Release -Ofast builds resolve EPC+RA;
# dev -O0 -g builds resolve every address with full line info.
#
# Exit codes:
#   0 — decoded at least one address
#   1 — no addresses found / no ELF / addr2line missing

set -uo pipefail

PROJECT_ROOT=$(git rev-parse --show-toplevel 2>/dev/null || pwd)
cd "$PROJECT_ROOT"

CRASH_LOG="${1:-}"
ELF="${2:-}"

# ── Locate crash log ────────────────────────────────────────────────────
if [ -z "$CRASH_LOG" ]; then
    for cand in "$HOME/.config/ppsspp/PSP/GAME/PSPalatroBGTest/crash.log" \
                "$HOME/.config/ppsspp/PSP/GAME/PSPalatro/crash.log" \
                "$PROJECT_ROOT/ppsspp-crash.log"; do
        if [ -f "$cand" ]; then
            CRASH_LOG="$cand"
            break
        fi
    done
fi
if [ -z "$CRASH_LOG" ] || [ ! -f "$CRASH_LOG" ]; then
    echo "ERROR: no crash log found (pass one as arg 1)" >&2
    exit 1
fi

# ── Locate ELF ──────────────────────────────────────────────────────────
if [ -z "$ELF" ]; then
    for cand in "$PROJECT_ROOT/pspalatro.elf" "$PROJECT_ROOT/build/dev/pspalatro_dev.elf"; do
        if [ -f "$cand" ]; then
            ELF="$cand"
            break
        fi
    done
fi
if [ -z "$ELF" ] || [ ! -f "$ELF" ]; then
    echo "ERROR: no ELF found (build first, or pass one as arg 2)" >&2
    exit 1
fi

ADDR2LINE=$(command -v psp-addr2line || echo "$(psp-config --psp-prefix 2>/dev/null)/bin/psp-addr2line")
if [ -z "$ADDR2LINE" ] || [ ! -x "$ADDR2LINE" ]; then
    echo "ERROR: psp-addr2line not found" >&2
    exit 1
fi

echo "Decoding: $CRASH_LOG"
echo "ELF:      $ELF"
echo ""

# ── Extract addresses ───────────────────────────────────────────────────
# Any hex token in the PSP user-RAM range, plus 0x-prefixed tokens that follow
# EPC=/RA=/PC: markers (addresses may also be printed without the 0x prefix in
# some register-dump formats, e.g. "R31=08801234").
# Shell arithmetic filters the range portably (BSD awk lacks strtonum).
mapfile -t ADDRS < <(grep -oE '(0x)?[0-9A-Fa-f]{8}' "$CRASH_LOG" \
    | tr 'A-F' 'a-f' \
    | sed 's/^0x//' \
    | sort -u \
    | while read -r a; do
          v=$((16#$a))
          [ "$v" -ge $((16#08800000)) ] && [ "$v" -le $((16#09ffffff)) ] && echo "$a"
      done)

if [ ${#ADDRS[@]} -eq 0 ]; then
    echo "No decodeable addresses found in $CRASH_LOG"
    exit 1
fi

# ── Decode ──────────────────────────────────────────────────────────────
# -Ofast release ELFs have symbols but no -g line info: addr2line prints
# "func at ??:?" — keep that (function-level decode is the EPC/RA release
# path). Only skip addresses that resolve to no function at all ("??").
DECODED=0
for addr in "${ADDRS[@]}"; do
    out=$("$ADDR2LINE" -e "$ELF" -f -C -s -p "0x$addr" 2>/dev/null)
    if [ -z "$out" ] || [[ "$out" != *" at "* ]]; then
        continue
    fi
    func=${out%% at *}
    if [ "$func" = "??" ]; then
        continue
    fi
    printf '0x%s -> %s\n' "$addr" "$out"
    DECODED=1
done

if [ "$DECODED" -eq 0 ]; then
    echo "No symbols resolved (is the ELF unstripped? release -Ofast decodes to function names only; dev -O0 -g adds line numbers)"
    exit 1
fi

exit 0
