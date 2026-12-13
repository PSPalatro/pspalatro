#!/usr/bin/env bash
# check_hook_fast_lane.sh — the pre-commit hook must stay cheap, and the
# expensive gate must stay in the gate.
#
# WHY THIS EXISTS
# #1298: the pre-commit hook ran all of scripts/pre-merge-check.sh (clean unity
# build + full host suite, minutes per commit) whenever a .c/.h file was staged,
# so the documented workaround was `git commit --no-verify` — which threw away
# the cheap signal with the expensive one. The fix splits the two: a fast lane
# in the hook, the build-and-test gate in `make pre-merge-check`.
#
# A split like that decays in two directions, and both are visible in the file
# text, so this guard reads the scripts rather than trusting review:
#   1. weight creeping back into the hook (a `make pre-merge-check` reappearing
#      there restores the reason people bypass it);
#   2. the gate losing its teeth (the build or the test suite being dropped from
#      pre-merge-check.sh while the hook no longer covers them either).
# It also pins the fast lane's membership to the set #1298 specified, so a check
# silently disappearing from it is a failure rather than an omission.
#
# #1639 added a second lane at the last local moment — .githooks/pre-push ->
# scripts/pre-push-checks.sh — and the same two-decay shape applies to it (a build
# creeping into the push path, or a check dropping out), so section 7 reads it too.
#
# Usage: check_hook_fast_lane.sh [repo-root]   # default: ../.. from this file
# Wired into tests/unit/Makefile as `check-hook-fast-lane` (a prerequisite of run).

set -u

ROOT="${1:-$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)}"
HOOK="$ROOT/.githooks/pre-commit"
FAST="$ROOT/scripts/pre-commit-checks.sh"
GATE="$ROOT/scripts/pre-merge-check.sh"

fail=0
problem() { printf 'ERROR: %s\n' "$1"; fail=1; }

for f in "$HOOK" "$FAST" "$GATE"; do
    [ -f "$f" ] || { echo "FATAL: missing $f"; exit 2; }
done

# Code lines only — a comment may legitimately mention make/naming.
code_of() { grep -vE '^[[:space:]]*#' "$1"; }

# 1. The hook must not run the heavy gate, and must run the fast lane.
if code_of "$HOOK" | grep -q 'pre-merge-check'; then
    problem ".githooks/pre-commit invokes the pre-merge gate again — the commit path is heavy (#1298)"
fi
if ! code_of "$HOOK" | grep -q 'scripts/pre-commit-checks.sh'; then
    problem ".githooks/pre-commit does not run scripts/pre-commit-checks.sh"
fi

# 2. The fast lane must not build. No make invoked as a command, nothing that
#    shells out to the toolchain: that is what makes it commit-time cheap.
#    (Mentions inside echo strings are the reminder text, not an invocation, so
#    the pattern anchors on a command position: line start, after ;, &, |, $(.)
if code_of "$FAST" | grep -qE '(^|[;&|][[:space:]]*|\$\()[[:space:]]*make([[:space:]]|$)'; then
    problem "scripts/pre-commit-checks.sh runs make — a build cannot be in the commit path (#1298)"
fi

# 3. The gate must still build and test.
code_of "$GATE" | grep -q 'make clean && make' \
    || problem "scripts/pre-merge-check.sh no longer runs the clean build"
code_of "$GATE" | grep -qE 'make test([[:space:]]|;|$)' \
    || problem "scripts/pre-merge-check.sh no longer runs the host test suite"

# #1517: HEAD is checked independently of staged repairs, locally and in CI.
code_of "$GATE" | grep -q 'bash scripts/check-conflict-markers.sh --head' \
    || problem "pre-merge gate no longer checks committed conflict markers"
# CI is refused account-wide and the workflow is deliberately removed (#1532):
# when ci.yml is absent there is no CI text to audit, and the committed-markers
# invariant is carried by the gate above and the pre-push lane below (both
# asserted here). Only audit CI text while a workflow exists to carry it.
if [ -f "$ROOT/.github/workflows/ci.yml" ]; then
code_of "$ROOT/.github/workflows/ci.yml" | grep -q 'run: bash scripts/check-conflict-markers.sh --head' \
    || problem "CI no longer checks committed conflict markers"
fi
if code_of "$FAST" | grep -q 'check-conflict-markers.sh --head'; then
    problem "pre-commit must allow a staged repair of markers in HEAD"
fi

# 4. The fast lane's membership is the set #1298 named.
for check in check-chg-record.sh check-context.sh semgrep-check.sh check-assets.sh check-tex-manifest.sh; do
    code_of "$FAST" | grep -q "$check" \
        || problem "fast lane no longer runs $check"
done
code_of "$FAST" | grep -q 'clang-format' \
    || problem "fast lane no longer checks formatting (CI's Code Style job)"
# …and over the same paths as CI, tests/ included: #1397 was that nothing under
# tests/ was ever style-checked, and narrowing the lane back to src/ would
# restore exactly that blind spot. Matched on the invocation, not on a mention —
# the lane's own "fix:" hint spells the pathspec out, so a loose pattern would
# be satisfied by the suggestion while the check itself skipped tests/.
code_of "$FAST" | grep -qE 'git clang-format --diff --staged -- src/ tests/' \
    || problem "fast lane's clang-format check no longer covers tests/ (CI does, #1397)"

# The lane must classify formatting by output, not by exit code: `git clang-format
# --diff` exits 1 *because* it has a diff, so an exit-code test reports every
# violation as tooling breakage. That misreading is what #1298 fixed in the lane
# and what #1397 fixed in CI — it must not come back on either side.
code_of "$FAST" | grep -qF "grep -Eq '^diff --git|^@@'" \
    || problem "fast lane no longer classifies clang-format by output — the exit code is not the signal (#1298/#1397)"

# 5. CI's Code Style job must report before it exits (#1397). All three ways it
#    produced a red badge with no message are visible in the workflow text:
#    classifying by exit code (which aborts the step under set -e), an unpinned
#    formatter, and a pathspec that skips tests/.
#    CI is refused account-wide and the workflow is deliberately removed (#1532):
#    with no ci.yml there is no Code Style job to audit, so this section runs
#    only while a workflow exists.
CI="$ROOT/.github/workflows/ci.yml"
if [ -f "$CI" ]; then
LINT_JOB=$(awk '/^  lint:/{f=1} f && /^  [a-z][a-z0-9-]*:$/ && !/^  lint:/{exit} f' "$CI" 2>/dev/null)
if [ -z "$LINT_JOB" ]; then
    problem "could not read the lint job out of .github/workflows/ci.yml"
else
    # Code lines only: the job's comments legitimately name all of these things
    # (they explain the bug), so an assertion that accepted a mention would be
    # satisfied by the explanation while the step itself regressed.
    LINT_CODE=$(printf '%s\n' "$LINT_JOB" | grep -vE '^[[:space:]]*#')
    printf '%s\n' "$LINT_CODE" | grep -qE '\|\|[[:space:]]*rc=\$\?' \
        || problem "CI's lint step does not capture git clang-format's exit code — under set -e the step aborts before reporting (#1397)"
    printf '%s\n' "$LINT_CODE" | grep -q 'cat /tmp/format.diff' \
        || problem "CI's lint step does not print the diff it found"
    printf '%s\n' "$LINT_CODE" | grep -qE 'PATHS=\(.*tests/' \
        || problem "CI's lint step does not check tests/ — a new test file goes unlinted (#1397)"
    printf '%s\n' "$LINT_CODE" | grep -qE 'CLANG_FORMAT_VERSION:[[:space:]]*[0-9]+\.[0-9]+\.[0-9]+' \
        || problem "CI's lint job does not pin a concrete clang-format version (#1397)"
    printf '%s\n' "$LINT_CODE" | grep -qF 'pipx install "clang-format==${CLANG_FORMAT_VERSION}"' \
        || problem "CI's lint install step does not use the pinned version (#1397)"
    if printf '%s\n' "$LINT_CODE" | grep -qE 'apt-get install -y clang-format([[:space:]]|$)'; then
        problem "CI's lint job installs clang-format unpinned from apt (#1397)"
    fi
fi
fi

# 6. Escapes documented, so the lane can be skipped deliberately rather than
#    bypassed wholesale with --no-verify.
code_of "$FAST" | grep -q 'PSP_LATRO_SKIP_FAST' \
    || problem "fast lane has no documented skip (PSP_LATRO_SKIP_FAST)"

# 7. The pre-push lane (#1639) is the same membership rule one moment later: the
#    seconds before the ref leaves the machine, which is the last local moment there
#    is (CI is refused account-wide, #1532). It decays the same two ways, and both are
#    readable in the file text — a build creeping back in, or a check quietly dropping
#    out of a lane whose whole value is that it is cheap enough to keep installed.
HOOK_PUSH="$ROOT/.githooks/pre-push"
FAST_PUSH="$ROOT/scripts/pre-push-checks.sh"
for f in "$HOOK_PUSH" "$FAST_PUSH"; do
    [ -f "$f" ] || { echo "FATAL: missing $f"; exit 2; }
done

# The hook must run the lane, and must not be the heavy gate.
if code_of "$HOOK_PUSH" | grep -q 'pre-merge-check'; then
    problem ".githooks/pre-push invokes the pre-merge gate — a push path that needs a build is the trap one step later (#1298)"
fi
if ! code_of "$HOOK_PUSH" | grep -q 'scripts/pre-push-checks.sh'; then
    problem ".githooks/pre-push does not run scripts/pre-push-checks.sh"
fi

# The lane must not build — same anchored pattern as the commit lane's.
if code_of "$FAST_PUSH" | grep -qE '(^|[;&|][[:space:]]*|\$\()[[:space:]]*make([[:space:]]|$)'; then
    problem "scripts/pre-push-checks.sh runs make — a build cannot be in the push path (#1639)"
fi

# Its membership: the two content invariants, and the marker check over HEAD (the
# committed snapshot, which is what a push carries) rather than the index.
for check in check-doc-index.py check-conflict-markers.sh; do
    code_of "$FAST_PUSH" | grep -q "$check" \
        || problem "pre-push lane no longer runs $check"
done
code_of "$FAST_PUSH" | grep -q 'check-conflict-markers.sh --head' \
    || problem "pre-push lane does not check the committed snapshot (check-conflict-markers.sh --head)"

# The escape: a hook with none is --no-verify'd, and then protects nothing.
code_of "$FAST_PUSH" | grep -q 'PSP_LATRO_SKIP_PRE_PUSH' \
    || problem "pre-push lane has no documented skip (PSP_LATRO_SKIP_PRE_PUSH)"

# Both hooks installed together, or a checkout carries one moment of a two-moment lane
# while its own docs say otherwise.
code_of "$ROOT/scripts/install-hooks.sh" | grep -q 'TARGET_HOOKS="pre-commit pre-push"' \
    || problem "scripts/install-hooks.sh no longer installs both pre-commit and pre-push (#1639)"

if [ "$fail" -ne 0 ]; then
    echo "  fix: the hook runs the fast lane only; the build + tests belong to make pre-merge-check (#1298)"
    exit 1
fi

printf 'check-hook-fast-lane: OK — hook is fast-lane only, pre-push lane is seconds-scale, gate still builds and tests, %s checks pinned\n' \
    "7"
