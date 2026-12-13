#!/usr/bin/env bash
#
# pre-merge-check.sh — Pre-merge guardrail for PSP-latro
#
# Run before merging into `main` (github remote) to verify:
#   0. change record gate (step 0 — scripts/check-chg-record.sh)
#   1. `make` (full clean build) succeeds
#   2. `make test` (host-side unit tests) succeeds
#   3. asset pipeline gates (step 0d), static analysis, memory budget
#   4. golden baseline (step 2c — scoped pixel comparison + stale-anchor report, #2480)
#
# Usage:
#   ./scripts/pre-merge-check.sh            # full gate: clean build + every surface
#   ./scripts/pre-merge-check.sh --fast     # iteration: incremental build, skip 1c/1d
#
# --fast exists because a full gate costs ~13 minutes and most of that is compiling
# the same tree three more times (clean build, card-render EBOOT, per-file profile).
# For iteration the suite and the pixel capture are what catch defects; the clean
# build proves the dependency graph, which only needs proving once, at merge.
# Steps 1c and 1d are reported as SKIPPED, never as a pass.
#
# This is the explicit, pre-push gate — not the pre-commit hook. The hook runs
# only the seconds-scale checks (scripts/pre-commit-checks.sh) so that committing
# stays cheap; the clean build and the suite live here (#1298).
#
# Exit code: 0 on success, 1 on failure.

set -e

FAST=0
case "${PSP_LATRO_FAST:-0}" in 1|true|yes) FAST=1 ;; esac
for arg in "$@"; do
  case "$arg" in
    --fast) FAST=1 ;;
    -h|--help) sed -n '2,29p' "${BASH_SOURCE[0]}" | sed 's/^# \{0,1\}//'; exit 0 ;;
    *) echo "usage: pre-merge-check.sh [--fast]" >&2; exit 2 ;;
  esac
done

PROJECT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
EXIT_CODE=0

# The exit-code contract as data (#2462): a gate reads a state, not a raw number,
# and the three outcomes stay distinct — ok / findings / could-not-audit.
. "$PROJECT_DIR/scripts/lib/verdict.sh" \
  || { echo "cannot source scripts/lib/verdict.sh" >&2; exit 2; }

# #2522: the summary starts after the module that defines it is sourced.
verdict_summary_reset

# gate_step <check> <rc> <pass-text> <warn-text> <could-not-audit-text> <skip-text>
gate_step() {
  local check="$1" rc="$2" ok_text="$3" warn_text="$4" cant_text="$5" skip_text="$6"
  local outcome state
  IFS="$(printf '\t')" read -r outcome state <<EOF
$(verdict_gate_line "$check" "$rc")
EOF
  case "$outcome" in
    pass) pass "$ok_text" ;;
    skip) echo "  ⏭ $skip_text" ;;
    warn) echo "  ⚠ $warn_text ($state)" ;;
    *)
      # could-not-audit / error: a gate that failed to run is never a pass, and it is
      # not the same thing as a finding either (#2462).
      fail "$cant_text ($state)"
      ;;
  esac
}

# ── helpers ──────────────────────────────────────────────────────────────────

# #2522: every step reports through these two calls, so this is the one place a summary
# row is recorded — at the decision, not reconstructed from the log afterwards.
pass() { echo "  ✅ PASS: $1"; verdict_summary_record ok "$1"; }
fail() { echo "  ❌ FAIL: $1"; EXIT_CODE=1; verdict_summary_record findings "$1"; }

# #2617: the third state. Nothing was judged — not because the branch is wrong, but
# because the tree lacks the record. It gets its own summary row so it cannot read as
# a finding, and it stays non-zero because the conservative gate reading is
# "could-not-audit is not a pass". If #2617 decides "no record ⇒ not a merge blocker",
# the line to change is `EXIT_CODE=1` here, and nothing else.
NOT_RECORDED=0
not_recorded() {
  echo "  ⏸ NOT RECORDED HERE: $1"
  NOT_RECORDED=1
  EXIT_CODE=1
  verdict_summary_record not-recorded "$1"
}

header() {
  echo ""
  echo "═══════════════════════════════════════════════════════════════════════"
  echo "  $1"
  echo "═══════════════════════════════════════════════════════════════════════"
}

# ── step 0: change record gate ───────────────────────────────────────────────

header "Step 0: Change record check"

cd "$PROJECT_DIR"

# Only enforce on feature branches (not main, or detached HEAD)
current_branch=$(git branch --show-current 2>/dev/null || echo "")
is_feature=true
case "$current_branch" in
  ""|main|develop|prod|production) is_feature=false ;;
esac

if [ "$is_feature" = true ]; then
  # The change-record rules live in scripts/check-chg-record.sh: this branch added a
  # CHG record, its id (the issue the branch serves) is unique against the mainline
  # base, and the id reads the same in the filename, the record's H1 and the INDEX row.
  # That script also owns the base-ref choice — the real mainline (github/main), never
  # the stale `origin` mirror (diffing it reports every CHG that landed after the mirror
  # was last synced as "added by this branch"; observed: 32), and deliberately never
  # @{upstream}, whose 3-dot diff is empty for a normally-pushed branch.
  if bash scripts/check-chg-record.sh; then
    pass "check-chg-record.sh"
  else
    fail "check-chg-record.sh — change record missing, colliding, or inconsistent with its INDEX row"
  fi
else
  echo "  ⚠ Not a feature branch — skipping change record check"
fi

# ── step 0c: unmerged feature branches check ──────────────────────────────────

header "Step 0c: Unmerged feature branches check"

cd "$PROJECT_DIR"

if [ "$is_feature" = true ]; then
  # Docs-only fast path: a branch carrying no code changes cannot strand code
  # work, so the full range-diff audit is pure cost on it. branch-is-docs-only
  # is fail-closed (exit 2 when the baseline cannot be resolved), so any doubt
  # runs the audit rather than skipping it.
  if bash scripts/branch-is-docs-only.sh github main; then
    echo "  ⏭ Docs-only branch — skipping unmerged-branch range-diff (nothing code to strand)"
  else
    # #2355: exit 3 is the local opt-out (PSP_LATRO_SKIP_UNMERGED=1). It is
    # mapped to a skip NOTE, not to the "no unmerged branches" pass — a skip
    # is not a clean audit, and this step must not print a green it did not earn.
    UNMERGED_RC=0
    bash scripts/check-unmerged-branches.sh github main || UNMERGED_RC=$?
    # ok / findings / could-not-audit are three outcomes, not two (#2462). The old
    # wiring printed the same soft warning for "found work" and "could not measure" —
    # the one collapse this gate exists to prevent.
    gate_step check-unmerged-branches "$UNMERGED_RC" \
      "no unmerged branches" \
      "FINDINGS: branches hold work the baseline lacks — review before release merge to main" \
      "COULD NOT AUDIT the unmerged branches — this is not a pass" \
      "Step 0c skipped by local opt-out (PSP_LATRO_SKIP_UNMERGED=1) — not a clean audit"
  fi
else
  echo "  ⚠ Not a feature branch — skipping unmerged-branch check"
fi

# ── step 0c-2: stale worktree scan (#2315) ────────────────────────────────────
#
# A lane cut from an old merge-base and left to sit diverges from the integration
# line by hundreds of commits with no visible sign (#2315: the issue's own evidence
# was 891). check-mainline-checkout.sh judges ONE branch; --worktrees iterates
# `git worktree list` and reports each lane more than 100 commits behind github/main.
#
# Advisory on purpose, and mapped like step 0c: a feature lane is *behind* main by
# construction, so a sibling worktree's staleness is not a defect in the branch being
# merged, and a gate that reddens on it is a gate people learn to ignore (the same
# reasoning as the cppcheck baseline, #2136). Exit 1 (a lane past the 500 hard cap) is
# the one case that fails — there the merge-base predates enough of the line that a
# fix claim from the lane cannot be relied on.
header "Step 0c-2: Stale worktree scan (#2315)"

cd "$PROJECT_DIR"

if ! git rev-parse --git-dir >/dev/null 2>&1; then
  echo "  ⏭ skipping — not in a git checkout"
else
  WT_RC=0
  bash scripts/check-mainline-checkout.sh --worktrees || WT_RC=$?
  WT_STATE="$(verdict_state check-mainline-checkout "$WT_RC")"
  case "$WT_STATE" in
    ok) pass "no worktree is far behind the integration line" ;;
    stale) echo "  ⚠ A worktree is far behind the integration line — rebase before trusting a fix claim from it (advisory, #2315)" ;;
    missing) echo "  ⏭ No integration ref resolves here — stale-worktree scan did not run (nothing judged)" ;;
    shadowed) echo "  ⚠ Integration name is shadowed — stale-worktree scan refused to judge (#1470)" ;;
    findings) fail "a worktree is beyond the hard cap behind the integration line — a fix claim from it cannot be relied on (#2315)" ;;
    *) fail "stale-worktree scan errored ($WT_STATE, rc $WT_RC)" ;;
  esac
fi

# ── step 0a: free space ───────────────────────────────────────────────────────
#
# #2487: the volume reached 100% mid-run and two agents died — one after a `wip:`
# commit nobody wanted, one with uncommitted edits and no commit at all. Nothing
# noticed, because no check asked whether the next write would land and a partial
# write is not a failure any later step can see.
#
# rc 1 is mapped to could-not-audit, not to findings: below the threshold it is not
# the branch that is wrong, it is the run that cannot be trusted. The mapping lives in
# scripts/lib/verdict.sh so the gate reads a state, never a raw number (#2462).

header "Step 0a: Free space"

cd "$PROJECT_DIR"

FREE_RC=0
bash scripts/check-free-space.sh || FREE_RC=$?
gate_step check-free-space "$FREE_RC" \
  "enough free space to build and capture" \
  "INSUFFICIENT free space — a run that cannot write must not begin" \
  "COULD NOT AUDIT the free space — the writes this gate depends on may have failed, so its results are not a pass" \
  "Step 0a skipped"

# ── step 0a-3: capture harness ────────────────────────────────────────────────
#
# Three gates on 21 Oct spent ten minutes each — clean build, host suite, cppcheck —
# before discovering at step 2c that the capture harness was held by a sibling
# worktree (BUSY) or that the runtime had no licensed archive. Both are decidable in
# under a second, and both make the golden verdict impossible. A run that cannot
# capture must refuse to start, not fail late (#2559).

header "Step 0a-3: Capture harness"

cd "$PROJECT_DIR"

# A docs-only branch compares zero screens, so it needs no harness. Running the
# preflight anyway means any sibling agent holding it blocks a change that would
# never capture — observed on a four-file docs branch (#2559).
DOCS_ONLY=0
if [ -x scripts/branch-is-docs-only.sh ] && scripts/branch-is-docs-only.sh >/dev/null 2>&1; then
  DOCS_ONLY=1
fi

mkdir -p build
HARNESS_RC=0
if [ "$DOCS_ONLY" = "1" ]; then
  echo "  ⏭ SKIPPED — docs-only branch: no screen is compared, so no capture is needed"
elif [ "${PSP_LATRO_SKIP_HARNESS:-0}" = "1" ]; then
  echo "  ⏭ SKIPPED by PSP_LATRO_SKIP_HARNESS=1 — the capture must be run before merge"
else
  # gate_step here, not outside the branch: `check-capture-harness` is not in the
  # verdict table (scripts/lib/verdict.sh), so an unknown name maps to `error` —
  # and a skipped step would have reported COULD NOT AUDIT while nothing ran.
  bash scripts/golden-sweep.sh --check-only > build/harness-preflight.log 2>&1 || HARNESS_RC=$?
  gate_step check-capture-harness "$HARNESS_RC" \
    "the capture harness is free" \
    "the capture harness is unavailable — no golden verdict can be produced" \
    "COULD NOT AUDIT the capture harness — a run that cannot capture must not begin" \
    "Step 0a-3 skipped"
fi

# ── step 0a-2: hook wiring ────────────────────────────────────────────────────
#
# #2490: a global `core.hooksPath` shadowed this repo's `.githooks/`, so every
# pre-commit guard was inert and nothing said so — six conflict markers reached a
# pushed branch while the lane that exists to catch them had not run. A shadow is
# `findings`, not `could-not-audit`: the guards exist and are readable, they are
# simply not wired to the events that would run them (#2462/#2490).

header "Step 0a-2: Hook wiring"

cd "$PROJECT_DIR"

HOOKS_RC=0
bash scripts/check-hooks-path.sh || HOOKS_RC=$?
gate_step check-hooks-path "$HOOKS_RC" \
  "this repo's hook guards are the ones git runs" \
  "FINDINGS: this clone's pre-commit guards are shadowed — the lane is not running; run bash scripts/install-hooks.sh" \
  "COULD NOT AUDIT the hook wiring" \
  "Step 0a-2 skipped"

# ── step 0b: context reference check ──────────────────────────────────────────

header "Step 0b: Context reference check"

cd "$PROJECT_DIR"

if bash scripts/check-context.sh; then
  pass "check-context.sh"
else
  fail "check-context.sh — stale file references in agent docs"
fi

# ── step 0d: asset pipeline gates ────────────────────────────────────────────
# Runs BEFORE the clean build so the drift comparison is against a generated
# dir this run did NOT produce (after a build it is tautological by
# construction). On a clean checkout there is no build dir yet: check-textures
# generates one first, so this degrades to generation + the orphan/limit checks.

header "Step 0d: Asset pipeline gates (drift/orphans + reachability + PSP limits)"

cd "$PROJECT_DIR"

if bash scripts/check-assets.sh; then
  pass "check-assets.sh"
else
  fail "check-assets.sh — PSP asset constraint violation"
fi

if make check-textures; then
  pass "check-textures (drift + orphan carrays)"
else
  fail "check-textures — generated carrays drift from tools/build_textures.py"
fi

if python3 tools/check_asset_geometry.py; then
  pass "check-asset-geometry (manifest size == PNG)"
else
  fail "check-asset-geometry — a manifest size disagrees with its PNG (#2513)"
fi

if python3 tools/check_asset_reachability.py; then
  pass "check-reachability (no dead manifest entries)"
else
  fail "check-reachability — a manifest entry no source can ask for by name (GH #1327)"
fi

if python3 scripts/check-asset-pipeline.py; then
  pass "check-asset-pipeline (sources in the build graph + shipped name set)"
else
  fail "check-asset-pipeline — a texture source, output or shipped name is unaccounted for (GH #1328)"
fi

# ── step 0e: save-data isolation (DISC_ID) guard ──────────────────────────────

header "Step 0e: Save-data isolation (DISC_ID) guard"

cd "$PROJECT_DIR"

if bash scripts/check-disc-id-isolation.sh; then
  pass "check-disc-id-isolation.sh (parallel worktrees segregate save data)"
else
  fail "check-disc-id-isolation.sh — parallel worktrees would share SAVEDATA (#1316)"
fi

# ── step 0e-2: the SFO must carry the values it is supposed to carry ─────────
#
# #2139: the DISC_ID guard above asserts the SOURCE side — that -DDISC_ID and the
# C macro derive correctly. It cannot see that PARAM.SFO, the artefact the console
# reads, was built once and never rebuilt: PSPSDK's build.mak:195 declares
# `$(PSP_EBOOT_SFO):` with no prerequisites. So the isolation enforced above was
# not the isolation the console saw.
header "Step 0e-2: PARAM.SFO prerequisites (build number and DISC_ID reach the XMB)"

cd "$PROJECT_DIR"

if bash scripts/check_sfo_prerequisites.sh; then
  pass "check_sfo_prerequisites.sh (PARAM.SFO regenerates when its values change)"
else
  fail "check_sfo_prerequisites.sh — PARAM.SFO carries a stale title or DISC_ID (#2139)"
fi

# ── step 0f: host-test reachability guard ────────────────────────────────────

header "Step 0f: Host-test reachability (no module fell out of the test graph)"

cd "$PROJECT_DIR"

if python3 scripts/check-test-reachability.py --quiet; then
  pass "check-test-reachability.py (no module lost from the test graph)"
else
  fail "check-test-reachability.py — a module host tests could reach is unreachable now (#1288)"
fi

# ── step 0g: conflict-marker guard ───────────────────────────────────────────

header "Step 0g: Conflict markers (no tracked file may commit both sides of a conflict)"

cd "$PROJECT_DIR"

if bash scripts/check-conflict-markers.sh --head; then
  pass "check-conflict-markers.sh --head (committed tree checked independently of local repairs)"
else
  fail "check-conflict-markers.sh --head — committed markers or Git error (GH #1517)"
fi

if bash scripts/check-conflict-markers.sh; then
  pass "check-conflict-markers.sh (no markers in the index or the working tree)"
else
  fail "check-conflict-markers.sh — a tracked file carries merge-conflict markers (GH #1502)"
fi

# ── step 0h: documentation corpus (#1561, #1563) ─────────────────────────────

header "Step 0h: Documentation corpus (reachable, marked, linked, stamped)"

cd "$PROJECT_DIR"

if python3 scripts/check-doc-index.py; then
  pass "check-doc-index.py (every document reachable, marked and linked; every backticked repo path resolves, and every cited line is inside the file it names — written with a directory or as a bare basename)"
else
  fail "check-doc-index.py — a document is unreachable, unmarked, unindexed, its link is broken, a backticked repo path resolves to nothing, or a cited line is past the end of the file it names, by path or by basename (GH #1561, #1563, #1611, #1613)"
fi

# #2611: the corpus publishes, so a published document may not name the machine it
# was written on. Same detector as `make scrub-docs`, so the two cannot disagree.
if python3 scripts/check-docs-portable.py; then
  pass "check-docs-portable.py (no local absolute path, session id or agent handle under docs/)"
else
  fail "check-docs-portable.py — a doc under docs/ names a local absolute path, a session/dispatch id or an agent handle; run 'make scrub-docs' (GH #2611)"
fi

if python3 scripts/doc-status.py --check; then
  pass "doc-status.py --check (the status page's stamp matches the sha it names)"
else
  fail "doc-status.py --check — docs/STATUS.md's stamp is invalid; regenerate with 'make status' (GH #1561)"
fi

# ── step 0i: game-derived assets (#2609) ─────────────────────────────────────
# The tree carries 42 tracked paths (5.35 MiB) whose bytes are the game's. The check
# refuses a path in one of the four denied groups; the ignore list cannot, and
# `git add -f` beats it. The 68 captured frames under tests/integration/golden/ are out by
# #2617's decision and are not judged here: the guard's arm stays commented until the flip
# changes the rule table, not this wiring.
#
# `findings` is a FAIL here rather than the shared warn, exactly as in step 2c and for
# the same reason: verdict_gate_outcome maps findings -> warn, so a gate_step wired by
# analogy with check-chg-record would find a leaked atlas, print a warning, and exit 0
# (research/exclusions.md §3.4). `could-not-audit` is already fail in the shared
# mapping but is named separately, so the message says the index could not be read
# rather than that art was found.
header "Step 0i: Game-derived assets (no game-derived file may be tracked, #2609)"

cd "$PROJECT_DIR"

GAME_ASSETS_RC=0
bash scripts/check-no-game-assets.sh || GAME_ASSETS_RC=$?
GAME_ASSETS_STATE="$(verdict_state check-no-game-assets "$GAME_ASSETS_RC")"
case "$GAME_ASSETS_STATE" in
  ok)
    pass "game-asset guard: no game-derived file is tracked (make check-no-game-assets)"
    ;;
  findings)
    fail "game-asset guard — a game-derived file is TRACKED. Remove it with 'git rm --cached <path>' (this is not a history rewrite; the exclusion is #2609's own work) — a leak is a blocker, not a warning"
    ;;
  could-not-audit)
    fail "COULD NOT AUDIT the game-asset guard — the index could not be read, or the rule table is broken. This is not a pass (#2609)"
    ;;
  *)
    fail "game-asset guard errored ($GAME_ASSETS_STATE, rc $GAME_ASSETS_RC) — not a pass"
    ;;
esac

# ── step 1: clean full build ─────────────────────────────────────────────────

header "Step 1: Clean full build (make clean && make)"

cd "$PROJECT_DIR"

if [ "$FAST" = "1" ]; then
  # Incremental: the dependency graph is proven by the full gate at merge, and
  # re-proving it on every iteration is most of what made a gate cost 13 minutes.
  if make; then
    pass "make (incremental — clean build skipped by --fast)"
  else
    fail "make (incremental)"
  fi
else
  if make clean && make; then
    pass "make clean && make"
  else
    fail "make clean && make"
  fi
fi

# ── step 1b: static analysis ─────────────────────────────────────────────────

header "Step 1b: Static analysis (cppcheck)"

cd "$PROJECT_DIR"

# PSP_LATRO_SKIP_CPPCHECK=1 skips cppcheck. --enable=all --inconclusive over the
# unity tree takes 20+ min, so short local runs skip it; CI and explicit merge
# checks keep it enabled. (Before #1298 the pre-commit hook ran this whole
# script, which is why the skip existed at all.)
# #2136: this row used to report PASS unconditionally.
#
# cppcheck exits 0 regardless of findings unless --error-exitcode is given, and
# `2>/dev/null` additionally discarded the findings text, so the `fail` branch
# below was unreachable. Proven against a definite null dereference:
#
#     $ printf 'int main(void){int*p=0;return *p;}\n' > ce.c
#     $ cppcheck --enable=all --inconclusive --suppress=missingIncludeSystem -q ce.c 2>/dev/null
#     ce.c:1:38: error: Null pointer dereference: p [nullPointer]
#     $ echo $?
#     0                       # ← the gate read this as PASS
#
# The verdict belongs to the drift classifier
# (scripts/cppcheck-baseline-classify.sh, #2385): cppcheck reports the FULL
# finding set into a log, and the classifier tells drift apart from new
# defects. Same id on the same file at a new line is drift — the classifier
# refreshes the pin and the row stays green. An id the baseline never saw (or
# a known id on a file it never appeared in) is a genuine new finding — the
# classifier exits 1 with the baseline untouched, and this row fails. So: no
# --error-exitcode (it would fail on drift before classification), no
# baseline-as---suppress (it would hide drift instead of classifying it), and
# the classifier is the baseline's only writer. Shrink-only discipline holds:
# pins change lines or drop by fix; nothing else edits the file. Findings go
# to the log and the tail is printed, so a failure is diagnosable.
#
# Choosing a baseline over a bare --error-exitcode=1 is deliberate. The checker
# set reports 69 findings on a clean tree; turning the row red on all of them
# would make the gate permanently red and therefore ignored, which is the state
# this issue is about. A baseline that only shrinks is the option that makes the
# row meaningful on day one and still fails on the next defect.
# NOTE on the suppress syntax, because it is a trap: `--suppress=id:reason` does
# NOT work. cppcheck parses everything after the id as file[:line], so a prose
# reason is read as a filename and matches nothing — verified: 2 findings survive
# `--suppress=unusedLabelSwitch:some reason`, 1 survives the id:file:line form.
# A suppression that silently does nothing is worse than none, so the class-wide
# suppressions below carry no prose. The reasons live in the comment, and the
# baseline file, where they cannot be mistaken for syntax.
CPPCHECK_SUPPRESS="--suppress=varFuncNullUB --suppress=unusedLabelSwitch"

if [ "${PSP_LATRO_SKIP_CPPCHECK:-0}" = "1" ]; then
  echo "  ⏭ skipping cppcheck (PSP_LATRO_SKIP_CPPCHECK=1)"
else
  if command -v cppcheck &>/dev/null; then
    # -q suppresses progress reports ("Checking ...", "% done"), which are not
    # findings and would pollute the classifier's input — it fails closed on
    # unrecognized lines. -q does NOT suppress findings: `cppcheck -q
    # --template='{id}:{file}:{line}' ce.c` still prints the nullPointer row
    # (verified; the #2136 transcript itself shows a finding in a -q run —
    # that row's blindness was the missing --error-exitcode plus 2>/dev/null,
    # not -q). Findings go to stderr, so log that.
    cpp_log=$(mktemp)
    baseline=scripts/cppcheck-baseline.txt

    cpp_rc=0
    # shellcheck disable=SC2086
    cppcheck -q --enable=warning,performance,portability \
                --suppress=missingIncludeSystem \
                $CPPCHECK_SUPPRESS \
                --template='{id}:{file}:{line}' \
                src/ >"$cpp_log" 2>&1 || cpp_rc=$?
    if [ "$cpp_rc" -ne 0 ]; then
      # The tool itself failed (usage error, I/O error) — not a finding, and
      # not the classifier's call: fail closed without touching the baseline.
      fail "cppcheck did not run (exit $cpp_rc)"
      echo "    ── cppcheck output (tail) ──"
      tail -25 "$cpp_log" | sed 's/^/    /'
    elif bash scripts/cppcheck-baseline-classify.sh "$cpp_log" "$baseline"; then
      # Green means no new findings: clean, drift refreshed, or pins dropped
      # by fix. The classifier printed which above, so the row names no count
      # it did not observe.
      pass "cppcheck (no new findings)"
    else
      fail "cppcheck found issues"
      echo "    ── cppcheck output (tail) ──"
      tail -25 "$cpp_log" | sed 's/^/    /'
      echo "    ── new findings fail the gate: fix the defect. Drifted lines refresh their pins automatically ──"
    fi
    rm -f "$cpp_log"
  else
    echo "  ⚠ cppcheck not installed — skipping static analysis"
  fi
fi

# #2136 / #2387: prove the row above is capable of failing. Asserting the
# wiring in the script's own text is not enough on its own — an invocation
# can be present and still wrong — so scripts/check_cppcheck_gating.sh also
# proves both verdicts end to end: a planted defect the baseline never saw
# fails through the classifier with the baseline untouched, a shifted pin
# refreshes, and the real tree reports no new findings. Skipped when cppcheck
# is absent, since the row above is skipped then too.
if [ "${PSP_LATRO_SKIP_CPPCHECK:-0}" != "1" ] && command -v cppcheck &>/dev/null; then
  if bash scripts/check_cppcheck_gating.sh; then
    pass "check_cppcheck_gating.sh (the cppcheck row can fail)"
  else
    fail "check_cppcheck_gating.sh — the cppcheck row cannot be trusted to fail (#2136)"
  fi
fi

# ── step 1b-2: unity build warnings ─────────────────────────────────────────
#
# #2703: the unity build passes -w, so the classes in scripts/check-warnings.sh
# compiled silently until they were fixed. The check overrides WARNFLAGS and
# judges the enforced classes only; the ~180 -Wswitch/-Wunused-label warnings
# are conventions and stay warnings. Needs the PSP toolchain, so a host without
# it gets a loud skip (the cppcheck row's pattern).
header "Step 1b-2: Unity build warnings (#2703)"

cd "$PROJECT_DIR"

if command -v psp-gcc &>/dev/null; then
  if bash scripts/check-warnings.sh; then
    pass "build warnings (enforced classes clean)"
  else
    fail "build warnings — an enforced class is present (see above)"
  fi
else
  echo "  ⚠ psp-gcc not installed — skipping the warning gate"
fi

# ── step 1c: card-render visual test build ───────────────────────────────────

header "Step 1c: Card-render visual test build (#1300)"

cd "$PROJECT_DIR"

# The standalone card-render test is a second compiled surface (its own EBOOT) that
# CI's psp-build job builds and merge-gate therefore gates. Nothing local built it
# before #1300, so a card_render*.c change could only fail after a push. Needs the
# PSP toolchain, so a host without it gets a loud skip rather than a silent pass.
if [ "$FAST" = "1" ]; then
  echo "  ⏭ SKIPPED by --fast — the full gate builds this surface at merge"
elif command -v psp-config &>/dev/null; then
  if make test-visual; then
    pass "make test-visual (standalone card-render EBOOT links)"
  else
    fail "make test-visual — the visual test's unity build does not link"
  fi
else
  echo "  ⏭ skipping — psp-config not found (no PSP toolchain; CI psp-build still covers it)"
fi

# ── step 1d: per-file dev/profile build ──────────────────────────────────────

header "Step 1d: Per-file dev/profile build (#1589)"

cd "$PROJECT_DIR"

# The per-file path (`build/dev`, and `-pg` into `build/profile`) is a second compile
# surface — every src/**/*.c as its own TU — and no step here built it. #1520's
# unity-order guard in src/ui/sidebar.c therefore left `make dev` and `make profile`
# uncompilable for two days while each `make clean && make` above stayed green: the
# release unity includes that file after ui/ui.c and never sees the guard fire.
# `make check-dev-build` IS `make profile`, the superset of both per-file targets.
if [ "$FAST" = "1" ]; then
  echo "  ⏭ SKIPPED by --fast — the full gate compiles the per-file path at merge"
elif make check-dev-build; then
  pass "make check-dev-build (make profile: per-file TUs compile and the dev ELF links)"
else
  fail "make check-dev-build — the per-file dev/profile path does not build (GH #1589)"
fi

# ── step 2: unit tests ──────────────────────────────────────────────────────

header "Step 2: Host-side unit tests (make test)"

cd "$PROJECT_DIR"

if make test; then
  pass "make test"
else
  fail "make test"
fi

# ── step 2b: memory budget check ─────────────────────────────────────────────

header "Step 2b: Memory budget check"

cd "$PROJECT_DIR"

MEMORY_BUDGET=11776  # KB — free space for game.love (11.5 MB)
PSP_READELF="${PSP_READELF:-psp-readelf}"

if [ -f pspalatro.elf ]; then
  ACTUAL=$(PSP_READELF="$PSP_READELF" python3 -c "
import subprocess, os
readelf = os.environ.get('PSP_READELF', 'psp-readelf')
r = subprocess.run([readelf, '-l', 'pspalatro.elf'], capture_output=True, text=True)
lines = [l for l in r.stdout.split('\n') if 'LOAD' in l]
if len(lines) >= 2:
    # Parse hex fields: LOAD offset vaddr paddr filesz memsz flags align
    # Find all 0x... fields
    import re
    fields1 = re.findall(r'0x[0-9a-fA-F]+', lines[0])
    fields2 = re.findall(r'0x[0-9a-fA-F]+', lines[1])
    # filesz is index 4, memsz is index 5
    code = int(fields1[4], 16)
    data_bss = int(fields2[5], 16)
    total = code + data_bss
    free = 0x09f70000 - (0x08804000 + total)
    print(int(free / 1024))
else:
    print(0)
" 2>/dev/null || echo "0")

  if [ "$ACTUAL" -ge "$MEMORY_BUDGET" ]; then
    pass "memory budget: ${ACTUAL} KB free (budget: ${MEMORY_BUDGET} KB)"
  else
    fail "memory budget: ${ACTUAL} KB free (budget: ${MEMORY_BUDGET} KB) — ELF too large"
  fi
else
  echo "  ⏭ skipping — pspalatro.elf not found"
fi

# ── step 2c: golden baseline (scoped pixels + stale anchors, #2480) ──────────
#
# The gate closed with "NOT checked by this gate: the rendered frames" while the
# baseline rotted: booster:9 failed 4,535 px over tolerance before and after an
# unrelated change, and fourteen screens were stale against their anchors. Nothing
# a merge ran could see either.
#
# Shape 2 (#2480): scripts/golden-gate.sh compares only the screens the branch can
# move (scripts/golden-fast.sh: diff ∩ each screen's declared `sources`, plus its
# shared-infra deny-list and core set), and reports stale anchors from the fixture
# checker's own map. It does NOT run the full 25-screen sweep.
#
# The #2462 outcomes, plus the `stale` state, and they are NOT collapsed:
#   ok              -> PASS
#   findings        -> FAIL   (a committed frame no longer matches: blocker)
#   stale           -> WARN   (pixels matched; named anchors need a re-record — "not a pass")
#   could-not-audit -> FAIL   (no runtime or no comparison: never a pass)
#   not-recorded    -> FAIL   (no frame in this tree: nothing was judged — #2617; its own
#                             summary row, and the one line that makes it non-blocking is
#                             named at the not_recorded() helper)
# `findings` is a FAIL here rather than the shared warn: a pixel mismatch is not
# advisory. `could-not-audit` is already fail in the shared mapping, but named
# separately so the message says what did not run.
header "Step 2c: Golden baseline (scoped pixel comparison + stale-anchor report, #2480)"

cd "$PROJECT_DIR"

GOLDEN_RC=0
bash scripts/golden-gate.sh || GOLDEN_RC=$?
GOLDEN_STATE="$(verdict_state check-golden-gate "$GOLDEN_RC")"
GOLDEN_STALE=0
case "$GOLDEN_STATE" in
  ok)
    pass "golden pixels: no in-scope screen failed (step 2c above names what was compared and why; a docs-only diff compares zero screens)"
    ;;
  findings)
    fail "golden PIXEL MISMATCH — a named screen's committed frame no longer matches its build; this is a pixel verdict, not a stale anchor (#2480)"
    ;;
  stale)
    GOLDEN_STALE=1
    echo "  ⚠ FINDINGS (stale, NOT a pass): pixels matched, but the named anchor(s) are stale beyond the bound — re-record them where a runtime exists (#2480)"
    # #2524: this outcome prints its warning itself rather than going through fail(), so
    # it had no row in the verdict table — the one step whose "not a pass" wording took
    # #2480 to get right was the one the summary did not surface.
    verdict_summary_record findings "golden anchors stale — pixels matched, not a pass (step 2c)"
    ;;
  not-recorded)
    # #2617: no frame in this tree. Not a pixel mismatch, not a missing runtime: the
    # pixel half was simply never supplied. Reported as its own state so nobody reads
    # it as a broken tree or as a pass. Do NOT claim which half was judged: the gate
    # says that above (it exits 2, not 3, when the anchor half could not be judged),
    # and this line must stay true for both absent and map-only trees.
    not_recorded "the golden pixels were not judged — this tree has no golden frames, so no pixel was compared (#2617; step 2c above names which half, if any, was judged)"
    ;;
  could-not-audit)
    fail "COULD NOT AUDIT the golden pixels — no runtime, or the comparison could not run. This is not a pass (#2480)"
    ;;
  *)
    fail "golden gate errored ($GOLDEN_STATE, rc $GOLDEN_RC) — not a pass"
    ;;
esac

# ── summary ──────────────────────────────────────────────────────────────────

echo ""
echo "═══════════════════════════════════════════════════════════════════════"
if [ "$EXIT_CODE" -eq 0 ]; then
  echo "  ✅ All merge-blocking checks passed — ready to merge into main"
  if [ "$GOLDEN_STALE" -ne 0 ]; then
    echo "  ⚠️  The golden baseline is NOT clean: the named anchor(s) in step 2c are stale."
    echo "      Pixels matched for this branch's scope; those screens still need a re-record."
  fi
else
  echo "  ❌ Some pre-merge checks failed — fix before merging"
  if [ "$NOT_RECORDED" -ne 0 ]; then
    echo "  ⏸  …and at least one step was NOT RECORDED: nothing was judged there, so this is not a pass"
    echo "      (the golden frames are not in this tree — #2617; step 2c names which half, if any, ran)."
  fi
fi
echo ""
echo "  The rendered frames ARE compared in step 2c, but only for the screens this"
echo "  branch can move (plus the shared-infra/core set; a docs-only diff compares"
echo "  zero screens), and only where a runtime is"
echo "  deployed. No runtime is reported as COULD NOT AUDIT and fails — never as a pass."
echo "  A full 25-screen sweep is still 'make golden-sweep' (see #2262/#2480)."
echo "═══════════════════════════════════════════════════════════════════════"

# #2522: the table prints last, so `tail` is a correct way to read a gate run and a
# pasted result carries its own verdict.
verdict_summary_print "$EXIT_CODE"

exit "$EXIT_CODE"
