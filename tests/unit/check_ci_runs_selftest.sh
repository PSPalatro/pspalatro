#!/usr/bin/env bash
# check_ci_runs_selftest.sh — absent CI must read differently from failing CI (#1966).
#
# WHY THIS EXISTS
# #1966 recorded a push that produced no Actions run at all — `total_count: 0`,
# no run object, while the very next push to the same branch ran normally. The
# repository had no way to *notice* that: at a glance "no run" and "a red run"
# are the same absence of green, which is how a real gate defect spent ten days
# reading as an external excuse (#1532 → #1961).
#
# scripts/check-ci-runs.py makes absence a verdict of its own (exit 4, NO RUNS).
# This drives every state it can return, against a stub `gh` on PATH, so the
# classification cannot quietly collapse — in particular that a red run is never
# reported as "pending", and that NO RUNS is never reported as anything else.
#
# Teeth check (do this when changing it): the cases below fail if
# check-ci-runs.py is replaced by something that always prints "looks fine". A
# guard that cannot fail against every state it claims to distinguish is not a
# guard; run it after touching classify() or the exit codes.
#
# Usage: check_ci_runs_selftest.sh [repo-root]   # default: ../.. from this file
# Wired into tests/unit/Makefile as `check-ci-runs-selftest` (a prerequisite of
# run) and mirrored at the root as `make check-ci-runs`.

set -u

ROOT="${1:-$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)}"
CHECK="$ROOT/scripts/check-ci-runs.py"

checks=0
failures=0

problem() { printf 'ERROR: %s\n' "$1"; failures=$((failures + 1)); }

[ -f "$CHECK" ] || { echo "FATAL: missing $CHECK"; exit 2; }

D=$(mktemp -d "${TMPDIR:-/tmp}/ci-runs-selftest.XXXXXX") || exit 2
trap 'rm -rf "$D"' EXIT

HEAD=1111111111111111111111111111111111111111

# ── a stub `gh` that answers from $CI_FIXTURE ───────────────────────────────
# Each fixture is a directory holding:
#   runs.tsv      the per-run rows check-ci-runs.py asks for
#   pull.tsv      the branch/sha pair for --pr
# The stub is a real executable on PATH, so the code under test is exercised
# exactly as shipped — no monkeypatching of the module under test.
mkdir -p "$D/bin"
cat >"$D/bin/gh" <<'STUB'
#!/usr/bin/env bash
# Stub gh. Answers only what check-ci-runs.py asks for, from $CI_FIXTURE.
args="$*"
case "$args" in
  *"pulls/"*)
    [ -f "$CI_FIXTURE/pull.tsv" ] && cat "$CI_FIXTURE/pull.tsv" && exit 0
    echo "HTTP 404" >&2; exit 1 ;;
  *"actions/runs"*"total_count"*)
    [ -f "$CI_FIXTURE/runs.tsv" ] || { echo "[]" ; exit 0; }
    n=$(grep -c . "$CI_FIXTURE/runs.tsv" 2>/dev/null || echo 0)
    printf '%s\t%s\n' "$n" "$n"
    exit 0 ;;
  *"actions/runs"*)
    [ -f "$CI_FIXTURE/runs.tsv" ] && cat "$CI_FIXTURE/runs.tsv"
    exit 0 ;;
  *api*) echo "HTTP 500" >&2; exit 1 ;;
esac
exit 0
STUB
chmod +x "$D/bin/gh"

# ── helpers ─────────────────────────────────────────────────────────────────
# `fixture` (re)creates the fixture directory AND its pull.tsv, so a case that
# does not care about PR resolution still has one and a case that deletes it (the
# unreadable-PR case) starts from a known state.
fixture() { # <name> — reset the fixture dir and write a valid pull.tsv
    rm -rf "$D/fx"; mkdir -p "$D/fx"
    printf '%s\t%s\n' "test-branch" "$HEAD" >"$D/fx/pull.tsv"
}

add_run() { # <id> <status> <conclusion> [sha]
    printf '%s\t%s\t%s\t%s\t%s\t%s\n' \
        "$1" "${4:-$HEAD}" "$2" "$3" "pull_request" \
        "https://example.test/runs/$1" >>"$D/fx/runs.tsv"
}

run_check() { # → prints the exit code, output lands in $D/out
    local rc=0
    PATH="$D/bin:$PATH" CI_FIXTURE="$D/fx" \
        python3 "$CHECK" --repo example/test --branch test-branch --pr 7 \
        >"$D/out" 2>&1 || rc=$?
    printf '%s' "$rc"
}

expect_rc() { # <want> <label>
    local want="$1" got
    got=$(run_check)
    checks=$((checks + 1))
    if [ "$got" != "$want" ]; then
        problem "${2:-case}: expected exit $want, got $got"
        sed 's/^/        /' "$D/out"
    fi
}

expect_text() { # <substring> <label>
    checks=$((checks + 1))
    if ! grep -Fq -- "$1" "$D/out"; then
        problem "${2:-case}: missing diagnostic: $1"
        sed 's/^/        /' "$D/out"
    fi
}

refute_text() {
    checks=$((checks + 1))
    if grep -Fq -- "$1" "$D/out"; then
        problem "${2:-case}: output should NOT contain: $1"
        sed 's/^/        /' "$D/out"
    fi
}

# 1. every run succeeded → RAN PASS, exit 0.
fixture
add_run 1001 completed success
add_run 1002 completed success
expect_rc 0 "all runs succeeded"
expect_text "RAN PASS" "all runs succeeded"

# 2. a run failed → RAN FAIL, exit 1. This is the state that must never be
#    softened into "pending" or "no runs": it executed and has a log.
fixture
add_run 1003 completed success
add_run 1004 completed failure
expect_rc 1 "a run failed"
expect_text "RAN FAIL" "a run failed"
refute_text "NO RUNS" "a failed run is not an absent one"

# 3. no run has concluded yet → PENDING, exit 0. A check that went red in the
#    minute before its verdict arrived would teach people to ignore it.
fixture
add_run 1005 in_progress ""
expect_rc 0 "run in progress"
expect_text "PENDING" "run in progress"
refute_text "NO RUNS" "a pending run exists"

# 4. one run finished red while another is still going → RAN FAIL, not PENDING.
#    The waiting run must not hide the verdict that already landed.
fixture
add_run 1006 completed failure
add_run 1007 in_progress ""
expect_rc 1 "one failed while another still runs"
expect_text "RAN FAIL" "one failed while another still runs"
refute_text "PENDING" "a finished failure outranks a pending sibling"

# 5. THE #1966 CASE: runs exist for the branch, none for this head sha. This is
#    the state the whole script exists for and the one a badge cannot show.
fixture
add_run 1008 completed success "9999999999999999999999999999999999999999"
expect_rc 4 "runs for the branch but not this sha"
expect_text "NO RUNS" "no run for this sha"
expect_text "no Actions run object exists" "no run for this sha"
refute_text "RAN PASS" "a sibling sha's run is not this head's run"

# 6. ...and its output must carry the four ruled-out causes and the next steps, so
#    the reader is not left to re-derive #1966 from scratch.
expect_text "ruled out" "NO RUNS names what is already ruled out"
expect_text "billing" "NO RUNS points at the billing page"
expect_text "Do NOT attribute a cause" "NO RUNS refuses to guess a cause"

# 7. no runs at all for the branch → still NO RUNS, not a pass.
fixture
expect_rc 4 "no runs on the branch at all"
expect_text "NO RUNS" "no runs on the branch"

# 8. a run that was cancelled or only skipped verified nothing — that is the
#    #1966 failure mode in a different hat, so it must not read as a pass.
fixture
add_run 1009 completed skipped
expect_rc 1 "run skipped"
expect_text "RAN FAIL" "a skipped run is not a pass"
fixture
add_run 1010 completed cancelled
expect_rc 1 "run cancelled"
expect_text "RAN FAIL" "a cancelled run is not a pass"

# 9. a check that cannot determine must say so and must NOT claim a verdict.
#    Skipping itself is how a gate passes while reporting nothing (#1299).
fixture
cat >"$D/bin/gh" <<'BROKEN'
#!/usr/bin/env bash
echo "HTTP 503" >&2
exit 1
BROKEN
chmod +x "$D/bin/gh"
expect_rc 3 "api unavailable"
expect_text "UNKNOWN" "api unavailable"
refute_text "RAN PASS" "an unreadable api is not a pass"
refute_text "NO RUNS" "an unreadable api is not an absent run"

# 10. ...and the same when the PR itself cannot be read. The broken stub is
#     removed first so this case fails for the PR reason alone — left in place it
#     would exit 3 for the API reason and pass without testing anything.
rm -f "$D/bin/gh"
fixture
rm -f "$D/fx/pull.tsv"
expect_rc 3 "PR unreadable"
expect_text "could not read PR" "PR unreadable"
refute_text "NO RUNS" "an unreadable PR is not an absent run"
refute_text "RAN PASS" "an unreadable PR is not a pass"

echo ""
if [ "$failures" -eq 0 ]; then
    echo "  ✅ check-ci-runs: $checks case(s) — absent CI reads differently from failing CI, and nothing skips itself"
    exit 0
fi
echo "  ❌ check-ci-runs: $failures of $checks case(s) failed"
exit 1