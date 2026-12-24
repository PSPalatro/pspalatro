#!/usr/bin/env bash
# #2555 control: one panel acceptance command; frozen goldens never read green,
# an unreadable golden state is could-not-audit, and panel failures fail.
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
SCRIPT="$ROOT/scripts/gates/panel-acceptance.sh"
FAIL=0

run_case() {
    local name="$1" expect_rc="$2" expect="$3" build="$4" run="$5" golden="$6"
    local out rc=0
    out="$(PANEL_ACCEPTANCE_BUILD="$build" PANEL_ACCEPTANCE_RUN="$run" \
        PANEL_ACCEPTANCE_GOLDEN="$golden" bash "$SCRIPT" 2>&1)" || rc=$?
    if [ "$rc" -eq "$expect_rc" ] && printf '%s' "$out" | grep -qF "$expect"; then
        printf '  PASS: %s\n' "$name"
    else
        printf '  FAIL: %s (rc=%s expected %s; wanted %q)\n%s\n' "$name" "$rc" "$expect_rc" "$expect" "$out"
        FAIL=$((FAIL + 1))
    fi
}

run_case "frozen goldens report explicitly and never green" 0 \
    "FROZEN / KNOWN-STALE (#2585)" true true "sh -c 'exit 5'"
run_case "clean baseline reports clean" 0 "CLEAN" true true "true"
run_case "unreadable golden state is could-not-audit" 2 \
    "COULD-NOT-AUDIT" true true "sh -c 'exit 2'"
run_case "panel suite build failure fails" 1 \
    "did not build" false true "true"
run_case "panel acceptance failure fails" 1 \
    "panel acceptance checks failed" true false "true"

if [ "$FAIL" -ne 0 ]; then
    printf 'check_panel_acceptance: %s FAILED\n' "$FAIL"
    exit 1
fi
printf 'check_panel_acceptance: all checks passed\n'
