#!/usr/bin/env bash
# check_check_family.sh — one owner for the line, the clean predicate and the verdict.
#
# WHY THIS EXISTS (#2462)
# The check family used to re-derive three shared facts:
#
#   the integration line  — the candidate precedence was written out by hand in a
#                           dozen modules, and three of them used a different list;
#   what a shadow means   — seven callers mapped the resolver's exit code to a
#                           different outcome, and two still handed git a SHORT ref
#                           name, so a local branch named `github/main` answered for
#                           the line (#1470, #1559);
#   what "clean" means    — implemented twice with different semantics, so one
#                           session report could call the same tree dirty and clean.
#
# The consolidation is only worth having if the rules still bite, so every case below
# runs the SHIPPED script through its command-line surface. The controls are the
# second state of each pair: the SAME fixture with the shadow removed, the SAME
# predicate on a tracked edit, the SAME gate with a finding instead of an audit
# failure. If a rule were re-inlined or the gate collapsed its third outcome, the
# control and the case would agree and this test would fail.
#
# Usage: check_check_family.sh   (no arguments)
# Wired into tests/unit/Makefile as `check-check-family` (a prerequisite of `run`).

set -u

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
LIB="$ROOT/scripts/lib/mainline.sh"
VERDICT="$ROOT/scripts/lib/verdict.sh"
WT_LIB="$ROOT/scripts/lib/worktree.sh"
GOLDEN_FAST="$ROOT/scripts/golden-fast.sh"
GOLDEN_RECORD_LIB="$ROOT/scripts/lib/golden-record.sh"
SWEEP="$ROOT/scripts/branch_reclamation_sweep.py"
DETACHED="$ROOT/scripts/check-detached-head-work.sh"
SESSION="$ROOT/scripts/session-start.sh"
GATE="$ROOT/scripts/pre-merge-check.sh"

fail=0
problem() { printf 'ERROR: %s\n' "$1"; fail=1; }
show() { printf '%s\n' "$1" | sed 's/^/        /' | tail -8; }

for f in "$LIB" "$VERDICT" "$WT_LIB" "$GOLDEN_FAST" "$GOLDEN_RECORD_LIB" "$SWEEP" "$DETACHED" "$SESSION" "$GATE"; do
  [ -f "$f" ] || { echo "FATAL: missing $f"; exit 2; }
done

WORK="$(mktemp -d "${TMPDIR:-/tmp}/check-family-test.XXXXXX")" || exit 2
trap 'rm -rf "$WORK"' EXIT

commit() { git -C "$1" add -A >/dev/null 2>&1 || true; git -C "$1" commit -qm "$2" --allow-empty; }

# A throwaway repo with two commits and NO remotes: refs are planted directly, so
# nothing here touches the host checkout or the network.
new_repo() { # <name> → path
  local d="$WORK/$1"
  mkdir -p "$d"
  git -C "$d" init -q -b main
  git -C "$d" config user.email test@example.com
  git -C "$d" config user.name test
  printf 'base\n' > "$d/README"
  commit "$d" base
  printf 'tip\n' >> "$d/README"
  commit "$d" tip
  printf '%s' "$d"
}

# The two states every shadow case needs: refs/remotes/github/main at the tip, and
# (optionally) a local refs/heads/github/main one commit behind it.
as_mainline() { git -C "$1" update-ref refs/remotes/github/main refs/heads/main; }
with_shadow() { git -C "$1" update-ref refs/heads/github/main refs/heads/main~1; }

# ── 1. the resolver answers for the line, or refuses with a distinguishable state ──
#
# One seam, three states. This is where a new candidate list is covered, rather
# than once per caller.

record() { ( cd "$1" && shift && . "$LIB" && mainline_integration_record "$@" ); }
field() { printf '%s\n' "$1" | awk -F'\t' -v n="$2" '{print $n}'; }

d=$(new_repo resolver-ok); as_mainline "$d"
REC="$(record "$d")"; RC=$?
[ "$RC" -eq 0 ] || problem "a resolved line returned rc=$RC, expected 0 (OK)"
[ "$(field "$REC" 1)" = "OK" ] || problem "a resolved line is not in the OK state (got '$(field "$REC" 1)')"
[ "$(field "$REC" 2)" = "github/main" ] || problem "the record does not name the candidate it used"
[ "$(field "$REC" 3)" = "refs/remotes/github/main" ] || problem "the record did not hand back the FULL refname (got '$(field "$REC" 3)')"

# 1b. the control that makes the shadow case bite: the same repo, shadow removed.
# (This is also the ordinary path: a checkout with no shadow must keep resolving.)
[ "$(field "$REC" 3)" = "refs/heads/github/main" ] \
  && problem "the resolver preferred the LOCAL branch over the remote-tracking ref — that is the #1470 defect itself"

with_shadow "$d"
REC="$(record "$d")"; RC=$?
[ "$RC" -eq 3 ] || problem "a shadowed line returned rc=$RC, expected 3 (SHADOWED) — the pre-#2462 callers handed git a short name and got a verdict"
[ "$(field "$REC" 1)" = "SHADOWED" ] || problem "a shadowed line is not in the SHADOWED state (got '$(field "$REC" 1)')"
case "$(field "$REC" 5)" in
  *refs/heads/github/main*) : ;;
  *) problem "the shadow refusal does not name the shadowing branch" ;;
esac

# 1c. missing is not shadowed and not diverged: a third state, with the names tried.
d=$(new_repo resolver-missing)
REC="$(record "$d")"; RC=$?
[ "$RC" -eq 1 ] || problem "a missing line returned rc=$RC, expected 1 (MISSING)"
[ "$(field "$REC" 1)" = "MISSING" ] || problem "a missing line is not in the MISSING state"
case "$(field "$REC" 5)" in
  *"tried:"*github/main*) : ;;
  *) problem "the missing refusal does not say which candidates were tried" ;;
esac

# 1d. the precedence has ONE home: a canonical remote under another NAME still
# answers (#1606), and no caller has to know its name.
d=$(new_repo resolver-upstream)
git -C "$d" remote add upstream https://github.com/scotthawes/PSP-latro.git
git -C "$d" update-ref refs/remotes/upstream/main refs/heads/main
REC="$(record "$d")"; RC=$?
[ "$RC" -eq 0 ] || problem "a canonical remote named 'upstream' did not resolve the line (rc=$RC) — the precedence is not asking by URL (#1606)"
[ "$(field "$REC" 2)" = "upstream/main" ] || problem "the canonical-remote candidate was not the one used (got '$(field "$REC" 2)')"

# 1e. no caller carries a candidate list any more. A text check, because a second
# copy can sit unused while every behavioural case above still passes.
for f in "$ROOT/scripts/session-start.sh" \
         "$ROOT/scripts/check-chg-record.sh" \
         "$ROOT/scripts/check-mainline-checkout.sh" \
         "$ROOT/scripts/workflow/chg-new.sh" \
         "$ROOT/scripts/golden-fast.sh"; do
  grep -qE 'for (cand|candidate) in github/main' "$f" \
    && problem "$(basename "$f") has grown its own candidate loop again — the precedence belongs to scripts/lib/mainline.sh"
  grep -q 'CANDIDATES=' "$f" \
    && problem "$(basename "$f") carries a candidate list again"
done

# ── 2. the two live shadow defects ────────────────────────────────────────────
#
# Both used to hand a SHORT ref name to git. With refs/heads/github/main present,
# git prefers the local branch — so the golden tier scoped its screens from a
# commit that is not the line, and the reclaim sweep classified every branch
# against one. Each fixture drives the shipped script; the control is the same
# fixture with the shadow removed.

# 2a. the golden path (scripts/golden-fast.sh, pick_mainline).
golden_fixture() { # <name> → path
  local d; d=$(new_repo "$1")
  mkdir -p "$d/scripts/lib" "$d/tests/integration/golden" "$d/tests/unit"
  cp "$GOLDEN_FAST" "$d/scripts/golden-fast.sh"
  cp "$ROOT/scripts/golden-scope.sh" "$d/scripts/golden-scope.sh"
  cp "$ROOT/tests/unit/check_golden_fixtures.py" "$d/tests/unit/check_golden_fixtures.py"
  cp "$LIB" "$d/scripts/lib/mainline.sh"
  cp "$VERDICT" "$d/scripts/lib/verdict.sh"
  # #2617: golden-fast sources the record predicate. Without the lib the fixture
  # exits 2 before it scopes anything, and this check (in the phase pool) turns the
  # branch red (#2621/#2629's shape).
  cp "$GOLDEN_RECORD_LIB" "$d/scripts/lib/golden-record.sh"
  printf 'GOLDEN_ALL_SCREENS ?= menu:0\n' > "$d/Makefile"
  printf '{"screens": {"menu": {"sources": []}}}\n' > "$d/tests/integration/golden/golden.json"
  # A frame makes the fixture `recorded`: this case is about the mainline shadow,
  # not the record state, and a map-only fixture would exit 3 at the record door.
  # A real (if unreadable) `.raw` keeps the predicate honest — no test seam.
  printf 'synthetic frame\n' > "$d/tests/integration/golden/menu_frame_120.raw"
  commit "$d" "golden fixture scripts"
  printf '%s' "$d"
}

# A non-docs commit ahead of the line: a tree with NO diff is docs-only by #2494's
# rule and compares zero screens, which would make this control vacuous.
d=$(golden_fixture golden-clean); as_mainline "$d"
printf 'scope control\n' > "$d/NOTE"; commit "$d" "a non-docs change"
OUT="$(cd "$d" && bash scripts/golden-fast.sh --print-only 2>&1)"; RC=$?
[ "$RC" -eq 0 ] || { problem "golden-fast refused a clean checkout (rc=$RC)"; show "$OUT"; }
printf '%s\n' "$OUT" | grep -q 'golden-fast: menu:0' \
  || problem "golden-fast did not scope the screens in the clean state — the control is not load-bearing"

d=$(golden_fixture golden-shadow); as_mainline "$d"
printf 'scope control\n' > "$d/NOTE"; commit "$d" "a non-docs change"
with_shadow "$d"
OUT="$(cd "$d" && bash scripts/golden-fast.sh --print-only 2>&1)"; RC=$?
# The pre-#2462 script resolved the LOCAL branch here and exited 0 with a screen set
# scoped from the wrong commit. Refusing is the fix; the rc is what proves it.
[ "$RC" -ne 0 ] || { problem "golden-fast scoped the golden tier through a shadow and returned a verdict (rc=0) — the #1470 defect is back on the golden path"; show "$OUT"; }
printf '%s\n' "$OUT" | grep -qi 'shadow' \
  || problem "golden-fast refused without saying the name was shadowed"

# 2a-bis. #2682: src/main.c is shared infra, but a logging/exit-only main.c edit
# keeps the diff-scoped set; a unity-include or draw/text edit still runs the
# FULL sweep.
d=$(golden_fixture golden-main-scope)
printf '{"screens": {"menu": {"sources": []}}, "shared_infra": ["src/main.c"]}\n' \
  > "$d/tests/integration/golden/golden.json"
mkdir -p "$d/src"
printf 'int main(void) { return 0; }\n' > "$d/src/main.c"
commit "$d" "add main.c to scoping fixture"
as_mainline "$d"
printf 'int main(void) { printf("log path\\n"); return 0; }\n' > "$d/src/main.c"
commit "$d" "logging plumbing in main.c"
OUT="$(cd "$d" && bash scripts/golden-fast.sh --print-only 2>&1)"; RC=$?
[ "$RC" -eq 0 ] || { problem "golden-fast refused a logging-only main.c change (rc=$RC)"; show "$OUT"; }
printf '%s\n' "$OUT" | grep -q 'golden-fast: menu:0' \
  || { problem "a logging-only main.c change was escalated to the full sweep (#2682)"; show "$OUT"; }
printf '%s\n' "$OUT" | grep -q 'FULL sweep' \
  && { problem "a logging-only main.c change still runs the FULL sweep (#2682)"; show "$OUT"; }

as_mainline "$d"
printf '#include "extra.c"\nint main(void) { return 0; }\n' > "$d/src/main.c"
commit "$d" "unity include change in main.c"
OUT="$(cd "$d" && bash scripts/golden-fast.sh --print-only 2>&1)"; RC=$?
[ "$RC" -eq 0 ] || { problem "golden-fast refused a unity-include main.c change (rc=$RC)"; show "$OUT"; }
printf '%s\n' "$OUT" | grep -q 'FULL sweep' \
  || { problem "a unity-include main.c change did not escalate to the FULL sweep (#2682)"; show "$OUT"; }
printf '%s\n' "$OUT" | grep -q 'golden-fast-scope: all screens' \
  || { problem "the unity-include main.c escalation did not name all screens"; show "$OUT"; }

grep -q 'JOBS="${LANDING_GATE_JOBS:-4}"' "$ROOT/scripts/gates/landing-gate.sh" \
  || problem "landing-gate no longer defaults the capture pool to 4 (#2682)"

# 2b. the reclaim sweep (scripts/branch_reclamation_sweep.py).
sweep_fixture() { # <name> → path
  local d; d=$(new_repo "$1")
  mkdir -p "$d/scripts/lib"
  cp "$SWEEP" "$d/scripts/branch_reclamation_sweep.py"
  cp "$LIB" "$d/scripts/lib/mainline.sh"
  # Commit the tool on main, so it exists on every branch the fixture creates.
  commit "$d" "sweep fixture scripts"
  git -C "$d" checkout -q -b feat
  printf 'work\n' > "$d/FEAT"
  commit "$d" "unlanded work"
  git -C "$d" checkout -q main
  as_mainline "$d"
  printf '%s' "$d"
}

d=$(sweep_fixture sweep-clean)
OUT="$(cd "$d" && python3 scripts/branch_reclamation_sweep.py --json 2>&1)"; RC=$?
[ "$RC" -eq 0 ] || { problem "the reclaim sweep failed on a clean checkout (rc=$RC)"; show "$OUT"; }
printf '%s\n' "$OUT" | grep -q '"at-risk"' \
  || problem "the reclaim sweep no longer reports unlanded work in the clean state — the control is not load-bearing"

d=$(sweep_fixture sweep-shadow); with_shadow "$d"
OUT="$(cd "$d" && python3 scripts/branch_reclamation_sweep.py --json 2>&1)"; RC=$?
[ "$RC" -eq 2 ] || { problem "the reclaim sweep measured branches through a shadow (rc=$RC, expected 2/refusal) — the #1470 defect is back on the reclamation path"; show "$OUT"; }
printf '%s\n' "$OUT" | grep -qi 'shadow' \
  || problem "the reclaim sweep refused without naming the shadow"

# ── 3. the merge gate keeps THREE outcomes ────────────────────────────────────
#
# ok / findings / could-not-audit. The collapse #2462 removed printed the same soft
# warning for the last two, so a gate that failed to run read as a finding rather
# than as a gate that did not run. The states must stay distinct AND the wiring must
# go through the one mapping (a text check, because running the whole gate needs a
# PSP toolchain).
gate_line() { ( . "$VERDICT" && verdict_gate_line "$1" "$2" ); }

L_OK="$(gate_line check-unmerged-branches 0)"
L_FIND="$(gate_line check-unmerged-branches 1)"
L_CANT="$(gate_line check-unmerged-branches 2)"
[ "$(printf '%s' "$L_OK" | cut -f1)" = "pass" ] || problem "the gate does not read rc 0 as a pass (got '$L_OK')"
[ "$(printf '%s' "$L_FIND" | cut -f1)" = "warn" ] || problem "the gate does not read findings as a warning (got '$L_FIND')"
[ "$(printf '%s' "$L_CANT" | cut -f1)" = "fail" ] || problem "the gate does not read could-not-audit as a failure (got '$L_CANT') — the third outcome collapsed"
[ "$L_FIND" != "$L_CANT" ] || problem "findings and could-not-audit map to the SAME gate outcome — the #2462 collapse is back"
[ "$(printf '%s' "$L_CANT" | cut -f2)" = "could-not-audit" ] || problem "the could-not-audit state is no longer named"
grep -q 'verdict_gate_line' "$GATE" \
  || problem "pre-merge-check.sh no longer maps the unmerged-branch exit code through the shared verdict — a caller can drift again"

# ── 4. one clean predicate, and the two callers agree ─────────────────────────
#
# The case where they used to disagree: a tree with ONLY untracked files. The
# tracked tree is clean (that is what the detached-HEAD guard asks), and the report
# must say so while still showing the untracked file.

clean_fixture() { # <name> → path
  local d; d=$(new_repo "$1")
  mkdir -p "$d/scripts/lib"
  cp "$DETACHED" "$d/scripts/check-detached-head-work.sh"
  chmod +x "$d/scripts/check-detached-head-work.sh"
  cp "$SESSION" "$d/scripts/session-start.sh"
  cp "$LIB" "$d/scripts/lib/mainline.sh"
  cp "$WT_LIB" "$d/scripts/lib/worktree.sh"
  cp "$VERDICT" "$d/scripts/lib/verdict.sh"
  commit "$d" "clean fixture scripts"
  printf '%s' "$d"
}

d=$(clean_fixture clean-untracked); as_mainline "$d"
git -C "$d" checkout -q --detach
printf 'scratch\n' > "$d/scratch.txt"

( cd "$d" && . scripts/lib/worktree.sh && worktree_tracked_dirty . )
[ "$?" -eq 1 ] || problem "the clean predicate calls an untracked-only tree 'tracked dirty'"
( cd "$d" && . scripts/lib/worktree.sh && worktree_dirty . )
[ "$?" -eq 0 ] || problem "the clean predicate does not see the untracked file at all"
[ "$(cd "$d" && . scripts/lib/worktree.sh && worktree_untracked_count .)" = "1" ] \
  || problem "the predicate's untracked count does not match the one untracked file"

OUT="$(cd "$d" && bash scripts/check-detached-head-work.sh --repo . 2>&1)"; RC=$?
[ "$RC" -eq 0 ] || { problem "the detached-HEAD guard treats untracked-only work as at-risk (rc=$RC)"; show "$OUT"; }
printf '%s\n' "$OUT" | grep -q 'tracked tree clean' \
  || problem "the detached-HEAD guard no longer names the tracked tree as the thing it judged"

# Derive the report from the same fixture. A stub `gh` keeps it offline and
# hermetic; the report's Clean line is the observable agreement.
mkdir -p "$WORK/bin"
printf '#!/usr/bin/env bash\necho "[]"\n' > "$WORK/bin/gh"
chmod +x "$WORK/bin/gh"
OUT="$(cd "$d" && PATH="$WORK/bin:$PATH" bash scripts/session-start.sh 2>&1)"; RC=$?
[ "$RC" -eq 0 ] || { problem "session-start exited rc=$RC on the clean fixture"; show "$OUT"; }
printf '%s\n' "$OUT" | grep -q 'Clean:.*untracked file' \
  || problem "the session report does not distinguish untracked-only from tracked changes — the two callers disagree again"
printf '%s\n' "$OUT" | grep -q 'Clean:.*no (tracked changes)' \
  && problem "the session report calls an untracked-only tree 'tracked changes' — the duplication is back"

grep -q 'worktree_tracked_dirty' "$SESSION" \
  || problem "the session report no longer asks the shared clean predicate"
grep -q 'git status --porcelain' "$SESSION" \
  && problem "the session report has re-inlined a git-status clean test"

# The control that keeps "tracked dirty" load-bearing: a real edit must still fire.
printf 'edit\n' >> "$d/README"
( cd "$d" && . scripts/lib/worktree.sh && worktree_tracked_dirty . )
[ "$?" -eq 0 ] || problem "the clean predicate misses a tracked edit — the untracked case proves nothing"

# ── 5. the Python consumer asks the resolver, and a drift test to keep it so ──
#
# Two runtimes justify one shared implementation behind a subprocess. The text half
# catches a hand-ported copy coming back; the behavioural half drives the real
# function against a shadow.

d=$(new_repo py-shadow); as_mainline "$d"; with_shadow "$d"
PY_OUT="$(cd "$d" && PYTHONPATH="$ROOT/scripts/lib" python3 -c '
import fix_reachability as fr
full, why = fr._resolve_mainline(".", "github/main")
print("%r|%s" % (full, why))
' 2>&1)"
case "$PY_OUT" in
  "None|"*) : ;;
  *) problem "fix_reachability did not refuse a shadowed mainline (got: $PY_OUT)"; show "$PY_OUT" ;;
esac
printf '%s\n' "$PY_OUT" | grep -q 'refs/heads/github/main' \
  || problem "fix_reachability's refusal does not carry the resolver's reason (it may be porting the rule again)"

grep -q 'mainline.sh' "$ROOT/scripts/lib/fix_reachability.py" \
  || problem "fix_reachability no longer asks scripts/lib/mainline.sh"
grep -q 'refs/remotes/{ref}' "$ROOT/scripts/lib/fix_reachability.py" \
  && problem "fix_reachability has hand-ported the resolver's rule again"
grep -q 'INTEGRATION_NAMES' "$ROOT/tests/unit/check_golden_fixtures.py" \
  && problem "check_golden_fixtures carries its own candidate list again"
grep -q 'mainline.sh' "$ROOT/tests/unit/check_golden_fixtures.py" \
  || problem "check_golden_fixtures no longer asks the shared resolver"

# ── verdict ───────────────────────────────────────────────────────────────────
if [ "$fail" -ne 0 ]; then
  echo "❌ check-check-family: FAILED"
  exit 1
fi
echo "✅ check-check-family: OK — the line, the clean predicate and the verdict have one owner; a shadow is refused on the golden and reclamation paths; the gate keeps ok/findings/could-not-audit apart"
