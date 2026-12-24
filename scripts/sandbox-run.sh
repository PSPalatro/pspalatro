#!/usr/bin/env bash
# sandbox-run.sh — Single-shot sandbox provision, execute, validate, push, cleanup.
#
# Usage:
#   scripts/sandbox-run.sh --id <task-id> --cmd "<shell-command>" [--push] [--no-cleanup]
#
# Example:
#   scripts/sandbox-run.sh \
#     --id fix-button-leak \
#     --cmd "sed -i 's/old/new/g' src/ui/button.c && make landing-gate" \
#     --push
#
# Output (JSON to stdout):
#   {"exit": 0, "branch": "agent/fix-button-leak"}
#   {"exit": 1, "error": "make landing-gate failed", "sandbox_dir": ".agent_sandboxes/fix-button-leak"}
#
# Exit codes:
#   0 — all good, branch pushed (if --push)
#   1 — command failed, sandbox left in place for debugging

set -euo pipefail
# shellcheck disable=SC1091
source "$(cd "$(dirname "$0")/lib" && pwd)/retry.sh"
# shellcheck disable=SC1091
source "$(cd "$(dirname "$0")/lib" && pwd)/worktree.sh"

SCRIPT_NAME="sandbox-run"

# Unified JSON output wrapper
json_output() {
    local status="$1" exit_code="$2" summary="$3" details_json="$4"
    local state_json="${5:-{\"scripts.${SCRIPT_NAME}.last_exit\":${exit_code}}}"
    cat <<JSONEOF
{"script":"${SCRIPT_NAME}","version":1,"status":"${status}","exit_code":${exit_code},"state_update":${state_json},"summary":"${summary//\"/\\\"}","details":${details_json},"errors":[]}
JSONEOF
}

SANDBOX_ROOT=".agent_sandboxes"
ORIGIN="origin"
BASE_BRANCH="develop"

# ── Parse args ──────────────────────────────────────────────────────────────
ID=""
CMD=""
PUSH=false
CLEANUP=true

while [[ $# -gt 0 ]]; do
    case "$1" in
        --id) ID="$2"; shift 2 ;;
        --cmd) CMD="$2"; shift 2 ;;
        --push) PUSH=true; shift ;;
        --no-cleanup) CLEANUP=false; shift ;;
        *) json_output "FAIL" 1 "Unknown arg: $1" "{\"error\":\"Unknown arg: $1\"}"; exit 1 ;;
    esac
done

if [[ -z "$ID" || -z "$CMD" ]]; then
    json_output "FAIL" 1 "--id and --cmd are required" "{\"error\":\"--id and --cmd are required\"}"
    exit 1
fi

BRANCH="agent/${ID}"
SANDBOX_DIR="${SANDBOX_ROOT}/${ID}"

# ── Step 1: Fetch latest origin ─────────────────────────────────────────────
echo >&2 "[sandbox] fetching origin/${BASE_BRANCH}..."
git fetch "${ORIGIN}" "${BASE_BRANCH}" 2>&1

# ── Step 2: Provision worktree ──────────────────────────────────────────────
if [[ -d "$SANDBOX_DIR" ]]; then
    if ! worktree_guard_cleanup_target "$SANDBOX_DIR"; then
        DETAILS_JSON="{\"error\":\"Refusing to remove current working directory\",\"sandbox_dir\":\"${SANDBOX_DIR}\"}"
        json_output "FAIL" 1 "Refusing to remove current working directory" "${DETAILS_JSON}"
        exit 1
    fi
    echo >&2 "[sandbox] WARNING: ${SANDBOX_DIR} exists, removing..."
    git worktree remove --force "${SANDBOX_DIR}" 2>&1
fi

echo >&2 "[sandbox] creating worktree at ${SANDBOX_DIR} on branch ${BRANCH}..."
git worktree add -b "${BRANCH}" "${SANDBOX_DIR}" "origin/${BASE_BRANCH}" 2>&1

# ── Step 3: Execute command inside sandbox ──────────────────────────────────
echo >&2 "[sandbox] running: ${CMD}"
set +e
(
    cd "${SANDBOX_DIR}"
    eval "${CMD}" 2>&1
)
CMD_EXIT=$?
set -e

echo >&2 "[sandbox] command exit code: ${CMD_EXIT}"

# ── Step 4: Handle result ───────────────────────────────────────────────────
if [[ $CMD_EXIT -ne 0 ]]; then
    DETAILS_JSON="{\"error\":\"Command failed with exit ${CMD_EXIT}\",\"sandbox_dir\":\"${SANDBOX_DIR}\",\"branch\":\"${BRANCH}\"}"
    json_output "FAIL" 1 "Command failed with exit ${CMD_EXIT}" "${DETAILS_JSON}"
    # Leave sandbox in place for debugging. User inspects and cleans up.
    exit 1
fi

# ── Step 5: Commit any uncommitted changes ──────────────────────────────────
(
    cd "${SANDBOX_DIR}"
    if ! git diff --quiet --cached || ! git diff --quiet; then
        git add -A
        git commit -m "agent: ${ID}" 2>&1 || true
    fi
) 2>&1

# ── Step 6: Push branch ─────────────────────────────────────────────────────
if [[ "$PUSH" == true ]]; then
    echo >&2 "[sandbox] pushing ${BRANCH} to ${ORIGIN}..."
    (
        cd "${SANDBOX_DIR}"
        git push "${ORIGIN}" "${BRANCH}" 2>&1
    )
    PUSH_EXIT=$?
    if [[ $PUSH_EXIT -ne 0 ]]; then
        DETAILS_JSON="{\"error\":\"Push failed with exit ${PUSH_EXIT}\",\"sandbox_dir\":\"${SANDBOX_DIR}\",\"branch\":\"${BRANCH}\"}"
        json_output "FAIL" 1 "Push failed with exit ${PUSH_EXIT}" "${DETAILS_JSON}"
        exit 1
    fi
fi

# ── Step 7: Cleanup ─────────────────────────────────────────────────────────
if [[ "$CLEANUP" == true ]]; then
    if ! worktree_guard_cleanup_target "$SANDBOX_DIR"; then
        DETAILS_JSON="{\"error\":\"Refusing to remove current working directory\",\"sandbox_dir\":\"${SANDBOX_DIR}\"}"
        json_output "FAIL" 1 "Refusing to remove current working directory" "${DETAILS_JSON}"
        exit 1
    fi
    echo >&2 "[sandbox] removing worktree..."
    git worktree remove "${SANDBOX_DIR}" 2>&1
fi

DETAILS_JSON="{\"branch\":\"${BRANCH}\"}"
json_output "PASS" 0 "Sandbox ${ID} complete (branch: ${BRANCH})" "${DETAILS_JSON}"
