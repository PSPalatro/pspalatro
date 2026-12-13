#!/usr/bin/env bash
# check_bootstrap_date_portable.sh — #1999
#
# WHY THIS EXISTS
# scripts/bootstrap-worktree.sh computed the OpenLore analysis age with
#
#     date -j -f "%Y-%m-%d" "$ANALYSIS_DATE" "+%s" 2>/dev/null || echo "0"
#
# `date -j -f` is BSD/macOS only. GNU date has neither -j nor -f, so on Linux the
# call fails for EVERY input and the `|| echo "0"` fallback yields the Unix
# epoch. ANALYSIS_TS=0, AGE_DAYS≈20727, and the staleness warning fired
# unconditionally and forever — including for an analysis run seconds earlier.
# A warning that always fires is one nobody reads, and it masks the only case it
# exists for. Both CI jobs run on ubuntu-latest, so the checks are not
# macOS-shaped even though the PSP build is.
#
# WHAT THIS CHECKS
# That the script's date parsing works when `date` is GNU, and that the three
# outcomes are distinguishable: PARSED (with a real age), UNPARSEABLE, ABSENT.
# A genuine epoch must read as PARSED, not as a failure — conflating those two
# is the defect.
#
# HOW IT PROVES IT BITES
# A fake `date` is placed first on PATH that implements ONLY GNU semantics: it
# accepts `-d`, and rejects `-j`/`-f` exactly as GNU coreutils does. Under that
# `date`, the ORIGINAL script's expression yields 0 (the epoch) for a date that
# is genuinely recent; the fixed one yields the real timestamp. Both are run, and
# the check FAILS if the old form still "works" — so a regression to the BSD-only
# form is caught, and the test is not one that passes either way.
#
# Usage: check_bootstrap_date_portable.sh [path/to/bootstrap-worktree.sh]
set -uo pipefail

REPO_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
TARGET="${1:-$REPO_ROOT/scripts/bootstrap-worktree.sh}"

fails=0
pass() { echo "  PASS: $*"; }
fail() { echo "  FAIL: $*"; fails=$((fails + 1)); }

if [ ! -f "$TARGET" ]; then
    echo "  FAIL: no such file: $TARGET"
    exit 1
fi

WORK="$(mktemp -d)"
trap 'rm -rf "$WORK"' EXIT

# ── A `date` that is GNU, and nothing else ────────────────────────────────────
# Rejects -j and -f (GNU coreutils has neither), accepts -d.
cat > "$WORK/date" <<'GNU_DATE'
#!/usr/bin/env bash
# GNU-only date: understands -d, refuses -j/-f like real GNU coreutils.
for a in "$@"; do
  case "$a" in
    -j|-f|--utc|-u) echo "date: invalid option -- '$a'" >&2; exit 1 ;;
  esac
done
spec=""
prev=""
for a in "$@"; do
  if [ "$prev" = "-d" ]; then spec="$a"; fi
  prev="$a"
done
case "$* " in
  *"%s"*)
    if [ -n "$spec" ]; then
      # Only an ISO date is accepted, which is what the script passes.
      if [[ "$spec" =~ ^[0-9]{4}-[0-9]{2}-[0-9]{2}$ ]]; then
        printf '%s\n' "$(python3 -c "import calendar,sys,time
d=sys.argv[1]
y,m,dd=map(int,d.split('-'))
print(int(time.mktime(time.struct_time((y,m,dd,0,0,0,0,1,-1)))))" "$spec")"
        exit 0
      fi
    fi
    # No usable -d spec: this is the GNU behaviour the old code hit.
    echo "date: invalid date" >&2
    exit 1 ;;
  *)
    # %s-free invocations (e.g. plain "+%s" with no -d) are not the shape under test
    printf '%s\n' "$(/bin/date "$@")" ;;
esac
GNU_DATE
chmod +x "$WORK/date"

run_with_gnu_date() {
    # Extracts just parse_date_to_epoch from the script and runs it under GNU date.
    bash -c '
        set -uo pipefail
        # Pull the function out of the real script so the test exercises shipped code.
        eval "$(awk "/^parse_date_to_epoch\(\) \{/,/^\}/" "'"$TARGET"'")"
        parse_date_to_epoch "'"$1"'"
    ' 2>/dev/null
}

OLD_PATH="$PATH"
export PATH="$WORK:$PATH"

# ── 1. The old, BSD-only expression under GNU date ───────────────────────────
RECENT="2026-09-15"
OLD_TS=$(bash -c 'date -j -f "%Y-%m-%d" "'"$RECENT"'" "+%s" 2>/dev/null || echo "0"' 2>/dev/null)
NEW_OUT=$(run_with_gnu_date "$RECENT")
NEW_RC=$?
NEW_TS=$(printf '%s\n' "$NEW_OUT" | tail -1)

EXPECTED_TS=$(python3 -c "import time;print(int(time.mktime(time.struct_time((2026,9,15,0,0,0,0,1,-1)))))")

if [ "$OLD_TS" = "0" ]; then
    pass "control: the BSD-only form yields the epoch under GNU date (this is the defect)"
else
    fail "control did not reproduce: 'date -j -f' returned '$OLD_TS' under GNU date, expected 0"
fi

if [ "$NEW_RC" -ne 0 ] || [ "$NEW_TS" != "$EXPECTED_TS" ]; then
    fail "the fixed parser did not recover the real timestamp under GNU date (rc=$NEW_RC, got '$NEW_TS', want '$EXPECTED_TS')"
else
    pass "the fixed parser recovers the real timestamp under GNU date"
fi

# ── 2. The three outcomes are distinguishable ────────────────────────────────
OUT=$(run_with_gnu_date "")
if [ "$OUT" = "ABSENT" ]; then
    pass "an absent date reports ABSENT, not an epoch"
else
    fail "an absent date should report ABSENT, got: $(printf '%s' "$OUT" | tr '\n' ' ')"
fi

OUT=$(run_with_gnu_date "not-a-date")
if [ "$OUT" = "UNPARSEABLE" ]; then
    pass "a malformed date reports UNPARSEABLE, not an epoch"
else
    fail "a malformed date should report UNPARSEABLE, got: $(printf '%s' "$OUT" | tr '\n' ' ')"
fi

OUT=$(run_with_gnu_date "1970-01-01")
# UTC-anchored: the fake date resolves in local time, and on a non-UTC host
# 1970-01-01 local midnight is not epoch 0. What matters is that this reads as a
# PARSE, not as UNPARSEABLE -- that the epoch is never mistaken for a failure.
if [ "$(printf '%s' "$OUT" | head -1)" = "PARSED" ]; then
    pass "1970-01-01 reads as PARSED (a real epoch is a parse, not a failure)"
else
    fail "1970-01-01 should read as PARSED, got: $(printf '%s' "$OUT" | tr '\n' ' ')"
fi

# ── 3. An analysis run seconds ago must NOT be stale under GNU date ─────────
# This is the behaviour the player-visible warning depends on.
NOW_DAY=$(python3 -c "import datetime;print(datetime.date.today().isoformat())")
OUT=$(run_with_gnu_date "$NOW_DAY")
if [ "$(printf '%s' "$OUT" | head -1)" = "PARSED" ] && \
   [ "$(printf '%s' "$OUT" | tail -1)" -gt 0 ]; then
    pass "today's date parses under GNU date, so AGE_DAYS=0 and no warning fires"
else
    fail "today's date ($NOW_DAY) should parse under GNU date, got: $(printf '%s' "$OUT" | tr '\n' ' ')"
fi

# ── 4. The BSD form is only ever a FALLBACK, never the sole parse ────────────
# 'date -j -f' legitimately appears inside parse_date_to_epoch as the BSD
# fallback. What must not exist is a bare BSD-only call with an `|| echo "0"`
# epoch fallback, which is the shape that silently yielded 1970 on Linux.
if grep -qE 'date -j -f[^|]*"\+%s"[^|]*\|\| *echo *"0"' "$TARGET"; then
    fail "$TARGET still has a BSD-only parse with an '|| echo 0' epoch fallback"
else
    pass "no BSD-only parse with an '|| echo 0' epoch fallback remains"
fi

# GNU must be attempted before BSD, or a host with both would take BSD first.
GNULINE=$(grep -n 'date -d "\$input"' "$TARGET" | head -1 | cut -d: -f1)
BSDLINE=$(grep -n 'date -j -f "%Y-%m-%d" "\$input"' "$TARGET" | head -1 | cut -d: -f1)
if [ -n "$GNULINE" ] && [ -n "$BSDLINE" ] && [ "$GNULINE" -lt "$BSDLINE" ]; then
    pass "GNU (-d) is attempted before the BSD (-j -f) fallback"
else
    fail "expected a GNU 'date -d' attempt before the BSD fallback (gnu line='$GNULINE' bsd line='$BSDLINE')"
fi

# ── 5. syntax ────────────────────────────────────────────────────────────────
if bash -n "$TARGET" 2>/dev/null; then
    pass "bootstrap-worktree.sh parses"
else
    fail "bootstrap-worktree.sh does not parse"
fi

export PATH="$OLD_PATH"

echo ""
if [ "$fails" -eq 0 ]; then
    echo "check-bootstrap-date-portable: all checks passed"
    exit 0
fi
echo "check-bootstrap-date-portable: ${fails} check(s) FAILED"
exit 1