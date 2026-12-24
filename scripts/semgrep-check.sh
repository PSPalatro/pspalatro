#!/usr/bin/env bash
# ─────────────────────────────────────────────────────────────────────────────
# PSPalatro hard-rule gate — AGENTS.md conventions as a failing check.
#
#  1. The src/main.c coordination rule — docs/project/CONTEXT.md, Hard Rules #1:
#       "Do not touch files in src/screen/, src/ui/ui.c, src/ui/ui_screens.h,
#        src/draw_core.c, src/graphics.c, src/graphics_api.h, src/ingame.c,
#        src/main.c without checking for concurrent ScreenDef work."
#       commit gate: a change this commit does NOT carry (left in the working
#       tree) fails, because that is the edit nobody reviewed. A change the
#       commit DOES carry is deliberate and passes with PSP_LATRO_ALLOW_MAIN_C=1
#       — main.c is the unity-build root, so a deliberate marker is wanted;
#       impossibility is not. Deliberately NOT PSP_LATRO_FORCE_COMMIT: that one
#       skips the whole fast lane (.githooks/pre-commit) and this narrow marker
#       keeps every other check running.
#       (A semgrep rule can only match file text, not changes, so this
#       rule is enforced here instead of in semgrep-rules/.)
#
#  2. "No malloc/free in hot paths — use static pools and fixed arrays."
#       semgrep rule: semgrep-rules/no-malloc-free-hot-path.yml
#       (ERROR severity; file-level whitelist for legit allocators).
#
# Exit codes:
#   0 — clean (all gates pass)
#   1 — hard-rule violation(s) found (semgrep match; a main.c change this
#       commit does not carry; or a staged main.c change without the
#       deliberate marker)
#   2 — the check itself broke (semgrep missing, git error) — report as
#       tooling breakage, NOT as a rule violation.
#
# Usage: bash scripts/semgrep-check.sh                 # full gate (CI + local fast lane)
#        bash scripts/semgrep-check.sh --main-c-only   # main.c coordination gate only
# CI:   invoked from .github/workflows/ci.yml ("Semgrep rules" job).
# ─────────────────────────────────────────────────────────────────────────────
set -u

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT" || exit 2   # anchor git + semgrep to this repo regardless of invocation dir
FAIL=0
OUT="$(mktemp)"
trap 'rm -f "$OUT"' EXIT

MAIN_C_ONLY=0
case "${1:-}" in
    --main-c-only) MAIN_C_ONLY=1 ;;
    "") ;;
    *) echo "usage: $0 [--main-c-only]" >&2; exit 2 ;;
esac

echo "── 1/2  main.c coordination gate (CONTEXT.md Hard Rule 1) ───"
# Two signals, because the old single one could not be satisfied:
#   UNSTAGED — main.c differs from the index: an edit this commit is not
#     carrying, i.e. the untracked-looking change the rule is worried about.
#     (A staged deletion or rename shows up here too.)
#   STAGED   — main.c is part of the commit being made. Deliberate by
#     definition of the escape, so it passes with PSP_LATRO_ALLOW_MAIN_C=1.
#     Not PSP_LATRO_FORCE_COMMIT: that one skips the whole fast lane, which is
#     the wholesale bypass this narrow marker exists to avoid.
# Reading `git status --porcelain` conflated these: it is non-empty for a
# staged change, so every commit carrying main.c failed the gate and the only
# way past was `git commit --no-verify`, which discards every other fast-lane
# check as well (#1439). Committed changes since any base stay ignored:
# reviewed/merged features that touched main.c must not fail CI.
MAIN_C_UNSTAGED=$(git diff --name-only -- src/main.c 2>/dev/null | grep -c '^' || true)
MAIN_C_STAGED=$(git diff --cached --name-only -- src/main.c 2>/dev/null | grep -c '^' || true)
MERGE_IN_PROGRESS=0
git rev-parse -q --verify MERGE_HEAD >/dev/null 2>&1 && MERGE_IN_PROGRESS=1
if [ "${MAIN_C_UNSTAGED:-0}" -ne 0 ]; then
    echo "❌ src/main.c has changes this commit does not carry — CONTEXT.md Hard Rule 1"
    echo "   Stage them with this commit (or revert: git checkout -- src/main.c)"
    echo "   Concurrent ScreenDef work is what the rule asks you to rule out."
    FAIL=1
elif [ "$MERGE_IN_PROGRESS" = "1" ] && [ "${MAIN_C_STAGED:-0}" -ne 0 ]; then
    # A merge commit commonly carries upstream main.c edits staged against the
    # first parent. That is not a local main.c edit; allow it when the index is
    # exactly one parent's blob, and require the deliberate marker only for a
    # merge resolution that changed main.c beyond both parents.
    INDEX_BLOB=$(git rev-parse -q --verify :src/main.c 2>/dev/null || true)
    HEAD_BLOB=$(git rev-parse -q --verify HEAD:src/main.c 2>/dev/null || true)
    MERGE_BLOB=$(git rev-parse -q --verify MERGE_HEAD:src/main.c 2>/dev/null || true)
    if [ -n "$INDEX_BLOB" ] && { [ "$INDEX_BLOB" = "$MERGE_BLOB" ] || [ "$INDEX_BLOB" = "$HEAD_BLOB" ]; }; then
        echo "✅ src/main.c: merge commit carries a parent's main.c — no marker needed"
    elif [ "${PSP_LATRO_ALLOW_MAIN_C:-0}" != "1" ]; then
        echo "❌ this merge commit resolves src/main.c differently from both parents — CONTEXT.md Hard Rule 1"
        echo "   If the resolution is deliberate: PSP_LATRO_ALLOW_MAIN_C=1 git commit ..."
        echo "   That marker speaks only for main.c — the rest of the fast lane still runs."
        FAIL=1
    else
        echo "✅ src/main.c: merge resolution marked deliberate"
    fi
elif [ "${MAIN_C_STAGED:-0}" -ne 0 ] && [ "${PSP_LATRO_ALLOW_MAIN_C:-0}" != "1" ]; then
    echo "❌ this commit changes src/main.c — CONTEXT.md Hard Rule 1"
    echo "   main.c is the unity-build root: an edit there re-orders the whole"
    echo "   compilation unit, so it should be deliberate and reviewed."
    echo "   If it is:  PSP_LATRO_ALLOW_MAIN_C=1 git commit ..."
    echo "   That marker speaks only for main.c — the rest of the fast lane still"
    echo "   runs. Do not reach for PSP_LATRO_FORCE_COMMIT or --no-verify here:"
    echo "   both drop every other check along with this one."
    FAIL=1
else
    echo "✅ src/main.c: nothing left uncommitted"
fi

echo "── 2/2  semgrep hard rules ──────────────────────────────────"
if [ "$MAIN_C_ONLY" = "1" ]; then
    echo "⏭️  skipped: --main-c-only (semgrep not installed locally; main.c gate still enforced)"
elif ! command -v semgrep >/dev/null 2>&1; then
    echo "❌ semgrep not installed. Install it first:"
    echo "   brew install semgrep   # macOS"
    echo "   pipx install semgrep   # Linux / CI"
    exit 2
else
# ERROR-severity findings → exit 1 (blocking). Fatal tool errors → exit 2.
# --error: semgrep >=1.x exits 0 by default even on blocking findings.
# shellcheck disable=SC2086
semgrep --config "$ROOT/semgrep-rules" --severity ERROR --error --metrics off \
    --include '*.c' --include '*.h' "$ROOT/src" > "$OUT" 2>&1
SEMGREP_RC=$?
if [ "$SEMGREP_RC" -eq 1 ]; then
    echo "❌ Hard-rule violations found (no-malloc-free-hot-path):"
    cat "$OUT"
    FAIL=1
elif [ "$SEMGREP_RC" -ne 0 ]; then
    echo "❌ semgrep itself failed (exit $SEMGREP_RC) — tooling issue, not a rule violation:"
    cat "$OUT"
    exit 2
else
    echo "✅ semgrep: no hard-rule violations in src/"
fi
fi

echo "─────────────────────────────────────────────────────────────"
if [ "$FAIL" -eq 0 ]; then
    echo "✅ All hard-rule gates passed."
else
    echo "❌ Hard-rule gate FAILED — see violations above."
    exit 1
fi
