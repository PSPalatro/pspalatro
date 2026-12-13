#!/usr/bin/env bash
# check_hooks_path.sh — scripts/check-hooks-path.sh must warn when this repo's hook
# guards are shadowed, pass when they are wired, and change nothing.
#
# WHY THIS EXISTS (#2490)
# A global `core.hooksPath` shadowed the repo's `.githooks/`, so every pre-commit guard
# was inert and nothing said so — six conflict markers reached a pushed branch while the
# lane that exists to catch them had not run. A check that only ever passes would give the
# same false comfort, so both arms are driven here against a throwaway repo.
#
#   - case A: core.hooksPath unset            -> warns (git falls back to .git/hooks)
#   - case B: relative `.githooks`            -> passes
#   - case C: absolute `<repo>/.githooks`     -> passes (same answer, two spellings)
#   - case D: somewhere else                  -> warns, naming both values + installer
#   - case E: read-only                       -> local config identical before/after
#   - case F: not a repository                -> rc 2, claims nothing
#
# Each case runs in a fixture repo under $TMPDIR with a private HOME and no system config,
# so the host's own hooks path cannot make the fixture pass or fail by accident.
#
# Usage: check_hooks_path.sh   (no arguments)
# Wired into tests/unit/Makefile as `check-hooks-path`.

set -u

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
CHECK="$ROOT/scripts/check-hooks-path.sh"

fail=0
problem() { printf 'ERROR: %s\n' "$1"; fail=1; }
show() { printf '%s\n' "$1" | sed 's/^/        /' | tail -6; }

[ -x "$CHECK" ] || { echo "ERROR: missing or not executable: $CHECK"; exit 1; }

WORK="$(mktemp -d "${TMPDIR:-/tmp}/hooks-path.XXXXXX")" || exit 1
trap 'rm -rf "$WORK"' EXIT

mkdir -p "$WORK/home" "$WORK/repo"
export HOME="$WORK/home"
export GIT_CONFIG_NOSYSTEM=1
export GIT_CONFIG_GLOBAL="$WORK/home/.gitconfig"
cd "$WORK/repo" || exit 1
git init -q .
git config user.email test@example.com
git config user.name "hooks-path test"
mkdir -p .githooks
printf '#!/usr/bin/env bash\nexit 0\n' > .githooks/pre-commit
chmod +x .githooks/pre-commit

run() { bash "$CHECK" --repo "$WORK/repo"; }

# ── case A: unset warns ─────────────────────────────────────────────────────
git config --unset core.hooksPath 2>/dev/null || true
OUT="$(run 2>&1)"; RC=$?
[ "$RC" -eq 1 ] || { problem "an unset core.hooksPath did not warn (rc=$RC) — the repo's guards are not running"; show "$OUT"; }
printf '%s\n' "$OUT" | grep -q 'unset' || { problem "the unset case does not say what git falls back to"; show "$OUT"; }
printf '%s\n' "$OUT" | grep -q 'install-hooks.sh' || { problem "the warning does not name the installer"; show "$OUT"; }

# ── case B: the repo value passes ───────────────────────────────────────────
git config core.hooksPath .githooks
OUT="$(run 2>&1)"; RC=$?
[ "$RC" -eq 0 ] || { problem "the repo's own .githooks did not pass (rc=$RC)"; show "$OUT"; }

# ── case C: an absolute spelling of the same path passes ────────────────────
git config core.hooksPath "$WORK/repo/.githooks"
OUT="$(run 2>&1)"; RC=$?
[ "$RC" -eq 0 ] || { problem "an absolute '.githooks' did not pass (rc=$RC) — the same path is two spellings"; show "$OUT"; }

# ── case D: a shadow warns, naming both values and the installer ────────────
git config core.hooksPath "$WORK/elsewhere"
OUT="$(run 2>&1)"; RC=$?
[ "$RC" -eq 1 ] || { problem "a shadowed hooks path did not warn (rc=$RC)"; show "$OUT"; }
printf '%s\n' "$OUT" | grep -q "$WORK/elsewhere" || { problem "the warning does not name the shadowing value"; show "$OUT"; }
EXPECTED_PHYS="$(cd "$WORK/repo/.githooks" && pwd -P)"
printf '%s\n' "$OUT" | grep -q "$EXPECTED_PHYS" || { problem "the warning does not name the expected value"; show "$OUT"; }
printf '%s\n' "$OUT" | grep -q 'install-hooks.sh' || { problem "the warning does not name the installer"; show "$OUT"; }

# ── case E: the check itself changes no config ──────────────────────────────
BEFORE="$(git config --local --list)"
run >/dev/null 2>&1 || true
AFTER="$(git config --local --list)"
[ "$BEFORE" = "$AFTER" ] || { problem "the check modified git config"; }

# ── case F: not a repository claims nothing ─────────────────────────────────
OUT="$(bash "$CHECK" --repo "$WORK/home" 2>&1)"; RC=$?
[ "$RC" -eq 2 ] || { problem "a non-repository did not exit 2 (rc=$RC)"; show "$OUT"; }

# ── the gate reads a shadow as findings, not could-not-audit ────────────────
# shellcheck source=/dev/null
. "$ROOT/scripts/lib/verdict.sh"
STATE="$(verdict_state check-hooks-path 1)"
[ "$STATE" = "findings" ] \
  || { problem "rc 1 maps to '$STATE' — a shadow is a defect in the clone, not an unmeasurable state (#2490)"; }

if [ "$fail" -ne 0 ]; then
  echo "❌ check-hooks-path: FAILED"
  exit 1
fi
echo "✅ check-hooks-path: OK — warns when the repo's guards are shadowed or unset (naming both values and the installer), passes on the repo value in either spelling, changes no config, and reads as findings in the gate"
