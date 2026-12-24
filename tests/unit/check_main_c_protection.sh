#!/usr/bin/env bash
# check_main_c_protection.sh — the main.c gate must be satisfiable by a
# deliberate commit, and must still catch an edit the commit does not carry.
#
# WHY THIS EXISTS
# #1439: the gate read `git status --porcelain -- src/main.c`, which is
# non-empty whenever main.c is *staged* — i.e. exactly when the commit being
# built carries the change. Every main.c commit failed the gate, and the escapes
# people reached for were `git commit --no-verify` or PSP_LATRO_FORCE_COMMIT=1,
# both of which discard every other fast-lane check with it. A gate whose only
# pass is a wholesale bypass is worse than no gate: it teaches the bypass it
# exists to prevent.
#
# The gate now separates the two signals the old one conflated:
#   * main.c differs from the index → this commit is NOT carrying it → fail
#     (the leftover-edit case the rule is actually worried about);
#   * main.c is staged → this commit IS carrying it → pass only with the
#     narrow, documented marker PSP_LATRO_ALLOW_MAIN_C=1. Narrow matters: the
#     marker may not be one that switches the rest of the fast lane off, or the
#     deliberate main.c change would still cost every other check.
#
# It runs the real scripts/semgrep-check.sh inside a scratch repo (with semgrep
# stubbed, so step 2 cannot decide these cases), so it tests the shipped file
# rather than a copy of its logic.
#
# Usage: check_main_c_protection.sh [repo-root]   # default: ../.. from this file
# Wired into tests/unit/Makefile as `check-main-c-protection` (prereq of run).

set -u

ROOT="${1:-$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)}"
SRC="$ROOT/scripts/semgrep-check.sh"
[ -f "$SRC" ] || { echo "FATAL: missing $SRC"; exit 2; }

fail=0
problem() { printf 'ERROR: %s\n' "$1"; fail=1; }

GATE_RC=0
GATE_OUT=""

make_fixture() {   # <dir> — scratch repo holding the real check script
    local d="$1"
    mkdir -p "$d/scripts" "$d/src" "$d/semgrep-rules" "$d/bin"
    cp "$SRC" "$d/scripts/semgrep-check.sh"
    printf 'int main(void) { return 0; }\n' > "$d/src/main.c"
    printf '#!/usr/bin/env bash\nexit 0\n' > "$d/bin/semgrep"
    chmod +x "$d/bin/semgrep"
    git -C "$d" -c init.defaultBranch=main init -q
    git -C "$d" config user.email test@example.invalid
    git -C "$d" config user.name test
    git -C "$d" add -A
    git -C "$d" -c core.hooksPath=/dev/null commit -qm base
}

gate() {           # <dir> [varname] [value] — sets GATE_RC and GATE_OUT
    local d="$1" var="${2:-}" val="${3:-1}"
    if [ -n "$var" ]; then
        (cd "$d" && env "$var=$val" PATH="$d/bin:$PATH" \
            bash scripts/semgrep-check.sh) >"$OUT_TMP" 2>&1
    else
        (cd "$d" && PATH="$d/bin:$PATH" bash scripts/semgrep-check.sh) >"$OUT_TMP" 2>&1
    fi
    GATE_RC=$?
    GATE_OUT="$(cat "$OUT_TMP")"
}

expect_exit() {    # <label> <want>
    local label="$1" want="$2"
    if [ "$GATE_RC" != "$want" ]; then
        problem "$label: expected exit $want, got $GATE_RC"
        printf '%s\n' "$GATE_OUT" | sed 's/^/    | /'
    fi
}

expect_text() {    # <label> <substring>
    case "$GATE_OUT" in
        *"$2"*) : ;;
        *) problem "$1: output does not mention '$2'"
           printf '%s\n' "$GATE_OUT" | sed 's/^/    | /' ;;
    esac
}

OUT_TMP="$(mktemp)"
D="$(mktemp -d)"
trap 'rm -rf "$D" "$OUT_TMP"' EXIT
make_fixture "$D" || { echo "FATAL: fixture setup failed"; exit 2; }

# 1. clean tree at HEAD → pass.
gate "$D"; expect_exit "clean tree" 0

# 2. main.c edited but not carried by any commit → fail.
printf 'int main(void) { return 1; }\n' > "$D/src/main.c"
gate "$D"; expect_exit "unstaged main.c edit" 1
expect_text "unstaged case" "does not carry"

# 3. main.c staged, unmarked → fail, naming the narrow escape and warning off
#    the wholesale ones.
git -C "$D" add src/main.c
gate "$D"; expect_exit "staged main.c, unmarked" 1
expect_text "staged case" "PSP_LATRO_ALLOW_MAIN_C=1"
expect_text "staged case" "--no-verify"
expect_text "staged case" "PSP_LATRO_FORCE_COMMIT"

# 4. main.c staged WITH the narrow marker → pass. This is #1439's point: the
#    commit that carries the change gets through without bypassing the lane.
gate "$D" PSP_LATRO_ALLOW_MAIN_C 1; expect_exit "staged main.c, marked" 0

# 5. a committed main.c change → pass. CI and `make pre-merge-check` run this
#    script on a committed tree; a merged main.c change must not fail CI.
git -C "$D" -c core.hooksPath=/dev/null commit -qm "touch main.c"
gate "$D"; expect_exit "committed main.c change" 0

# 6. the marker must not excuse a leftover edit: staged, then edited again.
printf 'int main(void) { return 2; }\n' > "$D/src/main.c"
git -C "$D" add src/main.c
printf 'int main(void) { return 3; }\n' > "$D/src/main.c"
gate "$D" PSP_LATRO_ALLOW_MAIN_C 1; expect_exit "marked but dirty" 1

# 7. the marker must be narrow: the lane-wide bypass may not satisfy this gate,
#    or a deliberate main.c change would still cost every other check.
git -C "$D" checkout -- src/main.c
gate "$D" PSP_LATRO_FORCE_COMMIT 1; expect_exit "lane-wide bypass is not the marker" 1
expect_text "narrowness case" "PSP_LATRO_ALLOW_MAIN_C=1"

# 8. --main-c-only is the local fallback when semgrep is not installed: it still
#    fails a leftover main.c edit and passes a clean tree without needing semgrep.
git -C "$D" reset -q --hard HEAD
rm -f "$D/bin/semgrep"
MAIN_C_ONLY_OUT="$(cd "$D" && bash scripts/semgrep-check.sh --main-c-only 2>&1)"; MAIN_C_ONLY_RC=$?
if [ "$MAIN_C_ONLY_RC" -ne 0 ]; then problem "main-c-only clean tree: expected exit 0, got $MAIN_C_ONLY_RC"; fi
case "$MAIN_C_ONLY_OUT" in
    *"--main-c-only"*) : ;;
    *) problem "main-c-only output does not name the skipped semgrep step" ;;
esac
printf 'int main(void) { return 4; }\n' > "$D/src/main.c"
MAIN_C_ONLY_OUT="$(cd "$D" && bash scripts/semgrep-check.sh --main-c-only 2>&1)"; MAIN_C_ONLY_RC=$?
if [ "$MAIN_C_ONLY_RC" -eq 1 ]; then :; else problem "main-c-only leftover edit: expected exit 1, got $MAIN_C_ONLY_RC"; fi
case "$MAIN_C_ONLY_OUT" in
    *"does not carry"*) : ;;
    *) problem "main-c-only leftover edit did not report the main.c rule" ;;
esac
git -C "$D" checkout -- src/main.c

# 9. a merge commit whose main.c change comes from the merged parent passes
#    without the deliberate marker (an empty merge base is not a local edit).
printf '#!/usr/bin/env bash\nexit 0\n' > "$D/bin/semgrep"
chmod +x "$D/bin/semgrep"
git -C "$D" reset -q --hard HEAD
git -C "$D" checkout -qb feature
printf 'feature\n' > "$D/FEATURE"
git -C "$D" add FEATURE
git -C "$D" -c core.hooksPath=/dev/null commit -qm "feature commit"
git -C "$D" checkout -q main
printf 'int main(void) { return 5; }\n' > "$D/src/main.c"
git -C "$D" add src/main.c
git -C "$D" -c core.hooksPath=/dev/null commit -qm "upstream main.c change"
git -C "$D" checkout -q feature
git -C "$D" merge --no-commit --no-ff main >/dev/null 2>&1 || true
if [ ! -f "$D/.git/MERGE_HEAD" ]; then
    problem "merge fixture did not leave MERGE_HEAD behind"
else
    gate "$D"; expect_exit "merge commit carrying parent main.c" 0
    expect_text "merge case" "no marker needed"
fi
git -C "$D" merge --abort >/dev/null 2>&1 || true

if [ "$fail" -ne 0 ]; then
    echo "  fix: step 1 of scripts/semgrep-check.sh must fail a main.c change the commit does not"
    echo "       carry, and pass a staged change only with PSP_LATRO_ALLOW_MAIN_C=1 (not a"
    echo "       lane-wide bypass such as PSP_LATRO_FORCE_COMMIT / --no-verify) (#1439)"
    exit 1
fi

printf 'check-main-c-protection: OK — 10 cases (clean, leftover, staged, marked, committed, marked+dirty, wrong-marker, main-c-only clean/dirty, merge-parent)\n'
