#!/usr/bin/env bash
#
# pre-commit-checks.sh — the fast lane the pre-commit hook runs (#1298).
#
# WHY THIS EXISTS
# The hook used to run all of scripts/pre-merge-check.sh on every commit that
# touched a .c/.h file: a clean unity build plus the full host test suite,
# minutes per commit. The predictable result was `git commit --no-verify`, which
# throws away the cheap signal with the expensive one (#1298). The commit path
# now runs only the checks that are about the change being committed and finish
# in seconds; the build-and-test gate stays in `make landing-gate` / `make release-gate`, run once
# before pushing.
#
# MEMBERSHIP RULE
# A check belongs here only if it costs ~seconds AND one commit can break it.
# Anything that needs a build does not belong here: the game compiles as a unity
# TU, so there is no cheap build check to offer — the build IS the expensive
# part. The checks below are exactly the CI jobs that are cheap to mirror
# (Code Style, Semgrep, context references, asset constraints, texture manifest)
# plus the repo's own change-record rule.
#
# Usage:  bash scripts/pre-commit-checks.sh
# Exit:   0 — hard checks passed (an advisory check may still have warned)
#         1 — a hard check failed (commit blocked)
# Escape: PSP_LATRO_SKIP_FAST=1 skips the lane with a warning.

set -uo pipefail

ROOT=$(git rev-parse --show-toplevel 2>/dev/null) || { echo "not inside a git checkout"; exit 1; }
cd "$ROOT" || exit 1

if [ "${PSP_LATRO_SKIP_FAST:-0}" = "1" ]; then
  echo "⚠️  PSP_LATRO_SKIP_FAST=1 — fast pre-commit checks skipped (run 'make landing-gate' before handoff)"
  exit 0
fi

now_ms() {
  python3 -c 'import time; print(int(time.time() * 1000))' 2>/dev/null \
    || echo $(( $(date +%s) * 1000 ))
}

# ── what is being committed ───────────────────────────────────────────────────
STAGED=$(git diff --cached --name-only --diff-filter=ACM 2>/dev/null || true)
C_H_STAGED=$(printf '%s\n' "$STAGED" | grep -cE '\.(c|h)$' || true)
ASSET_STAGED=$(printf '%s\n' "$STAGED" | grep -cE '^assets/' || true)
CHG_STAGED=$(printf '%s\n' "$STAGED" | grep -cE '^docs/changes/CHG-[0-9]+-.*\.md$' || true)
# The main.c rule in semgrep-check.sh is about uncommitted changes, so it has to
# be consulted even by a commit that stages no C at all.
MAIN_C_DIRTY=$(git status --porcelain -- src/main.c 2>/dev/null | wc -l | tr -d ' ')

ROWS=()
FAILED=0

# run_check <label> <hard|soft> <cmd...>
# Captures output and prints it only on failure, so a passing run stays quiet.
run_check() {
  local label="$1" kind="$2"; shift 2
  local t0 t1 out rc ms status
  t0=$(now_ms)
  if out=$("$@" 2>&1); then rc=0; else rc=$?; fi
  t1=$(now_ms)
  ms=$((t1 - t0))
  if [ "$rc" -eq 0 ]; then status=PASS; else status=FAIL; fi
  ROWS+=("$(printf '  %-24s %s  %5dms' "$label" "$status" "$ms")")
  if [ "$rc" -ne 0 ]; then
    printf '\n--- %s (exit %d) ---\n%s\n' "$label" "$rc" "$out"
    [ "$kind" = hard ] && FAILED=1
    [ "$kind" = soft ] && echo "  (advisory — not blocking this commit)"
  fi
  return 0
}

skip_row() { ROWS+=("$(printf '  %-24s %s' "$1" "skip ($2)")"); }

TOTAL_T0=$(now_ms)

# ── 1. change record consistency ──────────────────────────────────────────────
# Hard when this commit carries the record itself (that is where filename, H1 and
# INDEX row drift apart); advisory otherwise, because a WIP commit on a branch
# that has not written its record yet should not be blocked — the gate fails
# closed on a missing record before the branch can be pushed (#1298 keeps the
# old hook's warn-don't-block behaviour for that case).
if [ "${CHG_STAGED:-0}" -gt 0 ]; then
  run_check "check-chg-record" hard bash scripts/check-chg-record.sh
else
  run_check "check-chg-record" soft bash scripts/check-chg-record.sh
fi

# ── 1b. conflict markers ──────────────────────────────────────────────────────
# Milliseconds, and one commit can break it: a rebase resolved with `git add` alone
# commits the markers, and the other checks either cannot see them (docs, data) or
# fail far from the cause (a marked .c breaks the build much later). Unconditional —
# it is about the content being committed, not about which paths this commit touched.
run_check "check-conflict-markers" hard bash scripts/check-conflict-markers.sh

# ── 1c. game-derived assets (#2609) ───────────────────────────────────────────
# Unconditional, like the marker check above and for the same reason: the question is
# about the CONTENT being committed, not about which paths this commit touched. Path-
# gating on ASSET_STAGED (^assets/) would miss docs/images/*.png outright, and would
# miss the goldens too if #2617 ever puts them back in the table — the lane's existing
# asset gate is not the shape here (research/exclusions.md §4, finding 4). `--staged`
# keeps it cheap: it reads `git diff --cached`, and `git add -f` is visible there.
#
# Hard, and hard for the reason #2624 recorded about check-docs-portable: a guard whose
# producer is allowed to keep violating it is a guard people route around. The producer
# here is tools/generate_ui_assets.py, which writes assets/originals/*.png — OURS — so
# the false-positive direction is asserted at the check's startup and in its selftest;
# the rule was not widened to accommodate it.
run_check "check-no-game-assets" hard bash scripts/check-no-game-assets.sh --staged

# ── 2. context references ─────────────────────────────────────────────────────
# Deleting or moving a file stales the agent docs that point at it; the check is
# a few seconds and has no build dependency.
run_check "check-context" hard bash scripts/check-context.sh

# ── boot order ───────────────────────────────────────────────────────────────
# #2671: the first progress line must not be drawn before the display and the font atlas exist.
# main.c and graphics.c are linked by no host suite, so the hardware is the only other judge —
# and it took a device to see white blocks and a doubled frame. The invariant is a source-order
# fact, so it costs milliseconds to assert here.
run_check "check-boot-order" hard python3 scripts/check-boot-order.py

# ── boot screen layout ───────────────────────────────────────────────────────
# #2739: the same screen must keep its margins and keep the footer out of the log's path.
# Transient on screen, unlinked by every host suite, and the two faults it records were
# literal pixels (x = 0, SCREEN_WIDTH - 126). Milliseconds to assert, so it is asserted here.
run_check "check-boot-screen-layout" hard python3 scripts/check-boot-screen-layout.py

# ── log path and exit flush ──────────────────────────────────────────────────
# #2679: a build deployed under another folder name must still log beside its EBOOT, a failed
# open must be visible, and the buffer must be flushed BEFORE hal_kernel_exit_game() returns
# control to the XMB. main.c has no host suite, and on 2026-12-03 that cost the crash a
# deterministic reproduction with no evidence. Source-order facts, milliseconds to assert.
run_check "check-log-exit" hard python3 scripts/check-log-exit.py

# ── 3. semgrep hard rules ─────────────────────────────────────────────────────
# Mirrors CI's "Semgrep Rules (hard rules)" job, and it is the only place the
# "no uncommitted main.c changes" rule lives (a semgrep rule can match file text,
# not changes), so dirty main.c arms it even for a docs-only commit.
if [ "${C_H_STAGED:-0}" -gt 0 ] || [ "${MAIN_C_DIRTY:-0}" -gt 0 ]; then
  if command -v semgrep >/dev/null 2>&1; then
    run_check "semgrep-check" hard bash scripts/semgrep-check.sh
  else
    # Local machines without semgrep still get the main.c coordination rule; the
    # semgrep rule itself is reported as a skip rather than turning the whole lane
    # permanently red and teaching agents to set PSP_LATRO_SKIP_FAST=1.
    run_check "main.c gate" hard bash scripts/semgrep-check.sh --main-c-only
    skip_row "semgrep-check" "semgrep not installed (main.c gate ran)"
  fi
else
  skip_row "semgrep-check" "no C/H staged, main.c clean"
fi

# ── 4. clang-format on the staged lines ───────────────────────────────────────
# Mirrors CI's "Code Style (git clang-format)" job, which checks the changed
# lines of the branch against main with the same pathspec — `src/` and `tests/`,
# minus generated sources, so a new test file is style-checked too (#1397).
# Checking the index here turns a CI failure after the push into a sub-second
# failure before the commit. Classification is by output, not exit code — see
# the note below.
if [ "${C_H_STAGED:-0}" -gt 0 ]; then
  FMT_T0=$(now_ms)
  FMT_OUT=$(git clang-format --diff --staged -- src/ tests/ ':!src/generated' 2>&1); FMT_RC=$?
  FMT_MS=$(( $(now_ms) - FMT_T0 ))
  # The exit code is NOT the signal: `git clang-format --diff` exits 1 when it
  # has a diff to show, which is a formatting violation, not tooling breakage.
  # The output test is the same one CI's Code Style job applies.
  if printf '%s' "$FMT_OUT" | grep -Eq '^diff --git|^@@'; then
    ROWS+=("$(printf '  %-24s %s  %5dms' "clang-format (staged)" "FAIL" "$FMT_MS")")
    echo ""
    echo "--- clang-format (staged) ---"
    printf '%s\n' "$FMT_OUT"
    echo "  fix: git clang-format --staged -- src/ tests/ ':!src/generated'   (or hand-format the lines)"
    FAILED=1
  elif [ "$FMT_RC" -ne 0 ]; then
    ROWS+=("$(printf '  %-24s %s  %5dms' "clang-format (staged)" "WARN" "$FMT_MS")")
    echo ""
    echo "--- clang-format could not check the staged changes (exit $FMT_RC) ---"
    echo "$FMT_OUT"
    echo "  (tooling breakage, not a formatting violation — not blocking this commit)"
  else
    ROWS+=("$(printf '  %-24s %s  %5dms' "clang-format (staged)" "PASS" "$FMT_MS")")
  fi
  # The CI job pins the formatter: LLVM changes formatting defaults between
  # majors, so the same lines can pass here and fail there (#1397). The pin lives
  # in the workflow, so read it from there rather than keeping a second copy that
  # drifts. Reported, never blocking — the local toolchain is the contributor's
  # to choose, but they should know the verdicts can differ.
  CI_PIN=$(grep -m1 -E '^[[:space:]]*CLANG_FORMAT_VERSION:' "$ROOT/.github/workflows/ci.yml" 2>/dev/null | awk '{print $2}')
  LOCAL_FMT=$(clang-format --version 2>/dev/null | awk '{print $NF}')
  if [ -n "$CI_PIN" ] && [ -n "$LOCAL_FMT" ] && [ "$CI_PIN" != "$LOCAL_FMT" ]; then
    echo "  note: local clang-format $LOCAL_FMT vs CI-pinned $CI_PIN — the two can disagree on the same lines"
  fi
else
  skip_row "clang-format (staged)" "no C/H staged"
fi

# ── 5. asset constraints (only when the commit touches assets) ────────────────
# Mirrors CI's "Asset Constraints" job. Path-gated: a code-only commit has no
# business paying for it, an asset commit has.
if [ "${ASSET_STAGED:-0}" -gt 0 ]; then
  run_check "check-assets" hard bash scripts/check-assets.sh
else
  skip_row "check-assets" "no assets/ staged"
fi

# ── 6. texture manifest coverage ─────────────────────────────────────────────
# Every generated carray must be #included by tex_manifest.c (or listed as an
# intentional exclusion), or it silently ships unused data. Needs a build dir to
# say anything, so it is skipped on a clean checkout rather than guessed at.
if [ -d build/generated ]; then
  run_check "check-tex-manifest" hard bash scripts/check-tex-manifest.sh
else
  skip_row "check-tex-manifest" "no build/generated"
fi

# ── 7. the documentation corpus (#1561) ───────────────────────────────────────
# A document nothing indexes is unreachable however good it is, and a relative
# link or a status marker rots the moment a file moves. Both were false on main
# before this check existed: 2 of 253 documents reachable from the entry point,
# 248 with no status marker, three copies of a supersede banner pasted onto
# documents it was never true of. Seconds to run, and one commit can break it.
run_check "check-doc-index" hard python3 scripts/check-doc-index.py
# #2611: docs/ publishes, so no document may name a local path, a session id or an
# agent handle. Seconds to run (the same detector as `make scrub-docs`), and the
# public corpus is clean by rule rather than by the last reader's memory.
run_check "check-docs-portable" hard python3 scripts/check-docs-portable.py
# The status page's stamp is verified offline: its sha must exist here and its
# build number must be that sha's commit count, so a copied or remembered figure
# fails without needing `gh` and a network.
# #2559: a stale stamp is mechanical — repair it before evaluating the bound.
# Regeneration needs `gh`; if it is unavailable the original check still fails
# closed rather than silently passing.
if ! python3 scripts/doc-status.py --check >/dev/null 2>&1; then
  if python3 scripts/doc-status.py >/dev/null 2>&1; then
    git add docs/STATUS.md 2>/dev/null || true
  fi
fi
run_check "doc-status --check" hard python3 scripts/doc-status.py --check

TOTAL_MS=$(( $(now_ms) - TOTAL_T0 ))

# ── summary ──────────────────────────────────────────────────────────────────
echo ""
echo "──── fast pre-commit lane (#1298) ────"
for row in "${ROWS[@]}"; do echo "$row"; done
printf '  %-24s %s\n' "total" "$((TOTAL_MS / 1000)).$(printf '%02d' $((TOTAL_MS % 1000 / 10)))s"
echo ""

if [ "$FAILED" -eq 0 ]; then
  echo "  ✅ fast checks passed (nothing was built — see below)"
  echo "  ⚠️  After each edit: make edit-gate      (seconds: build + the suites this diff links)"
  echo "  ⚠️  Before handoff : make landing-gate   (pixels + cold-boot markers)"
  echo "      To cut a PBP   : make release-gate   (clean build, unit tests, cppcheck,"
  echo "                                           memory budget, texture drift, DISC_ID isolation)"
  exit 0
fi

echo "  ❌ fast checks failed — fix them, or skip with:"
echo "      PSP_LATRO_SKIP_FAST=1 git commit ..."
exit 1
