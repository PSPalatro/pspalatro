#!/usr/bin/env bash
# check_edit_gate_suites.sh — one failed suite must not mark later suites failed (#2734).
#
# Drives the shipped edit-gate.sh against a two-suite fixture where the first
# suite fails and the second passes. Before the per-iteration `rc=0` reset the
# second suite inherited the first failure and was reported FAIL; the gate must
# name only test_fail.
set -uo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
GATE="$ROOT/scripts/gates/edit-gate.sh"
RESOLVER="$ROOT/scripts/gates/resolve_paths.py"
for f in "$GATE" "$RESOLVER"; do
    [ -f "$f" ] || { echo "FATAL: missing $f" >&2; exit 2; }
done

WORK="$(mktemp -d "${TMPDIR:-/tmp}/edit-gate-suites.XXXXXX")" || exit 2
trap 'rm -rf "$WORK"' EXIT
FIX="$WORK/repo"
mkdir -p "$FIX/scripts/gates" "$FIX/tests/gates" "$FIX/tests/unit" "$FIX/src" "$FIX/bin"
cp "$GATE" "$FIX/scripts/gates/edit-gate.sh"
cp "$RESOLVER" "$FIX/scripts/gates/resolve_paths.py"

# The edit-gate needs Python 3.11+ (tomllib) for resolve_paths.py. A host can
# have an older `python3` first on PATH (macOS /usr/bin/python3 is 3.9); pin a
# 3.11+ interpreter explicitly so this check does not depend on ambient PATH.
PY311=""
for cand in python3 /Library/Frameworks/Python.framework/Versions/3.12/bin/python3 \
            /opt/homebrew/bin/python3 /usr/local/bin/python3; do
    command -v "$cand" >/dev/null 2>&1 || continue
    if "$cand" -c 'import sys, tomllib; assert sys.version_info >= (3, 11)' >/dev/null 2>&1; then
        PY311="$(command -v "$cand")"
        break
    fi
done
if [ -z "$PY311" ]; then
    echo "SKIP: no Python 3.11+ interpreter with tomllib on PATH" >&2
    exit 0
fi
cat > "$FIX/bin/python3" <<SH
#!/usr/bin/env bash
exec "$PY311" "\$@"
SH
chmod +x "$FIX/bin/python3"

# Isolate the check from the host Python/Pillow probe; this fixture is about
# suite rc propagation, not the interpreter preflight.
cat > "$FIX/scripts/check-python-env.sh" <<'SH'
#!/usr/bin/env bash
exit 0
SH
chmod +x "$FIX/scripts/check-python-env.sh"

cat > "$FIX/tests/gates/path-map.toml" <<'TOML'
[files]
"src/fake.c" = ["test_fail", "test_pass"]
TOML
cat > "$FIX/tests/gates/path-map.overlay.toml" <<'TOML'
[files_build]
"src/fake.c" = false
TOML
cat > "$FIX/tests/unit/Makefile" <<'MK'
.PHONY: test_fail test_pass
test_fail:
	@true
test_pass:
	@true
MK
cat > "$FIX/tests/unit/test_fail" <<'SH'
#!/usr/bin/env bash
echo "simulated suite failure"
exit 1
SH
cat > "$FIX/tests/unit/test_pass" <<'SH'
#!/usr/bin/env bash
echo "simulated suite pass"
exit 0
SH
chmod +x "$FIX/tests/unit/test_fail" "$FIX/tests/unit/test_pass"

git -C "$FIX" init -q -b main
git -C "$FIX" config user.email test@example.com
git -C "$FIX" config user.name test
printf 'build/\n' > "$FIX/.gitignore"
printf 'base\n' > "$FIX/src/fake.c"
git -C "$FIX" add .
git -C "$FIX" commit -qm "fixture base"
printf 'change\n' >> "$FIX/src/fake.c"
git -C "$FIX" add src/fake.c
git -C "$FIX" commit -qm "change fake.c"

OUT="$(cd "$FIX" && PATH="$FIX/bin:$PATH" bash scripts/gates/edit-gate.sh --base HEAD~1 --budget 60 2>&1)"
RC=$?

pass=0
fail=0
ok() { pass=$((pass + 1)); printf '  PASS: %s\n' "$1"; }
bad() { fail=$((fail + 1)); printf '  FAIL: %s\n' "$1"; }

[ "$RC" -eq 1 ] && ok "the gate exits 1 for the failing suite" || bad "gate exited $RC, expected 1: $OUT"
if printf '%s' "$OUT" | grep -q 'test_fail: FAIL'; then
    ok "the failing first suite is named FAIL"
else
    bad "the failing first suite was not named FAIL: $OUT"
fi
if printf '%s' "$OUT" | grep -q 'test_pass: FAIL'; then
    bad "the later passing suite was reported FAIL (rc leaked): $OUT"
else
    ok "the later passing suite is not reported FAIL"
fi
if printf '%s' "$OUT" | grep -q 'verdict: findings — failed:.*test_fail' \
   && ! printf '%s' "$OUT" | grep -q 'verdict: findings — failed:.*test_pass'; then
    ok "the verdict names only test_fail"
else
    bad "the verdict misreports the failed set: $OUT"
fi

printf '\nedit-gate-suites: %d passed, %d failed\n' "$pass" "$fail"
[ "$fail" -eq 0 ]
