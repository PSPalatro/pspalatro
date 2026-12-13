#!/usr/bin/env bash
# #2258: the golden harness must export an absolute hermetic HOME.
#
# #2252 shipped the fix (canonicalise HOME_DIR before `export HOME`) with manual
# verification only: nothing in tests/unit/ drives the harness's arg path, so a
# future edit can reintroduce a relative export silently. This control drives the
# SHIPPED harness with a relative --home and observes the HOME it exports — no
# emulator, no network, no PPSSPP.
#
# HOW IT OBSERVES — `bash -x`, not a probe child. The first child processes the
# harness runs after the export are `grep` (the EBOOT marker check) and then a
# `python3` provenance step; neither reports HOME, and on a machine whose
# interpreter resolves a $HOME-relative dylib shim the python3 dies under ANY
# hermetic HOME (measured: dyld aborting on
# `$HOME/.local/lib/libnomallocstacklogging.dylib`, absolute or relative).
# Depending on a surviving child would make this control host-fragile — the
# exact class of breakage #2252 is about. The -x trace renders the export
# itself (`+ export HOME=...`), which is bash-stable output, and the drive
# exits at the marker check before any emulator, python, or network is touched.
#
# What it proves, per case:
#   1. a relative --home is exported ABSOLUTE (the #2252 property);
#   2. the exported HOME is UNDER the calling directory (hermetic, not the real
#      $HOME, not some other cwd-relative directory);
#   3. the same drive against a harness with the canonicalisation stripped
#      exports the relative input — i.e. this control genuinely bites, and a
#      revert fails it rather than passing quietly;
#   4. a missing --home still errors (exit 2), so the arg contract the fix sits
#      beside is held too.

set -eu
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
HARNESS="$ROOT/tests/integration/ppsspp_headless_smoke.sh"
D=$(mktemp -d "${TMPDIR:-/tmp}/golden-home.XXXXXX")
trap 'rm -rf "$D"' EXIT
# macOS symlinks /var -> /private/var: the harness canonicalises with
# cd+pwd (physical path), so compare against the physical $D too.
DABS="$(cd "$D" && pwd)"

checks=0
failures=0

pass() { checks=$((checks + 1)); echo "  ok: $1"; }
fail() { checks=$((checks + 1)); failures=$((failures + 1)); echo "  FAIL: $1"; }

# drive <harness> — runs the harness from $D with a relative --home and a dummy
# EBOOT carrying no frame_base marker, so it exits 2 at the marker check, AFTER
# the HOME setup and BEFORE any emulator, python, or network. Sets globals:
# DRIVE_RC, DRIVE_EXPORT (the exported HOME value, empty if never exported).
drive() {
    local harness="$1"
    rm -rf "$D/fx"
    mkdir -p "$D/fx"
    printf 'plain-eboot-without-marker' >"$D/fx/eboot.PBP"
    # The probe is never launched (the drive exits at the marker check), but
    # the harness validates --ppsspp with `command -v` BEFORE the HOME setup,
    # so it must resolve to something executable.
    printf '#!/bin/sh\nexit 0\n' >"$D/fx/probe"
    chmod +x "$D/fx/probe"
    DRIVE_RC=0
    DRIVE_EXPORT=""
    ( cd "$D" && bash -x "$harness" --eboot "$D/fx/eboot.PBP" \
        --home fx/build/golden-home --ppsspp "$D/fx/probe" \
        --runtime "$D/fx" --screen menu --timeout 10 \
        --workdir "$D/fx/work" >"$D/trace.log" 2>&1 ) || DRIVE_RC=$?
    local line
    line="$(grep -E '^\+* export HOME=' "$D/trace.log" | head -1 || true)"
    DRIVE_EXPORT="${line##*export HOME=}"
}

# reverted <src> <dst> — copy of the harness with the #2252 canonicalisation
# stripped (the exact pre-fix shape: export verbatim, then mkdir). Fails loudly
# if the surgery does not apply, so a refactored block cannot make case 3 pass
# vacuously.
reverted() {
    awk '/^# #2252/{skip=1} skip && /^export HOME="\$HOME_DIR"$/{print "export HOME=\"$HOME_DIR\""; print "mkdir -p \"$HOME\""; skip=0; next} !skip' \
        "$1" >"$2"
    if grep -q 'cd "\$HOME_DIR"' "$2"; then
        echo "  FAIL: revert surgery did not apply to $1" >&2
        return 1
    fi
    chmod +x "$2"
}

# case 1+2: relative in, absolute hermetic HOME exported.
drive "$HARNESS"
if [ "$DRIVE_RC" -ne 0 ] && [ "$DRIVE_RC" -ne 2 ]; then
    fail "drive exited $DRIVE_RC, expected a clean harness exit (0 or 2)"
elif [ -z "$DRIVE_EXPORT" ]; then
    fail "no 'export HOME=' in the trace — HOME setup never ran"
else
    case "$DRIVE_EXPORT" in
        /*) pass "relative --home exports absolute ($DRIVE_EXPORT)" ;;
        *)  fail "exported HOME is not absolute: $DRIVE_EXPORT" ;;
    esac
    case "$DRIVE_EXPORT" in
        "$DABS"/*) pass "exported HOME is under the calling directory (hermetic)" ;;
        *)      fail "exported HOME escapes the calling directory: $DRIVE_EXPORT" ;;
    esac
    if [ "$DRIVE_EXPORT" = "fx/build/golden-home" ]; then
        fail "exported HOME is the raw relative input — the #2252 fix is absent"
    else
        pass "exported HOME is not the raw relative input"
    fi
fi

# case 3: the control bites — same drive against the reverted harness must
# export the relative input.
if reverted "$HARNESS" "$D/reverted.sh"; then
    drive "$D/reverted.sh"
    if [ "$DRIVE_EXPORT" = "fx/build/golden-home" ]; then
        pass "reverted harness exports the relative input (control bites)"
    else
        fail "reverted harness exported '$DRIVE_EXPORT' — expected the relative input"
    fi
fi

# case 4: missing --home still errors.
if bash "$HARNESS" --eboot /dev/null 2>/dev/null; then
    fail "missing --home exited 0"
else
    rc=$?
    if [ "$rc" -eq 2 ]; then
        pass "missing --home exits 2"
    else
        fail "missing --home exits $rc, expected 2"
    fi
fi

echo ""
if [ "$failures" -eq 0 ]; then
    echo "  ✅ check-golden-home: $checks case(s) — relative home exports absolute and hermetic, revert fails, missing home errors"
    exit 0
fi
echo "  ❌ check-golden-home: $failures of $checks case(s) failed"
exit 1
