#!/usr/bin/env bash
# verify-loop.sh — Post-fix verification pipeline: build → test → verdict
#
# Runs the full verification loop and outputs a structured JSON verdict.
# Designed for AI agent pipelines: deterministic, idempotent, machine-readable.
#
# Usage:
#   scripts/verify-loop.sh [options]
#
# Options:
#   --clean         Force clean build (default: incremental)
#   --runtime DIR   Deployed game dir for golden-frame test (skips if absent)
#   --issue ID      Multica issue ID to post verdict comment to
#   --issue-id ID   Alias for --issue
#   --json          Output JSON verdict to stdout (default)
#   --summary       Output human-readable summary
#   --timeout SEC   PPSSPP headless timeout (default: 60)
#   --ppsspp BIN    PPSSPP binary path (default: ppsspp)
#
# Exit codes:
#   0  All checks passed
#   1  One or more checks failed
#   2  Harness error (build system, missing deps, etc.)
#   3  NOT RECORDED HERE: nothing failed, but the golden-frame gate could not run
#      because this tree has no golden frames (#2617). Not a pass.
#
# Output:
#   JSON verdict to stdout (unless --summary):
#     { "overall": "PASS"|"FAIL"|"NOT_RECORDED", "golden_record": "recorded"|"map-only"|"absent",
#       "steps": [...], "summary": "..." }

set -euo pipefail

PROJECT_ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$PROJECT_ROOT"

# #2617: step 3 needs a golden frame to compare. A tree that has the map but not the
# frames (option 1's public shape) used to reach the harness and fail with
# "HARNESS FAIL: no golden at … (first run? use --update-golden)" — the command that
# records nothing. That is not a failed check and not a pass: no assertion was made.
. "$PROJECT_ROOT/scripts/lib/golden-record.sh" \
    || { echo "ERROR: cannot source scripts/lib/golden-record.sh" >&2; exit 2; }
GOLDEN_STATE="$(golden_record_state)"

# ── defaults ──────────────────────────────────────────────────────────────────
CLEAN=0
RUNTIME=""
ISSUE_ID=""
JSON_MODE=1
TIMEOUT=60
PPSSPP_BIN="ppsspp"

while [ $# -gt 0 ]; do
    case "$1" in
        --clean)     CLEAN=1; shift ;;
        --runtime)   RUNTIME="$2"; shift 2 ;;
        --issue)     ISSUE_ID="$2"; shift 2 ;;
        --issue-id)  ISSUE_ID="$2"; shift 2 ;;
        --json)      JSON_MODE=1; shift ;;
        --summary)   JSON_MODE=0; shift ;;
        --timeout)   TIMEOUT="$2"; shift 2 ;;
        --ppsspp)    PPSSPP_BIN="$2"; shift 2 ;;
        *) echo "unknown arg: $1" >&2; exit 2 ;;
    esac
done

# ── step tracking ─────────────────────────────────────────────────────────────
STEPS=()
add_step() {
    local name="$1" status="$2" detail="${3:-}"
    STEPS+=("{\"name\":\"$name\",\"status\":\"$status\",\"detail\":\"$detail\"}")
}

# ── Step 1: Clean build ───────────────────────────────────────────────────────
echo "--- Step 1: Build ---"
BUILD_START=$(date +%s)

if [ "$CLEAN" -eq 1 ]; then
    BUILD_OUTPUT=$(make clean 2>&1 && make 2>&1) && BUILD_OK=1 || BUILD_OK=0
else
    BUILD_OUTPUT=$(make 2>&1) && BUILD_OK=1 || BUILD_OK=0
fi

BUILD_END=$(date +%s)
BUILD_DURATION=$((BUILD_END - BUILD_START))

if [ "$BUILD_OK" -eq 1 ]; then
    # Verify EBOOT exists
    EBOOT_PATH=$(find . -name 'EBOOT.PBP' -not -path './build/*' 2>/dev/null | head -1)
    if [ -n "$EBOOT_PATH" ]; then
        add_step "build" "PASS" "EBOOT.PBP built in ${BUILD_DURATION}s"
        echo "  PASS: build (${BUILD_DURATION}s)"
    else
        add_step "build" "FAIL" "build succeeded but EBOOT.PBP not found"
        echo "  FAIL: build succeeded but no EBOOT.PBP"
    fi
else
    BUILD_ERRORS=$(echo "$BUILD_OUTPUT" | grep -i "error:" | head -5 || echo "unknown")
    add_step "build" "FAIL" "build failed in ${BUILD_DURATION}s: ${BUILD_ERRORS}"
    echo "  FAIL: build (${BUILD_DURATION}s)"
    # Build failure is fatal — skip remaining steps
    BUILD_OUTPUT_SHORT=$(echo "$BUILD_OUTPUT" | tail -20)
    echo "  Last 20 lines of build output:"
    echo "$BUILD_OUTPUT_SHORT" | sed 's/^/    /'
fi

# ── Step 2: Unit tests ────────────────────────────────────────────────────────
if [ "$BUILD_OK" -eq 1 ]; then
    echo "--- Step 2: Unit tests ---"
    TEST_START=$(date +%s)
    TEST_OUTPUT=$(make test 2>&1) && TEST_OK=1 || TEST_OK=0
    TEST_END=$(date +%s)
    TEST_DURATION=$((TEST_END - TEST_START))

    if [ "$TEST_OK" -eq 1 ]; then
        TEST_FAILURES=$(echo "$TEST_OUTPUT" | grep -oE "[0-9]+ FAIL" | head -1 || echo "0 FAIL")
        add_step "unit_tests" "PASS" "${TEST_FAILURES} — ${TEST_DURATION}s"
        echo "  PASS: unit tests (${TEST_DURATION}s)"
    else
        TEST_FAILURES=$(echo "$TEST_OUTPUT" | grep -oE "[0-9]+ FAIL" | head -1 || echo "unknown")
        add_step "unit_tests" "FAIL" "${TEST_FAILURES} — ${TEST_DURATION}s"
        echo "  FAIL: unit tests (${TEST_DURATION}s)"
    fi
else
    add_step "unit_tests" "SKIP" "build failed"
    echo "  SKIP: unit tests (build failed)"
fi

# ── Step 3: Headless integration (golden frame) ───────────────────────────────
INTEGRATION_SKIPPED=0
INTEGRATION_NOT_RECORDED=0
if [ "$BUILD_OK" -eq 1 ] && [ "$GOLDEN_STATE" != "recorded" ]; then
    # #2617: no frame, no pixel verdict. Saying SKIP would suggest the caller chose
    # not to run it (as a missing --runtime does); saying FAIL would call the tree
    # broken. It is its own state, and it is why this run is not a full verification.
    echo "--- Step 3: Headless integration (golden frame) — NOT RECORDED HERE ---"
    golden_record_report "verify-loop step 3"
    add_step "integration" "NOT_RECORDED" "the golden record is not in this tree — no pixel was compared"
    echo "  NOT RECORDED: integration (no golden frames in this tree)"
    INTEGRATION_NOT_RECORDED=1
elif [ "$BUILD_OK" -eq 1 ] && [ -n "$RUNTIME" ] && [ -d "$RUNTIME" ]; then
    echo "--- Step 3: Headless integration (golden frame) ---"
    INT_START=$(date +%s)

    # Build render-test EBOOT
    INT_BUILD=$(make EBOOT.PBP RENDER_TEST=1 FRAMEBUFFER_DUMP=1 2>&1) && INT_BUILD_OK=1 || INT_BUILD_OK=0

    if [ "$INT_BUILD_OK" -eq 1 ]; then
        HOME_DIR=$(mktemp -d)
        trap "rm -rf '$HOME_DIR'" EXIT

        # --require-runtime: verify-loop's exit code is its verdict, so an
        # unrunnable golden must not masquerade as a pass. Without it a --runtime
        # dir that merely exists (e.g. flat assets but no Balatro.exe) makes the
        # harness exit 0 via its SKIP path and this step is recorded as PASS
        # without ever comparing a pixel.
        INT_OUTPUT=$(bash tests/integration/ppsspp_headless_smoke.sh \
            --eboot EBOOT.PBP --runtime "$RUNTIME" --home "$HOME_DIR" \
            --timeout "$TIMEOUT" --require-runtime 2>&1) && INT_OK=1 || INT_OK=0

        INT_END=$(date +%s)
        INT_DURATION=$((INT_END - INT_START))

        if [ "$INT_OK" -eq 1 ]; then
            add_step "integration" "PASS" "golden frame matched — ${INT_DURATION}s"
            echo "  PASS: integration (${INT_DURATION}s)"
        else
            INT_DETAIL=$(echo "$INT_OUTPUT" | grep -E "(FAIL|SKIP|HARNESS)" | head -3 || echo "unknown")
            add_step "integration" "FAIL" "${INT_DETAIL} — ${INT_DURATION}s"
            echo "  FAIL: integration (${INT_DURATION}s)"
        fi
    else
        INT_END=$(date +%s)
        INT_DURATION=$((INT_END - INT_START))
        add_step "integration" "FAIL" "render-test build failed — ${INT_DURATION}s"
        echo "  FAIL: integration (render-test build failed)"
    fi
else
    if [ -z "$RUNTIME" ] || [ ! -d "$RUNTIME" ]; then
        add_step "integration" "SKIP" "no --runtime dir (Balatro.exe unavailable)"
        echo "  SKIP: integration (no runtime dir)"
        INTEGRATION_SKIPPED=1
    else
        add_step "integration" "SKIP" "build failed"
        echo "  SKIP: integration (build failed)"
    fi
fi

# ── restore normal EBOOT ─────────────────────────────────────────────────────
if [ "$BUILD_OK" -eq 1 ]; then
    make EBOOT.PBP >/dev/null 2>&1 || true
fi

# ── verdict ───────────────────────────────────────────────────────────────────
OVERALL="PASS"
for step_json in "${STEPS[@]}"; do
    if echo "$step_json" | grep -q '"status":"FAIL"'; then
        OVERALL="FAIL"
        break
    fi
done

# Count results. `grep -c` prints 0 and exits 1 when nothing matches, so `|| echo 0`
# appended a second line and every summary read "2 passed, 0\n0 skipped". Take the
# number it printed and ignore only its exit status.
count_status() { printf '%s\n' "${STEPS[@]}" | grep -c "\"status\":\"$1\"" || true; }
PASS_COUNT=$(count_status PASS)
FAIL_COUNT=$(count_status FAIL)
SKIP_COUNT=$(count_status SKIP)

# #2617: "nothing failed" and "everything was judged" are different claims. A run
# whose only gap is the golden half is not a failure, and its `overall` must not say
# PASS — a machine reading PASS would repeat the silence this branch removes.
if [ "$OVERALL" = "PASS" ] && [ "$INTEGRATION_NOT_RECORDED" -eq 1 ]; then
    OVERALL="NOT_RECORDED"
fi

# Summary line
if [ "$OVERALL" = "PASS" ] && [ "$INTEGRATION_SKIPPED" -eq 0 ]; then
    SUMMARY="All checks passed (${PASS_COUNT} passed, ${SKIP_COUNT} skipped)"
elif [ "$OVERALL" = "PASS" ]; then
    # The only step that inspects rendered pixels never ran, so "all checks
    # passed" would overstate what was verified. INTEGRATION_SKIPPED existed for
    # this purpose but was never consulted.
    SUMMARY="Executed checks passed, but the golden-frame gate was SKIPPED (${PASS_COUNT} passed, ${SKIP_COUNT} skipped) — not a full verification"
elif [ "$OVERALL" = "NOT_RECORDED" ]; then
    # #2617: the record is not in this tree, so no frame was compared. The executed
    # checks passed; the pixel claim was never made.
    SUMMARY="Executed checks passed, but the golden-frame gate was NOT RECORDED — this tree has no golden frames (${PASS_COUNT} passed, ${SKIP_COUNT} skipped) — not a full verification"
else
    SUMMARY="${FAIL_COUNT} failed, ${PASS_COUNT} passed, ${SKIP_COUNT} skipped"
fi

# Build JSON
STEPS_JSON=$(printf '%s,' "${STEPS[@]}" | sed 's/,$//')
VERDICT="{\"overall\":\"$OVERALL\",\"golden_record\":\"$GOLDEN_STATE\",\"steps\":[$STEPS_JSON],\"summary\":\"$SUMMARY\",\"build_duration\":$BUILD_DURATION,\"timestamp\":\"$(date -u +%Y-%m-%dT%H:%M:%SZ)\"}"

# ── output ────────────────────────────────────────────────────────────────────
if [ "$JSON_MODE" -eq 1 ]; then
    echo "$VERDICT"
else
    echo ""
    echo "═══════════════════════════════════════════════════════════════════════"
    if [ "$OVERALL" = "PASS" ] && [ "$INTEGRATION_SKIPPED" -eq 0 ]; then
        echo "  ✅ VERDICT: PASS — $SUMMARY"
    elif [ "$OVERALL" = "PASS" ]; then
        echo "  ⚠️  VERDICT: PASS (incomplete) — $SUMMARY"
    elif [ "$OVERALL" = "NOT_RECORDED" ]; then
        echo "  ⏸  VERDICT: NOT RECORDED — $SUMMARY"
        echo "     Nothing failed, but no pixel was compared: this is not a pass (#2617)."
    else
        echo "  ❌ VERDICT: FAIL — $SUMMARY"
    fi
    echo "═══════════════════════════════════════════════════════════════════════"
    echo ""
fi

# ── post to issue ─────────────────────────────────────────────────────────────
if [ -n "$ISSUE_ID" ] && command -v multica &>/dev/null; then
    echo "Posting verdict to issue $ISSUE_ID..."

    # Build comment body
    COMMENT_FILE=$(mktemp)
    cat > "$COMMENT_FILE" <<EOF
## Verification Loop Result

**Verdict:** $OVERALL

| Step | Status |
|------|--------|
$(for step_json in "${STEPS[@]}"; do
    name=$(echo "$step_json" | grep -o '"name":"[^"]*"' | cut -d'"' -f4)
    status=$(echo "$step_json" | grep -o '"status":"[^"]*"' | cut -d'"' -f4)
    detail=$(echo "$step_json" | grep -o '"detail":"[^"]*"' | cut -d'"' -f4)
    case "$status" in
        PASS) icon="✅" ;;
        FAIL) icon="❌" ;;
        SKIP) icon="⏭" ;;
        NOT_RECORDED) icon="⏸" ;;
        *) icon="?" ;;
    esac
    echo "| $name | $icon $status — $detail |"
done)

**Timestamp:** $(date -u +%Y-%m-%dT%H:%M:%SZ)
EOF

    multica issue comment add "$ISSUE_ID" --content-file "$COMMENT_FILE" || \
        echo "WARNING: Failed to post comment to issue $ISSUE_ID"

    rm -f "$COMMENT_FILE"
fi

# ── exit ──────────────────────────────────────────────────────────────────────
case "$OVERALL" in
    PASS) exit 0 ;;
    NOT_RECORDED) exit 3 ;;
    *) exit 1 ;;
esac
