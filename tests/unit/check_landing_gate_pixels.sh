#!/usr/bin/env bash
# check_landing_gate_pixels.sh — the landing gate must be able to skip the frozen
# pixel tier without losing its boot/CI assertions (#2585).
#
# The committed 25-screen golden baseline is frozen/known-red while #2585 is
# open (25/25 anchors are stale). A handoff gate that always runs the pixel
# stage cannot pass; --no-pixels must make the skip explicit, must not invoke
# golden-fast, and must leave the cold-boot/CI stages intact. The default path
# must keep calling golden-fast unchanged.
set -uo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
GATE="$ROOT/scripts/gates/landing-gate.sh"

fails=0
pass=0
ok() { pass=$((pass + 1)); printf '  PASS: %s\n' "$1"; }
bad() { fails=$((fails + 1)); printf '  FAIL: %s\n' "$1"; }

[ -f "$GATE" ] || { echo "FATAL: missing $GATE" >&2; exit 2; }

WORK="$(mktemp -d "${TMPDIR:-/tmp}/landing-gate-pixels.XXXXXX")" || exit 2
trap 'rm -rf "$WORK"' EXIT
FIX="$WORK/repo"
mkdir -p "$FIX/scripts/gates" "$FIX/scripts/lib" "$FIX/bin" "$FIX/runtime"
cp "$GATE" "$FIX/scripts/gates/landing-gate.sh"
cp "$ROOT/scripts/check-ci-runs.py" "$FIX/scripts/check-ci-runs.py"
: > "$FIX/runtime/Balatro.exe"
printf '' > "$FIX/Makefile"
cat >> "$FIX/Makefile" <<'MK'
GOLDEN_RUNTIME ?= $(PSP_GAME_DIR)
qa-case:
	@echo "QA_STUB ok"
MK
cat > "$FIX/scripts/golden-fast.sh" <<'STUB'
#!/usr/bin/env bash
printf '%s\n' "$*" >> "$STUB_LOG"
echo "GOLDEN_STUB called"
exit 0
STUB
chmod +x "$FIX/scripts/golden-fast.sh"
cat > "$FIX/bin/gh" <<'STUB'
#!/usr/bin/env bash
case "$*" in
    *actions/permissions*) printf '{"enabled":false}'; exit 0 ;;
    *) exit 0 ;;
esac
STUB
chmod +x "$FIX/bin/gh"

CALLED="$FIX/golden-called"

run_gate() {
    rm -f "$CALLED"
    OUT="$(cd "$FIX" && GOLDEN_RUNTIME="$FIX/runtime" STUB_LOG="$CALLED" \
        PATH="$FIX/bin:$PATH" bash scripts/gates/landing-gate.sh "$@" 2>&1)"
    RC=$?
}

# 1. --no-pixels skips golden-fast and still passes the boot/CI stages.
run_gate --no-pixels
if [ "$RC" -eq 0 ]; then ok "--no-pixels exits 0 when boot/CI pass"; else bad "--no-pixels exited $RC: $OUT"; fi
if [ ! -e "$CALLED" ]; then ok "--no-pixels does not invoke golden-fast"; else bad "--no-pixels invoked golden-fast: $(cat "$CALLED")"; fi
if printf '%s' "$OUT" | grep -q 'A: skipped'; then ok "--no-pixels reports stage A as skipped"; else bad "stage A was not reported skipped: $OUT"; fi
if printf '%s' "$OUT" | grep -qi 'pixel.*frozen\|frozen.*pixel'; then
    ok "the skip names the frozen pixel baseline"
else
    bad "the skip does not explain the frozen pixel baseline: $OUT"
fi
if printf '%s' "$OUT" | grep -q 'B: ok'; then ok "--no-pixels still runs the boot assertion"; else bad "boot assertion did not run: $OUT"; fi

# 2. the default remains the pixel gate: it still calls golden-fast.
run_gate --no-markers
if [ -e "$CALLED" ]; then ok "default landing gate still invokes golden-fast"; else bad "default landing gate skipped golden-fast: $OUT"; fi
if [ "$RC" -eq 0 ]; then ok "default landing gate passes when golden-fast passes"; else bad "default landing gate exited $RC: $OUT"; fi

# 3. make golden-status is the cheap runtime-free preflight. The baseline may be
# stale (exit 5) or refreshed/clean (exit 0); either way the report must run.
# The root Makefile includes PSPSDK's build.mak, so a host-only runner without
# psp-config cannot parse it; say so rather than failing on the environment.
if ! command -v psp-config >/dev/null 2>&1; then
    echo "  SKIP: make golden-status — psp-config is not on PATH (host-only runner)"
else
    STATUS_OUT="$(make -s -C "$ROOT" golden-status 2>&1)"
    STATUS_RC=$?
    if { [ "$STATUS_RC" -eq 0 ] || [ "$STATUS_RC" -eq 5 ] || [ "$STATUS_RC" -eq 2 ]; } \
       && printf '%s' "$STATUS_OUT" | grep -q 'stale beyond the bound\|No screen is stale'; then
        ok "make golden-status reports the baseline stale check (rc=$STATUS_RC)"
    else
        bad "make golden-status did not report the baseline stale check (rc=$STATUS_RC): $STATUS_OUT"
    fi
fi

printf '\nlanding-gate-pixels: %d passed, %d failed\n' "$pass" "$fails"
[ "$fails" -eq 0 ]
